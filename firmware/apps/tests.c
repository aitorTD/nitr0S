// App Test: las oposiciones y la carrera, por puertas separadas.
//
// Decisiones ya cerradas que se ven aquí:
//  T1: el registro guarda CUATRO niveles, pero la interfaz de v1 ofrece dos.
//      El fallo se registra como "otra vez" y el acierto como "bien", con
//      grade_source = derivada.
//  T2: los dos modos, y se elige antes de empezar junto con cuántas preguntas. Por
//      omisión se corrige cada una al contestarla; en modo EXAMEN no se dice nada hasta
//      la nota. Cambiado por el autor el 22-12-2026: antes solo había examen.
//
// POR QUÉ DOS PUERTAS Y NO UNA LISTA CON TODO.
//
// Lo que se repasa son dos cosas que no se mezclan: el temario de las
// oposiciones al cuerpo de Técnicos Auxiliares de Informática y las
// asignaturas de la carrera de Psicología. No es una etiqueta para filtrar:
// son dos sesiones de estudio distintas, en dos momentos distintos del día, y
// una sola lista obligaría a esquivar la mitad de las filas cada vez. La
// separación la hace EL ALMACÉN, con un conjunto de datos por categoría
// (1003 y 1004), y no esta app: una app que se olvide de filtrar enseña los de
// la carrera dentro de las oposiciones y nadie se entera hasta verlo.
//
// QUÉ PREGUNTAS SALEN. Lo que toca hoy según nucleo/planificador.c, y si se piden más,
// nuevas: lo vencido va siempre primero (T4). O al azar, o solo las que se fallaron la última
// vez. Salir en un test cuenta igual en los tres.
//
// DE DÓNDE SALEN LAS PREGUNTAS. De dos sitios, y hacen falta los dos. El
// PUNTERO de cada banco —su nombre y el resumen SHA-256 de sus preguntas—
// llega por el registro de operaciones, como cualquier otra entidad. Los
// BYTES llegan por el canal de contenido y los guarda la plataforma en la
// tarjeta; esta app los pide con banco_bytes y los entiende con nucleo/banco.c.
// Lo que todavía no se ha bajado se dice en la fila en vez de abrirse vacío.
#include "registro.h"
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/banco.h"
#include "../nucleo/render.h"

// Los dos conjuntos de datos, uno por puerta. El número es el mismo que usa el
// almacén y que usa la consola al publicar: cambiarlo aquí sin cambiarlo allí
// deja la pantalla vacía sin decir por qué.
#define DS_TAI 1003u
#define DS_PSICOLOGIA 1004u

// Tope de bancos que se enseñan de una puerta. Doce son tres pantallas y más
// temas de los que nadie lleva abiertos a la vez; el tope está para que la
// arena de la app no dependa de cuántos bancos publique la consola.
#define MAX_BANCOS 12
#define MAX_NOMBRE 40
// Preguntas por sesión, como mucho. Un banco puede traer mil; salen salteadas y no se
// repite ninguna hasta haber pasado por todas.
#define MAX_PREGUNTAS 200
#define TODAS 9999  // en el gusto guardado: todas las que haya

typedef enum {
    VISTA_PUERTAS = 0,  // «Test TAI» o «Test Psicología»
    VISTA_BANCOS,       // los bancos de la puerta elegida
    VISTA_AJUSTES,      // cuántas y en qué modo
    VISTA_SESION,       // una pregunta
    VISTA_RESULTADO,
    VISTA_FALLOS,       // las falladas, con la buena a la vista
} vista_t;

typedef struct {
    char nombre[MAX_NOMBRE];
    char hash[65];
    bool bajado;
    int16_t preguntas;  // -1 si aún no se sabe
    // Del plan. Las que no traen solución no se programan.
    int16_t hoy, manana;  // las que tocan ya, y las que tocarán mañana si hoy no se hace nada
    int16_t falladas;     // la última vez
    int16_t vistas;       // alguna vez
} banco_t;

typedef struct {
    vista_t vista;
    int16_t puerta;      // 0 = TAI, 1 = Psicología
    int16_t sel_puerta;
    int16_t sel_banco;
    int16_t pagina;
    int16_t fpp;
    int16_t n_bancos;
    banco_t bancos[MAX_BANCOS];
    // Cuántos bancos tiene CADA puerta, para poder decirlo en la primera
    // pantalla sin entrar. Se cuentan las dos aunque solo se liste una.
    int16_t n_puerta[2];

    // La sesión en marcha.
    int16_t i;        // pregunta actual
    int16_t sel_op;   // opción marcada
    int16_t sel_aj;   // fila de los ajustes
    uint32_t bank_id;
    uint32_t desde_ms;  // cuándo salió la pregunta
    int16_t anotadas;   // respuestas que se han guardado
    int16_t perdidas;   // y las que no se pudo
    bool corregida;   // la de delante ya está contestada y se está viendo la solución
    int16_t n;        // preguntas de la sesión
    int16_t aciertos;
    int16_t vistas;   // del banco, contando esta sesión
    bool hay_plan;
    uint16_t dia;     // el de hoy, para el plan. 0 sin hora
    uint32_t azar;    // cambia en cada sesión
    int16_t puntuan;  // las que traen la solución: solo esas cuentan para la nota
    int16_t i_fallo;
    int8_t respuestas[MAX_PREGUNTAS];
    int8_t buenas[MAX_PREGUNTAS];   // -1 si el banco no la trae
    int16_t cuales[MAX_PREGUNTAS];  // qué preguntas del banco han tocado
    // La pregunta que se está pintando, leída del buffer en cada repintado.
    // Se guarda entera y no un puntero al JSON porque el buffer es DE LA
    // PLATAFORMA y vale hasta la llamada siguiente: pintar desde él sería
    // pintar desde memoria que ya puede ser de otro banco.
    n0_banco_pregunta_t p;
    bool hay_p;
} estado_t;

// EL SORTEO. De «desde», avanzando de «paso» en «paso» y dando la vuelta: con un paso que
// no comparta divisores con el total, se pasa por todas antes de repetir ninguna, y basta
// con recordar por dónde se va. Fuera de la arena, que se borra al cerrar la app; al
// dormir se pierde y entonces se empieza otra vuelta por otro sitio.
typedef struct {
    char hash[9];
    int16_t total, desde, paso, hechas;
} vuelta_t;
static vuelta_t g_vueltas[2 * MAX_BANCOS];

static int mcd(int a, int b) {
    while (b) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

static uint32_t mezclar(uint32_t x) {
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    return x ^ (x >> 16);
}

static vuelta_t *vuelta_de(n0_ctx_t *c, const char *hash, int16_t total) {
    vuelta_t *v = NULL;
    for (size_t i = 0; i < sizeof(g_vueltas) / sizeof(g_vueltas[0]) && !v; i++)
        if (!memcmp(g_vueltas[i].hash, hash, 8) || !g_vueltas[i].hash[0]) v = &g_vueltas[i];
    if (!v) v = &g_vueltas[(uint8_t)hash[0] % (2 * MAX_BANCOS)];  // no cabe: se olvida una
    if (memcmp(v->hash, hash, 8) || v->total != total || v->hechas >= total) {
        static n0_tablero_hora_t h;
        memset(&h, 0, sizeof(h));
        if (!c->sv->tablero_hora || c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
        snprintf(v->hash, sizeof(v->hash), "%.8s", hash);
        v->total = total;
        v->hechas = 0;
        v->desde = 0;
        v->paso = 1;
        if (h.ahora_s > 0) {  // sin hora, en el orden del banco
            const uint32_t az = mezclar((uint32_t)h.ahora_s);
            v->desde = (int16_t)(az % (uint32_t)total);
            v->paso = (int16_t)(1 + (az >> 12) % (uint32_t)total);
            while (mcd(v->paso, total) != 1) v->paso++;
        }
    }
    return v;
}

// CÓMO SE QUIEREN LOS TESTS. Vale para todos los bancos y lo guarda la plataforma, para no
// tener que elegirlo cada día.
typedef enum { LO_QUE_TOCA = 0, AL_AZAR, SOLO_FALLOS } modo_t;
static struct {
    int16_t cuantas;
    bool examen;
    modo_t modo;
} g_gusto = {20, false, LO_QUE_TOCA};

static void gusto_leer(n0_ctx_t *c) {
    uint32_t v = 0;
    if (!c->sv->tests_gusto || c->sv->tests_gusto(c, &v, false) != N0_OK) return;
    if ((v & 0xFFFF) == 0 || (v & 0xFFFF) > TODAS) return;
    g_gusto.cuantas = (int16_t)(v & 0xFFFF);
    g_gusto.examen = (v >> 16) & 1;
    g_gusto.modo = ((v >> 17) & 3) <= SOLO_FALLOS ? (modo_t)((v >> 17) & 3) : LO_QUE_TOCA;
}

static void gusto_guardar(n0_ctx_t *c) {
    uint32_t v = (uint32_t)g_gusto.cuantas | (g_gusto.examen ? 1u << 16 : 0) | (uint32_t)g_gusto.modo << 17;
    if (c->sv->tests_gusto) c->sv->tests_gusto(c, &v, true);
}

// El modo vale para todos los bancos: en uno sin fallos, «solo fallos» no se puede.
static modo_t modo_de(const banco_t *b) {
    return g_gusto.modo == SOLO_FALLOS && b->falladas == 0 ? LO_QUE_TOCA : g_gusto.modo;
}

static void otro_modo(const banco_t *b) {
    const modo_t m = modo_de(b);
    g_gusto.modo = m == LO_QUE_TOCA ? AL_AZAR : m == AL_AZAR && b->falladas > 0 ? SOLO_FALLOS : LO_QUE_TOCA;
}

static int16_t tope_de(const banco_t *b) {
    const int16_t hay = modo_de(b) == SOLO_FALLOS ? b->falladas : b->preguntas;
    return hay < MAX_PREGUNTAS ? hay : MAX_PREGUNTAS;
}

static int16_t cuantas_de(const banco_t *b) {
    const int16_t t = tope_de(b);
    return g_gusto.cuantas < t ? g_gusto.cuantas : t;
}

static void otra_cantidad(const banco_t *b) {
    static const int16_t PASOS[] = {5, 10, 20, 30, 50, 100};
    const int16_t t = tope_de(b), hay = cuantas_de(b);
    if (t <= PASOS[0]) return;  // no hay qué elegir, y no se toca lo de los demás bancos
    if (hay >= t) {
        g_gusto.cuantas = PASOS[0];
        return;
    }
    g_gusto.cuantas = TODAS;
    for (size_t i = 0; i < sizeof(PASOS) / sizeof(PASOS[0]); i++)
        if (PASOS[i] > hay && PASOS[i] < t) {
            g_gusto.cuantas = PASOS[i];
            return;
        }
}

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static uint32_t ds_de(int16_t puerta) { return puerta == 1 ? DS_PSICOLOGIA : DS_TAI; }

static const char *rotulo_puerta(int16_t puerta) {
    return puerta == 1 ? "Test Psicología" : "Test TAI";
}

// --- Leer el almacén ---------------------------------------------------------

// Cuántos bancos hay en cada puerta. Se recorre sin copiar nada: lo único que
// hace falta en la primera pantalla es el número.
static void contar_puertas(n0_ctx_t *c) {
    estado_t *e = est(c);
    for (int16_t pu = 0; pu < 2; pu++) {
        e->n_puerta[pu] = 0;
        if (!c->sv->lista_abrir) continue;
        void *it = NULL;
        if (c->sv->lista_abrir(c, ds_de(pu), &it) != N0_OK) continue;
        for (;;) {
            const char *t = NULL, *h = NULL;
            n0_id_t id = {0, 0};
            uint8_t m = 0;
            if (c->sv->lista_siguiente(c, it, &t, &h, &id, &m) != N0_OK) break;
            e->n_puerta[pu]++;
        }
        c->sv->lista_cerrar(c, it);
    }
}

// Contar un banco: cuántas trae y, de esas, cuántas tocan.
typedef struct {
    const n0_plan_tabla_t *plan;
    banco_t *b;
    uint16_t dia;
} cuenta_t;

static void contar_una(void *ctx, int i, const n0_banco_pregunta_t *p) {
    (void)i;
    cuenta_t *k = ctx;
    const n0_plan_t *q = p->correcta >= 0 ? n0_plan_de(k->plan, p->question_id) : NULL;
    if (!q) return;
    k->b->vistas++;
    k->b->falladas = (int16_t)(k->b->falladas + q->mal);
    if (!k->dia) return;
    k->b->hoy = (int16_t)(k->b->hoy + (q->vence <= k->dia));
    k->b->manana = (int16_t)(k->b->manana + (q->vence <= k->dia + 1));
}

static void contar_banco(n0_ctx_t *c, banco_t *b) {
    estado_t *e = est(c);
    b->bajado = false;
    b->preguntas = -1;
    b->hoy = b->manana = b->falladas = b->vistas = 0;
    const char *datos = NULL;
    size_t n = 0;
    if (!c->sv->banco_bytes || !b->hash[0] || c->sv->banco_bytes(c, b->hash, &datos, &n) != N0_OK || !datos)
        return;
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    e->dia = c->sv->tablero_hora && c->sv->tablero_hora(c, &h) == N0_OK ? n0_plan_dia(h.ahora_s) : 0;
    cuenta_t k = {.plan = c->sv->tests_plan ? c->sv->tests_plan(c) : NULL, .b = b, .dia = e->dia};
    e->hay_plan = k.plan != NULL;
    b->bajado = true;
    b->preguntas = (int16_t)n0_banco_recorrer(datos, n, contar_una, &k);
}

// Los bancos de la puerta abierta, con su nombre y su hash copiados a la
// arena: el almacén reutiliza su buffer en cada llamada.
//
// Se mira TAMBIÉN si el contenido está bajado, y se mira aquí y no al pintar:
// preguntarlo en cada repintado sería abrir un fichero de la tarjeta cuatro
// veces por segundo, y el repintado tiene presupuesto.
static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->n_bancos = 0;
    if (!c->sv->lista_abrir) return N0_ERR_SIN_CAP;
    void *it = NULL;
    n0_err_t r = c->sv->lista_abrir(c, ds_de(e->puerta), &it);
    if (r != N0_OK) return r;
    for (;;) {
        const char *t = NULL, *h = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (c->sv->lista_siguiente(c, it, &t, &h, &id, &m) != N0_OK) break;
        if (e->n_bancos >= MAX_BANCOS) continue;
        banco_t *b = &e->bancos[e->n_bancos];
        snprintf(b->nombre, sizeof(b->nombre), "%s", t ? t : "(sin nombre)");
        snprintf(b->hash, sizeof(b->hash), "%s", h ? h : "");
        contar_banco(c, b);
        e->n_bancos++;
    }
    c->sv->lista_cerrar(c, it);
    if (e->sel_banco >= e->n_bancos) e->sel_banco = (int16_t)(e->n_bancos > 0 ? e->n_bancos - 1 : 0);
    contar_puertas(c);
    return N0_OK;
}

// Cargar la pregunta `e->i` del banco elegido en `e->p`. Vuelve a pedir el
// buffer cada vez a propósito: entre una pregunta y la siguiente puede haber
// pasado cualquier cosa con la tarjeta, y leer de un puntero viejo sería leer
// de donde ya no hay nada.
static void cargar_pregunta(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->hay_p = false;
    if (e->sel_banco < 0 || e->sel_banco >= e->n_bancos) return;
    if (!c->sv->banco_bytes) return;
    const char *datos = NULL;
    size_t n = 0;
    if (c->sv->banco_bytes(c, e->bancos[e->sel_banco].hash, &datos, &n) != N0_OK) return;
    if (!datos) return;
    e->hay_p = n0_banco_pregunta(datos, n, e->cuales[e->i], &e->p);
    e->bank_id = n0_banco_id(datos, n);
    e->desde_ms = c->sv->ahora_ms ? c->sv->ahora_ms(c) : 0;
}

// --- El ciclo de vida de la app ----------------------------------------------

_Static_assert(sizeof(estado_t) <= 4000, "no cabe en su arena (registro.c)");

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = est(c);
    memset(e, 0, sizeof(*e));
    e->vista = VISTA_PUERTAS;
    e->fpp = 6;
    memset(e->respuestas, -1, sizeof(e->respuestas));
    contar_puertas(c);
    gusto_leer(c);
    return N0_OK;
}

void n0_tests_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (!c || !c->estado || fpp <= 0) return;
    est(c)->fpp = fpp;
}

static n0_err_t cambiaron_datos(n0_ctx_t *c, uint32_t ds) {
    estado_t *e = est(c);
    if (ds != DS_TAI && ds != DS_PSICOLOGIA) return N0_OK;
    // Fuera de la lista de bancos solo se actualizan los contadores: recargar
    // la lista mientras alguien está contestando le cambiaría el banco debajo.
    if (e->vista == VISTA_BANCOS) releer(c);
    else contar_puertas(c);
    return N0_OK;
}

// ELEGIR CON EL PLAN. De una pasada, quedándose con las de número más bajo: primero lo que
// toca, por lo que lleva esperando; luego las nuevas, revueltas; luego lo que aún no toca; y
// al final las que no traen solución, que ni se corrigen ni se aprenden.
typedef struct {
    const n0_plan_tabla_t *plan;
    estado_t *e;
    int16_t quiere;
    bool fallos;
} eleccion_t;
static uint32_t g_puntos[MAX_PREGUNTAS];

static void elegir_una(void *ctx, int i, const n0_banco_pregunta_t *p) {
    eleccion_t *k = ctx;
    estado_t *e = k->e;
    const n0_plan_t *q = p->correcta >= 0 ? n0_plan_de(k->plan, p->question_id) : NULL;
    const uint32_t az = e->azar ? mezclar(e->azar + (uint32_t)i) : 0;
    uint32_t v;
    if (k->fallos) {
        if (!q || !q->mal) return;
        v = (127u - q->fallos) << 8 | (az & 0xFF);
    } else if (q) {  // sin hora no se sabe qué ha vencido: por orden, y basta
        v = (e->dia && q->vence > e->dia ? 2u << 30 : 0) | (uint32_t)q->vence << 8 | (az & 0xFF);
    } else {
        v = (p->correcta >= 0 ? 1u : 3u) << 30 | az >> 2;
    }
    if (e->n == k->quiere && g_puntos[e->n - 1] <= v) return;
    int j = e->n < k->quiere ? e->n++ : e->n - 1;
    for (; j > 0 && g_puntos[j - 1] > v; j--) {
        g_puntos[j] = g_puntos[j - 1];
        e->cuales[j] = e->cuales[j - 1];
    }
    g_puntos[j] = v;
    e->cuales[j] = (int16_t)i;
}

static void elegir(n0_ctx_t *c, const banco_t *b, modo_t modo) {
    estado_t *e = est(c);
    const char *datos = NULL;
    size_t n = 0;
    e->n = 0;
    if (c->sv->banco_bytes(c, b->hash, &datos, &n) != N0_OK || !datos) return;
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    if (!c->sv->tablero_hora || c->sv->tablero_hora(c, &h) != N0_OK) h.ahora_s = 0;
    e->dia = n0_plan_dia(h.ahora_s);
    e->azar = h.ahora_s > 0 ? mezclar((uint32_t)h.ahora_s) : 0;  // sin hora, en el orden del banco
    eleccion_t k = {.plan = c->sv->tests_plan ? c->sv->tests_plan(c) : NULL, .e = e,
                    .quiere = cuantas_de(b), .fallos = modo == SOLO_FALLOS};
    n0_banco_recorrer(datos, n, elegir_una, &k);
}

static void elegir_al_azar(n0_ctx_t *c, const banco_t *b) {
    estado_t *e = est(c);
    // Si la vuelta se acaba a medias se empieza otra, saltándose las que ya están en esta
    // sesión: quien pide veinte tiene veinte, y ninguna dos veces.
    const int16_t quiere = cuantas_de(b);
    vuelta_t *v = NULL;
    e->n = 0;
    while (e->n < quiere) {
        v = vuelta_de(c, b->hash, b->preguntas);
        const int16_t q = (int16_t)((v->desde + (int32_t)v->paso * v->hechas++) % v->total);
        int k = 0;
        while (k < e->n && e->cuales[k] != q) k++;
        if (k == e->n) e->cuales[e->n++] = q;
    }
    e->vistas = v->hechas;
}

static void empezar_sesion(n0_ctx_t *c) {
    estado_t *e = est(c);
    const banco_t *b = &e->bancos[e->sel_banco];
    if (b->preguntas <= 0) return;  // sin preguntas no hay sesión que empezar
    const modo_t modo = modo_de(b);
    e->vistas = 0;
    if (modo == AL_AZAR) elegir_al_azar(c, b);
    else elegir(c, b, modo);
    if (e->n == 0) return;
    e->corregida = false;
    e->anotadas = e->perdidas = 0;
    e->vista = VISTA_SESION;
    e->i = 0;
    e->sel_op = 0;
    e->aciertos = 0;
    e->puntuan = 0;
    memset(e->respuestas, -1, sizeof(e->respuestas));
    memset(e->buenas, -1, sizeof(e->buenas));
    cargar_pregunta(c);
}

// Sin solución en el banco no hay acierto ni fallo que apuntar.
static void anotar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (e->p.correcta < 0) return;
    const n0_respuesta_t r = {
        .question_id = e->p.question_id,
        .bank_id = e->bank_id,
        .tardo_ms = c->sv->ahora_ms ? c->sv->ahora_ms(c) - e->desde_ms : 0,
        .elegida = (uint8_t)e->sel_op,
        .acierto = e->sel_op == e->p.correcta,
        .examen = g_gusto.examen,
        .primera = e->anotadas == 0,
    };
    if (c->sv->test_respuesta && c->sv->test_respuesta(c, &r) == N0_OK) e->anotadas++;
    else e->perdidas++;
}

static void siguiente(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->corregida = false;
    e->sel_op = 0;
    if (++e->i < e->n) {
        cargar_pregunta(c);
        return;
    }
    e->vista = VISTA_RESULTADO;
    contar_banco(c, &e->bancos[e->sel_banco]);  // con lo que se acaba de contestar
}

static bool fallada(const estado_t *e, int k) { return e->buenas[k] >= 0 && e->respuestas[k] != e->buenas[k]; }

// Deja en `e->p` la fallada siguiente a `desde` (o la anterior, con dir -1). Falso si no hay.
static bool ir_a_fallo(n0_ctx_t *c, int desde, int dir) {
    estado_t *e = est(c);
    for (int k = desde + dir; k >= 0 && k < e->n; k += dir)
        if (fallada(e, k)) {
            e->i = (int16_t)k;
            e->i_fallo = (int16_t)(e->i_fallo + dir);
            cargar_pregunta(c);
            return true;
        }
    return false;
}

// MANTENER ATRÁS SUBE UN NIVEL DENTRO DE LA APP, y por eso hay que pedírsela
// al shell. Atrás corta es la salida y el shell la maneja antes que nadie —
// «siempre hay vuelta atrás» no puede depender de que cada app se acuerde—,
// así que una app con pantallas dentro necesita OTRA acción, no secuestrar
// esa. Ver retiene_atras en app.h.
//
// En las puertas NO se retiene: allí subir un nivel es salir de la app, que es
// justo lo que el shell ya hace. Retenerla también allí dejaría la app sin
// salida por ese botón y obligaría a pulsar dos veces para lo mismo.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    // De elegir cuántas se vuelve a los bancos: todavía no hay nada que dejar a medias.
    if (e->vista == VISTA_AJUSTES && a == N0_ACT_ATRAS) return true;
    if (a != N0_ACT_ATRAS_LARGO) return false;
    return e->vista != VISTA_PUERTAS;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_FILA) {
        if (e->vista == VISTA_PUERTAS) {
            if ((int)ev->arg < 2) e->sel_puerta = (int16_t)ev->arg;
        } else if (e->vista == VISTA_BANCOS) {
            if ((int)ev->arg < e->n_bancos) e->sel_banco = (int16_t)ev->arg;
        } else if (e->vista == VISTA_AJUSTES) {
            if ((int)ev->arg < 4) e->sel_aj = (int16_t)ev->arg;
        } else if (e->vista == VISTA_SESION && e->hay_p && !e->corregida) {
            if ((int)ev->arg < e->p.n_opciones) e->sel_op = (int16_t)ev->arg;
        }
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);

    switch (e->vista) {
        case VISTA_PUERTAS:
            e->sel_puerta = n0_mover_sel(e->sel_puerta, 2, 2, ev->accion, paso);
            if (ev->accion == N0_ACT_ELEGIR) {
                e->puerta = e->sel_puerta;
                e->sel_banco = 0;
                e->pagina = 0;
                e->vista = VISTA_BANCOS;
                releer(c);
            }
            break;

        case VISTA_BANCOS:
            e->sel_banco = n0_mover_sel(e->sel_banco, e->n_bancos, e->fpp, ev->accion, paso);
            if (ev->accion == N0_ACT_ELEGIR && e->n_bancos > 0 &&
                e->bancos[e->sel_banco].bajado && e->bancos[e->sel_banco].preguntas > 0) {
                e->vista = VISTA_AJUSTES;
                e->sel_aj = 3;  // en «Empezar»: lo de la última vez está a una pulsación
                break;
            }
            // Volver a elegir asignatura es navegación INTERNA de la app, así
            // que va en una acción propia y no en «atrás»: atrás es del shell
            // y sale de la app entera, que no es lo que quiere quien se ha
            // equivocado de puerta.
            if (ev->accion == N0_ACT_ATRAS_LARGO) {
                e->vista = VISTA_PUERTAS;
                e->sel_puerta = e->puerta;
            }
            break;

        case VISTA_AJUSTES:
            e->sel_aj = n0_mover_sel(e->sel_aj, 4, 1, ev->accion, paso);
            if (ev->accion == N0_ACT_ATRAS || ev->accion == N0_ACT_ATRAS_LARGO) e->vista = VISTA_BANCOS;
            if (ev->accion != N0_ACT_ELEGIR) break;
            if (e->sel_aj == 0) otro_modo(&e->bancos[e->sel_banco]);
            else if (e->sel_aj == 1) otra_cantidad(&e->bancos[e->sel_banco]);
            else if (e->sel_aj == 2) g_gusto.examen = !g_gusto.examen;
            else {
                gusto_guardar(c);
                empezar_sesion(c);
            }
            break;

        case VISTA_SESION: {
            if (ev->accion == N0_ACT_ATRAS_LARGO) {
                e->vista = VISTA_BANCOS;
                break;
            }
            if (!e->hay_p) {
                if (ev->accion == N0_ACT_ELEGIR) e->vista = VISTA_BANCOS;
                break;
            }
            if (e->corregida) {  // solo ELEGIR: que un roce no se lleve la solución
                if (ev->accion == N0_ACT_ELEGIR) siguiente(c);
                break;
            }
            int16_t nop = e->p.n_opciones > 0 ? e->p.n_opciones : 1;
            // Una página de UNA fila. En una lista larga las teclas del canto
            // dan el salto grande, pero aquí no hay nada grande que saltar:
            // son cuatro opciones en una pantalla, y un «salto de página» de
            // cuatro filas manda siempre a la última, que es lo que pasaba.
            // Con todas las teclas moviendo una opción, cualquiera de las
            // cuatro recorre las respuestas y ninguna hace algo raro.
            e->sel_op = n0_mover_sel(e->sel_op, nop, 1, ev->accion, paso);
            if (ev->accion == N0_ACT_ELEGIR) {
                e->respuestas[e->i] = (int8_t)e->sel_op;
                e->buenas[e->i] = e->p.correcta;
                if (e->p.correcta >= 0) e->puntuan++;
                if (e->p.correcta >= 0 && e->sel_op == e->p.correcta) e->aciertos++;
                anotar(c);
                if (g_gusto.examen) siguiente(c);
                else e->corregida = true;
            }
            break;
        }

        case VISTA_RESULTADO:
            e->i_fallo = 0;
            if (ev->accion == N0_ACT_ELEGIR && ir_a_fallo(c, -1, 1)) {
                e->vista = VISTA_FALLOS;
            } else if (ev->accion == N0_ACT_ELEGIR || ev->accion == N0_ACT_ATRAS_LARGO) {
                e->vista = VISTA_BANCOS;
                releer(c);
            }
            break;

        case VISTA_FALLOS:
            if (ev->accion == N0_ACT_ATRAS_LARGO) e->vista = VISTA_RESULTADO;
            else if (ev->accion == N0_ACT_IZQUIERDA || ev->accion == N0_ACT_ANTERIOR) ir_a_fallo(c, e->i, -1);
            else if ((ev->accion == N0_ACT_ELEGIR || ev->accion == N0_ACT_DERECHA ||
                      ev->accion == N0_ACT_SIGUIENTE) && !ir_a_fallo(c, e->i, 1))
                e->vista = VISTA_RESULTADO;
            break;
    }
    return N0_OK;
}

// --- Pintar ------------------------------------------------------------------
//
// LAS CUATRO PANTALLAS SE PARECEN A LA DE INICIO, a propósito.
//
// El aparato tiene un estilo y no son cuatro: una cabecera con el nombre de
// dónde estás, un rótulo en versalitas con el contador de lo que hay debajo a
// la derecha, y una barra abajo que dice qué hace cada botón. La pantalla de
// inicio es eso mismo —«APLICACIONES», «RECORDATORIOS»— y estas lo son ahora
// también. Antes la lista de bancos no llevaba rótulo y el resultado era una
// lista de dos filas sueltas sin encabezar: dos pantallas que no se parecían
// a ninguna otra del aparato.
//
// El contador va en el rótulo y no en el título porque el título dice DÓNDE
// estás y el contador dice CUÁNTO hay, y mezclarlos obliga a leer el título
// entero para saber si hay algo.

// Una pregunta con la buena señalada con el visto y, si se falló, la elegida con la cruz.
static int16_t pregunta_corregida(n0_vista_t *v, int16_t p, const estado_t *e) {
    const int buena = e->buenas[e->i], mia = e->respuestas[e->i];
    int16_t pr = n0_pregunta(v, p, e->p.enunciado, (int16_t)(buena >= 0 ? buena : mia));
    for (int i = 0; i < e->p.n_opciones; i++)
        n0_fila(v, pr, e->p.opciones[i], NULL,
                i == buena ? N0_MARCA_HECHO : i == mia && buena >= 0 ? N0_MARCA_MAL : N0_MARCA_NINGUNA);
    return pr;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    static char sub[MAX_BANCOS][24];
    static char titulo[48];

    if (e->vista == VISTA_PUERTAS) {
        int16_t p = n0_pantalla(v, "Test");
        int16_t l = n0_lista(v, p, e->sel_puerta, 0, 1, N0_LISTA_ABRE);
        n0_lista_rotulo(v, l, "QUÉ SE REPASA");
        for (int16_t pu = 0; pu < 2; pu++) {
            // Cuántos bancos hay detrás de cada puerta. Es el dato que decide
            // por cuál entrar, así que va en la fila y no una pantalla más
            // adentro. Cero se dice con palabras: un «0» a la derecha se lee
            // como un contador roto.
            if (e->n_puerta[pu] == 0) snprintf(sub[pu], sizeof(sub[pu]), "sin bancos");
            else if (e->n_puerta[pu] == 1) snprintf(sub[pu], sizeof(sub[pu]), "1 banco");
            else snprintf(sub[pu], sizeof(sub[pu]), "%d bancos", e->n_puerta[pu]);
            n0_fila(v, l, rotulo_puerta(pu), sub[pu],
                    e->n_puerta[pu] > 0 ? N0_MARCA_PENDIENTE : N0_MARCA_NINGUNA);
        }
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
        n0_accion(v, b, N0_ACT_ELEGIR, "Entrar");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    if (e->vista == VISTA_BANCOS) {
        int16_t p = n0_pantalla(v, rotulo_puerta(e->puerta));
        if (e->n_bancos == 0) {
            // HUECO MARCADO, y la causa de ESTE hueco y no una genérica.
            // «No hay bancos» y «hay bancos pero no se han bajado» se arreglan
            // en sitios distintos: uno en la consola, el otro sincronizando.
            n0_vacio(v, p, "Aquí no hay bancos todavía.",
                     "Publica preguntas en el panel y sincroniza.");
            int16_t b0 = n0_barra(v, p);
            n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
            n0_accion(v, b0, N0_ACT_ATRAS_LARGO, "Materia");
            return N0_OK;
        }
        int16_t fpp = e->fpp > 0 ? e->fpp : 1;
        int16_t paginas = (int16_t)((e->n_bancos + fpp - 1) / fpp);
        int16_t pagina = (int16_t)(e->sel_banco / fpp);
        int16_t l = n0_lista(v, p, e->sel_banco, pagina, paginas, N0_LISTA_ABRE);
        n0_lista_rotulo(v, l, "BANCOS");
        for (int16_t i = 0; i < e->n_bancos; i++) {
            const banco_t *b = &e->bancos[i];
            if (!b->bajado)
                snprintf(sub[i], sizeof(sub[i]), "sin bajar");
            else if (b->preguntas <= 0)
                snprintf(sub[i], sizeof(sub[i]), "vacío");
            else if (b->hoy > 0)
                snprintf(sub[i], sizeof(sub[i]), "%d para hoy", b->hoy);
            else
                snprintf(sub[i], sizeof(sub[i]), "%d preguntas", b->preguntas);
            // La marca dice de un vistazo si se puede abrir: pendiente es
            // «listo para repasar» y sin entregar es «aún no está aquí».
            n0_fila(v, l, b->nombre, sub[i],
                    b->bajado ? (b->preguntas > 0 ? N0_MARCA_PENDIENTE : N0_MARCA_NINGUNA)
                              : N0_MARCA_SIN_ENTREGAR);
        }
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
        n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Materia");
        return N0_OK;
    }

    if (e->vista == VISTA_AJUSTES) {
        const banco_t *bk = &e->bancos[e->sel_banco];
        const int16_t n = cuantas_de(bk);
        int16_t p = n0_pantalla(v, bk->nombre);
        int16_t l = n0_lista(v, p, e->sel_aj, 0, 1, N0_LISTA_ABRE);
        n0_lista_rotulo(v, l, "ANTES DE EMPEZAR");
        const modo_t m = modo_de(bk);
        const int hay = m == SOLO_FALLOS ? bk->falladas : bk->preguntas;
        const int cuenta = m == SOLO_FALLOS ? bk->falladas : m == LO_QUE_TOCA ? bk->hoy : 0;
        const char *que = m == SOLO_FALLOS ? "solo fallos" : m == AL_AZAR ? "al azar" : "lo que toca";
        if (cuenta > 0) snprintf(sub[1], sizeof(sub[1]), "%s (%d)", que, cuenta);
        else snprintf(sub[1], sizeof(sub[1]), "%s", que);
        n0_fila(v, l, "Repasar", sub[1], N0_MARCA_NINGUNA);
        if (n == hay) snprintf(sub[0], sizeof(sub[0]), "todas (%d)", n);
        else snprintf(sub[0], sizeof(sub[0]), "%d de %d", n, hay);
        n0_fila(v, l, "Preguntas", sub[0], N0_MARCA_NINGUNA);
        n0_fila(v, l, "Modo examen", g_gusto.examen ? "Sí" : "No", N0_MARCA_NINGUNA);
        n0_fila(v, l, "Empezar", NULL, N0_MARCA_NINGUNA);
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
        n0_accion(v, b, N0_ACT_ELEGIR, e->sel_aj == 3 ? "Empezar" : "Cambiar");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    if (e->vista == VISTA_SESION) {
        if (!e->hay_p) {
            int16_t p = n0_pantalla(v, rotulo_puerta(e->puerta));
            const char *por_que = c->sv->banco_por_que ? c->sv->banco_por_que(c) : NULL;
            n0_error(v, p, "TST-01", "Este banco no se pudo leer.",
                     por_que && por_que[0] ? por_que : "Sincroniza y vuelve a entrar.");
            int16_t b = n0_barra(v, p);
            n0_accion(v, b, N0_ACT_ELEGIR, "Volver");
            n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
            return N0_OK;
        }
        // El título dice por dónde se va, que es lo que se mira entre pregunta
        // y pregunta; el nombre del banco ya se eligió y ocuparía el sitio del
        // único dato que cambia.
        snprintf(titulo, sizeof(titulo), "Pregunta %d de %d", e->i + 1, e->n);
        int16_t p = n0_pantalla(v, titulo);
        if (e->corregida) {
            const int buena = e->buenas[e->i];
            const bool bien = buena == e->respuestas[e->i];
            int16_t q = pregunta_corregida(v, p, e);
            n0_pregunta_veredicto(v, q, buena < 0 ? N0_MARCA_NINGUNA : bien ? N0_MARCA_HECHO : N0_MARCA_MAL,
                                  buena < 0 ? "Sin solución en el banco" : bien ? "Has acertado" : "Has fallado");
            int16_t b = n0_barra(v, p);
            n0_accion(v, b, N0_ACT_ELEGIR, e->i + 1 < e->n ? "Siguiente" : "Ver nota");
            n0_accion(v, b, N0_ACT_ATRAS, "Dejarlo");
            n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Bancos");
            return N0_OK;
        }
        int16_t pr = n0_pregunta(v, p, e->p.enunciado, e->sel_op);
        if (!g_gusto.examen) n0_pregunta_veredicto(v, pr, N0_MARCA_NINGUNA, "");
        for (int i = 0; i < e->p.n_opciones; i++)
            n0_fila(v, pr, e->p.opciones[i], NULL, N0_MARCA_NINGUNA);
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
        n0_accion(v, b, N0_ACT_ELEGIR, "Responder");
        n0_accion(v, b, N0_ACT_ATRAS, "Dejarlo");
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Bancos");
        return N0_OK;
    }

    const int fallos = e->puntuan - e->aciertos;
    if (e->vista == VISTA_FALLOS && e->hay_p) {
        snprintf(titulo, sizeof(titulo), "Fallo %d de %d", e->i_fallo, fallos);
        int16_t p = n0_pantalla(v, titulo);
        pregunta_corregida(v, p, e);
        int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_ELEGIR, e->i_fallo < fallos ? "Otro" : "Acabar");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Nota");
        return N0_OK;
    }

    snprintf(titulo, sizeof(titulo), "%s · resultado", rotulo_puerta(e->puerta));
    int16_t p = n0_pantalla(v, titulo);
    int16_t l = n0_lista(v, p, -1, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "CÓMO HA IDO");
    snprintf(sub[0], sizeof(sub[0]), "%d de %d", e->aciertos, e->puntuan);
    n0_fila(v, l, "Aciertos", sub[0], N0_MARCA_NINGUNA);
    // Una pregunta sin solución en el banco no es un fallo: no cuenta.
    if (e->puntuan) snprintf(sub[1], sizeof(sub[1]), "%d%%", (100 * e->aciertos) / e->puntuan);
    else snprintf(sub[1], sizeof(sub[1]), "sin soluciones");
    n0_fila(v, l, "Nota", sub[1], N0_MARCA_NINGUNA);
    const banco_t *bk = &e->bancos[e->sel_banco];
    const int vistas = e->hay_plan ? bk->vistas : e->vistas;
    if (vistas > 0) {
        snprintf(sub[2], sizeof(sub[2]), "%d de %d vistas", vistas, bk->preguntas);
        n0_fila(v, l, bk->nombre, sub[2], N0_MARCA_NINGUNA);
    }
    if (e->hay_plan && e->dia) {
        snprintf(sub[4], sizeof(sub[4]), "%d", bk->manana);
        n0_fila(v, l, "Para mañana", sub[4], N0_MARCA_NINGUNA);
    }
    // Que se guarden es lo normal y no se dice. Que no, sí.
    if (e->perdidas) {
        snprintf(sub[3], sizeof(sub[3]), "%d sin guardar", e->perdidas);
        n0_fila(v, l, "Respuestas", sub[3], N0_MARCA_SIN_ENTREGAR);
    }
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, fallos > 0 ? "Ver fallos" : "Otro banco");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    if (fallos > 0) n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Bancos");
    return N0_OK;
}

const n0_app_t n0_app_tests = {
    .api_required = 1,
    .id = "tests",
    // «Test», a secas. Se llamaba «Tests UNED» de cuando solo iba a haber una
    // asignatura y una universidad; ahora hay dos puertas y la de las
    // oposiciones no es de la UNED, así que el nombre mentía en la mitad de
    // los casos. El id NO cambia: el icono se elige por el id y cambiarlo le
    // quitaría el dibujo a la app en la pantalla de inicio.
    .nombre = "Test",
    .capacidades = N0_CAP_STORE | N0_CAP_SYNC_STATUS | N0_CAP_TIME_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = cambiaron_datos,
    .retiene_atras = retiene_atras,
    .al_parar = NULL,
    .pintar = pintar,
};

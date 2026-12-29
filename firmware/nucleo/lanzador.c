#include "lanzador.h"

#include <stdio.h>
#include <string.h>

// EL SHELL LEE DATOS, y esta línea es la decisión. Hasta ahora el lanzador solo
// hablaba por la tabla de servicios y no sabía que existiera un almacén; el
// tablero de inicio es justo lo que rompe esa regla, porque es una vista
// CRUZADA de contenido: el clima hoy y la agenda mañana. La alternativa era un
// servicio de plataforma por cada dato, que es inventar un segundo camino para
// lo que ya llega por el primero y, de paso, obligar a cada plataforma a
// reimplementarlo. El almacén activo es estado del núcleo, así que esto no
// cruza ninguna costura: no sube de capa, se mueve dentro de la suya.
#include "almacen.h"

// Todas las capacidades que este núcleo conoce. Una que no esté aquí se
// RECHAZA al cargar: ignorarla la concedería en silencio como "ninguna" y el
// fallo aparecería en el aparato en vez de en la publicación.
#define N0_CAPS_CONOCIDAS                                                            \
    (N0_CAP_STORE | N0_CAP_SYNC_STATUS | N0_CAP_SYNC_FORCE | N0_CAP_POWER_READ |     \
     N0_CAP_DEVICE_CONTROL | N0_CAP_RADIO | N0_CAP_UPDATE | N0_CAP_DIAG |            \
     N0_CAP_TIME_STATUS)

const char *n0_err_codigo(n0_err_t e) {
    switch (e) {
        case N0_OK: return "OK";
        case N0_ERR_ARG: return "APP-01";
        case N0_ERR_ESTADO: return "APP-02";
        case N0_ERR_CUOTA: return "STORE-01";
        case N0_ERR_NO_ENCONTRADO: return "STORE-02";
        case N0_ERR_SIN_CAP: return "APP-03";
        case N0_ERR_PLAZO: return "APP-04";
        case N0_ERR_ALMACEN: return "STORE-03";
        case N0_ERR_ESQUEMA: return "APP-05";
        case N0_ERR_INTERNO: return "SYS-01";
    }
    return "SYS-01";
}

void *n0_reservar(n0_ctx_t *c, size_t n) {
    n = (n + 7u) & ~(size_t)7u;  // alineado a 8
    if (c->arena_usada + n > c->arena_n) return NULL;
    void *p = (char *)c->arena + c->arena_usada;
    c->arena_usada += n;
    memset(p, 0, n);
    return p;
}

void n0_lanzador_init(n0_lanzador_t *l, const n0_servicios_t *sv, uint64_t (*ahora_us)(void)) {
    memset(l, 0, sizeof(*l));
    l->sv = sv;
    l->ahora_us = ahora_us;
    l->n_pila = 0;
    l->elegida = -1;

    // El contexto DEL PROPIO SHELL. No es una app: no tiene arena, no se
    // carga, no se puede poner en cuarentena y no cuenta para el presupuesto
    // de reloj. Existe porque los servicios se piden con un contexto delante
    // —ahí es donde se miran las capacidades— y hasta ahora el lanzador no
    // tenía ninguno, así que había cosas que sabía hacer el aparato y el shell
    // no podía pedir: sincronizar desde la pantalla de inicio, o enseñar en el
    // tablero si la última sincronización fue bien.
    l->propio.app_id = "shell";
    l->propio.capacidades = N0_CAPS_CONOCIDAS;
    l->propio.sv = sv;
}

n0_carga_t n0_cargar(n0_lanzador_t *l, const n0_app_t *app, void *arena, size_t arena_n) {
    if (l->n_apps >= N0_MAX_APPS) return N0_CARGA_SIN_SITIO;
    if (app->api_required < N0_API_FLOOR || app->api_required > N0_API_VERSION)
        return N0_CARGA_API_FUERA_DE_RANGO;
    if (app->capacidades & ~(uint32_t)N0_CAPS_CONOCIDAS) return N0_CARGA_CAP_DESCONOCIDA;
    if (app->pintar == NULL) return N0_CARGA_SIN_PINTAR;

    int i = l->n_apps++;
    l->apps[i].app = app;
    l->apps[i].fallos_seguidos = 0;
    l->apps[i].en_cuarentena = false;
    memset(l->apps[i].us_peor, 0, sizeof(l->apps[i].us_peor));

    n0_ctx_t *c = &l->ctx[i];
    memset(c, 0, sizeof(*c));
    c->app_id = app->id;
    c->capacidades = app->capacidades;
    c->sv = l->sv;
    c->arena = arena;
    c->arena_n = arena_n;
    c->arena_usada = 0;
    return N0_CARGA_OK;
}

static int buscar(const n0_lanzador_t *l, const char *id) {
    for (int i = 0; i < l->n_apps; i++)
        if (strcmp(l->apps[i].app->id, id) == 0) return i;
    return -1;
}

int n0_activa(const n0_lanzador_t *l) {
    return l->n_pila > 0 ? l->pila[l->n_pila - 1] : -1;
}

// anotar_fallo deja la app, cuenta el fallo y aplica la cuarentena. Libera
// además los cerrojos de vigilia pedidos en su nombre: los posee el sistema,
// así que un fallo de app no puede impedir dormir.
void n0_lanzador_arbitro(n0_lanzador_t *l, n0_arbitro_t *a) { l->arbitro = a; }

// soltar_vigilia le quita a una app TODOS sus cerrojos. Se llama siempre que
// se la abandona, por fallo o por cierre: los cerrojos pedidos en su nombre
// son del sistema y se liberan cuando el lanzador la deja.
static void soltar_vigilia(n0_lanzador_t *l, int idx) {
    if (l->arbitro) n0_cerrojos_soltar_de(l->arbitro, l->apps[idx].app->id);
}

static void anotar_fallo(n0_lanzador_t *l, int idx, n0_err_t e, const char *gancho) {
    l->ultimo_err = e;
    l->error_pendiente = true;
    l->ultima_app = l->apps[idx].app->id;
    l->ultimo_gancho = gancho;
    soltar_vigilia(l, idx);
    l->ctx[idx].arena_usada = 0;
    l->ctx[idx].estado = NULL;
    if (l->apps[idx].fallos_seguidos < 255) l->apps[idx].fallos_seguidos++;
    // Ajustes no se cierra nunca del todo: ahí está ponerse la versión que lo arregle.
    if (l->apps[idx].fallos_seguidos >= N0_CUARENTENA && strcmp(l->apps[idx].app->id, "estado") != 0)
        l->apps[idx].en_cuarentena = true;
    if (l->n_pila > 0 && l->pila[l->n_pila - 1] == idx) l->n_pila--;
}

// El contador se pone a cero SOLO cuando la app termina una sesión limpia, no
// cada vez que un gancho devuelve N0_OK.
//
// Resetearlo en cada gancho bueno parecía razonable y estaba mal: una app que
// arranca bien y revienta en CADA pulsación volvía a cero en cada arranque, y
// no entraba en cuarentena nunca. "Dos fallos consecutivos" tiene que
// significar "sin una sesión buena en medio", o el umbral no muerde.
static void anotar_bien(n0_lanzador_t *l, int idx) {
    l->apps[idx].fallos_seguidos = 0;
}

// Cronometrar un gancho: se pide la hora antes, se llama, y `medido` cierra.
// Trata UN ERROR DEVUELTO Y UN PLAZO AGOTADO EXACTAMENTE IGUAL.
//
// El presupuesto es cooperativo: no interrumpe a nadie. Lo que contiene a una
// app que no vuelve es que su tarea sea matable y que exista el perro
// guardián; esto detecta a la que vuelve tarde.
//
// Va como función y no como macro con `({...})` a propósito: eso es una
// extensión de GNU, y el núcleo se compila tal cual para el aparato.
static uint64_t ahora(const n0_lanzador_t *l) {
    return l->ahora_us ? l->ahora_us() - l->us_ajenos : 0;
}

static n0_err_t medido(n0_lanzador_t *l, int idx, int gancho, uint32_t presup_us,
                       n0_err_t e, uint64_t t0) {
    uint64_t dt = ahora(l) - t0;
    if (dt > l->apps[idx].us_peor[gancho]) l->apps[idx].us_peor[gancho] = (uint32_t)dt;
    if (e == N0_OK && presup_us > 0 && dt > presup_us) return N0_ERR_PLAZO;
    return e;
}

n0_err_t n0_abrir(n0_lanzador_t *l, const char *app_id, bool frio) {
    int i = buscar(l, app_id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    if (l->apps[i].en_cuarentena) return N0_ERR_ESTADO;
    if (l->n_pila >= N0_MAX_PILA) return N0_ERR_ESTADO;

    l->pila[l->n_pila++] = i;
    l->error_pendiente = false;
    const n0_app_t *a = l->apps[i].app;
    if (!a->al_arrancar) return N0_OK;

    uint64_t t0 = ahora(l);
    n0_err_t e = medido(l, i, 0, N0_PRESUP_ARRANCAR_US, a->al_arrancar(&l->ctx[i], frio), t0);
    if (e != N0_OK) {
        anotar_fallo(l, i, e, "al_arrancar");
        return e;
    }
    return N0_OK;
}

void n0_orden_leer(uint64_t v, int n, uint8_t out[N0_MAX_APPS]) {
    for (int i = 0; i < n; i++) {
        const int sitio = i - (int)(v % (uint64_t)(i + 1));
        v /= (uint64_t)(i + 1);
        for (int k = i; k > sitio; k--) out[k] = out[k - 1];
        out[sitio] = (uint8_t)i;
    }
}

uint64_t n0_orden_escribir(const uint8_t *orden, int n) {
    uint64_t v = 0, peso = 1;
    for (int i = 0; i < n; i++) {
        uint32_t detras = 0;
        bool visto = false;
        for (int k = 0; k < n; k++) {
            if (orden[k] == i) visto = true;
            else if (visto && orden[k] < i) detras++;
        }
        v += detras * peso;
        peso *= (uint64_t)(i + 1);
    }
    return v;
}

#define DOCE_FACTORIAL 479001600u
uint64_t n0_orden_gusto(n0_ctx_t *c) {
    if (!c->sv || !c->sv->gusto) return 0;
    const int a = c->sv->gusto(c, N0_GUSTO_ORDEN, -1), b = c->sv->gusto(c, N0_GUSTO_ORDEN2, -1);
    return (a > 0 ? (uint32_t)a % DOCE_FACTORIAL : 0) + (uint64_t)(b > 0 ? b : 0) * DOCE_FACTORIAL;
}

void n0_orden_gusto_poner(n0_ctx_t *c, uint64_t v) {
    c->sv->gusto(c, N0_GUSTO_ORDEN, (int)(v % DOCE_FACTORIAL));
    c->sv->gusto(c, N0_GUSTO_ORDEN2, (int)(v / DOCE_FACTORIAL));
}

bool n0_app_quitable(const n0_app_t *a) { return a->ficha != NULL; }

bool n0_app_puesta(const n0_app_t *a, int i, uint32_t cambiadas) {
    if (a->en_ajustes) return false;
    return !n0_app_quitable(a) || a->ficha->a_demanda == (cambiadas >> i & 1u);
}

static uint32_t gusto(n0_lanzador_t *l, n0_gusto_t cual, uint32_t si_no);

// Las apps que salen en el inicio, en su orden: cuántas son, y su número en `out`. Una en
// cuarentena sigue en la lista, pero se muestra como no disponible: esconderla haría que el
// autor no supiera por qué le falta algo. Las que ha quitado él, sí faltan.
static int inicio_apps(n0_lanzador_t *l, uint8_t out[N0_MAX_APPS]) {
    uint8_t orden[N0_MAX_APPS];
    const uint32_t cambiadas = gusto(l, N0_GUSTO_APPS, 0);
    int n = 0;
    n0_orden_leer(n0_orden_gusto(&l->propio), l->n_apps, orden);
    for (int k = 0; k < l->n_apps; k++)
        if (n0_app_puesta(l->apps[orden[k]].app, orden[k], cambiadas)) out[n++] = orden[k];
    return n;
}

// UNA REJILLA SE MUEVE COMO UNA REJILLA. Izquierda y derecha —la fila de abajo— van de celda
// en celda; las dos laterales saltan una FILA entera, que es lo que evita tener que recorrer
// todas las apps para llegar a la última.
//
// Es el mismo reparto que en una lista: el pulgar va cosa por cosa y las laterales dan el salto
// grande. Lo único que cambia es cuánto mide el salto, porque aquí una «página» es una fila.
//
// DA LA VUELTA POR LOS CUATRO LADOS: tras la última app va la primera, y bajar desde la fila
// de abajo lleva a la de arriba, en la misma columna. Donde la fila está incompleta y no hay
// celda debajo, se cae en la última app que haya.
int16_t n0_rejilla_mover(int16_t sel, int16_t n, uint8_t accion, int16_t paso) {
    if (n <= 0) return 0;
    if (paso < 1) paso = 1;
    const int filas = (n - 1) / N0_REJILLA_COLS + 1, fila = sel / N0_REJILLA_COLS;
    int va;
    switch (accion) {
        case N0_ACT_SIGUIENTE: va = (fila + paso) % filas; break;
        case N0_ACT_ANTERIOR: va = (fila + filas - paso % filas) % filas; break;
        case N0_ACT_DERECHA: return (int16_t)((sel + paso) % n);
        case N0_ACT_IZQUIERDA: return (int16_t)((sel - paso % n + n) % n);
        default: return sel;
    }
    const int d = va * N0_REJILLA_COLS + sel % N0_REJILLA_COLS;
    return (int16_t)(d < n ? d : n - 1);
}

static n0_err_t evento_inicio(n0_lanzador_t *l, const n0_evento_t *ev) {
    uint8_t cual[N0_MAX_APPS];
    const int n = inicio_apps(l, cual);
    if (ev->tipo == N0_EV_FILA) {
        if ((int)ev->arg < n) l->sel_inicio = (int16_t)ev->arg;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    // Cualquier pulsación descarta el error que se estaba enseñando.
    if (l->error_pendiente) {
        l->error_pendiente = false;
        return N0_OK;
    }
    if (n == 0) return N0_OK;
    if (l->sel_inicio >= n) l->sel_inicio = (int16_t)(n - 1);
    if (ev->accion == N0_ACT_ELEGIR) {
        l->elegida = cual[l->sel_inicio];
        return n0_abrir(l, l->apps[l->elegida].app->id, true);
    }
    l->sel_inicio = n0_rejilla_mover(l->sel_inicio, (int16_t)n, (uint8_t)ev->accion, (int16_t)(ev->repeat > 0 ? ev->repeat : 1));
    return N0_OK;
}

// Las acciones que NO son de ninguna app. Hoy solo hay una. Se atienden antes
// de mirar siquiera qué hay en pantalla, porque su sentido no depende de dónde
// estés: «sincroniza» quiere decir lo mismo en la pantalla de inicio, dentro
// de una lista y encima de un error.
//
// Devuelve true si se la ha quedado el shell.
static bool shell_se_la_queda(n0_lanzador_t *l, const n0_evento_t *ev, n0_err_t *e) {
    if (ev->tipo != N0_EV_ACCION) return false;
    switch (ev->accion) {
        case N0_ACT_SINCRONIZAR:
            *e = l->sv && l->sv->sync_forzar ? l->sv->sync_forzar(&l->propio) : N0_ERR_ESTADO;
            return true;
        case N0_ACT_PONER_A_PUNTO: {
            // Las dos, y el error que se devuelve es el PRIMERO que falle,
            // pero sin saltarse la segunda por ello: si no hay red, la
            // pantalla se calibra igual. Son dos arreglos independientes y
            // quien pulsa esto quiere los dos.
            //
            // CALIBRAR SE PIDE PRIMERO, y es solo pedirlo: así, cuando la
            // sincronización empieza, la plataforma ya sabe que puede hacer
            // las dos cosas a la vez en lugar de una detrás de otra.
            n0_err_t b = l->sv && l->sv->pantalla_calibrar ? l->sv->pantalla_calibrar(&l->propio) : N0_ERR_ESTADO;
            n0_err_t a = l->sv && l->sv->sync_forzar ? l->sv->sync_forzar(&l->propio) : N0_ERR_ESTADO;
            *e = a != N0_OK ? a : b;
            return true;
        }
        case N0_ACT_APAGAR:
            // Antes de apagar se desenrolla la pila. No es cortesía: apagar es
            // un sueño profundo del que se vuelve ARRANCANDO, así que lo que
            // una app tenga a medias y sin guardar se pierde igual. Darle su
            // `parar()` es lo que le da la ocasión de guardarlo.
            n0_desenrollar(l);
            *e = l->sv && l->sv->apagar ? l->sv->apagar(&l->propio) : N0_ERR_ESTADO;
            return true;
        default:
            return false;
    }
}

n0_err_t n0_evento(n0_lanzador_t *l, const n0_evento_t *ev) {
    n0_err_t propia;
    if (shell_se_la_queda(l, ev, &propia)) return propia;

    int i = n0_activa(l);
    if (i < 0) return evento_inicio(l, ev);
    if (l->error_pendiente && ev->tipo == N0_EV_ACCION) {  // el de la que estaba encima
        l->error_pendiente = false;
        return N0_OK;
    }
    const n0_app_t *a = l->apps[i].app;

    // ATRÁS lo maneja el shell, antes que la app: «siempre hay vuelta atrás»
    // (sección 13 del brief) no puede depender de que cada app se acuerde de
    // implementarlo. Una app que necesite navegación interna usa otra acción,
    // no secuestra la vuelta atrás.
    //
    // CON UNA EXCEPCIÓN, y solo mientras la app la pida: un campo de texto
    // abierto. Ahí atrás es borrar una letra, que es lo que hace cualquier
    // teléfono y lo que la barra de esa pantalla ya decía. Ver retiene_atras
    // en app.h, y la prueba que comprueba que nadie se queda con ella para
    // siempre.
    if (ev->tipo == N0_EV_ACCION &&
        (ev->accion == N0_ACT_ATRAS || ev->accion == N0_ACT_ATRAS_LARGO) &&
        !(a->retiene_atras && a->retiene_atras(&l->ctx[i], (n0_accion_t)ev->accion))) {
        return n0_cerrar(l);
    }
    if (!a->al_evento) return N0_OK;

    n0_err_t e;
    uint64_t t0 = ahora(l);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS && a->al_cambiar_datos) {
        e = medido(l, i, 3, N0_PRESUP_DATOS_US, a->al_cambiar_datos(&l->ctx[i], ev->arg), t0);
    } else {
        e = medido(l, i, 1, N0_PRESUP_EVENTO_US, a->al_evento(&l->ctx[i], ev), t0);
    }
    if (e != N0_OK) {
        anotar_fallo(l, i, e, ev->tipo == N0_EV_DATOS_CAMBIADOS ? "al_cambiar_datos" : "al_evento");
        return e;
    }
    const char *otra = l->ctx[i].abrir;
    l->ctx[i].abrir = NULL;
    return otra ? n0_abrir(l, otra, true) : N0_OK;
}

n0_err_t n0_cerrar(n0_lanzador_t *l) {
    int i = n0_activa(l);
    if (i < 0) return N0_ERR_ESTADO;
    const n0_app_t *a = l->apps[i].app;
    n0_err_t e = N0_OK;
    if (a->al_parar) {
        uint64_t t0 = ahora(l);
        e = medido(l, i, 4, N0_PRESUP_PARAR_US, a->al_parar(&l->ctx[i]), t0);
    }
    // Se abandona pase lo que pase: cerrar descriptores y tirar la arena.
    l->ctx[i].arena_usada = 0;
    l->ctx[i].estado = NULL;
    soltar_vigilia(l, i);
    if (l->n_pila > 0) l->n_pila--;
    if (l->n_pila == 0 && l->elegida == i) {
        // Desde Ajustes se puede haber movido la propia Ajustes.
        uint8_t cual[N0_MAX_APPS];
        const int n = inicio_apps(l, cual);
        for (int k = 0; k < n; k++)
            if (cual[k] == i) l->sel_inicio = (int16_t)k;
        l->elegida = -1;
    }
    if (e != N0_OK) {
        l->ultimo_err = e;
        l->ultima_app = l->apps[i].app->id;
        l->ultimo_gancho = "al_parar";
    } else {
        // Sesión terminada limpiamente: eso, y solo eso, borra la racha.
        anotar_bien(l, i);
    }
    // Al volver, la de debajo recibe al_volver.
    int j = n0_activa(l);
    if (j >= 0 && l->apps[j].app->al_volver) {
        uint64_t t1 = ahora(l);
        n0_err_t e2 = medido(l, j, 2, N0_PRESUP_VOLVER_US, l->apps[j].app->al_volver(&l->ctx[j]), t1);
        if (e2 != N0_OK) anotar_fallo(l, j, e2, "al_volver");
    }
    return e;
}

void n0_desenrollar(n0_lanzador_t *l) {
    // No pregunta y no puede fallar: el invariante de dormir siempre gana.
    while (l->n_pila > 0) {
        int i = l->pila[l->n_pila - 1];
        if (l->apps[i].app->al_parar) {
            uint64_t t0 = ahora(l);
            (void)medido(l, i, 4, N0_PRESUP_PARAR_US, l->apps[i].app->al_parar(&l->ctx[i]), t0);
        }
        soltar_vigilia(l, i);
        l->ctx[i].arena_usada = 0;
        l->ctx[i].estado = NULL;
        l->n_pila--;
    }
}

// Pantalla de error del sistema. La construye el NÚCLEO, no la app culpable:
// una app que acaba de fallar no está en condiciones de pintar su propio
// error. Y cumple las mismas reglas que exige a las apps: dice qué pasó, qué
// hacer, y ofrece acciones.
static void vista_error(n0_vista_t *v, const char *codigo, const char *app, const char *gancho) {
    static char frase[128];
    snprintf(frase, sizeof(frase), "«%s» se ha cerrado por un error (%s).", app ? app : "?", gancho ? gancho : "?");
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Error");
    n0_error(v, p, codigo, frase, "Ábrela de nuevo. Si el error se repite, la aplicación se desactivará.");
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Inicio");
}

// La pantalla de inicio. La construye el lanzador y cumple las mismas reglas
// que exige a las apps: tiene acciones, tiene vuelta atrás y, si no hubiera
// ninguna app, tendría un estado vacío que dice qué hacer.
// CUÁNTO HACE, en escalas redondas y no en la cuenta exacta: en un tablero que
// se mira de reojo «hace 2 h» dice lo mismo que «hace 127 min» y se lee de un
// vistazo. El salto a días está en 48 h y no en 24 para que nunca salga «HACE
// 1 DÍAS».
//
// Está sacado a función porque hace falta en DOS sitios —el pie dice cuándo se
// sincronizó y el clima cuándo se midió— y dos copias de una escala acaban
// diciendo cosas distintas: la primera que se toque deja de cuadrar con la
// otra y nadie se entera hasta que las ve juntas en la misma pantalla.
//
// Con minutos negativos no escribe nada: «no lo sé» no es «hace cero».
static void hace_cuanto(char *out, size_t n, int32_t min) {
    out[0] = 0;
    if (min < 0) return;
    if (min == 0) snprintf(out, n, "AHORA MISMO");
    else if (min < 60) snprintf(out, n, "HACE %d MIN", (int)min);
    else if (min < 48 * 60) snprintf(out, n, "HACE %d H", (int)(min / 60));
    else snprintf(out, n, "HACE %d DÍAS", (int)(min / 1440));
}

// Las filas que se preparan para la pantalla principal, entre todos los trozos: las que
// caben en dos columnas. El renderizador pinta las que quepan.
#define FILAS_INICIO 24

static void colgar_trozo(n0_vista_t *v, int16_t t, const n0_trozo_t *z) {
    const int16_t p = n0_panel(v, t, z->titulo, z->cuenta[0] ? z->cuenta : NULL, NULL);
    if (!z->casillas) n0_panel_sin_casillas(v, p);
    for (int k = 0; k < z->n; k++) {
        const n0_trozo_fila_t *f = &z->f[k];
        const int16_t i = n0_fila_icono(v, p, f->icono, f->texto, f->dato[0] ? f->dato : NULL);
        if (i >= 0) v->nodos[i].marca = f->marca;
    }
}

// Los trozos elegidos QUE TIENEN ALGO QUE ENSEÑAR, y cuántos son. El que no tiene nada no
// sale, y su sitio se lo quedan los demás: por eso al caerse uno se vuelve a empezar, con más
// filas para cada uno.
static int colgar_trozos(n0_vista_t *v, int16_t t, uint32_t elegidos, int max, const n0_tablero_hora_t *h,
                         n0_trozo_fila_t *filas, int hay) {
    static n0_trozo_t trozo[N0_TROZOS_APAGADO];
    uint8_t cuales[N0_TROZOS_APAGADO];
    int n = n0_trozos_leer(elegidos, cuales);
    if (n > max) n = max;
    for (int k = 0; k < n;) {
        const int caben = hay / n < N0_HOJA_FILAS ? hay / n : N0_HOJA_FILAS;
        n0_trozo(&trozo[k], (n0_trozo_que_t)cuales[k], h->ahora_s, h->desfase_s, filas + k * caben, caben, n == 1);
        if (trozo[k].n > 0) {
            k++;
            continue;
        }
        n--;
        memmove(cuales + k, cuales + k + 1, (size_t)(n - k));
        k = 0;
    }
    for (int k = 0; k < n; k++) colgar_trozo(v, t, &trozo[k]);
    return n;
}

static uint32_t gusto(n0_lanzador_t *l, n0_gusto_t cual, uint32_t si_no) {
    const int v = l->sv && l->sv->gusto ? l->sv->gusto(&l->propio, cual, -1) : -1;
    return v < 0 ? si_no : (uint32_t)v;
}

// La batería para enseñarla, en el tablero y en la cabecera de las apps. Si el
// medidor no contesta no toca nada, y eso se pinta como una pila vacía con un
// guion: «no lo sé» no es «queda un cero».
static void leer_bateria(n0_lanzador_t *l, const char **txt, int16_t *nivel, bool *cargando) {
    static char buf[12];
    int pct = 0, mv = 0;
    bool carga = false;
    if (!l->sv || !l->sv->bateria) return;
    if (l->sv->bateria(&l->propio, &pct, &mv, &carga) != N0_OK) return;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    snprintf(buf, sizeof(buf), "%d%%", pct);
    *txt = buf;
    *nivel = (int16_t)pct;
    *cargando = carga;
}

static void vista_inicio(n0_lanzador_t *l, n0_vista_t *v) {
    n0_vista_init(v);
    // EL TABLERO. Todo lo que no se sabe va a NULL y el renderizador lo pinta
    // como hueco marcado: un dato que falta se ve que falta.
    //
    // LA HORA Y EL PIE SÍ SE SABEN, desde que existe `tablero_hora`. Antes
    // iban a NULL con una nota que decía que el aparato tenía la hora pero no
    // la exponía, y eso era exactamente el fallo: un aparato en hora enseñando
    // "--:--" no se lee como «falta un servicio», se lee como que el reloj no
    // funciona.
    //
    // LA BATERÍA SÍ SE SABE. El servicio la lee del medidor del I2C; si no
    // contesta, devuelve error y aquí se queda en NULL, que es lo que el
    // renderizador pinta como pila vacía con un guion. El shell la pide y no
    // una app porque el tablero es suyo.
    const char *bat = NULL;
    int16_t nivel = -1;
    bool cargando = false;
    leer_bateria(l, &bat, &nivel, &cargando);

    // LA HORA, LA FECHA Y EL PIE. Los tres salen del mismo servicio porque son
    // la misma lectura del reloj: preguntar la hora dos veces podría dar las
    // 23:59 arriba y el día de mañana abajo.
    static n0_tablero_hora_t h;
    static char pie_buf[56];
    const char *hora = NULL, *fecha = NULL, *pie = NULL;
    h.hora[0] = h.fecha[0] = 0;
    h.ahora_s = 0;
    h.sinc_min = -1;
    if (l->sv && l->sv->tablero_hora && l->sv->tablero_hora(&l->propio, &h) == N0_OK) {
        if (h.hora[0]) hora = h.hora;
        if (h.fecha[0]) fecha = h.fecha;
    }

    // El pie junta DOS datos: en qué estado está la sincronización, que lo
    // dice sync_estado, y cuándo fue la última, que lo dice tablero_hora. Sin
    // el segundo el pie es un adjetivo sin fecha —«al día» desde cuándo—, y
    // sin el primero son unos minutos sin decir de qué.
    n0_sync_estado_t se = N0_SYNC_NUNCA;
    if (l->sv && l->sv->sync_estado && l->sv->sync_estado(&l->propio, &se) == N0_OK) {
        const char *que = NULL;
        switch (se) {
            case N0_SYNC_AL_DIA:     que = "SINCRONIZADO"; break;
            case N0_SYNC_PENDIENTE:  que = "SINCRONIZACIÓN PENDIENTE"; break;
            case N0_SYNC_FALLANDO:   que = "ERROR AL SINCRONIZAR"; break;
            // NUNCA se queda en NULL: el hueco marcado del renderizador ya
            // dice «SIN SINCRONIZAR», y repetirlo aquí sería escribir el mismo
            // texto en dos sitios para que digan lo mismo.
            case N0_SYNC_NUNCA:      break;
        }
        if (que) {
            char cuando[24];
            hace_cuanto(cuando, sizeof(cuando), h.sinc_min);
            if (cuando[0] && se != N0_SYNC_FALLANDO)
                snprintf(pie_buf, sizeof(pie_buf), "%s · %s", que, cuando);
            else
                snprintf(pie_buf, sizeof(pie_buf), "%s", que);
            pie = pie_buf;
        }
    }

    int16_t t = n0_tablero(v, "nitr0S", NULL, bat, pie);
    n0_tablero_nivel(v, t, nivel, cargando);
    n0_reloj_vista(v, t, hora, NULL, fecha);

    // EL CLIMA, del almacén. No hay servicio de plataforma para esto y no debe
    // haberlo: el parte es un dato del conjunto, no una lectura del hardware,
    // y pedirlo por la tabla de servicios habría sido inventar un segundo
    // camino para algo que ya llega por el primero.
    //
    // Lo único que pone la plataforma es la hora, que es lo que convierte la
    // fecha de la medida en una edad. Sin hora de fiar se enseña el clima SIN
    // edad en vez de no enseñarlo: la temperatura de hace un rato sigue siendo
    // mejor que un hueco, y una edad calculada con un reloj dudoso sería un
    // número con pinta de cierto.
    static char temp_buf[12], cielo_buf[52];
    const char *temp = NULL, *cielo = NULL, *icono = NULL;
    n0_tiempo_dato_t tp;
    if (n0_almacen_tiempo(&tp)) {
        snprintf(temp_buf, sizeof(temp_buf), "%d°", (int)tp.grados);
        temp = temp_buf;
        char que_cielo[24] = "";
        if (tp.fino < N0_FINO__N) {
            // El mismo dibujo y el mismo nombre que en la app Clima.
            static n0_prevision_t pr;
            bool noche = false;
            if (h.ahora_s > 0 && n0_almacen_prevision(&pr)) {
                int64_t local = h.ahora_s + pr.desfase_s;
                int64_t d = local / 86400 - pr.primer;
                noche = d >= 0 && d < pr.n_dias &&
                        n0_clima_noche(&pr.dias[d], (int)(local % 86400 / 60));
            }
            n0_mayusculas(que_cielo, (int)sizeof(que_cielo), n0_cielo_nombre(tp.fino));
            icono = n0_cielo_icono(tp.fino, noche);
        } else {
            static const char *const NOMBRES[] = {"DESPEJADO", "NUBES", "LLUVIA"};
            static const char *const ICONOS[] = {"tiempo-sol", "tiempo-nube", "tiempo-lluvia"};
            snprintf(que_cielo, sizeof(que_cielo), "%s", NOMBRES[tp.cielo]);
            icono = ICONOS[tp.cielo];
        }

        // LA EDAD SOLO CUANDO EL PARTE YA NO SIRVE, y antes salía siempre.
        //
        // «NUBES · HACE 2 H» es ruido: el tablero se mira de reojo para saber
        // si hace falta chaqueta, y a las dos horas el parte sigue siendo
        // bueno. Decirlo cada vez enseña a no leerlo, y entonces el día que
        // ponga «HACE 3 DÍAS» tampoco se leerá.
        //
        // Pero callarla del todo tampoco vale: este aparato puede pasar días
        // sin red, y un parte de anteayer sin nada al lado se lee como el de
        // ahora. Eso no es un hueco de información, es información falsa.
        //
        // Seis horas es el corte, y sale del origen: la Pi pide el clima cada
        // pocos minutos, así que un parte de más de seis horas no es «un poco
        // viejo», es que hace seis horas que no hay red.
        char edad[24];
        edad[0] = 0;
        if (h.ahora_s > 0 && tp.medido_s > 0) {
            int64_t seg = h.ahora_s - tp.medido_s;
            // Una medida en el futuro es un reloj mal puesto, no una profecía:
            // se calla en vez de escribir «hace -3 h».
            if (seg >= 6 * 3600) hace_cuanto(edad, sizeof(edad), (int32_t)(seg / 60));
        }
        if (edad[0]) snprintf(cielo_buf, sizeof(cielo_buf), "%s · %s", que_cielo, edad);
        else snprintf(cielo_buf, sizeof(cielo_buf), "%s", que_cielo);
        cielo = cielo_buf;
    }
    n0_tiempo(v, t, temp, cielo, icono);

    // LOS TROZOS que se hayan elegido en Ajustes. De fábrica, los recordatorios.
    static n0_trozo_fila_t filas[FILAS_INICIO];
    colgar_trozos(v, t, gusto(l, N0_GUSTO_INICIO, N0_TROZOS_DE_FABRICA), N0_TROZOS_INICIO, &h, filas, FILAS_INICIO);

    uint8_t cual[N0_MAX_APPS];
    const int n = inicio_apps(l, cual);
    if (n == 0) {
        n0_vacio(v, t, "Sin aplicaciones",
                 "Vuelve a instalar nitr0S.");
    } else {
        if (l->sel_inicio >= n) l->sel_inicio = (int16_t)(n - 1);
        if (l->sel_inicio < 0) l->sel_inicio = 0;
        int16_t r = n0_rejilla(v, t, "APLICACIONES", NULL, l->sel_inicio);
        // Con el Pomodoro en marcha, su icono dice cuánto queda.
        static char pomo_buf[12];
        n0_pomo_foto_t pf;
        n0_pomo_foto(n0_pomo(), h.ahora_s, &pf);
        const bool contando = h.ahora_s > 0 && pf.estado != N0_POMO_LISTO;
        if (contando) snprintf(pomo_buf, sizeof(pomo_buf), pf.terminado ? "+%d min" : "%d min", (int)pf.minutos);
        for (int i = 0; i < n; i++) {
            const n0_ranura_t *ra = &l->apps[cual[i]];
            const bool es_pomo = contando && strcmp(ra->app->id, "pomodoro") == 0;
            n0_celda(v, r, es_pomo ? pomo_buf : ra->app->nombre ? ra->app->nombre : ra->app->id,
                     ra->app->id,
                     ra->en_cuarentena ? "off" : NULL,
                     ra->en_cuarentena ? N0_MARCA_VENCIDO : N0_MARCA_NINGUNA);
        }
    }

    // Las acciones siguen declaradas aunque el tablero no las dibuje como
    // barra: son el contrato con la consola web y con el validador, que no
    // deja pasar una pantalla sin salida.
    int16_t b = n0_barra(v, t);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Anterior");
    n0_accion(v, b, N0_ACT_DERECHA, "Siguiente");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Fila -");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Fila +");
    n0_accion(v, b, N0_ACT_ELEGIR, "Abrir");
    n0_accion(v, b, N0_ACT_ATRAS, "Suspender");
}

static n0_vista_t g_ultima;
const n0_vista_t *n0_ultima_vista(void) { return &g_ultima; }

bool n0_pintar_apagado(n0_lanzador_t *l, n0_lienzo_t *lz, const n0_maqueta_t *m, const char *version,
                       n0_trozo_fila_t *filas) {
    const uint32_t elegidos = gusto(l, N0_GUSTO_APAGADO, 0);
    if (elegidos == 0 || !filas) return false;
    static n0_tablero_hora_t h;
    static char pie[64];
    memset(&h, 0, sizeof(h));
    if (!l->sv->tablero_hora || l->sv->tablero_hora(&l->propio, &h) != N0_OK) memset(&h, 0, sizeof(h));
    if (h.hora[0]) snprintf(pie, sizeof(pie), "%s · A LAS %s", version, h.hora);
    else snprintf(pie, sizeof(pie), "%s", version);

    n0_vista_t *v = &g_ultima;
    n0_vista_init(v);
    const int16_t t = n0_tablero(v, "nitr0S", "APAGADO", NULL, pie);
    n0_reloj_vista(v, t, NULL, NULL, h.fecha[0] ? h.fecha : NULL);
    if (colgar_trozos(v, t, elegidos, N0_TROZOS_APAGADO, &h, filas, N0_HOJA_FILAS_TOTAL) == 0) return false;
    n0_accion(v, n0_barra(v, t), N0_ACT_ATRAS, "Encender");
    return n0_render_hoja(lz, v, m) == N0_VISTA_OK;
}

void n0_pintar(n0_lanzador_t *l, n0_lienzo_t *lz, const n0_maqueta_t *m) {
    // Se pinta siempre sobre g_ultima para que n0_ultima_vista() devuelva lo
    // que hay EN LA PANTALLA, sea de una app o de la pantalla de inicio.
    n0_vista_t *v = &g_ultima;
    int i = n0_activa(l);

    if (i >= 0 && !l->error_pendiente) {
        n0_vista_init(v);
        uint64_t t0 = ahora(l);
        n0_err_t e = medido(l, i, 5, N0_PRESUP_PINTAR_US, l->apps[i].app->pintar(&l->ctx[i], v), t0);

        if (e == N0_OK) {
            // La cabecera de la app lleva la batería, y la pone el shell.
            const char *bat = NULL;
            int16_t nivel = -1;
            bool cargando = false;
            leer_bateria(l, &bat, &nivel, &cargando);
            n0_pantalla_bateria(v, bat, nivel, cargando);
            n0_vista_err_t ve = n0_render(lz, v, m);
            if (ve == N0_VISTA_OK) return;
            // Un árbol inválido es un fallo de la app, no una pantalla a medias.
            e = N0_ERR_ESQUEMA;
        }
        anotar_fallo(l, i, e, "pintar");
    }

    // Con la pila vacía: primero el error si lo hay, y si no, el inicio.
    // Nunca se devuelve un lienzo sin pintar.
    if (l->error_pendiente) {
        vista_error(v, n0_err_codigo(l->ultimo_err ? l->ultimo_err : N0_ERR_INTERNO),
                    l->ultima_app, l->ultimo_gancho);
        (void)n0_render(lz, v, m);
        return;
    }
    vista_inicio(l, v);
    (void)n0_render(lz, v, m);
}

// App Recordatorios, en el aparato. Por dentro sigue siendo «tareas», que es como se llamaba.
//
// La primera «app prevista» que pasa a ser real, y la que cierra un círculo
// que llevaba abierto: los recordatorios se escriben desde la consola y desde
// el agente, se sincronizan, y hasta ahora NO SE VEÍAN EN NINGÚN SITIO del
// aparato. La tarjeta de la portada del móvil decía literalmente «todavía no
// hay app de recordatorios», que era verdad y era un agujero.
//
// Es casi la misma app que Compra, y eso es una señal buena y no un copiar y
// pegar perezoso: son los mismos datos con otra cara —una lista de cosas que
// se marcan— y cuando dos pantallas quieren lo mismo, conviene que se parezcan
// de verdad. Lo que cambia es el conjunto de datos y que aquí hay una HORA.
//
// SALE LO DE HOY: lo que se pasó de hora, lo que toca hoy y lo que no tiene fecha. Lo de otros
// días está en Próximos, y lo marcado en Completados; mantener Atrás pasa de una a otra.
//
// Mantener OK abre lo demás: apuntar uno, cambiar el elegido o borrarlo. Cambiarlo es una
// ficha con su texto, el día, la hora y cada cuánto se repite; el día y la hora se eligen en
// un calendario y en un reloj (elegir.h). Salir de la ficha la guarda.
//
// Capacidades: store y nada más. La hora que es viene con el servicio de los recordatorios.

#include "registro.h"
#include "completar.h"
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/calendario.h"
#include "../nucleo/clima.h"
#include "../nucleo/elegir.h"
#include "../nucleo/render.h"
#include "../nucleo/repetir.h"
#include "../nucleo/teclado.h"

#define DS_RECORDATORIOS 1002u
#define MAX_VISIBLES 24
#define MAX_TEXTO 48
#define MAX_CUANDO 40  // «mañana 09:00 · cada semana»

typedef enum { FICHA_TEXTO = 0, FICHA_DIA, FICHA_HORA, FICHA_REPETIR, FICHA__N } ficha_fila_t;
typedef enum { MENU_NUEVO = 0, MENU_CAMBIAR, MENU_BORRAR, MENU__N } menu_fila_t;

typedef enum { V_HOY = 0, V_PROXIMOS, V_HECHOS } ver_t;

typedef struct {
    ver_t ver;
    ver_t margen_en;  // en cuál se marcó lo que está en su margen: ahí se queda hasta que acabe
    int16_t sel;
    int16_t pagina;
    int16_t fpp;
    int16_t n;
    n0_id_t ids[MAX_VISIBLES];
    char textos[MAX_VISIBLES][MAX_TEXTO];
    char cuandos[MAX_VISIBLES][MAX_CUANDO];
    uint8_t marcas[MAX_VISIBLES];
    bool editando;
    n0_entrada_t ed;
    bool menu, borrar;  // borrar se elige dos veces; es sobre `cual`, que la lista se puede mover debajo
    int16_t menusel;
    // La ficha, en borrador hasta que se sale de ella.
    bool ficha, nueva, texto_nuevo;
    int16_t fsel;
    n0_id_t cual;
    char texto[N0_ENTRADA_MAX];
    n0_cuando_t q, era;
    n0_elige_t eli;
    char dia[32], hora[8];
    // Lo hecho y lo que queda, igual que en Compra: ver completar.h.
    n0_completar_t comp;
    // Cuántos hay en cada lista, contando TODOS y no solo las filas que caben en ids[].
    int16_t cuantos[V_HECHOS + 1];
    bool sin_hora;  // no se sabe qué día es: no hay hoy ni próximos, van todos juntos
    char contador[28];
} estado_t;
_Static_assert(sizeof(estado_t) <= N0_ARENA_APP, "no cabe en su arena");

// Tope VISIBLE de un recordatorio. Más largo que un artículo de la compra
// —«Repasar Tema 4» no cabe en veinticuatro— y aun así bajo: es un aviso, y
// lo largo tiene sitio en Notas.
#define TOPE_RECORDATORIO 60

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

#define DIA_S 86400
static int32_t dia_de(int64_t s) { return (int32_t)(s / DIA_S); }

// ¿Es de otro día, más adelante?
static bool de_otro_dia(n0_ctx_t *c, n0_id_t id) {
    n0_cuando_t q;
    if (!c->sv->recordatorio || c->sv->recordatorio(c, id, &q, false) != N0_OK) return false;
    return q.ahora_s > 0 && q.toca_s > 0 && dia_de(q.toca_s) > dia_de(q.ahora_s);
}

static void mirar(estado_t *e, ver_t cual) {
    e->ver = cual;
    e->comp.mirando_hechos = cual == V_HECHOS;
}

static ver_t siguiente(const estado_t *e) {
    if (e->ver == V_HOY && e->sin_hora) return V_HECHOS;
    return e->ver == V_HECHOS ? V_HOY : (ver_t)(e->ver + 1);
}

static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    n0_cuando_t q = {0, 0, 0};
    e->sin_hora = !c->sv->recordatorio || c->sv->recordatorio(c, (n0_id_t){0, 0}, &q, false) != N0_OK || q.ahora_s <= 0;
    if (e->sin_hora && e->ver == V_PROXIMOS) mirar(e, V_HOY);
    void *it = NULL;
    n0_err_t r = c->sv->lista_abrir(c, DS_RECORDATORIOS, &it);
    if (r != N0_OK) return r;
    e->n = 0;
    memset(e->cuantos, 0, sizeof(e->cuantos));
    for (;;) {
        const char *t = NULL, *cuando = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (c->sv->lista_siguiente(c, it, &t, &cuando, &id, &m) != N0_OK) break;
        // Lo que se repite no se queda hecho, pasa a la vez siguiente. En su margen se
        // enseña marcado igual, y con la hora nueva.
        const bool en_margen = e->comp.hay_margen && n0_completar_misma(e->comp.margen, id);
        if (en_margen) m = N0_MARCA_HECHO;
        // Se recorre todo y se filtra: lo que no sale aquí sale en otra lista, y hay que
        // contarlo para poder decir que está allí. Lo que está en su margen ya cuenta como
        // hecho: el número dice lo que hay guardado.
        const ver_t suya = en_margen ? e->margen_en : m == N0_MARCA_HECHO ? V_HECHOS : de_otro_dia(c, id) ? V_PROXIMOS : V_HOY;
        e->cuantos[m == N0_MARCA_HECHO ? V_HECHOS : suya]++;
        if (suya != e->ver) continue;
        if (e->n >= MAX_VISIBLES) continue;
        e->ids[e->n] = id;
        // Copia propia: el almacén reutiliza sus dos buffers en cada llamada, y
        // guardar los punteros hace que todas las filas acaben enseñando lo
        // último leído.
        snprintf(e->textos[e->n], MAX_TEXTO, "%s", t ? t : "");
        // Un recordatorio sin hora es un recordatorio válido —se escribe así
        // desde la consola—, así que la ausencia se guarda como ausencia y no
        // como «--:--», que sería inventarse un dato que no hay.
        snprintf(e->cuandos[e->n], MAX_CUANDO, "%s", cuando ? cuando : "");
        e->marcas[e->n] = m;
        e->n++;
    }
    c->sv->lista_cerrar(c, it);
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
    return N0_OK;
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = est(c);
    e->sel = 0;
    e->pagina = 0;
    e->fpp = 8;  // el shell lo corrige antes de pintar
    return releer(c);
}

// --- La ficha de uno ------------------------------------------------------------------

static void abrir_teclado(n0_ctx_t *c, const char *texto) {
    estado_t *e = est(c);
    e->editando = true;
    n0_entrada_abrir(c, &e->ed, texto ? "Corregir" : "Recordatorio nuevo", texto, TOPE_RECORDATORIO);
}

static void leer_cuando(n0_ctx_t *c, n0_id_t id) {
    estado_t *e = est(c);
    memset(&e->q, 0, sizeof(e->q));
    if (!c->sv->recordatorio || c->sv->recordatorio(c, id, &e->q, false) != N0_OK) memset(&e->q, 0, sizeof(e->q));
    e->era = e->q;
}

static void abrir_ficha(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->ficha = true;
    e->nueva = false;
    e->texto_nuevo = false;
    e->fsel = FICHA_DIA;
    leer_cuando(c, e->cual);
}

static void apuntar_cual(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->cual = e->ids[e->sel];
    // Entero, que el de la fila va cortado.
    const bool leido = c->sv->texto_leer && c->sv->texto_leer(c, DS_RECORDATORIOS, e->cual, e->texto, sizeof(e->texto)) == N0_OK;
    if (!leido) snprintf(e->texto, sizeof(e->texto), "%s", e->textos[e->sel]);
}

// Lo que se acaba de tocar, debajo del cursor: con la fecha nueva cambia de sitio.
static void ir_a(estado_t *e, n0_id_t id) {
    for (int16_t i = 0; i < e->n; i++)
        if (n0_completar_misma(e->ids[i], id)) e->sel = i;
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
}

static n0_err_t guardar_ficha(n0_ctx_t *c) {
    estado_t *e = est(c);
    n0_err_t r = N0_OK;
    e->ficha = false;
    // Se va a la lista donde cae: apuntado para el jueves, no está en la de hoy.
    if (e->nueva) mirar(e, V_HOY);
    if (e->nueva) {
        r = c->sv->crear ? c->sv->crear(c, DS_RECORDATORIOS, e->texto, &e->cual) : N0_ERR_ESTADO;
    } else if (e->texto_nuevo) {
        r = c->sv->texto_fijar ? c->sv->texto_fijar(c, DS_RECORDATORIOS, e->cual, e->texto) : N0_ERR_ESTADO;
    }
    // Solo lo que se ha tocado: si mientras tanto ha cambiado en el panel, lo demás no se pisa.
    const bool otra = e->q.toca_s != e->era.toca_s || e->q.repite != e->era.repite;
    if (r == N0_OK && otra && c->sv->recordatorio) r = c->sv->recordatorio(c, e->cual, &e->q, true);
    if (r != N0_OK) return r;
    if (e->ver != V_HECHOS) mirar(e, de_otro_dia(c, e->cual) ? V_PROXIMOS : V_HOY);
    r = releer(c);
    ir_a(e, e->cual);
    return r;
}

static n0_err_t cerrar_teclado(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->editando = false;
    if (e->ed.estado != N0_ENTRADA_HECHA || e->ed.n == 0) return N0_OK;
    snprintf(e->texto, sizeof(e->texto), "%s", e->ed.texto);
    e->texto_nuevo = true;
    if (!e->ficha) {
        // Uno nuevo pasa por la ficha: ahí se le pone fecha, o se sale y se queda sin ella.
        e->ficha = e->nueva = true;
        e->fsel = FICHA_DIA;
        leer_cuando(c, (n0_id_t){0, 0});
    }
    return N0_OK;
}

static int min_de(int64_t s) { return (int)(s % DIA_S / 60); }

// Lo que se propone al ponerle fecha: a las nueve, y si es para hoy, la próxima en punto.
static int64_t propuesta(const estado_t *e, int32_t dia) {
    int64_t s = (int64_t)dia * DIA_S + 9 * 3600;
    if (s <= e->q.ahora_s && dia == dia_de(e->q.ahora_s)) s = (e->q.ahora_s / 3600 + 1) * 3600;
    return dia_de(s) == dia ? s : (int64_t)(dia + 1) * DIA_S - 60;
}

static void elegir_hora(estado_t *e) { n0_elige_hora(&e->eli, "Hora", NULL, NULL, min_de(e->q.toca_s)); }

static void ficha_elegido(estado_t *e, n0_elige_que_t que) {
    if (que == N0_ELIGE_QUITADO) {
        e->q.toca_s = 0;
        e->q.repite = N0_REPITE_NO;
    }
    if (que != N0_ELIGE_HECHO) return;
    if (!e->eli.fecha) {
        e->q.toca_s = (int64_t)dia_de(e->q.toca_s) * DIA_S + e->eli.min * 60;
    } else if (e->q.toca_s > 0) {
        e->q.toca_s = (int64_t)e->eli.dia * DIA_S + e->q.toca_s % DIA_S;
    } else {
        // Con el día recién puesto, lo siguiente es la hora.
        e->q.toca_s = propuesta(e, e->eli.dia);
        elegir_hora(e);
    }
}

static n0_err_t ficha_evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (e->eli.abierto) {
        ficha_elegido(e, n0_elige_evento(&e->eli, ev));
        return N0_OK;
    }
    const int16_t paso = (int16_t)((ev->repeat > 0 ? ev->repeat : 1) % FICHA__N);
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE: e->fsel = (int16_t)((e->fsel + paso) % FICHA__N); break;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR: e->fsel = (int16_t)((e->fsel - paso + FICHA__N) % FICHA__N); break;
        case N0_ACT_ATRAS: return guardar_ficha(c);
        case N0_ACT_ATRAS_LARGO: e->ficha = false; break;
        case N0_ACT_ELEGIR:
            if (e->fsel == FICHA_TEXTO) {
                abrir_teclado(c, e->texto);
                break;
            }
            // Sin hora no se sabe qué día es hoy, y no hay calendario que abrir.
            if (e->q.ahora_s <= 0) break;
            if (e->fsel == FICHA_DIA) {
                n0_elige_dia(&e->eli, "Día", e->q.toca_s > 0 ? "Sin fecha" : NULL, dia_de(e->q.toca_s), dia_de(e->q.ahora_s));
                break;
            }
            if (e->q.toca_s <= 0) e->q.toca_s = propuesta(e, dia_de(e->q.ahora_s));
            if (e->fsel == FICHA_HORA) elegir_hora(e);
            else e->q.repite = (uint8_t)((e->q.repite + 1) % N0_REPITE__N);
            break;
        default: break;
    }
    return N0_OK;
}

static n0_err_t menu_evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    const int16_t paso = (int16_t)((ev->repeat > 0 ? ev->repeat : 1) % MENU__N);
    const bool borrar = e->borrar;
    e->borrar = false;
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE: e->menusel = (int16_t)((e->menusel + paso) % MENU__N); break;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR: e->menusel = (int16_t)((e->menusel - paso + MENU__N) % MENU__N); break;
        case N0_ACT_ATRAS:
            if (!borrar) e->menu = false;
            break;
        case N0_ACT_ELEGIR:
            if (e->menusel == MENU_BORRAR && !borrar) {
                e->borrar = true;
                break;
            }
            e->menu = false;
            if (e->menusel == MENU_NUEVO) {
                abrir_teclado(c, NULL);
            } else if (e->menusel == MENU_CAMBIAR) {
                abrir_ficha(c);
            } else {
                const n0_err_t r = c->sv->borrar ? c->sv->borrar(c, DS_RECORDATORIOS, e->cual) : N0_OK;
                return r == N0_OK ? releer(c) : r;
            }
            break;
        default: break;
    }
    return N0_OK;
}

// Con algo abierto encima, atrás es suyo: borra una letra, deshace un paso o guarda la ficha.
// Ver retiene_atras en app.h.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    if (e->editando || e->ficha) return true;
    if (e->menu && a == N0_ACT_ATRAS) return true;
    // Solo la larga, que es la que pasa de una lista a otra. La
    // corta NUNCA: es la salida, y la salida no se toca.
    return a == N0_ACT_ATRAS_LARGO;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) {
        // Con el menú abierto, el elegido puede haberse ido: se cierra y se vuelve a mirar.
        e->menu = false;
        return releer(c);
    }
    if (ev->tipo == N0_EV_PLAZO) {
        n0_completar_plazo(&e->comp);
        return releer(c);
    }

    if (e->editando) {
        if (!n0_entrada_evento(&e->ed, ev)) return N0_OK;
        if (e->ed.estado != N0_ENTRADA_ESCRIBIENDO) return cerrar_teclado(c);
        return N0_OK;
    }
    if (e->ficha || e->menu) {
        if (ev->tipo != N0_EV_ACCION) return N0_OK;
        if (e->menu && ev->accion == N0_ACT_ATRAS_LARGO) e->menu = false;
        else return e->ficha ? ficha_evento(c, ev) : menu_evento(c, ev);
        return N0_OK;
    }
    if (ev->tipo == N0_EV_FILA) {
        int16_t abs = (int16_t)(e->pagina * e->fpp + (int16_t)ev->arg);
        if (abs < e->n) e->sel = abs;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    // Mantener atrás PASA A LA LISTA SIGUIENTE —hoy, próximos, completados—; atrás a secas
    // sale de la app desde las tres. Ver el comentario gemelo en listas.c: que atrás no
    // vuelva a la otra lista es lo que mantiene cierto el invariante de que
    // atrás siempre saca de aquí.
    if (ev->accion == N0_ACT_ATRAS_LARGO) {
        mirar(e, siguiente(e));
        e->sel = 0;
        e->pagina = 0;
        return releer(c);
    }

    // Sin ninguno no hay nada que cambiar ni que borrar: directo a escribir.
    if (ev->accion == N0_ACT_ELEGIR_LARGO) {
        if (e->n == 0) {
            abrir_teclado(c, NULL);
            return N0_OK;
        }
        apuntar_cual(c);
        e->menu = true;
        e->borrar = false;
        e->menusel = MENU_NUEVO;
        return N0_OK;
    }
    if (ev->accion == N0_ACT_1 && e->n > 0) {
        apuntar_cual(c);
        abrir_ficha(c);
        return N0_OK;
    }
    if (e->n == 0) return N0_OK;

    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (ev->accion) {
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            e->sel = n0_mover_sel(e->sel, e->n, e->fpp, ev->accion, paso);
            break;
        case N0_ACT_ELEGIR: {
            // Marcar puede quitar otra fila de en medio: solo hay UN margen, y marcar algo
            // manda a Completados lo que estuviera en el anterior. El cursor sigue a la suya.
            const n0_id_t objetivo = e->ids[e->sel];
            n0_err_t r = n0_completar_elegir(c, &e->comp, DS_RECORDATORIOS, objetivo);
            if (r != N0_OK) return r;
            e->margen_en = e->ver;
            r = releer(c);
            if (r == N0_OK) ir_a(e, objetivo);
            return r;
        }
        default:
            break;
    }
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
    return N0_OK;
}

// «■ HOY                    [PENDIENTES: 6]»
static void encabezar(n0_vista_t *v, int16_t l, estado_t *e) {
    static const char *const ROTULO[] = {"Hoy", "Próximos días", "Hechos"};
    snprintf(e->contador, sizeof(e->contador), "%s: %d", e->ver == V_HECHOS ? "HECHOS" : "PENDIENTES", e->cuantos[e->ver]);
    n0_lista_rotulo(v, l, e->ver == V_HOY && e->sin_hora ? "Por hacer" : ROTULO[e->ver]);
    n0_lista_contador(v, l, e->contador);
}

static int16_t barra_de_lista(n0_vista_t *v, int16_t p, const char *elegir, const char *atras) {
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ELEGIR, elegir);
    n0_accion(v, b, N0_ACT_ATRAS, atras);
    return b;
}

static n0_err_t pintar_ficha(n0_vista_t *v, estado_t *e) {
    if (e->eli.abierto) {
        n0_elige_pintar(v, &e->eli);
        return N0_OK;
    }
    static const char *const REPITE[N0_REPITE__N] = {"No", "Cada día", "Cada semana", "Cada mes"};
    const int64_t t = e->q.toca_s;
    snprintf(e->dia, sizeof(e->dia), "%s", e->q.ahora_s > 0 ? "Sin fecha" : "El reloj no está en hora");
    snprintf(e->hora, sizeof(e->hora), "%s", "");
    if (t > 0) {
        const int32_t dia = dia_de(t), hoy = dia_de(e->q.ahora_s);
        int d = 0, m = 0;
        n0_dia_civil(dia, &d, &m);
        if (e->q.ahora_s > 0 && (dia == hoy || dia == hoy + 1)) snprintf(e->dia, sizeof(e->dia), dia == hoy ? "Hoy" : "Mañana");
        else snprintf(e->dia, sizeof(e->dia), "%s %d %s", N0_DIAS_SEMANA[n0_dia_semana(dia)], d, N0_MESES_CORTOS[m - 1]);
        snprintf(e->hora, sizeof(e->hora), "%02d:%02d", min_de(t) / 60, min_de(t) % 60);
    }
    const int16_t p = n0_pantalla(v, "Recordatorio"), l = n0_lista(v, p, e->fsel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, e->nueva ? "Nuevo" : "Cambiar");
    n0_fila(v, l, e->texto, NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Día", e->dia, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Hora", t > 0 ? e->hora : NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Se repite", REPITE[e->q.repite < N0_REPITE__N ? e->q.repite : 0], N0_MARCA_NINGUNA);
    n0_accion(v, barra_de_lista(v, p, "Cambiar", "Guardar"), N0_ACT_ATRAS_LARGO, "Descartar");
    return N0_OK;
}

static n0_err_t pintar_menu(n0_vista_t *v, estado_t *e) {
    const int16_t p = n0_pantalla(v, "Recordatorios"), l = n0_lista(v, p, e->menusel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, e->texto);
    n0_fila(v, l, "Apuntar uno nuevo", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Cambiar este", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Borrar este", e->borrar ? "OK, borrar" : NULL, N0_MARCA_NINGUNA);
    barra_de_lista(v, p, e->borrar ? "Borrar" : "Elegir", "Atrás");
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    if (!e->editando && e->ficha) return pintar_ficha(v, e);
    if (!e->editando && e->menu) return pintar_menu(v, e);
    static const char *const TITULO[] = {"Recordatorios", "Próximos", "Completados"};
    // «Hechos» y no «Completados» porque la barra son cuatro huecos en 480 px y la palabra
    // larga sale cortada. La pantalla a la que lleva sí lo dice entero.
    static const char *const ETIQUETA[] = {"Hoy", "Próximos", "Hechos"};
    const char *titulo = TITULO[e->ver], *otra = siguiente(e) == V_HOY && e->sin_hora ? "Volver" : ETIQUETA[siguiente(e)];
    int16_t p = n0_pantalla(v, e->editando ? e->ed.etiqueta : titulo);

    if (e->editando) {
        if (e->n > 0) {
            int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
            int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
            encabezar(v, l, e);
            for (int16_t i = 0; i < e->n; i++) {
                const char *cuando = e->cuandos[i][0] ? e->cuandos[i] : NULL;
                n0_fila(v, l, e->textos[i], cuando, (n0_marca_t)e->marcas[i]);
            }
        }
        n0_entrada_vista(v, p, &e->ed);
        n0_entrada_barra(v, p, &e->ed, "Guardar");
        return N0_OK;
    }

    if (e->n == 0) {
        // El estado vacío dice qué falta Y qué hacer: sin el segundo, el
        // núcleo rechaza el árbol. Y nombra los DOS sitios desde los que se
        // escriben, porque los dos existen.
        int16_t b0;
        if (e->ver == V_HECHOS) {
            n0_vacio(v, p, "Sin completados",
                     "Lo que marques aparecerá aquí.");
            b0 = n0_barra(v, p);
            n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
            n0_accion(v, b0, N0_ACT_ATRAS_LARGO, otra);
            return N0_OK;
        }
        const int luego = e->cuantos[V_PROXIMOS];
        if (e->ver == V_PROXIMOS) n0_vacio(v, p, "Sin próximos", "Mantén OK para añadir.");
        else if (luego > 0) n0_vacio(v, p, "Nada para hoy", "Mantén Atrás para ver los próximos días.");
        else n0_vacio(v, p, e->cuantos[V_HECHOS] > 0 ? "Todo hecho" : "Sin recordatorios", "Mantén OK para añadir.");
        b0 = n0_barra(v, p);
        // La barra del estado vacío declara lo de mantener: es la única
        // acción que hay aquí y tiene que verse, no solo leerse en la frase.
        n0_accion(v, b0, N0_ACT_ELEGIR_LARGO, "Apuntar");
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        if (e->ver == V_PROXIMOS || luego > 0 || e->cuantos[V_HECHOS] > 0) n0_accion(v, b0, N0_ACT_ATRAS_LARGO, otra);
        return N0_OK;
    }

    int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
    encabezar(v, l, e);
    for (int16_t i = 0; i < e->n; i++) {
        // La hora va de secundaria cuando la hay. Una cadena vacía no es
        // «sin hora» para el renderizador, es una cadena vacía que ocupa
        // sitio, así que se pasa NULL.
        const char *cuando = e->cuandos[i][0] ? e->cuandos[i] : NULL;
        n0_fila(v, l, e->textos[i], cuando, (n0_marca_t)e->marcas[i]);
    }

    int16_t b = n0_barra(v, p);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    // Las dos laterales. No se pintan en la barra —la barra son los cuatro de
    // abajo—, pero se declaran: es lo que lee la consola web, y es lo que hace
    // que un mapa de teclas cambiado las siga encontrando.
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR,
              n0_completar_etiqueta(&e->comp, e->ids[e->sel], e->marcas[e->sel]));
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Más");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, otra);
    return N0_OK;
}

// Al apagar con la ficha abierta, lo escrito se guarda: es lo mismo que salir de ella.
static n0_err_t parar(n0_ctx_t *c) {
    return est(c) && est(c)->ficha ? guardar_ficha(c) : N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "Recordatorios con su hora",
    .texto = "Lo que tienes para hoy, y lo de otros días en Próximos. Los que se repiten vuelven solos el día "
             "que toca.",
    .novedades = "Al abrirla sale solo lo de hoy. Mantén Atrás para ver los próximos días.",
    .version = "0.9.24",
    .datos = "Panel web y aparato",
};

const n0_app_t n0_app_tareas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "tareas",
    .nombre = "Recordatorios",
    .capacidades = N0_CAP_STORE,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = parar,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};

// Igual que en Compra: cuántas filas caben lo dice el shell, porque depende de
// la maqueta y la maqueta no es cosa de la app.
void n0_tareas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado) est(c)->fpp = fpp;
}

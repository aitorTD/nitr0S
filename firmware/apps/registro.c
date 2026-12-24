#include "registro.h"

#include "../nucleo/almacen.h"

// Las ocho del diseño, en el orden del diseño, y las que han venido después: la rejilla se lee de izquierda
// a derecha y de arriba abajo, así que el orden de esta tabla es la posición de fábrica de
// cada icono en la pantalla principal. Lo que se elige en Ajustes se guarda por el NÚMERO de
// esta tabla: una app nueva va al final, y ninguna cambia de número.
//
//   Test         Compra     Recordatorios  Noticias
//   Horario      Clima      Ajustes    Pomodoro
//   Libros       Calendario
//
// La App Store y Estadísticas son apartados de Ajustes: ver en_ajustes en app.h.
// Tarjetas y Notas no salen hasta que se obtienen en la App Store: ver n0_ficha_t.
//
// Una app nueva es su fichero y su línea de aquí: ni la pantalla de inicio, ni el icono, ni
// el orden se tocan.
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tareas;
extern const n0_app_t n0_app_noticias;
extern const n0_app_t n0_app_horario;
extern const n0_app_t n0_app_clima;
extern const n0_app_t n0_app_estado;
extern const n0_app_t n0_app_pomodoro;
extern const n0_app_t n0_app_libros;
extern const n0_app_t n0_app_calendario;
extern const n0_app_t n0_app_tienda;
extern const n0_app_t n0_app_tarjetas;
extern const n0_app_t n0_app_notas;
extern const n0_app_t n0_app_estadisticas;

// Las arenas. El tamaño va junto a la app a propósito: así se ve de un vistazo qué cuesta
// cada una.
#define ARENA_CALENDARIO 2048

static char arena_tests[N0_ARENA_APP];
static char arena_listas[N0_ARENA_APP];
static char arena_tareas[N0_ARENA_APP];
static char arena_estado[N0_ARENA_AJUSTES];
static char arena_calendario[ARENA_CALENDARIO];
static char arena_tienda[N0_ARENA_TIENDA];
// Libros necesita más que las demás: tres portadas de 128×176 son 8,3 KB, las
// fichas de los libros 7 y el trozo de texto otros 3. Es la app más cara del
// aparato y se ve aquí, que es donde hay que verlo.
#define ARENA_LIBROS 20480
// Una página de texto, la de titulares que se ve y el índice de los cuarenta.
#define ARENA_NOTICIAS 8192
// La semana entera y los textos de una pantalla.
#define ARENA_CLIMA 2048
#define ARENA_POMODORO 1024
#define ARENA_ESTADISTICAS 2048
// Ocho días de veinticuatro bloques, con sus nombres enteros.
#define ARENA_HORARIO 26624

// Estas juntas son 74 KB. En el aparato las pone la plataforma en la PSRAM: en la
// RAM interna le quitan sitio a la radio y al TLS, y con la segunda ya ni enlazaba.
#ifdef N0_ARENAS_DE_FUERA
static char *arena_libros, *arena_noticias, *arena_clima, *arena_pomodoro, *arena_horario, *arena_tarjetas,
    *arena_notas, *arena_estadisticas;
void n0_apps_arenas(void *(*pedir)(size_t)) {
    // Si no hay sitio la app no se carga, y el lanzador lo dice.
    arena_libros = pedir(ARENA_LIBROS);
    arena_noticias = pedir(ARENA_NOTICIAS);
    arena_clima = pedir(ARENA_CLIMA);
    arena_pomodoro = pedir(ARENA_POMODORO);
    arena_horario = pedir(ARENA_HORARIO);
    arena_tarjetas = pedir(N0_ARENA_TARJETAS);
    arena_notas = pedir(N0_ARENA_NOTAS);
    arena_estadisticas = pedir(ARENA_ESTADISTICAS);
}
#else
static char arena_libros[ARENA_LIBROS], arena_noticias[ARENA_NOTICIAS], arena_clima[ARENA_CLIMA],
    arena_pomodoro[ARENA_POMODORO], arena_horario[ARENA_HORARIO], arena_tarjetas[N0_ARENA_TARJETAS],
    arena_notas[N0_ARENA_NOTAS], arena_estadisticas[ARENA_ESTADISTICAS];
#endif

typedef struct {
    const n0_app_t *app;
    char *arena;
    unsigned arena_n;
} entrada_t;

static entrada_t tabla(int i) {
    switch (i) {
        case 0: return (entrada_t){&n0_app_tests, arena_tests, N0_ARENA_APP};
        case 1: return (entrada_t){&n0_app_listas, arena_listas, N0_ARENA_APP};
        case 2: return (entrada_t){&n0_app_tareas, arena_tareas, N0_ARENA_APP};
        case 3: return (entrada_t){&n0_app_noticias, arena_noticias, ARENA_NOTICIAS};
        case 4: return (entrada_t){&n0_app_horario, arena_horario, ARENA_HORARIO};
        case 5: return (entrada_t){&n0_app_clima, arena_clima, ARENA_CLIMA};
        // Ajustes es la app de estado y diagnóstico, que enseña justo lo que se
        // busca en unos ajustes.
        case 6: return (entrada_t){&n0_app_estado, arena_estado, N0_ARENA_AJUSTES};
        case 7: return (entrada_t){&n0_app_pomodoro, arena_pomodoro, ARENA_POMODORO};
        // La tercera fila de la rejilla. Lo nuevo va al
        // final y no en medio porque el orden de esta tabla es el orden de la
        // pantalla de inicio, y mover una app de sitio le cambia el botón a
        // quien ya se lo sabe.
        case 8: return (entrada_t){&n0_app_libros, arena_libros, ARENA_LIBROS};
        case 9: return (entrada_t){&n0_app_calendario, arena_calendario, ARENA_CALENDARIO};
        case 10: return (entrada_t){&n0_app_tienda, arena_tienda, N0_ARENA_TIENDA};
        case 11: return (entrada_t){&n0_app_tarjetas, arena_tarjetas, N0_ARENA_TARJETAS};
        case 12: return (entrada_t){&n0_app_notas, arena_notas, N0_ARENA_NOTAS};
        default: return (entrada_t){&n0_app_estadisticas, arena_estadisticas, ARENA_ESTADISTICAS};
    }
}

#define N_APPS 14
_Static_assert(N_APPS <= N0_MAX_APPS, "no caben en el lanzador");

int n0_apps_n(void) { return N_APPS; }
const n0_app_t *n0_apps_app(int i) { return tabla(i).app; }

int n0_registrar_apps(n0_lanzador_t *l) {
    int cargadas = 0;
    for (int i = 0; i < N_APPS; i++) {
        entrada_t e = tabla(i);
        if (!e.arena) continue;
        if (n0_cargar(l, e.app, e.arena, e.arena_n) == N0_CARGA_OK) cargadas++;
    }
    return cargadas;
}

static uint32_t cambiadas_de(n0_ctx_t *c) { return c->sv->gusto ? (uint32_t)c->sv->gusto(c, N0_GUSTO_APPS, -1) : 0; }

int n0_inicio_leer(n0_ctx_t *c, uint8_t orden[N0_MAX_APPS]) {
    uint8_t todas[N0_MAX_APPS];
    const uint32_t cambiadas = cambiadas_de(c);
    n0_orden_leer(n0_orden_gusto(c), N_APPS, todas);
    int n = 0, van = 0;
    for (int vuelta = 1; vuelta >= 0; vuelta--) {
        for (int k = 0; k < N_APPS; k++)
            if (n0_app_puesta(tabla(todas[k]).app, todas[k], cambiadas) == (vuelta == 1)) orden[van++] = todas[k];
        if (vuelta) n = van;
    }
    return n;
}

void n0_inicio_escribir(n0_ctx_t *c, const uint8_t orden[N0_MAX_APPS]) {
    n0_orden_gusto_poner(c, n0_orden_escribir(orden, N_APPS));
}

bool n0_inicio_tiene(n0_ctx_t *c, int i) {
    return n0_app_puesta(tabla(i).app, i, cambiadas_de(c));
}

void n0_inicio_poner(n0_ctx_t *c, int i, bool puesta) {
    if (!c->sv->gusto || !n0_app_quitable(tabla(i).app) || n0_inicio_tiene(c, i) == puesta) return;
    uint8_t orden[N0_MAX_APPS];
    const int n = n0_inicio_leer(c, orden);
    c->sv->gusto(c, N0_GUSTO_APPS, (int)(cambiadas_de(c) ^ 1u << i));
    (void)n0_almacen_ajuste_fijar(N0_AJUSTE_APP + (unsigned)i, puesta);
    if (!puesta) return;
    int k = n;
    while (orden[k] != i) k++;
    for (; k > n; k--) orden[k] = orden[k - 1];
    orden[n] = (uint8_t)i;
    n0_inicio_escribir(c, orden);
}

void n0_tema_poner(n0_ctx_t *c, int tema) {
    if (!c->sv->gusto || tema < 0 || tema >= N0_TEMAS) return;
    c->sv->gusto(c, N0_GUSTO_TEMA, tema);
    (void)n0_almacen_ajuste_fijar(N0_AJUSTE_TEMA, (uint8_t)tema);
}

void n0_sinc_fijar(n0_ctx_t *c, n0_sinc_campo_t cual, uint8_t v) {
    if (!c->sv->gusto || !n0_sinc_vale(cual, v)) return;
    c->sv->gusto(c, N0_GUSTO_SINC, (int)n0_sinc_con((uint32_t)c->sv->gusto(c, N0_GUSTO_SINC, -1), cual, v));
    (void)n0_almacen_ajuste_fijar(N0_AJUSTE_SINC + (unsigned)cual, v);
}

bool n0_compartidos_al_dia(n0_lanzador_t *l) {
    n0_ctx_t *c = &l->propio;
    if (!c->sv || !c->sv->gusto) return false;
    bool cambia = false;
    const int tema = c->sv->gusto(c, N0_GUSTO_TEMA, -1), dicho = n0_almacen_ajuste(N0_AJUSTE_TEMA);
    if (dicho >= 0 && dicho < N0_TEMAS) {
        if (dicho != tema) {
            c->sv->gusto(c, N0_GUSTO_TEMA, dicho);
            cambia = true;
        }
    } else if (dicho < 0 && tema != 0) (void)n0_almacen_ajuste_fijar(N0_AJUSTE_TEMA, (uint8_t)tema);
    for (int k = 0; k < N0_SINC__N; k++) {
        const n0_sinc_campo_t cual = (n0_sinc_campo_t)k;
        const int d = n0_almacen_ajuste(N0_AJUSTE_SINC + (unsigned)k);
        const uint8_t v = n0_sinc_valor((uint32_t)c->sv->gusto(c, N0_GUSTO_SINC, -1), cual);
        if (d >= 0 ? d != v : v != n0_sinc_valor(N0_SINC_DE_FABRICA, cual)) n0_sinc_fijar(c, cual, d >= 0 ? (uint8_t)d : v);
    }
    for (int i = 0; i < N_APPS; i++) {
        const n0_app_t *app = tabla(i).app;
        if (!n0_app_quitable(app)) continue;
        const int d = n0_almacen_ajuste(N0_AJUSTE_APP + (unsigned)i);
        const bool tiene = n0_inicio_tiene(c, i);
        if (d >= 0) {
            if ((d != 0) != tiene) {
                n0_inicio_poner(c, i, d != 0);
                cambia = true;
            }
        } else if (tiene != n0_app_puesta(app, i, 0)) (void)n0_almacen_ajuste_fijar(N0_AJUSTE_APP + (unsigned)i, tiene);
    }
    return cambia;
}

// Cuántas filas caben se lo dice el shell a la app, y no todas las apps tienen
// una lista que paginar. Esa pregunta estaba escrita tres veces —en el móvil y
// en los dos simuladores— y las tres nombraban a mano a UNA app: el día que
// apareció la segunda con listas, las tres se quedaron cortas a la vez. Vive
// aquí porque este fichero ya es el que conoce las apps.
void n0_listas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_tareas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_estado_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_tests_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_tarjetas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_notas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_estadisticas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_notas_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto);
void n0_libros_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto);
void n0_noticias_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto);

// Libros, Noticias y Notas no quieren un número de filas: quieren el RECTÁNGULO, porque
// lo que paginan es texto corrido y la cuenta depende del ancho y de la fuente.
// Pedirlo aparte es más honrado que colarlo en «filas por página», que es otra
// cosa.
void n0_apps_fijar_caja(n0_lanzador_t *l, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    int a = n0_activa(l);
    if (a < 0) return;
    if (l->apps[a].app == &n0_app_libros) n0_libros_fijar_caja(&l->ctx[a], m, ancho, alto);
    if (l->apps[a].app == &n0_app_noticias) n0_noticias_fijar_caja(&l->ctx[a], m, ancho, alto);
    if (l->apps[a].app == &n0_app_notas) n0_notas_fijar_caja(&l->ctx[a], m, ancho, alto);
}

void n0_apps_fijar_fpp(n0_lanzador_t *l, int16_t fpp) {
    int a = n0_activa(l);
    if (a < 0) return;
    const n0_app_t *app = l->apps[a].app;
    if (app == &n0_app_listas)
        n0_listas_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_tareas)
        n0_tareas_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_estado)
        n0_estado_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_tests)
        n0_tests_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_tarjetas)
        n0_tarjetas_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_notas)
        n0_notas_fijar_fpp(&l->ctx[a], fpp);
    else if (app == &n0_app_estadisticas)
        n0_estadisticas_fijar_fpp(&l->ctx[a], fpp);
}

// --- Mover la selección, igual en las tres listas ----------------------------

// EN UNA LISTA VERTICAL, «DERECHA» ES BAJAR.
//
// No hay teclas de arriba y abajo en este aparato: hay cuatro de movimiento y
// dos sentidos, adelante y atrás. Lo que significa «adelante» lo pone la
// pantalla, no la tecla. En una lista, la siguiente cosa está debajo, así que
// derecha baja y izquierda sube; en el teclado, la siguiente celda está al
// lado, así que derecha va al lado. Es lo mismo que hacer que la rueda de un
// ratón signifique una cosa en una página y otra en un mapa.
//
// Esto estaba al revés: la fila de abajo paginaba y las laterales movían fila
// a fila. Con el aparato en la mano no funciona, porque el dedo que recorre
// una lista es el del pulgar, que cae en la fila de abajo, y el que da el
// salto grande es el de las laterales, que se usa mucho menos.
//
// LAS DOS LATERALES DAN EL SALTO GRANDE: una página entera. En el inicio es
// una fila de la rejilla y en el teclado una fila de teclas. Siempre son «lo
// mismo pero de golpe», y por eso en el menú principal se puede ir a la
// última app sin recorrerlas todas.
int16_t n0_mover_sel(int16_t sel, int16_t n, int16_t fpp, uint8_t accion, int16_t paso) {
    if (n <= 0) return 0;
    if (paso < 1) paso = 1;
    int16_t pag = (int16_t)(fpp > 0 ? fpp : 1);
    switch (accion) {
        case N0_ACT_DERECHA: return (int16_t)((sel + paso) % n);
        case N0_ACT_IZQUIERDA: return (int16_t)((sel - paso % n + n) % n);
        // Una página entera. NO salta al principio de la página: la fila elegida se queda en
        // el mismo sitio de la pantalla y cambia la vista entera. Saltar al principio movería
        // la selección y la página a la vez, y entonces no se sabe a cuál de las dos cosas
        // respondió la tecla.
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR: break;
        default: return sel;
    }
    const bool baja = accion == N0_ACT_SIGUIENTE;
    const int pags = (n + pag - 1) / pag;
    // Con una sola página, a sus extremos: del primero al último y al revés.
    if (pags == 1) return (int16_t)(baja ? (sel == n - 1 ? 0 : n - 1) : (sel == 0 ? n - 1 : 0));
    const int va = (sel / pag + (baja ? paso : pags - paso % pags)) % pags * pag + sel % pag;
    return (int16_t)(va < n ? va : n - 1);
}

// --- El Pomodoro se abre solo -------------------------------------------------

void n0_pomodoro_al_reloj(n0_ctx_t *c);

bool n0_apps_pomodoro_activo(const n0_lanzador_t *l) {
    int a = n0_activa(l);
    return a >= 0 && l->apps[a].app == &n0_app_pomodoro;
}

bool n0_apps_pomodoro_delante(n0_lanzador_t *l) {
    if (!n0_apps_pomodoro_activo(l) && n0_abrir(l, n0_app_pomodoro.id, false) != N0_OK) return false;
    n0_pomodoro_al_reloj(&l->ctx[n0_activa(l)]);
    return true;
}

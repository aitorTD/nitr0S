#include "registro.h"

// Las ocho del diseño, en el orden del diseño, y las que han venido después: la rejilla se lee de izquierda
// a derecha y de arriba abajo, así que el orden de esta tabla es la posición de fábrica de
// cada icono en la pantalla principal. Lo que se elige en Ajustes se guarda por el NÚMERO de
// esta tabla: una app nueva va al final, y ninguna cambia de número.
//
//   Test         Compra     Tareas     Noticias
//   Horario      Clima      Ajustes    Pomodoro
//   Libros       Calendario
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

// Las arenas. El tamaño va junto a la app a propósito: así se ve de un vistazo qué cuesta
// cada una.
#define ARENA_APP 4096
#define ARENA_CALENDARIO 2048

static char arena_tests[ARENA_APP];
static char arena_listas[ARENA_APP];
static char arena_tareas[ARENA_APP];
static char arena_estado[ARENA_APP];
static char arena_calendario[ARENA_CALENDARIO];
// Libros necesita más que las demás: tres portadas de 128×176 son 8,3 KB, las
// fichas de los libros 3,6 y el trozo de texto otros 3. Es la app más cara del
// aparato y se ve aquí, que es donde hay que verlo.
#define ARENA_LIBROS 16384
// Una página de texto, la de titulares que se ve y el índice de los cuarenta.
#define ARENA_NOTICIAS 8192
// La semana entera y los textos de una pantalla.
#define ARENA_CLIMA 2048
#define ARENA_POMODORO 1024
// Ocho días de veinticuatro bloques, con sus nombres enteros.
#define ARENA_HORARIO 26624

// Estas juntas son 53 KB. En el aparato las pone la plataforma en la PSRAM: en la
// RAM interna le quitan sitio a la radio y al TLS, y con la segunda ya ni enlazaba.
#ifdef N0_ARENAS_DE_FUERA
static char *arena_libros, *arena_noticias, *arena_clima, *arena_pomodoro, *arena_horario;
void n0_apps_arenas(void *(*pedir)(size_t)) {
    // Si no hay sitio la app no se carga, y el lanzador lo dice.
    arena_libros = pedir(ARENA_LIBROS);
    arena_noticias = pedir(ARENA_NOTICIAS);
    arena_clima = pedir(ARENA_CLIMA);
    arena_pomodoro = pedir(ARENA_POMODORO);
    arena_horario = pedir(ARENA_HORARIO);
}
#else
static char arena_libros[ARENA_LIBROS], arena_noticias[ARENA_NOTICIAS], arena_clima[ARENA_CLIMA],
    arena_pomodoro[ARENA_POMODORO], arena_horario[ARENA_HORARIO];
#endif

typedef struct {
    const n0_app_t *app;
    char *arena;
    unsigned arena_n;
} entrada_t;

static entrada_t tabla(int i) {
    switch (i) {
        case 0: return (entrada_t){&n0_app_tests, arena_tests, ARENA_APP};
        case 1: return (entrada_t){&n0_app_listas, arena_listas, ARENA_APP};
        case 2: return (entrada_t){&n0_app_tareas, arena_tareas, ARENA_APP};
        case 3: return (entrada_t){&n0_app_noticias, arena_noticias, ARENA_NOTICIAS};
        case 4: return (entrada_t){&n0_app_horario, arena_horario, ARENA_HORARIO};
        case 5: return (entrada_t){&n0_app_clima, arena_clima, ARENA_CLIMA};
        // Ajustes es la app de estado y diagnóstico, que enseña justo lo que se
        // busca en unos ajustes.
        case 6: return (entrada_t){&n0_app_estado, arena_estado, ARENA_APP};
        case 7: return (entrada_t){&n0_app_pomodoro, arena_pomodoro, ARENA_POMODORO};
        // La tercera fila de la rejilla. Lo nuevo va al
        // final y no en medio porque el orden de esta tabla es el orden de la
        // pantalla de inicio, y mover una app de sitio le cambia el botón a
        // quien ya se lo sabe.
        case 8: return (entrada_t){&n0_app_libros, arena_libros, ARENA_LIBROS};
        default: return (entrada_t){&n0_app_calendario, arena_calendario, ARENA_CALENDARIO};
    }
}

#define N_APPS 10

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

// Cuántas filas caben se lo dice el shell a la app, y no todas las apps tienen
// una lista que paginar. Esa pregunta estaba escrita tres veces —en el móvil y
// en los dos simuladores— y las tres nombraban a mano a UNA app: el día que
// apareció la segunda con listas, las tres se quedaron cortas a la vez. Vive
// aquí porque este fichero ya es el que conoce las apps.
void n0_listas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_tareas_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_estado_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_tests_fijar_fpp(n0_ctx_t *c, int16_t fpp);
void n0_libros_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto);
void n0_noticias_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto);

// Libros y Noticias no quieren un número de filas: quieren el RECTÁNGULO, porque
// lo que paginan es texto corrido y la cuenta depende del ancho y de la fuente.
// Pedirlo aparte es más honrado que colarlo en «filas por página», que es otra
// cosa.
void n0_apps_fijar_caja(n0_lanzador_t *l, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    int a = n0_activa(l);
    if (a < 0) return;
    if (l->apps[a].app == &n0_app_libros) n0_libros_fijar_caja(&l->ctx[a], m, ancho, alto);
    if (l->apps[a].app == &n0_app_noticias) n0_noticias_fijar_caja(&l->ctx[a], m, ancho, alto);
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
// salto grande es el del canto, que se usa mucho menos.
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
        case N0_ACT_DERECHA: sel = (int16_t)(sel + paso); break;
        case N0_ACT_IZQUIERDA: sel = (int16_t)(sel - paso); break;
        // Una página entera. NO salta al principio de la página: salta `fpp`
        // filas desde donde estabas, así que la fila elegida se queda en el
        // mismo sitio de la pantalla y la vista entera se desplaza. Saltar al
        // principio movería la selección y la página a la vez, y entonces no
        // se sabe a cuál de las dos cosas respondió la tecla.
        case N0_ACT_SIGUIENTE: sel = (int16_t)(sel + pag * paso); break;
        case N0_ACT_ANTERIOR: sel = (int16_t)(sel - pag * paso); break;
        default: return sel;
    }
    if (sel < 0) sel = 0;
    if (sel >= n) sel = (int16_t)(n - 1);
    return sel;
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

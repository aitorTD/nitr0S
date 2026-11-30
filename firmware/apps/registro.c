#include "registro.h"

// Las OCHO del diseño, en el orden del diseño: la rejilla se lee de izquierda
// a derecha y de arriba abajo, así que el orden de esta tabla ES la posición
// de cada icono en la pantalla principal.
//
//   Tests UNED   Compra     Tareas     Noticias
//   Horario      Clima      Ajustes    Pomodoro
//
// Tres existen —Tests UNED, Compra y Ajustes, que es la app de estado y
// diagnóstico—. Las otras cinco son apps PREVISTAS: se abren, dicen qué van a
// ser y dicen que todavía no están. Cuando una se escriba, lo único que hay
// que tocar es su línea de aquí: ni la pantalla de inicio, ni el icono, ni el
// orden.
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tareas;
extern const n0_app_t n0_app_noticias;
extern const n0_app_t n0_app_horario;
extern const n0_app_t n0_app_clima;
extern const n0_app_t n0_app_estado;
extern const n0_app_t n0_app_pomodoro;

// Las arenas. Las de verdad necesitan sitio; las previstas no reservan nada,
// así que darles 4 KiB cada una serían 24 KiB de una Pi… de un ESP32-S3
// gastados en pantallas que solo tienen un párrafo. El tamaño va junto a la
// app a propósito: así se ve de un vistazo qué cuesta cada una.
#define ARENA_APP 4096
#define ARENA_PREVISTA 64

static char arena_tests[ARENA_APP];
static char arena_listas[ARENA_APP];
static char arena_estado[ARENA_APP];
static char arena_prevista[5][ARENA_PREVISTA];

typedef struct {
    const n0_app_t *app;
    char *arena;
    unsigned arena_n;
} entrada_t;

static entrada_t tabla(int i) {
    switch (i) {
        case 0: return (entrada_t){&n0_app_tests, arena_tests, ARENA_APP};
        case 1: return (entrada_t){&n0_app_listas, arena_listas, ARENA_APP};
        case 2: return (entrada_t){&n0_app_tareas, arena_prevista[0], ARENA_PREVISTA};
        case 3: return (entrada_t){&n0_app_noticias, arena_prevista[1], ARENA_PREVISTA};
        case 4: return (entrada_t){&n0_app_horario, arena_prevista[2], ARENA_PREVISTA};
        case 5: return (entrada_t){&n0_app_clima, arena_prevista[3], ARENA_PREVISTA};
        // Ajustes NO es una prevista: es la app de estado y diagnóstico, que
        // ya existía y que enseña justo lo que se busca en unos ajustes.
        case 6: return (entrada_t){&n0_app_estado, arena_estado, ARENA_APP};
        default: return (entrada_t){&n0_app_pomodoro, arena_prevista[4], ARENA_PREVISTA};
    }
}

#define N_APPS 8

int n0_apps_n(void) { return N_APPS; }

int n0_registrar_apps(n0_lanzador_t *l) {
    int cargadas = 0;
    for (int i = 0; i < N_APPS; i++) {
        entrada_t e = tabla(i);
        if (n0_cargar(l, e.app, e.arena, e.arena_n) == N0_CARGA_OK) cargadas++;
    }
    return cargadas;
}

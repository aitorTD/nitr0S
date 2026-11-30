// Apps previstas: las que el proyecto VA A TENER y todavía no tiene.
//
// La pantalla de inicio enseña las ocho del diseño. Seis no existen aún, y
// había tres maneras de hacerlo:
//
//   1. Poner ocho iconos y que cinco no hagan nada al pulsarlos. Es una
//      maqueta metida dentro de un sistema que funciona, y la peor de las
//      tres: el aparato pasa a mentir sobre lo que sabe hacer.
//   2. Enseñar solo las que existen. Es honesto y es lo que había, pero
//      entonces el diseño de la pantalla principal no se puede ver hasta que
//      estén las ocho, que es justo cuando ya no hace falta verlo.
//   3. Que cada una sea una app DE VERDAD, registrada como las demás, que al
//      abrirse dice qué va a ser y que todavía no está. Es esta.
//
// No hay concepto nuevo en el lanzador: una app prevista es una app con sus
// mismos ganchos, su mismo presupuesto de reloj y su mismo sitio en la pila.
// Lo único que la distingue es lo que pinta. Y cuando una se escriba de
// verdad, lo que hay que hacer es cambiar su línea en la tabla de registro:
// ni tocar la pantalla de inicio, ni el icono, ni el orden.
//
// Capacidades: NINGUNA. El manifiesto §5 dice que la lista es cerrada y que
// lo que no está no existe; una app que no hace nada no necesita nada, y
// pedir permisos «para luego» es justo cómo se acaba con permisos que nadie
// recuerda por qué están.

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"

typedef struct {
    const char *id;
    const char *nombre;
    const char *sera;  // qué va a ser, en una línea
} prevista_t;

// El texto de cada una. Es lo que se lee al abrirla, así que dice QUÉ VA A
// HACER y no «próximamente»: quien abre esto quiere saber si lo que buscaba
// va a estar aquí, no que alguien tiene intención de trabajar.
static const prevista_t PREVISTAS[] = {
    {"tareas", "Tareas",
     "Los recordatorios con su hora, los mismos que ya se escriben desde la "
     "consola y desde el agente."},
    {"noticias", "Noticias",
     "Los titulares del día, bajados en la sincronización y leídos sin red."},
    {"horario", "Horario",
     "Las clases y las citas de la semana, en una rejilla."},
    {"clima", "Clima",
     "La previsión de varios días para Granada, no solo la de ahora."},
    {"pomodoro", "Pomodoro",
     "Un temporizador de estudio con sus descansos."},
};

static bool mismo(const char *a, const char *b) {
    // Comparación a mano: el núcleo no enlaza con la libc del sistema.
    while (*a && *a == *b) { a++; b++; }
    return *a == '\0' && *b == '\0';
}

static const prevista_t *prevista_de(const char *id) {
    for (unsigned i = 0; i < sizeof(PREVISTAS) / sizeof(PREVISTAS[0]); i++) {
        if (mismo(PREVISTAS[i].id, id)) return &PREVISTAS[i];
    }
    return NULL;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    n0_vista_init(v);
    // El título es el nombre de la app, no «No disponible»: la pantalla sigue
    // siendo la de esa app, y quien llega tiene que reconocer dónde está.
    const prevista_t *pv = prevista_de(c->app_id);
    int16_t p = n0_pantalla(v, pv ? pv->nombre : c->app_id);
    n0_vacio(v, p, pv ? pv->sera : "Una app de nitr0S.", "Todavía no está hecha.");
    int16_t b = n0_barra(v, p);
    // Una sola acción, y la que hay: volver. Ofrecer «Elegir» donde no hay
    // nada que elegir es prometer con la barra lo que la pantalla no tiene.
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// La misma definición para todas, cambiando id y nombre. El cuerpo es idéntico
// a propósito: en cuanto una necesite algo propio, deja de ser prevista y pasa
// a tener su fichero.
#define PREVISTA(simbolo, ident, rotulo)      \
    const n0_app_t simbolo = {                \
        .api_required = 1,                    \
        .id = ident,                          \
        .nombre = rotulo,                     \
        .capacidades = 0,                     \
        .pintar = pintar,                     \
    }

PREVISTA(n0_app_tareas, "tareas", "Tareas");
PREVISTA(n0_app_noticias, "noticias", "Noticias");
PREVISTA(n0_app_horario, "horario", "Horario");
PREVISTA(n0_app_clima, "clima", "Clima");
PREVISTA(n0_app_pomodoro, "pomodoro", "Pomodoro");

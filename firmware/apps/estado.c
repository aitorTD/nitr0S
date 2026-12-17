// App Estado y diagnóstico: lo que queda de Ajustes.
//
// Es la prueba de que las apps son pantallas igual que lo es el sistema: en
// vez de un caso especial tallado en C, es una app con cinco capacidades.
//
// Tiene DOS pantallas: la de estado y el editor de teclas. No son dos apps
// porque el editor no se abre desde el inicio, se abre desde aquí, y porque
// comparte la arena: el borrador del mapa de teclas vive en ella.
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"

// Las filas de la pantalla de estado que hacen algo. Las cuatro primeras son
// información y no llevan a ningún sitio.
#define FILA_INFO_N 4
#define FILA_SINCRONIZAR (FILA_INFO_N + 0)
#define FILA_CALIBRAR (FILA_INFO_N + 1)
#define FILA_TECLAS (FILA_INFO_N + 2)
#define FILAS_ESTADO (FILA_INFO_N + 3)

// LAS FILAS DEL EDITOR, Y POR QUÉ SON LA MITAD QUE ANTES.
//
// La primera versión daba una fila a cada cosa que se puede cambiar: dos por
// tecla (corta y larga) y tres por combinación (las dos teclas y la acción).
// Veinticinco filas, tres páginas. El autor lo probó y dijo las dos cosas que
// estaban mal: «no me entero de cuál es cuál» y «hay muchas opciones».
//
// Son el mismo problema. Con veinticinco filas hay que paginar, y paginando
// no se ve el mapa: se ven trozos. Ahora cada tecla es UNA fila que enseña lo
// que hace al pulsarla y al mantenerla, y cada combinación es UNA fila que
// enseña las dos teclas y lo que hacen. Doce filas, una página, el mapa
// entero a la vez.
//
// Lo segundo —cuál es cuál— no se arregla con rótulos, porque las teclas de
// este aparato no llevan nada escrito y además su posición es una suposición
// (diseno/botones-del-aparato.md). Se arregla dejando que la pulses: eso es la
// primera fila.
#define EDIT_IDENT 0
#define EDIT_TECLA0 1
#define EDIT_COMBO0 (EDIT_TECLA0 + N0_TECLA__MAX)
#define EDIT_FABRICA (EDIT_COMBO0 + N0_COMBOS_MAX)
#define EDIT_FILAS (EDIT_FABRICA + 1)

typedef struct {
    char bateria[32];
    char sync[48];
    char reloj[40];
    char fallo[64];

    bool editando;
    n0_teclas_t borrador;
    int16_t sel;        // fila en la pantalla de estado
    int16_t sel_edit;   // fila en el editor
    int16_t fpp;        // filas por página: se lo dice el núcleo antes de pintar
    char aviso[80];     // por qué no se ha guardado, si no se ha guardado

    // Los rótulos del editor se arman aquí porque el árbol de vista guarda
    // PUNTEROS, no copias: una cadena en la pila del pintado sería un puntero
    // a basura en cuanto la función vuelva.
    char izq[EDIT_FILAS][24];
    char der[EDIT_FILAS][40];

    // Lo que se está esperando que pulses, si se está esperando algo.
    // IDENT = «dime cuál es esta»; COMBO = «dime qué dos teclas son».
    enum { ESCUCHA_NO = 0, ESCUCHA_IDENT, ESCUCHA_COMBO } escuchando;
    int16_t combo_que_escucha;
} estado_t;

static const char *sync_txt(n0_sync_estado_t s) {
    switch (s) {
        case N0_SYNC_NUNCA: return "nunca";
        case N0_SYNC_AL_DIA: return "al día";
        case N0_SYNC_PENDIENTE: return "hay cambios sin subir";
        case N0_SYNC_FALLANDO: return "fallando; se reintenta";
    }
    return "?";
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = (estado_t *)c->estado;
    memset(e, 0, sizeof(*e));

    int pct = 0, mv = 0;
    bool cargando = false;
    if (c->sv->bateria && c->sv->bateria(c, &pct, &mv, &cargando) == N0_OK) {
        snprintf(e->bateria, sizeof(e->bateria), "%d%% (%d mV)%s", pct, mv,
                 cargando ? " cargando" : "");
    } else {
        snprintf(e->bateria, sizeof(e->bateria), "sin lectura");
    }

    n0_sync_estado_t s = N0_SYNC_NUNCA;
    if (c->sv->sync_estado) c->sv->sync_estado(c, &s);
    snprintf(e->sync, sizeof(e->sync), "%s", sync_txt(s));

    n0_reloj_estado_t r = N0_RELOJ_FIABLE;
    if (c->sv->reloj_estado) c->sv->reloj_estado(c, &r);
    snprintf(e->reloj, sizeof(e->reloj), "%s",
             r == N0_RELOJ_FIABLE ? "en hora" : "dudoso desde el último apagón");

    const char *uf = NULL;
    uint32_t rein = 0;
    if (c->sv->diag && c->sv->diag(c, &uf, &rein) == N0_OK) {
        // El molde con (unsigned) no sobra: en xtensa uint32_t es
        // «long unsigned int» y %u pide «unsigned int». En x86 son lo mismo,
        // así que el simulador no podía ver este fallo; el compilador del
        // aparato lo paró al primer intento.
        snprintf(e->fallo, sizeof(e->fallo), "%s (%u reinicios)", uf ? uf : "ninguno",
                 (unsigned)rein);
    } else {
        snprintf(e->fallo, sizeof(e->fallo), "sin registro");
    }

    e->fpp = 8;  // el armazón lo corrige antes de pintar
    n0_teclas_defecto(&e->borrador);
    if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
    return N0_OK;
}

void n0_estado_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado && fpp > 0) ((estado_t *)c->estado)->fpp = fpp;
}

// --- El editor de teclas -----------------------------------------------------

// Girar un valor por su lista. Es una lista CERRADA, así que girar es todo el
// editor: no hay forma mejor de elegir entre quince cosas que quepa en esta
// pantalla.
//
// Gira en los DOS sentidos desde que las dos teclas de abajo a la izquierda
// son «izquierda» y «derecha». Con quince opciones y una sola dirección,
// pasarse de la que buscabas costaba catorce pulsaciones más; con las dos,
// una. ELEGIR sigue girando hacia delante y no se va a ninguna parte: es lo
// que queda si alguien le quita el uso a esas dos teclas desde este mismo
// editor, y quedarse sin poder cambiar un valor dentro del editor de teclas
// sería la peor forma de quedarse fuera.
static uint8_t gira_accion(uint8_t a, int sentido) {
    // N0_ACT__MAX es «sin uso» y cuenta como una opción más, así que la rueda
    // tiene N0_ACT__MAX + 1 posiciones.
    int n = (int)N0_ACT__MAX + 1;
    int v = (a >= N0_ACT__MAX) ? (int)N0_ACT__MAX : (int)a;
    return (uint8_t)(((v + sentido) % n + n) % n);
}

// QUÉ HACE MANTENER UNA TECLA. No se elige: se deduce de lo que hace al
// pulsarla, y esa es la mitad de las opciones que tenía este editor.
//
// La primera versión dejaba configurar las dos por separado, doce filas solo
// para eso, y el autor dijo que había demasiadas. Mirando para qué servían: la
// pulsación larga de una tecla de mover tiene que REPETIR —si no, bajar una
// lista larga es un suplicio—, y la de elegir y volver tiene su acción larga
// propia porque el núcleo la tiene. Fuera de ahí no había ningún caso.
//
// Lo que no puede pasar es que mantener repita algo que no se debe repetir.
// Mantener «sincronizar» encendería la radio cada 600 ms.
static uint8_t larga_de(uint8_t corta) {
    switch (corta) {
        case N0_ACT_ANTERIOR:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            return corta;  // las cuatro direcciones repiten
        case N0_ACT_ELEGIR: return N0_ACT_ELEGIR_LARGO;
        case N0_ACT_ATRAS: return N0_ACT_ATRAS_LARGO;
        default:
            // Ni repite ni tiene larga propia: mantenerla no hace nada. Y como
            // corta != larga, además deja de responder al pulsar y pasa a
            // responder al soltar, que es lo correcto para algo que no se
            // repite.
            return corta >= N0_ACT__MAX ? corta : N0_ACT__MAX;
    }
}

// Lo que se lee en la fila. «(repite)» es información, no decoración: es la
// diferencia entre bajar una lista de veinte y pulsar veinte veces.
static const char *larga_nota(uint8_t corta) {
    uint8_t l = larga_de(corta);
    if (corta >= N0_ACT__MAX) return "";
    if (l == corta) return " (repite)";
    // Que «elegir» y «volver» tengan además una acción larga propia es cosa
    // del núcleo, no se elige aquí y no cambia nada de lo que se ve. Decirlo
    // sería una palabra más por fila para no decidir nada.
    return "";
}

// ELEGIR gira el valor de la fila. Mantener ELEGIR solo sirve en las filas de
// combinación, para pedir las dos teclas; en las demás no hace nada, y no
// hacer nada es mejor que esconder ahí media pantalla de opciones.
static void cambiar(estado_t *e, int16_t fila, bool larga, int sentido) {
    if (fila >= EDIT_TECLA0 && fila < EDIT_COMBO0) {
        if (larga) return;
        int tecla = fila - EDIT_TECLA0;
        e->borrador.corta[tecla] = gira_accion(e->borrador.corta[tecla], sentido);
        e->borrador.larga[tecla] = larga_de(e->borrador.corta[tecla]);
        return;
    }
    if (fila >= EDIT_COMBO0 && fila < EDIT_FABRICA) {
        n0_combo_t *k = &e->borrador.combo[fila - EDIT_COMBO0];
        // La larga NO gira nada: pide las teclas. Girar dos teclas por
        // separado era lo que llenaba la pantalla de filas en la versión de
        // antes, y encima había que adivinar cuál era «Inferior 2».
        if (!larga) k->accion = gira_accion(k->accion, sentido);
        return;
    }
    // Restaurar fábrica no es un valor que gire: izquierda y derecha no hacen
    // nada en esa fila, y hacerla girar en los dos sentidos la convertiría en
    // dos formas distintas de hacer lo mismo sin avisar.
    if (fila == EDIT_FABRICA && !larga && sentido > 0) {
        n0_teclas_defecto(&e->borrador);
        e->aviso[0] = 0;
    }
}

// Cuántas teclas hay en la máscara, y cuál es la primera.
static int cuantas_mascara(uint32_t m) {
    int n = 0;
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (m & (1u << i)) n++;
    return n;
}
static int primera_mascara(uint32_t m, int desde) {
    for (int i = desde; i < N0_TECLA__MAX; i++)
        if (m & (1u << i)) return i;
    return -1;
}

static void armar_filas(estado_t *e) {
    snprintf(e->izq[EDIT_IDENT], sizeof(e->izq[0]), "¿Cuál es cuál?");
    if (e->escuchando == ESCUCHA_IDENT)
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "pulsa una ahora");
    else if (e->der[EDIT_IDENT][0] == 0)
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "pulsa para saberlo");

    for (int t = 0; t < N0_TECLA__MAX; t++) {
        int f = EDIT_TECLA0 + t;
        snprintf(e->izq[f], sizeof(e->izq[0]), "%s", n0_tecla_str((n0_tecla_t)t));
        snprintf(e->der[f], sizeof(e->der[0]), "%s%s",
                 n0_accion_str((n0_accion_t)e->borrador.corta[t]),
                 larga_nota(e->borrador.corta[t]));
    }

    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        const n0_combo_t *k = &e->borrador.combo[i];
        int f = EDIT_COMBO0 + i;
        snprintf(e->izq[f], sizeof(e->izq[0]), "Combinación %d", i + 1);
        if (e->escuchando == ESCUCHA_COMBO && e->combo_que_escucha == i)
            snprintf(e->der[f], sizeof(e->der[0]), "pulsa dos a la vez");
        else if (k->a == k->b)
            // Las dos teclas iguales quieren decir que no hay combinación. Y
            // en vez de decir solo «sin usar», dice CÓMO se usa: es la única
            // cosa del editor que no se hace con ELEGIR a secas, así que la
            // pista tiene que estar justo donde hace falta.
            snprintf(e->der[f], sizeof(e->der[0]), "mantén OK aquí");
        else
            snprintf(e->der[f], sizeof(e->der[0]), "%s+%s · %s",
                     n0_tecla_corta((n0_tecla_t)k->a), n0_tecla_corta((n0_tecla_t)k->b),
                     n0_accion_str((n0_accion_t)k->accion));
    }

    snprintf(e->izq[EDIT_FABRICA], sizeof(e->izq[0]), "Valores de fábrica");
    snprintf(e->der[EDIT_FABRICA], sizeof(e->der[0]), "restaurar");
}

// Llegó la pulsación en crudo que se había pedido. `m` es el mapa de bits de
// teclas; 0 quiere decir que se agotó la espera sin que nadie pulsara.
static void llego_tecla(estado_t *e, uint32_t m) {
    int modo = e->escuchando;
    e->escuchando = ESCUCHA_NO;
    if (m == 0) {
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "pulsa para saberlo");
        return;
    }
    if (modo == ESCUCHA_IDENT) {
        int t = primera_mascara(m, 0);
        if (cuantas_mascara(m) != 1 || t < 0) {
            snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "una sola, no dos");
            return;
        }
        // Y además de decirlo, LLEVA hasta su fila: lo que se quiere después
        // de saber cuál es, es cambiarla.
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "esa es «%s»",
                 n0_tecla_str((n0_tecla_t)t));
        e->sel_edit = (int16_t)(EDIT_TECLA0 + t);
        return;
    }
    if (modo == ESCUCHA_COMBO) {
        int i = e->combo_que_escucha;
        if (i < 0 || i >= N0_COMBOS_MAX) return;
        if (cuantas_mascara(m) != 2) {
            snprintf(e->aviso, sizeof(e->aviso),
                     "Una combinación son DOS teclas a la vez, y llegaron %d.",
                     cuantas_mascara(m));
            return;
        }
        int a = primera_mascara(m, 0);
        int b = primera_mascara(m, a + 1);
        e->borrador.combo[i].a = (uint8_t)a;
        e->borrador.combo[i].b = (uint8_t)b;
        // Una combinación recién hecha sin acción no sirve de nada, así que si
        // no la tenía se le pone una por defecto y ya se gira si no gusta.
        if (e->borrador.combo[i].accion >= N0_ACT__MAX)
            e->borrador.combo[i].accion = N0_ACT_SINCRONIZAR;
        e->aviso[0] = 0;
    }
}

// Guardar, si se puede. Devuelve false y deja el aviso puesto si el mapa
// dejaría el aparato sin forma de manejarse.
static bool guardar(n0_ctx_t *c, estado_t *e) {
    n0_accion_t falta = N0_ACT__MAX;
    if (!n0_teclas_utilizable(&e->borrador, &falta)) {
        snprintf(e->aviso, sizeof(e->aviso),
                 "No se guarda: ninguna tecla hace «%s» y sin eso no se sale de aquí.",
                 n0_accion_str(falta));
        return false;
    }
    if (c->sv->teclas_fijar && c->sv->teclas_fijar(c, &e->borrador) != N0_OK) {
        snprintf(e->aviso, sizeof(e->aviso), "No se pudo guardar el mapa de teclas.");
        return false;
    }
    e->aviso[0] = 0;
    return true;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = (estado_t *)c->estado;

    // La pulsación en crudo que se pidió. Llega una sola vez y solo si se
    // pidió, así que no hace falta comprobar que estábamos esperándola: si no
    // lo estábamos, llego_tecla no hace nada.
    if (ev->tipo == N0_EV_TECLA) {
        llego_tecla(e, ev->arg);
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    // Mientras se espera una pulsación en crudo no llega ninguna acción —el
    // aparato no las emite—, así que esto solo pasa si la espera se agotó por
    // otro lado. Se cancela y la acción sigue su camino.
    if (e->escuchando != ESCUCHA_NO) e->escuchando = ESCUCHA_NO;

    if (e->editando) {
        switch (ev->accion) {
            case N0_ACT_SIGUIENTE:
                e->sel_edit = (int16_t)((e->sel_edit + ev->repeat) % EDIT_FILAS);
                return N0_OK;
            case N0_ACT_ANTERIOR:
                e->sel_edit = (int16_t)((e->sel_edit - ev->repeat % EDIT_FILAS + EDIT_FILAS) %
                                        EDIT_FILAS);
                return N0_OK;
            case N0_ACT_IZQUIERDA:
            case N0_ACT_DERECHA:
                // Cambiar el valor de la fila sin girar la lista entera. La
                // fila de «¿Cuál es cuál?» no tiene valor que cambiar.
                if (e->sel_edit != EDIT_IDENT)
                    cambiar(e, e->sel_edit, false,
                            ev->accion == N0_ACT_DERECHA ? +1 : -1);
                return N0_OK;
            case N0_ACT_ELEGIR:
                if (e->sel_edit == EDIT_IDENT) {
                    if (!c->sv->teclas_escuchar) return N0_OK;
                    e->escuchando = ESCUCHA_IDENT;
                    return c->sv->teclas_escuchar(c);
                }
                cambiar(e, e->sel_edit, false, +1);
                return N0_OK;
            case N0_ACT_ELEGIR_LARGO:
                if (e->sel_edit >= EDIT_COMBO0 && e->sel_edit < EDIT_FABRICA) {
                    if (!c->sv->teclas_escuchar) return N0_OK;
                    e->escuchando = ESCUCHA_COMBO;
                    e->combo_que_escucha = (int16_t)(e->sel_edit - EDIT_COMBO0);
                    return c->sv->teclas_escuchar(c);
                }
                cambiar(e, e->sel_edit, true, +1);
                return N0_OK;
            case N0_ACT_ATRAS:
                // Solo se sale si lo que hay guardaría bien. Si no, se queda
                // aquí con el aviso puesto, que es el único sitio donde se
                // puede arreglar.
                if (guardar(c, e)) e->editando = false;
                return N0_OK;
            case N0_ACT_ATRAS_LARGO:
                // La salida de emergencia: dejarlo como estaba y salir.
                n0_teclas_defecto(&e->borrador);
                if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
                e->aviso[0] = 0;
                e->editando = false;
                return N0_OK;
            default:
                return N0_OK;
        }
    }

    switch (ev->accion) {
        // Lista vertical: derecha baja, izquierda sube. Esta da la vuelta por
        // los dos extremos porque son seis filas en una página y dar la vuelta
        // es más corto que volver sobre tus pasos.
        case N0_ACT_DERECHA:
            e->sel = (int16_t)((e->sel + ev->repeat) % FILAS_ESTADO);
            return N0_OK;
        case N0_ACT_IZQUIERDA:
            e->sel = (int16_t)((e->sel - ev->repeat % FILAS_ESTADO + FILAS_ESTADO) %
                               FILAS_ESTADO);
            return N0_OK;
        case N0_ACT_ELEGIR:
            if (e->sel == FILA_SINCRONIZAR && c->sv->sync_forzar) return c->sv->sync_forzar(c);
            if (e->sel == FILA_CALIBRAR && c->sv->pantalla_calibrar)
                return c->sv->pantalla_calibrar(c);
            if (e->sel == FILA_TECLAS && c->sv->teclas_leer) {
                e->editando = true;
                e->sel_edit = 0;
                e->aviso[0] = 0;
            }
            return N0_OK;
        // Calibrar sigue estando en la pulsación LARGA de OK además de en su
        // fila. La fila es para encontrarlo; el atajo es para quien ya sabe.
        case N0_ACT_ELEGIR_LARGO:
            if (c->sv->pantalla_calibrar) return c->sv->pantalla_calibrar(c);
            return N0_OK;
        default:
            return N0_OK;
    }
}

static n0_err_t pintar_editor(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    (void)c;
    armar_filas(e);
    int16_t p = n0_pantalla(v, "Teclas");
    if (e->aviso[0]) n0_error(v, p, "TEC-01", e->aviso, "Dale a otra fila una acción que falte.");
    // Las doce filas caben en una página, pero la paginación se queda: el
    // número de filas depende de N0_TECLA__MAX y de N0_COMBOS_MAX, y el día
    // que el aparato tenga una tecla más esto no puede empezar a comerse la
    // última en silencio.
    //
    // Se pagina como las demás listas del proyecto: se entregan TODAS las
    // filas con la selección ABSOLUTA y el número de página, y quien recorta
    // es el renderizador. La primera versión recortaba aquí y mandaba la
    // selección relativa, y la segunda página salía en blanco.
    int16_t fpp = e->fpp > 0 ? e->fpp : EDIT_FILAS;
    int16_t pags = (int16_t)((EDIT_FILAS + fpp - 1) / fpp);
    int16_t l = n0_lista(v, p, e->sel_edit, (int16_t)(e->sel_edit / fpp), pags,
                         N0_LISTA_MARCA);
    for (int16_t i = 0; i < EDIT_FILAS; i++)
        n0_fila(v, l, e->izq[i], e->der[i], N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    // El editor de teclas es lo ÚNICO con un eje horizontal de verdad: cada
    // fila lleva un valor que se recorre hacia delante y hacia atrás. Por eso
    // aquí izquierda y derecha cambian el valor, como en cualquier cosa
    // horizontal, y cambiar de fila lo hacen las laterales. En una lista
    // normal es al revés, porque allí no hay eje horizontal que respetar.
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Antes");
    n0_accion(v, b, N0_ACT_DERECHA, "Después");
    n0_accion(v, b, N0_ACT_ELEGIR, "Cambiar");
    n0_accion(v, b, N0_ACT_ATRAS, "Guardar");
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = (estado_t *)c->estado;
    if (e->editando) return pintar_editor(c, v, e);

    int16_t p = n0_pantalla(v, "Estado");
    int16_t l = n0_lista(v, p, e->sel, 0, 1, N0_LISTA_ABRE);
    n0_fila(v, l, "Batería", e->bateria, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronización", e->sync, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Reloj", e->reloj, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Último fallo", e->fallo, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronizar ahora", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Calibrar pantalla", NULL, N0_MARCA_NINGUNA);
    // La fila solo aparece si el aparato sabe de teclas. En el navegador no
    // hay teclas que mapear y enseñar la fila sería prometer algo que no pasa.
    if (c->sv->teclas_leer)
        n0_fila(v, l, "Teclas y combinaciones", NULL, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Pág. -");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Pág. +");
    n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

const n0_app_t n0_app_estado = {
    .api_required = 1,
    .id = "estado",
    // «Ajustes» y no «Estado»: es la baldosa que el diseño pone ahí, y lo que
    // esta app enseña —batería, sincronización, reloj y último fallo— es
    // exactamente lo que se busca al abrir los ajustes de un aparato. El id
    // sigue siendo «estado», porque el id es del sistema y el nombre es de la
    // pantalla; cambiar el id obligaría a tocar el guion y las capturas por
    // una palabra.
    .nombre = "Ajustes",
    .capacidades = N0_CAP_POWER_READ | N0_CAP_SYNC_STATUS | N0_CAP_SYNC_FORCE |
                   N0_CAP_DIAG | N0_CAP_TIME_STATUS | N0_CAP_DEVICE_CONTROL,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = NULL,
    .pintar = pintar,
};

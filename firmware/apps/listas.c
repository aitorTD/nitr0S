// App Listas: compra y recordatorios unidos, con varias listas con nombre
// (decisión 8 del brief).
//
// Capacidades que necesita: store y sync_status. Nada más. Que la app más
// usada necesite dos es la señal de que la lista cerrada está bien
// dimensionada.
#include "registro.h"
#include "completar.h"
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/teclado.h"

#define DS_ITEMS 1001u
#define MAX_VISIBLES 24
#define MAX_TEXTO 48

typedef struct {
    int16_t sel;
    int16_t pagina;
    int16_t fpp;  // filas por página, se lo dice el núcleo
    int16_t n;
    n0_id_t ids[MAX_VISIBLES];
    // Copia propia: el almacén reutiliza su buffer en cada llamada.
    char textos[MAX_VISIBLES][MAX_TEXTO];
    uint8_t marcas[MAX_VISIBLES];
    // Escribir. `editando` dice si el teclado está abierto, y `corrigiendo`
    // si lo que se escribe reemplaza a una fila que ya existe en vez de
    // crear una nueva. La id se guarda al abrir porque la lista puede
    // reordenarse por debajo mientras se escribe.
    bool editando;
    bool corrigiendo;
    n0_id_t editada;
    n0_entrada_t ed;
    // Lo hecho y lo que queda: ver completar.h. `otros` es cuántas filas hay
    // en la OTRA lista, que es lo único que hace falta para decirlo en la
    // barra sin tener que leerlas.
    n0_completar_t comp;
    int16_t otros;
    // Para la etiqueta de sección: cuánto queda y cuánto hay, contando TODO el
    // conjunto y no solo las filas que caben en ids[].
    int16_t quedan, total;
    char contador[28];
} estado_t;

// Tope VISIBLE de un artículo. Bajo a propósito: el teclado del aparato es el
// apaño del súper —añadir una cosa corta que falta, arreglar una palabra mal
// escrita—, no el sitio donde se escribe de verdad. Y el tope se ENSEÑA,
// porque un tope invisible es una pared en la oscuridad.
#define TOPE_ARTICULO 24

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    void *it = NULL;
    n0_err_t r = c->sv->lista_abrir(c, DS_ITEMS, &it);
    if (r != N0_OK) return r;
    e->n = 0;
    e->otros = 0;
    e->quedan = 0;
    e->total = 0;
    for (;;) {
        const char *t = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        // NULL en el secundario: un artículo de la compra no tiene segunda
        // línea, y pedirla para no usarla sería trabajo por nada.
        if (c->sv->lista_siguiente(c, it, &t, NULL, &id, &m) != N0_OK) break;
        // Se recorre TODO y se filtra, en vez de parar a las 24: las filas
        // que no salen en esta pantalla salen en la otra, y hay que contarlas
        // para poder decir cuántas hay allí.
        e->total++;
        if (m != N0_MARCA_HECHO) e->quedan++;
        if (!n0_completar_visible(&e->comp, id, m)) {
            e->otros++;
            continue;
        }
        if (e->n >= MAX_VISIBLES) continue;
        e->ids[e->n] = id;
        snprintf(e->textos[e->n], MAX_TEXTO, "%s", t ? t : "");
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
    e->fpp = 8;  // el shell se lo corrige antes de pintar
    return releer(c);
}

// Abrir el teclado. Con `corregir` empieza con el texto de la fila elegida
// puesto, que es la otra mitad del alcance: arreglar una palabra mal escrita.
static void abrir_teclado(estado_t *e, bool corregir) {
    e->editando = true;
    e->corrigiendo = corregir && e->n > 0;
    if (e->corrigiendo) {
        e->editada = e->ids[e->sel];
        n0_entrada_init(&e->ed, "Corregir", e->textos[e->sel], TOPE_ARTICULO, true);
    } else {
        n0_entrada_init(&e->ed, "Artículo nuevo", NULL, TOPE_ARTICULO, true);
    }
}

static n0_err_t cerrar_teclado(n0_ctx_t *c) {
    estado_t *e = est(c);
    n0_err_t r = N0_OK;
    if (e->ed.estado == N0_ENTRADA_HECHA && e->ed.n > 0) {
        if (e->corrigiendo)
            r = c->sv->texto_fijar ? c->sv->texto_fijar(c, DS_ITEMS, e->editada, e->ed.texto)
                                   : N0_ERR_ESTADO;
        else
            r = c->sv->crear ? c->sv->crear(c, DS_ITEMS, e->ed.texto, NULL) : N0_ERR_ESTADO;
    }
    e->editando = false;
    if (r != N0_OK) return r;
    return releer(c);
}

// Mientras el teclado está abierto, atrás es borrar y mantener atrás es
// guardar. Ver retiene_atras en app.h: sin esto las dos cerraban la app y
// tiraban lo escrito, aunque la barra de la pantalla dijera otra cosa.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    if (e->editando) return true;  // atrás borra, mantener atrás guarda
    // Mantener atrás lleva a Completados y vuelve de allí, así que la app se
    // la queda siempre. La corta NO: es la salida, y la salida no se toca
    // salvo en Completados, donde significa volver a la lista.
    // Solo la larga, que es la que alterna entre pendientes y completados. La
    // corta NUNCA: es la salida, y la salida no se toca.
    return a == N0_ACT_ATRAS_LARGO;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) return releer(c);
    // Se acabó el margen de arrepentimiento: lo marcado deja de salir aquí.
    if (ev->tipo == N0_EV_PLAZO) {
        n0_completar_plazo(&e->comp);
        return releer(c);
    }

    // Con el teclado abierto se lo queda todo él. No es un modo escondido:
    // la pantalla enseña la rejilla, así que se ve que lo está.
    if (e->editando) {
        if (!n0_entrada_evento(&e->ed, ev)) return N0_OK;
        if (e->ed.estado != N0_ENTRADA_ESCRIBIENDO) return cerrar_teclado(c);
        return N0_OK;
    }
    if (ev->tipo == N0_EV_FILA) {
        // La fila que llega es la VISIBLE; la absoluta depende de la página.
        int16_t abs = (int16_t)(e->pagina * e->fpp + (int16_t)ev->arg);
        if (abs < e->n) e->sel = abs;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    // Mantener atrás ALTERNA entre las dos listas, y atrás a secas sale de la
    // app esté en la que esté. No es una pantalla dentro de otra: son dos
    // caras de la misma lista, y la salida es la misma desde las dos.
    //
    // Que atrás no signifique «vuelve a la otra lista» no es un descuido: es
    // lo que hace cierto que atrás SIEMPRE saque de aquí, que es el
    // invariante del brief y lo que comprueba
    // test_nadie_se_queda_con_atras_para_siempre. Una pantalla que se queda
    // con atrás para volver a otra suya es exactamente el laberinto que ese
    // invariante prohíbe.
    if (ev->accion == N0_ACT_ATRAS_LARGO) {
        e->comp.mirando_hechos = !e->comp.mirando_hechos;
        e->sel = 0;
        e->pagina = 0;
        return releer(c);
    }

    // Mantener «elegir» añade, y se atiende ANTES del corte por lista vacía:
    // añadir el primer artículo es justo lo que hace falta cuando no hay
    // ninguno, y antes esa pantalla no dejaba hacer nada.
    if (ev->accion == N0_ACT_ELEGIR_LARGO) {
        abrir_teclado(e, false);
        return N0_OK;
    }
    // Corregir la fila elegida. Hoy no la produce ninguna tecla de fábrica
    // —no queda ninguna libre en una lista—, así que es para quien se la
    // ponga en una combinación desde Ajustes. Está escrita porque el trabajo
    // era el mismo y dejarla fuera obligaba a volver a entrar aquí.
    if (ev->accion == N0_ACT_1 && e->n > 0) {
        abrir_teclado(e, true);
        return N0_OK;
    }
    if (e->n == 0) return N0_OK;

    // repeat > 1: cinco pulsaciones rápidas son un salto de cinco filas y UN
    // repintado. Nunca se descartan.
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (ev->accion) {
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            e->sel = n0_mover_sel(e->sel, e->n, e->fpp, ev->accion, paso);
            break;
        case N0_ACT_ELEGIR: {
            // EL CURSOR SIGUE A LA FILA, y hace falta porque esta pulsación
            // puede quitar otra de en medio: solo hay UN margen, así que
            // marcar algo manda definitivamente a Completados lo que estuviera
            // en el margen anterior y todo lo de debajo sube un puesto. Sin
            // esto el cursor se quedaba en su número y acababa encima de otra
            // cosa, que es la peor forma de perder una pulsación: la siguiente
            // marca lo que no era.
            n0_id_t objetivo = e->ids[e->sel];
            n0_err_t r = n0_completar_elegir(c, &e->comp, DS_ITEMS, objetivo);
            if (r != N0_OK) return r;
            r = releer(c);
            if (r != N0_OK) return r;
            for (int16_t i = 0; i < e->n; i++)
                if (n0_completar_misma(e->ids[i], objetivo)) {
                    e->sel = i;
                    break;
                }
            if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
            return N0_OK;
        }
        default:
            break;
    }
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
    return N0_OK;
}

// La barra del teclado. Cada etiqueta cae encima de su tecla sola, porque el
// renderizador las coloca por el mapa: izquierda, derecha, escribir, borrar.
static void barra_teclado(n0_vista_t *v, int16_t p) {
    int16_t b = n0_barra(v, p);
    // Izquierda y derecha las hacen las dos LATERALES, así que no salen en la
    // barra: la barra son los cuatro de abajo. No se pierden por no estar,
    // son las dos únicas teclas de ese canto.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Escribir");
    // Mantener escribe la cara larga de la celda, que desde que no hay tildes
    // es siempre la mayúscula.
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Mayúscula");
    n0_accion(v, b, N0_ACT_ATRAS, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Guardar");
}

// «■ ARTÍCULOS                [PENDIENTES: 6/7]». Lo que está en su margen de
// cinco segundos ya cuenta como hecho: el número dice lo que hay guardado.
static void encabezar(n0_vista_t *v, int16_t l, estado_t *e) {
    if (e->comp.mirando_hechos)
        snprintf(e->contador, sizeof(e->contador), "HECHOS: %d/%d", e->total - e->quedan, e->total);
    else
        snprintf(e->contador, sizeof(e->contador), "PENDIENTES: %d/%d", e->quedan, e->total);
    n0_lista_rotulo(v, l, "Artículos");
    n0_lista_contador(v, l, e->contador);
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    const char *titulo = e->comp.mirando_hechos ? "Completados" : "Lista de la compra";
    int16_t p = n0_pantalla(v, e->editando ? e->ed.etiqueta : titulo);

    if (e->editando) {
        // La lista sigue debajo mientras se escribe: ver lo que ya hay es lo
        // que evita apuntar dos veces la misma cosa. Si no cabe, el
        // renderizador se queda con el teclado, que es lo que no se puede
        // usar a medias.
        if (e->n > 0) {
            int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
            int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
            encabezar(v, l, e);
            for (int16_t i = 0; i < e->n; i++)
                n0_fila(v, l, e->textos[i], NULL, (n0_marca_t)e->marcas[i]);
        }
        n0_entrada_vista(v, p, &e->ed);
        barra_teclado(v, p);
        return N0_OK;
    }

    if (e->n == 0) {
        // Estado vacío DISEÑADO: dice qué falta y qué hacer. Sin el "qué
        // hacer" el núcleo rechaza el árbol, así que no es opcional.
        int16_t b0;
        if (e->comp.mirando_hechos) {
            n0_vacio(v, p, "Sin completados",
                     "Lo que marques aparecerá aquí.");
            b0 = n0_barra(v, p);
            n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
            return N0_OK;
        }
        n0_vacio(v, p,
                 "Lista vacía", "Mantén OK para añadir.");
        b0 = n0_barra(v, p);
        // La barra del estado vacío declara lo de mantener: es la única
        // acción que hay aquí y tiene que verse, no solo leerse en la frase.
        n0_accion(v, b0, N0_ACT_ELEGIR_LARGO, "Añadir");
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        if (e->otros > 0) n0_accion(v, b0, N0_ACT_ATRAS_LARGO, "Hechos");
        return N0_OK;
    }

    int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
    encabezar(v, l, e);
    for (int16_t i = 0; i < e->n; i++)
        n0_fila(v, l, e->textos[i], NULL, (n0_marca_t)e->marcas[i]);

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
    if (e->comp.mirando_hechos) {
        // Aquí no se añade: lo que entra en Completados entra por haberse
        // marcado, no por escribirse. Y mantener atrás vuelve, igual que
        // trajo.
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Volver");
        return N0_OK;
    }
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Añadir");
    // «Hechos» y no «Completados» porque la barra son cuatro huecos en 480 px
    // y la palabra larga sale cortada, que es peor que una corta: una etiqueta
    // a medias no dice qué hace el botón. La pantalla a la que lleva sí se
    // llama Completados, que es donde hay sitio para decirlo entero.
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Hechos");
    return N0_OK;
}

static n0_err_t parar(n0_ctx_t *c) {
    (void)c;
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "La lista de la compra",
    .texto = "Apunta lo que falta desde aquí o desde el panel y márcalo en la tienda. Lo comprado se "
             "guarda en Completados.",
    .novedades = "Lo que marcas aparece en el panel al momento.",
    .version = "0.9.15",
    .datos = "Panel web y aparato",
};

const n0_app_t n0_app_listas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "listas",
    // «Compra» y no «Listas»: es como la llama el diseño de la pantalla
    // principal, y el rótulo de la baldosa es lo que el usuario lee. El id
    // sigue siendo «listas», que es lo que usan los datos y la consola: el
    // nombre es de la pantalla, el id es del sistema, y mezclarlos obliga a
    // migrar datos cada vez que se cambia una palabra.
    .nombre = "Compra",
    .capacidades = N0_CAP_STORE | N0_CAP_SYNC_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = parar,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};

// El shell le dice cuántas filas caben, porque eso depende de la maqueta y la
// maqueta no es cosa de la app.
void n0_listas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado) est(c)->fpp = fpp;
}

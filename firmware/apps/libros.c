// libros — leer los libros que haya en la tarjeta.
//
// Dos pantallas: la ESTANTERÍA, que es la lista de libros con su portada, su
// título y por dónde vas, y la LECTURA, que es el texto paginado.
//
// LO QUE ESTA APP NO SABE: que hay una tarjeta. No abre ficheros, no sabe qué
// formato tienen y no sabe dónde están. Pide «el libro número 3» y «un trozo
// de texto desde el byte 40 000», y quien tenga tarjeta delante se lo da. En
// el navegador no hay servicio de libros y la app lo dice en vez de fingir una
// estantería vacía, que parecería que te has quedado sin libros.
//
// LA MARCA DE LECTURA SE GUARDA EN BYTES, no en páginas. Las páginas dependen
// del tamaño de letra y del alto de la pantalla, así que una marca en páginas
// se movería sola el día que se cambie la fuente. En bytes, el sitio es el
// sitio.
//
// Y SE PAGINA HACIA DELANTE, nunca hacia atrás sobre el fichero entero. Un
// libro son cientos de KB y el montón libre del aparato unas decenas: lo que
// cabe en memoria es una página y un poco más. Por eso «página anterior» no
// resta bytes a ojo —eso partiría palabras y haría que ir y volver no cayera
// en el mismo sitio—, sino que se guarda dónde empezaba cada una de las
// páginas por las que has pasado.

#include <stdint.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"

#define LIBROS_MAX 16
// Cuánto texto se tiene en memoria de una vez. Una página de 480×800 con la
// fuente del cuerpo son unos 30 renglones de unos 40 caracteres: 1200 bytes
// largos. Con 3 KB sobra para una página y el principio de la siguiente, que
// es lo que hace falta para cortar por un espacio y no por mitad de palabra.
#define TROZO 3072
// Cuántos comienzos de página se recuerdan hacia atrás. Veinte páginas son
// bastante más de lo que nadie retrocede de un tirón, y cuando se acaban se
// vuelve al principio del libro, que es el único sitio que siempre se sabe.
#define ATRAS_MAX 20

typedef struct {
    n0_libro_t libros[LIBROS_MAX];
    int n;
    int16_t sel;
    int16_t pagina;   // de la estantería
    int16_t fpp;      // libros por página de la estantería
    bool leyendo;
    int abierto;      // índice en `libros`
    // Se ha pedido convertir el libro `abierto` y todavía no está. No es un
    // error: es el rato que tarda un .epub en volverse texto la primera vez.
    bool preparando;

    char texto[TROZO + 1];
    uint32_t texto_desde;  // byte del libro en el que empieza `texto`
    uint32_t texto_n;
    uint32_t fin_pagina;   // byte del libro donde acaba la página pintada

    uint32_t comienzos[ATRAS_MAX];
    int n_comienzos;

    // Las portadas de los libros que se están viendo. Es lo más caro de la
    // app con diferencia, y por eso son solo las de una página de estantería:
    // cargar las dieciséis costaría 13 KB para enseñar cuatro.
    uint8_t portadas[4][N0_PORTADA_BYTES];
    bool portada_hay[4];
    int16_t portadas_de_pagina;  // de qué página son las que hay cargadas

    // La maqueta y el hueco del cuerpo, que los pone el lanzador. La app no
    // los deduce: no sabe de qué tamaño es la pantalla ni con qué fuente se
    // pinta, y adivinarlo es justo lo que haría que la página medida y la
    // pintada no fueran la misma.
    const n0_maqueta_t *maqueta;
    int16_t caja_w, caja_h;
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static int16_t pct_de(const n0_libro_t *b) {
    if (b->bytes == 0) return 0;
    uint32_t p = (uint64_t)b->leido * 100 / b->bytes;
    return (int16_t)(p > 100 ? 100 : p);
}

static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->n = 0;
    e->portadas_de_pagina = -1;
    if (!c->sv->libros_n || !c->sv->libros_info) return N0_OK;
    int n = 0;
    n0_err_t r = c->sv->libros_n(c, &n);
    if (r != N0_OK) return r;
    if (n > LIBROS_MAX) n = LIBROS_MAX;
    for (int i = 0; i < n; i++) {
        if (c->sv->libros_info(c, i, &e->libros[e->n]) == N0_OK) e->n++;
    }
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
    return N0_OK;
}

// Carga las portadas de la página de estantería que se está viendo. Se hace al
// pintar y no al abrir porque depende de la página, y cambiar de página es
// justo cuando hay que cambiarlas.
static void portadas_de(n0_ctx_t *c, estado_t *e) {
    if (e->portadas_de_pagina == e->pagina) return;
    e->portadas_de_pagina = e->pagina;
    int16_t fpp = e->fpp > 0 ? e->fpp : 4;
    if (fpp > 4) fpp = 4;
    for (int k = 0; k < 4; k++) e->portada_hay[k] = false;
    if (!c->sv->libros_portada) return;
    for (int16_t k = 0; k < fpp; k++) {
        int i = e->pagina * fpp + k;
        if (i >= e->n) break;
        if (!e->libros[i].portada) continue;
        e->portada_hay[k] = c->sv->libros_portada(c, e->libros[i].id, e->portadas[k],
                                                  N0_PORTADA_ANCHO, N0_PORTADA_ALTO) == N0_OK;
    }
}

// Trae a memoria el trozo que empieza en `desde`.
static n0_err_t traer(n0_ctx_t *c, uint32_t desde) {
    estado_t *e = est(c);
    if (!c->sv->libros_texto) return N0_ERR_SIN_CAP;
    uint32_t puestos = 0;
    n0_err_t r = c->sv->libros_texto(c, e->libros[e->abierto].id, desde, e->texto, TROZO,
                                     &puestos);
    if (r != N0_OK) return r;
    e->texto[puestos] = 0;
    e->texto_desde = desde;
    e->texto_n = puestos;
    return N0_OK;
}

// ABRIR UN LIBRO QUE A LO MEJOR NO ESTÁ LISTO.
//
// Un .epub de la tarjeta no se puede leer a trozos: hay que convertirlo entero
// a texto la primera vez, y eso tarda segundos —3,3 s para un libro de 208 KB
// en quince capítulos—. Un manejador de evento tiene 50 ms, así que la app no
// puede hacerlo ni esperarlo: lo PIDE, y quien tiene el bucle lo hace fuera del
// plazo y vuelve a entregar este mismo evento. A la segunda, `traer` funciona.
//
// Se mira el fallo de `traer` y no el `bytes` del libro a propósito: `bytes` es
// una copia que la app hizo al arrancar y no se entera de que la conversión ha
// terminado, mientras que `traer` pregunta por el fichero de verdad.
static n0_err_t abrir_libro(n0_ctx_t *c, int i) {
    estado_t *e = est(c);
    e->abierto = i;
    e->n_comienzos = 0;
    n0_err_t r = traer(c, e->libros[i].leido);
    if (r == N0_ERR_ESTADO && c->sv->libros_preparar) {
        e->preparando = true;
        e->leyendo = false;
        return c->sv->libros_preparar(c, e->libros[i].id);
    }
    e->preparando = false;
    e->leyendo = (r == N0_OK);
    return r;
}

static void cerrar_libro(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (c->sv->libros_marcar)
        c->sv->libros_marcar(c, e->libros[e->abierto].id, e->libros[e->abierto].leido);
    e->leyendo = false;
    e->preparando = false;
    e->portadas_de_pagina = -1;  // el porcentaje cambió: hay que repintar
}

static void apuntar_comienzo(estado_t *e, uint32_t donde) {
    if (e->n_comienzos < ATRAS_MAX) {
        e->comienzos[e->n_comienzos++] = donde;
        return;
    }
    // Lleno: se tira el más viejo. Retroceder más allá de eso lleva al
    // principio del libro, que es feo pero no es mentira.
    memmove(e->comienzos, e->comienzos + 1, sizeof(e->comienzos[0]) * (ATRAS_MAX - 1));
    e->comienzos[ATRAS_MAX - 1] = donde;
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;  // no hay nada que conservar entre arranques: los libros los
                 // tiene la tarjeta y la marca de lectura también
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = est(c);
    memset(e, 0, sizeof(*e));
    e->fpp = 4;
    e->portadas_de_pagina = -1;
    return releer(c);
}

static n0_err_t parar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (e->leyendo) cerrar_libro(c);
    return N0_OK;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_FILA) {
        if (!e->leyendo && (int)ev->arg < e->n) e->sel = (int16_t)ev->arg;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);

    if (e->leyendo) {
        switch (ev->accion) {
            // PASAR PÁGINA. Adelante se avanza hasta donde acabó la página
            // pintada, que lo sabe el renderizador y nos lo dejó en
            // `fin_pagina`; atrás se vuelve al comienzo apuntado.
            case N0_ACT_DERECHA:
            case N0_ACT_SIGUIENTE: {
                n0_libro_t *b = &e->libros[e->abierto];
                if (e->fin_pagina >= b->bytes) return N0_OK;  // última página
                apuntar_comienzo(e, b->leido);
                b->leido = e->fin_pagina;
                if (b->leido < e->texto_desde || b->leido >= e->texto_desde + e->texto_n ||
                    e->texto_desde + e->texto_n - b->leido < TROZO / 2)
                    return traer(c, b->leido);
                return N0_OK;
            }
            case N0_ACT_IZQUIERDA:
            case N0_ACT_ANTERIOR: {
                n0_libro_t *b = &e->libros[e->abierto];
                uint32_t destino = 0;
                if (e->n_comienzos > 0) destino = e->comienzos[--e->n_comienzos];
                b->leido = destino;
                return traer(c, destino);
            }
            case N0_ACT_ATRAS:
            case N0_ACT_ATRAS_LARGO:
                cerrar_libro(c);
                return N0_OK;
            default:
                (void)paso;
                return N0_OK;
        }
    }

    switch (ev->accion) {
        case N0_ACT_DERECHA:
            e->sel = (int16_t)(e->sel + paso);
            if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
            break;
        case N0_ACT_IZQUIERDA:
            e->sel = (int16_t)(e->sel - paso);
            if (e->sel < 0) e->sel = 0;
            break;
        case N0_ACT_SIGUIENTE:
            e->sel = (int16_t)(e->sel + e->fpp * paso);
            if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
            break;
        case N0_ACT_ANTERIOR:
            e->sel = (int16_t)(e->sel - e->fpp * paso);
            if (e->sel < 0) e->sel = 0;
            break;
        case N0_ACT_ELEGIR:
            if (e->n > 0) return abrir_libro(c, e->sel);
            break;
        default:
            break;
    }
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);

    // PREPARANDO. Es la pantalla que se ve mientras un .epub se convierte a
    // texto, y existe para que ese rato no parezca que el aparato se ha
    // colgado: dice qué está pasando, cuánto dura y que es solo la primera vez.
    if (e->preparando) {
        n0_libro_t *b = &e->libros[e->abierto];
        int16_t p = n0_pantalla(v, b->titulo);
        n0_vacio(v, p, "Preparando el libro...",
                 "Un .epub se convierte a texto la primera vez que se abre. "
                 "Tarda unos segundos y solo pasa una vez.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    if (e->leyendo) {
        n0_libro_t *b = &e->libros[e->abierto];
        int16_t p = n0_pantalla(v, b->titulo);
        // El texto empieza donde va la marca, dentro del trozo que hay en
        // memoria. Si la marca se salió del trozo, se enseña el trozo entero:
        // es un caso que no debería darse, y enseñar algo es mejor que una
        // pantalla en blanco.
        uint32_t off = (b->leido >= e->texto_desde && b->leido < e->texto_desde + e->texto_n)
                           ? b->leido - e->texto_desde
                           : 0;
        // DÓNDE ACABA ESTA PÁGINA. Se mide con la misma función que luego la
        // pinta, así que el pase de página cae exactamente donde se dejó de
        // leer. Sin maqueta todavía —el primer pintado— se deja el final del
        // trozo, que como mucho pasa una página de más una vez.
        uint32_t cabe = e->maqueta ? n0_texto_cabe_en(e->maqueta, e->caja_w, e->caja_h,
                                                      e->texto + off)
                                   : e->texto_n - off;
        e->fin_pagina = e->texto_desde + off + cabe;
        if (e->fin_pagina > b->bytes) e->fin_pagina = b->bytes;

        int16_t pct = pct_de(b);
        n0_texto(v, p, e->texto + off, pct, 100);
        int16_t bar = n0_barra(v, p);
        // Las cuatro del pulgar son las que salen en la barra; las del canto
        // hacen lo mismo pero no caben ahí, y pasar página es lo único que se
        // hace leyendo, así que va en los dos ejes.
        n0_accion(v, bar, N0_ACT_IZQUIERDA, "Anterior");
        n0_accion(v, bar, N0_ACT_DERECHA, "Siguiente");
        n0_accion(v, bar, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, bar, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
        n0_accion(v, bar, N0_ACT_ATRAS, "Cerrar");
        return N0_OK;
    }

    int16_t p = n0_pantalla(v, "Libros");

    if (!c->sv->libros_n) {
        // El servicio no existe: esto no es un aparato con tarjeta. Decirlo es
        // distinto de decir «no tienes libros», y la diferencia importa:
        // copiar libros a una tarjeta que no se va a leer es perder la tarde.
        n0_vacio(v, p, "Aquí no hay tarjeta.",
                 "Los libros se leen en el aparato, no en el navegador.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->n == 0) {
        n0_vacio(v, p, "No hay libros en la tarjeta.",
                 "Copia ficheros .txt a /nitr0s/libros y vuelve a entrar.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    portadas_de(c, e);
    int16_t paginas = (int16_t)((e->n + e->fpp - 1) / e->fpp);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, paginas, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Biblioteca");
    for (int i = 0; i < e->n; i++) {
        int k = i - e->pagina * e->fpp;
        const uint8_t *port = (k >= 0 && k < 4 && e->portada_hay[k]) ? e->portadas[k] : NULL;
        n0_libro(v, l, e->libros[i].titulo, NULL, pct_de(&e->libros[i]), port);
    }
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Leer");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// Cuántos libros caben en una pantalla de estantería. Lo fija el lanzador al
// arrancar, igual que las filas por página de las listas.
void n0_libros_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    estado_t *e = est(c);
    e->maqueta = m;
    e->caja_w = ancho;
    e->caja_h = alto;
    // Cuántos libros caben en la estantería sale del mismo hueco. El tope de
    // cuatro no es de diseño: es que solo hay sitio reservado para cuatro
    // portadas, y una quinta se pintaría sin ella.
    int16_t fpp = (int16_t)((alto - (m ? m->alto_rotulo : 0)) / N0_LIBRO_ALTO);
    if (fpp < 1) fpp = 1;
    if (fpp > N0_LIBROS_POR_PAGINA) fpp = N0_LIBROS_POR_PAGINA;
    e->fpp = fpp;
    e->portadas_de_pagina = -1;
}

const n0_app_t n0_app_libros = {
    .api_required = 1,
    .id = "libros",
    .nombre = "Libros",
    // NINGUNA capacidad del registro: un libro no es una entidad, no se
    // sincroniza y no se funde. Lo único que esta app guarda es por dónde vas,
    // y eso va a la tarjeta al lado del libro, no al registro.
    .capacidades = 0,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = parar,
    .pintar = pintar,
};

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
#include "../nucleo/lectura.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"

#define LIBROS_MAX 16
// Cuánto texto se tiene en memoria de una vez. Con la letra pequeña una página
// llena no llega a 1,5 KB, así que en 3 KB cabe una y el principio de la
// siguiente, que es lo que hace falta para no cortar una palabra por la mitad.
#define TROZO 3072
// De esos, cuántos se leen por delante de la página actual para retroceder. Tiene
// que ser más que una página y dejar sitio para volver a llegar a la actual.
#define HACIA_ATRAS 2400
// Cuántos comienzos de página se recuerdan hacia atrás. Veinte páginas son
// bastante más de lo que nadie retrocede de un tirón, y cuando se acaban la
// página anterior se calcula leyendo hacia atrás.
#define ATRAS_MAX 20

typedef struct {
    n0_libro_t libros[LIBROS_MAX];
    int n;
    int16_t sel;
    int16_t pagina;   // de la estantería
    int16_t fpp;      // libros por página de la estantería
    bool leyendo;
    bool menu;        // el menú del lector, encima de la página
    int letra;        // tamaño, 0..N0_LETRAS-1
    int abierto;      // índice en `libros`
    // Se ha pedido convertir el libro `abierto` y todavía no está. No es un
    // error: es el rato que tarda un .epub en volverse texto la primera vez.
    bool preparando;

    char texto[TROZO + 1];
    uint32_t texto_desde;  // byte del libro en el que empieza `texto`
    uint32_t texto_n;
    // De dónde es la medida de abajo: posición más uno y letra. 0 = de nada.
    uint32_t medida_de;
    int medida_letra;
    uint32_t fin_pagina;   // byte del libro donde acaba la página pintada

    uint32_t comienzos[ATRAS_MAX];
    int n_comienzos;

    // Las portadas de los libros que se están viendo. Es lo más caro de la
    // app con diferencia, y por eso son solo las de una página de estantería:
    // cargar las dieciséis costaría 45 KB para enseñar tres.
    uint8_t portadas[N0_LIBROS_POR_PAGINA][N0_PORTADA_BYTES];
    bool portada_hay[N0_LIBROS_POR_PAGINA];
    int16_t portadas_de_pagina;  // de qué página son las que hay cargadas

    // El lienzo entero, que lo pone el lanzador: una página de libro va a pantalla
    // completa. La app no lo deduce, no sabe de qué tamaño es la pantalla.
    int16_t lienzo_w, lienzo_h;
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

// Lo que se guarda es dónde EMPIEZA la página, así que un libro acabado se queda a
// una página del final. Con menos de esto por delante se da por terminado.
#define CASI_NADA 700

static int16_t pct_de(const n0_libro_t *b) {
    if (b->bytes == 0 || b->leido == 0) return 0;
    if (b->bytes > 4 * CASI_NADA && b->leido + CASI_NADA >= b->bytes) return 100;
    uint32_t p = (uint32_t)((uint64_t)b->leido * 100 / b->bytes);
    // Empezado es empezado, aunque sea la segunda página.
    return (int16_t)(p > 99 ? 99 : p < 1 ? 1 : p);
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

// Carga las portadas de la página de estantería que se está viendo.
static void portadas_de(n0_ctx_t *c, estado_t *e) {
    if (e->portadas_de_pagina == e->pagina) return;
    e->portadas_de_pagina = e->pagina;
    int16_t fpp = e->fpp > 0 ? e->fpp : N0_LIBROS_POR_PAGINA;
    if (fpp > N0_LIBROS_POR_PAGINA) fpp = N0_LIBROS_POR_PAGINA;
    for (int k = 0; k < N0_LIBROS_POR_PAGINA; k++) e->portada_hay[k] = false;
    if (!c->sv->libros_portada) return;
    for (int16_t k = 0; k < fpp; k++) {
        int i = e->pagina * fpp + k;
        if (i >= e->n) break;
        if (!e->libros[i].portada) continue;
        // Si todavía no está sacada, la plataforma la apunta y avisa cuando la
        // tenga. Mientras tanto se pinta la tapa con el título.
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

static uint32_t medir(const estado_t *e, uint32_t off) {
    return n0_lectura_pagina(NULL, e->letra, e->lienzo_w, e->lienzo_h, e->texto + off);
}

static uint32_t desplazamiento(const estado_t *e) {
    // Si la marca se salió del trozo que hay en memoria se enseña el trozo entero:
    // no debería darse, y enseñar algo es mejor que una pantalla en blanco.
    uint32_t p = e->libros[e->abierto].leido;
    return p >= e->texto_desde && p < e->texto_desde + e->texto_n ? p - e->texto_desde : 0;
}

// TODO LO QUE TARDA, ANTES DE PINTAR: las portadas de esta página o dónde acaba la
// del libro. Pintar tiene 10 ms de plazo y un evento 50. Con esto en `pintar` la
// app se cerraba sola con un APP-04 nada más abrirse (22-12-2026). `pintar` lo
// llama también, por si acaso, y entonces no cuesta nada: ya está hecho.
static void dejar_listo(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (!e || e->preparando) return;
    if (!e->leyendo) {
        portadas_de(c, e);
        return;
    }
    const n0_libro_t *b = &e->libros[e->abierto];
    if (e->medida_de == b->leido + 1 && e->medida_letra == e->letra) return;
    uint32_t off = desplazamiento(e);
    // Se mide con la misma función que luego la pinta, así que el pase de página
    // cae exactamente donde se dejó de leer.
    e->fin_pagina = e->texto_desde + off + medir(e, off);
    if (e->fin_pagina > b->bytes) e->fin_pagina = b->bytes;
    e->medida_de = b->leido + 1;
    e->medida_letra = e->letra;
}

static void marcar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (c->sv->libros_marcar)
        c->sv->libros_marcar(c, e->libros[e->abierto].id, e->libros[e->abierto].leido);
}

// ¿Hay bastante texto por delante de `donde` para una página entera?
static bool alcanza(const estado_t *e, uint32_t donde) {
    if (donde < e->texto_desde || donde >= e->texto_desde + e->texto_n) return false;
    return e->texto_desde + e->texto_n - donde >= TROZO / 2 ||
           e->texto_desde + e->texto_n >= e->libros[e->abierto].bytes;
}

// LA PÁGINA ANTERIOR SIN HABER PASADO POR ELLA: al reabrir un libro a medias, o
// después de cambiar la letra, no hay comienzos apuntados. Antes eso mandaba al
// principio del libro. Ahora se lee un trozo de detrás y se compone hacia delante
// desde un párrafo hasta llegar aquí: la última página que empieza antes es la
// anterior. Puede repetir algún renglón de esta; saltárselo, nunca.
static n0_err_t pagina_anterior(n0_ctx_t *c, uint32_t *destino) {
    estado_t *e = est(c);
    const uint32_t meta = e->libros[e->abierto].leido;
    const uint32_t desde = meta > HACIA_ATRAS ? meta - HACIA_ATRAS : 0;
    n0_err_t r = traer(c, desde);
    if (r != N0_OK) return r;
    const uint32_t hasta = meta - desde;
    uint32_t p = 0;
    if (desde > 0) {
        // Se ha caído en cualquier sitio, quizá en mitad de una letra. El primer
        // sitio bueno es el siguiente párrafo; si no hay, la siguiente palabra.
        while (p < hasta && e->texto[p] != '\n') p++;
        if (p >= hasta)
            for (p = 0; p < hasta && e->texto[p] != ' ';) p++;
        if (p >= hasta) p = 0;
    }
    for (;;) {
        uint32_t cabe = medir(e, p);
        if (cabe == 0 || p + cabe >= hasta) break;
        p += cabe;
    }
    *destino = desde + p;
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
    e->medida_de = 0;
    e->menu = false;
    n0_err_t r = traer(c, e->libros[i].leido);
    if (r == N0_ERR_ESTADO && c->sv->libros_preparar) {
        e->preparando = true;
        e->leyendo = false;
        return c->sv->libros_preparar(c, e->libros[i].id);
    }
    e->preparando = false;
    e->leyendo = (r == N0_OK);
    // La ficha es una copia del arranque, y convertir el libro la ha cambiado:
    // ahora se sabe cuánto mide. Con la vieja, de cero bytes, la primera página
    // parecía la última y no se podía pasar.
    if (r == N0_OK && c->sv->libros_info) {
        n0_libro_t b;
        if (c->sv->libros_info(c, i, &b) == N0_OK && strcmp(b.id, e->libros[i].id) == 0) {
            bool movida = b.leido != e->libros[i].leido;
            e->libros[i] = b;
            if (movida) return traer(c, b.leido);
        }
    }
    return r;
}

static void cerrar_libro(n0_ctx_t *c) {
    estado_t *e = est(c);
    marcar(c);
    e->leyendo = false;
    e->menu = false;
    e->preparando = false;
    e->portadas_de_pagina = -1;  // el porcentaje cambió: hay que repintar
}

static void apuntar_comienzo(estado_t *e, uint32_t donde) {
    if (e->n_comienzos < ATRAS_MAX) {
        e->comienzos[e->n_comienzos++] = donde;
        return;
    }
    // Lleno: se tira el más viejo.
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
    e->fpp = N0_LIBROS_POR_PAGINA;
    e->letra = N0_LETRA_DEFECTO;
    if (c->sv->libros_letra && c->sv->libros_letra(c, &e->letra, false) != N0_OK)
        e->letra = N0_LETRA_DEFECTO;
    if (e->letra < 0 || e->letra >= N0_LETRAS) e->letra = N0_LETRA_DEFECTO;
    e->portadas_de_pagina = -1;
    n0_err_t r = releer(c);
    if (r == N0_OK) dejar_listo(c);
    return r;
}

static n0_err_t parar(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (e->leyendo) cerrar_libro(c);
    return N0_OK;
}

static n0_err_t atender(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_FILA) {
        if (!e->leyendo && (int)ev->arg < e->n) e->sel = (int16_t)ev->arg;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);

    if (e->preparando) {
        // Aquí solo se puede volver. Elegir otra vez es la reentrega del evento
        // con el libro ya convertido.
        if (ev->accion == N0_ACT_ATRAS) e->preparando = false;
        else if (ev->accion == N0_ACT_ELEGIR) return abrir_libro(c, e->abierto);
        return N0_OK;
    }

    if (e->leyendo && e->menu) {
        int letra = e->letra;
        switch (ev->accion) {
            case N0_ACT_DERECHA:
            case N0_ACT_SIGUIENTE: letra++; break;
            case N0_ACT_IZQUIERDA:
            case N0_ACT_ANTERIOR: letra--; break;
            case N0_ACT_ELEGIR:
            case N0_ACT_ATRAS: e->menu = false; return N0_OK;
            default: return N0_OK;
        }
        if (letra < 0 || letra >= N0_LETRAS || letra == e->letra) return N0_OK;
        // La página sigue empezando en el mismo sitio; lo que cambia es dónde
        // acaba. Los comienzos apuntados eran de la otra letra.
        e->letra = letra;
        e->n_comienzos = 0;
        if (c->sv->libros_letra) c->sv->libros_letra(c, &letra, true);
        return N0_OK;
    }

    if (e->leyendo) {
        n0_libro_t *b = &e->libros[e->abierto];
        switch (ev->accion) {
            // PASAR PÁGINA. Adelante se avanza hasta donde acabó la página
            // pintada; atrás se vuelve al comienzo apuntado, o se calcula.
            case N0_ACT_DERECHA:
            case N0_ACT_SIGUIENTE:
                if (e->fin_pagina >= b->bytes || e->fin_pagina <= b->leido) return N0_OK;
                apuntar_comienzo(e, b->leido);
                b->leido = e->fin_pagina;
                marcar(c);
                return alcanza(e, b->leido) ? N0_OK : traer(c, b->leido);
            case N0_ACT_IZQUIERDA:
            case N0_ACT_ANTERIOR: {
                if (b->leido == 0) return N0_OK;
                uint32_t destino = 0;
                if (e->n_comienzos > 0) {
                    destino = e->comienzos[--e->n_comienzos];
                } else {
                    n0_err_t r = pagina_anterior(c, &destino);
                    if (r != N0_OK) return r;
                }
                b->leido = destino;
                marcar(c);
                return alcanza(e, destino) ? N0_OK : traer(c, destino);
            }
            case N0_ACT_ELEGIR:
                e->menu = true;
                return N0_OK;
            case N0_ACT_ATRAS:
            case N0_ACT_ATRAS_LARGO:
                cerrar_libro(c);
                return N0_OK;
            default:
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
        n0_vacio(v, p, "Preparando el libro…",
                 "Solo la primera vez.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    if (e->leyendo) {
        n0_libro_t *b = &e->libros[e->abierto];
        int16_t p = n0_pantalla(v, b->titulo);
        dejar_listo(c);
        const uint32_t off = desplazamiento(e);

        // En la última página se dice 100, que es lo que has leído al acabarla.
        int16_t pct = e->fin_pagina >= b->bytes
                          ? 100
                          : (int16_t)((uint64_t)b->leido * 100 / b->bytes);
        n0_lectura(v, p, e->texto + off, b->titulo, pct, (int16_t)e->letra, e->menu);
        int16_t bar = n0_barra(v, p);
        if (e->menu) {
            n0_accion(v, bar, N0_ACT_IZQUIERDA, "Letra menor");
            n0_accion(v, bar, N0_ACT_DERECHA, "Letra mayor");
            n0_accion(v, bar, N0_ACT_ANTERIOR, "Menor");
            n0_accion(v, bar, N0_ACT_SIGUIENTE, "Mayor");
            n0_accion(v, bar, N0_ACT_ELEGIR, "Listo");
            n0_accion(v, bar, N0_ACT_ATRAS, "Atrás");
            return N0_OK;
        }
        // Declaradas aunque leyendo no se pinten: son el contrato con la consola
        // web y con el validador.
        n0_accion(v, bar, N0_ACT_IZQUIERDA, "Anterior");
        n0_accion(v, bar, N0_ACT_DERECHA, "Siguiente");
        n0_accion(v, bar, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, bar, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
        n0_accion(v, bar, N0_ACT_ELEGIR, "Letra");
        n0_accion(v, bar, N0_ACT_ATRAS, "Cerrar");
        return N0_OK;
    }

    int16_t p = n0_pantalla(v, "Libros");

    if (!c->sv->libros_n) {
        // El servicio no existe: esto no es un aparato con tarjeta. Decirlo es
        // distinto de decir «no tienes libros», y la diferencia importa:
        // copiar libros a una tarjeta que no se va a leer es perder la tarde.
        n0_vacio(v, p, "Sin tarjeta",
                 "Los libros se leen en el aparato.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->n == 0) {
        n0_vacio(v, p, "Sin libros",
                 "Copia archivos .epub en la carpeta Pushed Books de la tarjeta.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    dejar_listo(c);
    int16_t paginas = (int16_t)((e->n + e->fpp - 1) / e->fpp);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, paginas, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Biblioteca");
    for (int i = 0; i < e->n; i++) {
        int k = i - e->pagina * e->fpp;
        const uint8_t *port = (k >= 0 && k < N0_LIBROS_POR_PAGINA && e->portada_hay[k]) ? e->portadas[k] : NULL;
        n0_libro(v, l, e->libros[i].titulo, e->libros[i].autor, pct_de(&e->libros[i]), port);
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

// Cuántos libros caben en la estantería y de qué tamaño es la página de lectura.
// Lo fija el lanzador al arrancar y antes de cada pintado, igual que las filas por
// página de las listas.
void n0_libros_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    estado_t *e = est(c);
    int16_t cuerpo = 0;
    n0_caja_cuerpo(m, ancho, alto, NULL, &cuerpo);
    e->lienzo_w = ancho;
    e->lienzo_h = alto;
    // El tope no es de diseño: es que solo hay sitio reservado para esas portadas,
    // y una más se pintaría sin ella.
    int16_t fpp = (int16_t)((cuerpo - m->alto_rotulo) / N0_LIBRO_ALTO);
    if (fpp < 1) fpp = 1;
    if (fpp > N0_LIBROS_POR_PAGINA) fpp = N0_LIBROS_POR_PAGINA;
    if (fpp == e->fpp) return;
    e->fpp = fpp;
    e->pagina = (int16_t)(e->sel / fpp);
    e->portadas_de_pagina = -1;
}

// ATRÁS, LEYENDO, VUELVE A LA ESTANTERÍA y no a la pantalla de inicio. Mantenerlo
// sí va al inicio, como en todas partes.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t accion) {
    estado_t *e = est(c);
    return accion == N0_ACT_ATRAS && e && (e->leyendo || e->preparando);
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    n0_err_t r = atender(c, ev);
    if (r == N0_OK) dejar_listo(c);
    return r;
}

// La plataforma ha sacado una portada, o ha averiguado un título.
static n0_err_t cambiar_datos(n0_ctx_t *c, uint32_t dataset) {
    (void)dataset;
    estado_t *e = est(c);
    if (e->leyendo || e->preparando) return N0_OK;
    n0_err_t r = releer(c);
    if (r == N0_OK) dejar_listo(c);
    return r;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_LECTURA,
    .subtitulo = "Los libros de tu tarjeta",
    .texto = "Lee los EPUB y TXT de la tarjeta SD, con sus portadas y cuatro tamaños de letra. Se abre "
             "por donde lo dejaste.",
    .novedades = "La barra de lo leído cambia con el tema que elijas.",
    .version = "0.9.12",
    .datos = "Tarjeta SD",
};

const n0_app_t n0_app_libros = {
    .ficha = &FICHA,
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
    .al_cambiar_datos = cambiar_datos,
    .retiene_atras = retiene_atras,
    .al_parar = parar,
    .pintar = pintar,
};

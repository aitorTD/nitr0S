#include "render.h"
#include "iconos.h"
#include "teclado.h"

#include <stdio.h>
#include <string.h>

// El mapa que manda: el de la maqueta, o el de fábrica si no lo trae.
static const n0_teclas_t *mapa(const n0_maqueta_t *m) {
    static n0_teclas_t fabrica;
    static int hecho;
    if (m->teclas) return m->teclas;
    if (!hecho) { n0_teclas_defecto(&fabrica); hecho = 1; }
    return &fabrica;
}

int16_t n0_hueco_barra(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones) {
    (void)n_acciones;
    return (int16_t)((ancho_lienzo - 2 * m->margen_x) / N0_BARRA_HUECOS);
}

int n0_etiqueta_cabe(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones,
                     const char *etiqueta) {
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : m->f_cuerpo;
    int16_t hueco = n0_hueco_barra(m, ancho_lienzo, n_acciones);
    return n0_texto_ancho(fb, etiqueta ? etiqueta : "") <= hueco - 6;
}

// El alto que la barra ocupa DE VERDAD en esta maqueta. Todo el reparto
// vertical pasa por aquí, para que esconder la barra no deje un hueco muerto
// ni haya que repetir la condición en cinco sitios.
static int16_t alto_barra(const n0_maqueta_t *m) {
    return m->sin_barra ? 0 : m->alto_barra;
}

int16_t n0_cuerpo_y(const n0_maqueta_t *m) {
    int16_t y_cab = m->barra_arriba ? (int16_t)(m->margen_y + alto_barra(m)) : m->margen_y;
    return (int16_t)(y_cab + m->alto_cabecera);
}

void n0_caja_cuerpo(const n0_maqueta_t *m, int16_t ancho_lienzo, int16_t alto_lienzo,
                    int16_t *ancho, int16_t *alto) {
    if (ancho) *ancho = (int16_t)(ancho_lienzo - 2 * m->margen_x);
    if (alto)
        *alto = (int16_t)(alto_lienzo - m->alto_cabecera - alto_barra(m) - 2 * m->margen_y);
}

int16_t n0_filas_por_pagina(const n0_maqueta_t *m, int16_t alto_lienzo) {
    int16_t util = (int16_t)(alto_lienzo - m->alto_cabecera - alto_barra(m) - 2 * m->margen_y);
    if (util <= 0 || m->alto_fila <= 0) return 0;
    return (int16_t)(util / m->alto_fila);
}

static const char *marca_txt(n0_marca_t m) {
    switch (m) {
        case N0_MARCA_HECHO: return "hecho";
        case N0_MARCA_PENDIENTE: return "pendiente";
        case N0_MARCA_VENCIDO: return "vencido";
        case N0_MARCA_SIN_ENTREGAR: return "sin entregar";
        default: return "";
    }
}

// --- EL ACUSE DE LA SELECCIÓN, EN UN SOLO SITIO ------------------------------
//
// Estaba repetido en tres sitios —la lista, la estantería y las opciones de
// una pregunta— y los tres hacían n0_invertir de la fila entera. Juntarlo no
// es orden por el orden: es que la decisión de CÓMO se acusa una selección
// tiene un coste físico y hay que poder cambiarla en un sitio.
//
// EL COSTE. El cristal está montado girado: una COLUMNA del lienzo es una
// PUERTA del panel, y el barrido recorre puertas. Lo que cuesta un refresco
// escala con el ANCHO de lo que cambia, no con su alto. Invertir una fila
// entera cambia las 480 columnas, así que mover el cursor UNA FILA obligaba a
// refrescar la pantalla entera: 607 ms medidos, en cada pulsación. Y de ahí
// venía lo de que el aparato pareciera que no te oye y luego se moviera dos
// veces: el segundo botón entraba en la cola mientras el primero barría.
//
// Una cuña de 10 px en el borde izquierdo cambia DOS columnas de byte. El
// mismo movimiento pasa a ser una ventana de 16 px.
//
// Y es, además, lo que pedía el brief desde el principio (§12.1): «el acuse de
// una pulsación cabe en la región más pequeña posible». La barra invertida se
// había colado por ser la más barata de PINTAR, que en tinta electrónica no es
// lo mismo que la más barata de MOSTRAR.
//
// La barra invertida se queda para las maquetas de pantalla normal, donde
// refrescar no cuesta nada y una fila en negativo se lee mejor.
//
// LA CUÑA VA EN EL MARGEN, NO DENTRO DE LA FILA, y esto se aprendió pintándolo:
// metida dentro, hay que correr a la derecha la marca de estado, la portada de
// un libro y la letra de una opción para que no queden debajo, y la «x» de
// «comprado» acababa pegada a la primera letra del texto. Fuera, en los 14 px
// de margen que ya existen y donde no hay nada, no desplaza absolutamente
// nada: el resto de la pantalla se pinta igual que antes.
//
// Y de paso cae en las columnas de byte 0 y 1, que son las que menos cuestan
// de describir como ventana.
static void acuse_seleccion(n0_lienzo_t *l, const n0_maqueta_t *m, n0_rect_t fila) {
    if (m->sel_invertida) {
        n0_invertir(l, fila);
        return;
    }
    int16_t x = (int16_t)((m->margen_x - N0_ANCHO_CUNA) / 2);
    if (x < 1) x = 1;
    n0_rect_lleno(l, (n0_rect_t){x, fila.y, N0_ANCHO_CUNA, fila.h}, N0_TINTA);
}

// La cabecera lleva el indicador de página a la derecha. Va AQUÍ y no al pie
// del cuerpo porque allí se solapaba con la última fila: se pagina, así que
// decir en qué página estás es obligatorio, y lo obligatorio necesita sitio
// propio. Dónde exactamente es decisión visual; que no pise nada, no.
static void cabecera(n0_lienzo_t *l, const n0_maqueta_t *m, const char *titulo,
                     int16_t y0, int16_t pagina, int16_t paginas) {
    int16_t base = (int16_t)(y0 + m->f_titulo->ascenso);
    int16_t reservado = 0;
    if (paginas > 1) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%d/%d", pagina + 1, paginas);
        int16_t w = n0_texto_ancho(m->f_cuerpo, buf);
        n0_texto_pintar(l, m->f_cuerpo, (int16_t)(l->ancho - m->margen_x - w), base, buf, N0_TINTA);
        reservado = (int16_t)(w + 16);
    }
    n0_texto_pintar_ancho(l, m->f_titulo, m->margen_x, base, titulo,
                          (int16_t)(l->ancho - 2 * m->margen_x - reservado), N0_TINTA);
    if (m->regla_cabecera) {
        n0_hlinea(l, m->margen_x, (int16_t)(y0 + m->alto_cabecera - 2),
                  (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);
    }
}

// Busca la etiqueta que la pantalla ha declarado para una acción, o NULL si
// no la declara. La barra pregunta por ACCIÓN y no recorre los nodos al
// revés, porque lo que la barra tiene que contestar es «qué hace ESTE botón»,
// y eso empieza por el botón.
static const char *etiqueta_de(const n0_vista_t *v, int16_t barra, uint8_t accion) {
    for (int16_t i = v->nodos[barra].hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].accion == accion) return v->nodos[i].a ? v->nodos[i].a : "";
    return NULL;
}

static void etiqueta_en(n0_lienzo_t *l, const n0_fuente_t *f, int16_t cx, int16_t ancho,
                        int16_t base, const char *et) {
    int16_t w = n0_texto_ancho(f, et);
    // Centrada dentro de su hueco. Si no cabe se recorta con elipsis en vez
    // de invadir al vecino, que sería invadir el botón de al lado.
    if (w > ancho - 6)
        n0_texto_pintar_ancho(l, f, (int16_t)(cx + 3), base, et, (int16_t)(ancho - 6), N0_TINTA);
    else
        n0_texto_pintar(l, f, (int16_t)(cx + (ancho - w) / 2), base, et, N0_TINTA);
}

static void barra_acciones(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                           int16_t barra, int16_t y0) {
    if (barra < 0) return;
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : m->f_cuerpo;

    int16_t ancho = (int16_t)((l->ancho - 2 * m->margen_x) / N0_BARRA_HUECOS);
    if (m->regla_cabecera) n0_hlinea(l, m->margen_x, y0, (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);

    const n0_teclas_t *t = mapa(m);
    // ¿Hay alguna segunda línea? Si la hay, TODAS las primeras líneas se
    // alinean con ella. Centrar las de una línea y subir las de dos dejaba
    // la barra a dos alturas, y una barra a dos alturas se lee como dos
    // cosas distintas cuando es una sola.
    bool hay_larga = false;
    for (int16_t k = 0; k < N0_BARRA_HUECOS; k++) {
        int16_t tk = (int16_t)(N0_TECLA_INF_1 + k);
        if (t->larga[tk] != t->corta[tk] && etiqueta_de(v, barra, t->larga[tk]) &&
            etiqueta_de(v, barra, t->corta[tk]))
            hay_larga = true;
    }
    int16_t alto_lin = fb->alto_linea;
    int16_t base_1 = hay_larga
                         ? (int16_t)(y0 + (m->alto_barra - 2 * alto_lin) / 2 + fb->ascenso)
                         : (int16_t)(y0 + (m->alto_barra + fb->ascenso) / 2);

    for (int16_t k = 0; k < N0_BARRA_HUECOS; k++) {
        int16_t tecla = (int16_t)(N0_TECLA_INF_1 + k);
        const char *corta = etiqueta_de(v, barra, t->corta[tecla]);
        // Y LO QUE HACE MANTENERLA, en una segunda línea. Mantener un botón
        // era hasta ahora invisible: estaba en la documentación y en ningún
        // sitio del aparato, que es justo lo que no sirve. Solo sale si la
        // pantalla lo declara y si no es lo mismo que la pulsación corta
        // —las teclas de mover repiten, y «·Abajo» debajo de «Abajo» sería
        // ruido—.
        const char *larga = NULL;
        if (t->larga[tecla] != t->corta[tecla])
            larga = etiqueta_de(v, barra, t->larga[tecla]);

        int16_t cx = (int16_t)(m->margen_x + k * ancho);
        if (corta) etiqueta_en(l, fb, cx, ancho, base_1, corta);
        if (larga) {
            // El punto delante es lo que distingue «mantener» de «pulsar»
            // sin gastar una palabra: cabe en un hueco de diez caracteres y
            // se lee igual de lejos.
            char buf[32];
            snprintf(buf, sizeof(buf), "·%s", larga);
            etiqueta_en(l, fb, cx, ancho, corta ? (int16_t)(base_1 + alto_lin) : base_1, buf);
        }
    }
}

// --- Texto corrido: una página de libro --------------------------------------
//
// Parte por ESPACIOS y por saltos de línea, nunca por mitad de palabra, y se
// para cuando se acaba el alto. Es la misma función que pinta y que mide: si
// fueran dos, una página se pintaría hasta un sitio y el pase de página
// saltaría a otro, y el libro se iría descuadrando renglón a renglón sin que
// nadie supiera por qué.
//
// Con `l` nulo no pinta, solo mide. Devuelve el byte de `txt` por el que se
// quedó, que es por donde empieza la página siguiente.
// `alto_usado`, opcional: cuántos píxeles ocupó de verdad lo que se pintó.
// Hace falta para colocar lo que va DEBAJO de un párrafo de alto variable —el
// enunciado de una pregunta y sus opciones—, y se devuelve en vez de
// calcularse fuera porque el reparto de renglones lo decide esta función: una
// cuenta de líneas hecha aparte sería la misma lógica escrita dos veces, y de
// las dos la de fuera es la que se queda atrás.
static uint32_t parrafo(n0_lienzo_t *l, const n0_fuente_t *f, const char *txt, int16_t x,
                        int16_t y0, int16_t ancho, int16_t alto, int16_t *alto_usado) {
    if (alto_usado) *alto_usado = 0;
    if (!txt || !f) return 0;
    const int16_t INTERLINEA = 4;
    int16_t salto = (int16_t)(f->alto_linea + INTERLINEA);
    uint32_t i = 0;
    int16_t y = y0;

    while (txt[i] && y + f->alto_linea <= y0 + alto) {
        // Un salto de línea del fichero se respeta: es del autor, no del
        // ancho de la pantalla. Dos seguidos son un párrafo y dejan hueco.
        if (txt[i] == '\n') {
            i++;
            y = (int16_t)(y + salto);
            continue;
        }
        if (txt[i] == '\r') { i++; continue; }

        // Cuánto cabe en este renglón. Se avanza palabra a palabra y se
        // recuerda el último corte bueno; así nunca se parte una palabra.
        uint32_t fin = i, corte = 0;
        while (txt[fin] && txt[fin] != '\n') {
            uint32_t sig = fin;
            while (txt[sig] && txt[sig] != ' ' && txt[sig] != '\n') sig++;
            if (n0_texto_ancho_n(f, txt + i, (int)(sig - i)) > ancho) break;
            corte = sig;
            while (txt[sig] == ' ') sig++;
            if (sig == fin) break;
            fin = sig;
        }
        // Una palabra sola más ancha que el renglón: se corta a lo bruto, o el
        // libro se queda clavado en ella para siempre.
        if (corte == i) {
            corte = i;
            while (txt[corte] && n0_texto_ancho_n(f, txt + i, (int)(corte + 1 - i)) <= ancho)
                corte++;
            if (corte == i) corte = i + 1;
        }
        if (l)
            n0_texto_pintar_n(l, f, x, (int16_t)(y + f->ascenso), txt + i, (int)(corte - i),
                              N0_TINTA);
        i = corte;
        while (txt[i] == ' ') i++;
        if (txt[i] == '\n') i++;
        y = (int16_t)(y + salto);
        if (alto_usado) *alto_usado = (int16_t)(y - y0);
    }
    return i;
}

uint32_t n0_texto_cabe_en(const n0_maqueta_t *m, int16_t ancho, int16_t alto, const char *txt) {
    if (!m) return 0;
    return parrafo(NULL, m->f_cuerpo, txt, 0, 0, ancho, alto, NULL);
}

// LA ESTANTERÍA: una lista cuyas filas son libros.
//
// Es una lista de verdad —lleva su selección, su página y su cuenta— y por eso
// entra por el mismo nodo que las demás; lo único que cambia es que cada fila
// es alta y lleva portada. Hacerlo así es lo que le da gratis la paginación,
// el cursor y la barra de acciones, que ya funcionan.
#define LIB_ALTO (N0_PORTADA_ALTO + 16)

static void estanteria(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                       int16_t nodo, int16_t y0, int16_t alto) {
    const n0_nodo_t *ln = &v->nodos[nodo];
    int16_t fpp = (int16_t)(alto / LIB_ALTO);
    if (fpp < 1) fpp = 1;
    int16_t y = y0, idx = 0, pintadas = 0;

    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        if (ln->pagina > 0 && idx < ln->pagina * fpp) continue;
        if (pintadas >= fpp || y + LIB_ALTO > y0 + alto) break;
        const n0_nodo_t *b = &v->nodos[i];
        n0_rect_t fila = {m->margen_x, y, (int16_t)(l->ancho - 2 * m->margen_x), LIB_ALTO};

        // La portada, con su marco. El marco va SIEMPRE, con portada y sin
        // ella: es lo que dice dónde acaba el libro, y sin él una portada
        // clara se derrama sobre el fondo.
        n0_rect_t tapa = {(int16_t)(fila.x + 4), (int16_t)(y + 8), N0_PORTADA_ANCHO,
                          N0_PORTADA_ALTO};
        n0_rect_borde(l, tapa, N0_TINTA);
        if (b->sel >= 0 && b->sel < v->n_imagenes && v->imagenes[b->sel]) {
            const uint8_t *bits = v->imagenes[b->sel];
            const int16_t paso = (N0_PORTADA_ANCHO + 7) / 8;
            for (int16_t py = 0; py < N0_PORTADA_ALTO; py++)
                for (int16_t px = 0; px < N0_PORTADA_ANCHO; px++)
                    if (bits[py * paso + px / 8] & (0x80 >> (px % 8)))
                        n0_punto(l, (int16_t)(tapa.x + px), (int16_t)(tapa.y + py), N0_TINTA);
        } else {
            // SIN PORTADA SE PINTA UN LOMO, no un hueco. Dos rayas paralelas
            // al borde izquierdo: se lee como la pasta de un libro de verdad y
            // dice «este libro no trae portada», no «aquí falta algo».
            n0_vlinea(l, (int16_t)(tapa.x + 8), (int16_t)(tapa.y + 6),
                      (int16_t)(N0_PORTADA_ALTO - 12), N0_TINTA);
            n0_vlinea(l, (int16_t)(tapa.x + 11), (int16_t)(tapa.y + 6),
                      (int16_t)(N0_PORTADA_ALTO - 12), N0_TINTA);
        }

        int16_t tx = (int16_t)(tapa.x + N0_PORTADA_ANCHO + 14);
        int16_t tw = (int16_t)(fila.x + fila.w - tx - 8);
        int16_t ty = (int16_t)(tapa.y + m->f_cuerpo->ascenso + 4);
        n0_texto_pintar_ancho(l, m->f_cuerpo, tx, ty, b->a ? b->a : "", tw, N0_TINTA);
        const n0_fuente_t *fp = m->f_valor ? m->f_valor : m->f_cuerpo;
        if (b->b && b->b[0]) {
            ty = (int16_t)(ty + m->f_cuerpo->alto_linea + 2);
            n0_texto_pintar_ancho(l, fp, tx, ty, b->b, tw, N0_TINTA);
        }

        // POR DÓNDE VAS: una barra y el número. La barra sola no sirve —a
        // medio libro, media barra y media barra se parecen demasiado— y el
        // número solo tampoco: lo que se mira de reojo es la barra.
        int16_t by = (int16_t)(tapa.y + N0_PORTADA_ALTO - 14);
        char pct[8];
        snprintf(pct, sizeof(pct), "%d%%", b->pagina);
        int16_t pw = n0_texto_ancho(fp, pct);
        n0_texto_pintar(l, fp, (int16_t)(fila.x + fila.w - 8 - pw),
                        (int16_t)(by + fp->ascenso), pct, N0_TINTA);
        n0_rect_t barra = {tx, (int16_t)(by + 3), (int16_t)(tw - pw - 10), 10};
        if (barra.w > 10) {
            n0_rect_borde(l, barra, N0_TINTA);
            int16_t lleno = (int16_t)((barra.w - 4) * b->pagina / 100);
            if (lleno > 0)
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(barra.x + 2), (int16_t)(barra.y + 2),
                                             lleno, 6},
                              N0_TINTA);
        }

        if (idx == ln->sel) acuse_seleccion(l, m, fila);
        y = (int16_t)(y + LIB_ALTO);
        pintadas++;
    }
}

// El encabezado de un bloque: cuadradito, nombre y contador a la derecha. Lo
// usan el tablero de inicio y las listas de las apps, y está declarado aquí
// arriba porque la lista se pinta antes de que lo defina.
static int16_t rotulo(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                      int16_t w, const char *titulo, const char *contador);

static void lista(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                  int16_t nodo, int16_t y0, int16_t alto) {
    const n0_nodo_t *ln = &v->nodos[nodo];
    // Una lista de libros se pinta como estantería. Se mira el primer hijo y
    // no una bandera del nodo: el tipo de los hijos ES el dato, y una bandera
    // que contradiga a los hijos sería una tercera cosa que mantener.
    if (ln->hijo >= 0 && v->nodos[ln->hijo].tipo == N0_NODO_LIBRO) {
        estanteria(l, v, m, nodo, y0, alto);
        return;
    }
    // EL RÓTULO DE LA LISTA, EL MISMO QUE EL DE LA PANTALLA DE INICIO.
    //
    // Las apps llevaban declarándolo desde que se arregló lo de «Artículos»
    // escrito a mano en el armazón, pero el aparato lo IGNORABA: lo pintaba
    // solo el móvil. El resultado es que la pantalla principal encabeza sus
    // bloques con un cuadradito y una palabra en versalitas —«APLICACIONES»,
    // «RECORDATORIOS»— y las pantallas de las apps no encabezaban nada, así
    // que el aparato tenía dos estilos y no uno.
    //
    // Se pinta con el MISMO `rotulo()` que el tablero, no con uno parecido:
    // dos funciones que dibujan lo mismo se separan al primer retoque.
    //
    // Cuesta una línea pequeña y su regla, y esa altura se le quita al cuerpo
    // ANTES de contar filas. Lo que no se hace es quitársela al número de
    // filas por página que el núcleo le dijo a la app: ese número lo calcula
    // n0_filas_por_pagina() con la maqueta, y si aquí cupiera una fila menos
    // que allí, la última de cada página desaparecería sin que la app lo
    // supiera. Por eso el rótulo solo se pinta cuando sobra sitio para él.
    int16_t fpp = n0_filas_por_pagina(m, l->alto);
    int16_t y = y0;
    if (ln->a && ln->a[0]) {
        const n0_fuente_t *fp = m->f_valor ? m->f_valor : m->f_cuerpo;
        int16_t coste = (int16_t)(fp->alto_linea + 8);
        if (alto - coste >= fpp * m->alto_fila) {
            int16_t w = (int16_t)(l->ancho - 2 * m->margen_x);
            int16_t yr = rotulo(l, fp, m->margen_x, y, w, ln->a, ln->b);
            n0_hlinea(l, m->margen_x, (int16_t)(yr + 3), w, N0_TINTA);
            y = (int16_t)(yr + 8);
            // Se mueven LOS DOS: el final del hueco es y0 + alto, así que
            // bajar el principio sin bajar y0 lo acortaría por los dos lados y
            // la última fila se caería fuera sin motivo.
            y0 = y;
            alto = (int16_t)(alto - coste);
        }
    }
    int16_t idx = 0;
    int16_t pintadas = 0;

    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        if (ln->pagina > 0 && idx < ln->pagina * fpp) continue;
        if (pintadas >= fpp || y + m->alto_fila > y0 + alto) break;
        const n0_nodo_t *f = &v->nodos[i];

        n0_rect_t fila = {m->margen_x, y, (int16_t)(l->ancho - 2 * m->margen_x), m->alto_fila};
        int sel = (idx == ln->sel);

        int16_t tx = (int16_t)(m->margen_x + m->sangria_marca);
        int16_t base = (int16_t)(y + (m->alto_fila + m->f_cuerpo->ascenso) / 2 - 2);

        // La marca de estado va donde siempre: la cuña de selección vive en el
        // margen, fuera de la fila, así que no hay nada que esquivar.
        int16_t mx = (int16_t)(m->margen_x + 2);

        // La marca de estado va a la izquierda, delante del texto.
        const char *mk = marca_txt((n0_marca_t)f->marca);
        if (f->marca == N0_MARCA_HECHO) {
            n0_texto_pintar(l, m->f_cuerpo, mx, base, "x", N0_TINTA);
        } else if (f->marca != N0_MARCA_NINGUNA) {
            n0_texto_pintar(l, m->f_cuerpo, mx, base, "·", N0_TINTA);
        }

        // El texto secundario va pegado al borde derecho, y el principal se
        // recorta para no llegar hasta él. La cuenta estaba mal —restaba su
        // ancho dos veces— y a 800 píxeles de ancho no se notaba; a 480 los
        // dos textos se montaban uno encima del otro.
        // Reparto del ancho entre la etiqueta y su valor. En un panel estrecho
        // los dos no caben enteros a menudo, así que se acota CADA UNO: antes
        // el valor se pintaba sin recorte y se comía la etiqueta, que es lo
        // que de verdad identifica la fila.
        // Se reparte lo que hay, no un porcentaje fijo: cada texto pide lo que
        // mide y solo se acota si los dos juntos no caben. Un tope fijo le
        // quitaba sitio al valor aunque la etiqueta fuese corta, y recortaba
        // textos que cabían enteros.
        // El valor no llega hasta el final de la fila: deja un respiro. Sin él
        // la última letra queda pegada al borde de la barra invertida y parece
        // cortada aunque esté entera —pasaba con "restaurar" en el editor de
        // teclas—. El texto de la izquierda ya tiene su sangría; este es el
        // mismo gesto por el otro lado.
        const n0_fuente_t *fv = m->f_valor ? m->f_valor : m->f_cuerpo;
        const int16_t SEPARACION = 10;
        const int16_t RESPIRO = 8;
        int16_t borde = (int16_t)(fila.x + fila.w - RESPIRO);
        int16_t disponible = (int16_t)(fila.w - m->sangria_marca - RESPIRO);
        int16_t w_sec = (f->b && f->b[0]) ? n0_texto_ancho(fv, f->b) : 0;
        int16_t w_pri = n0_texto_ancho(m->f_cuerpo, f->a ? f->a : "");
        int16_t hueco_principal = disponible;
        if (w_sec > 0) {
            int16_t sobra = (int16_t)(disponible - SEPARACION);
            if (w_pri + w_sec <= sobra) {
                // Caben enteros: el valor se pinta tal cual y la etiqueta se
                // queda con todo lo demás.
                hueco_principal = (int16_t)(sobra - w_sec);
            } else {
                // No caben. A cada uno le toca media fila, PERO el que
                // necesita menos de su mitad le cede lo que no usa al otro:
                // repartir media y media a secas recortaba una etiqueta larga
                // mientras su valor —"3 vencidas"— dejaba la mitad vacía.
                int16_t mitad = (int16_t)(sobra / 2);
                if (w_sec <= mitad) {
                    hueco_principal = (int16_t)(sobra - w_sec);
                } else if (w_pri <= mitad) {
                    hueco_principal = w_pri;
                    w_sec = (int16_t)(sobra - w_pri);
                } else {
                    hueco_principal = mitad;
                    w_sec = (int16_t)(sobra - mitad);
                }
            }
        }
        if (hueco_principal < 24) hueco_principal = 24;
        if (w_sec < 0) w_sec = 0;

        n0_texto_pintar_ancho(l, m->f_cuerpo, tx, base, f->a ? f->a : "",
                              hueco_principal, N0_TINTA);
        if (w_sec > 0) {
            // El valor se apoya en la MISMA línea base que la etiqueta, no en
            // el centro de la fila: con dos tamaños distintos, centrar cada uno
            // por su lado los deja desalineados.
            n0_texto_pintar_ancho(l, fv, (int16_t)(borde - w_sec), base,
                                  f->b, w_sec, N0_TINTA);
        }
        (void)mk;

        if (sel) acuse_seleccion(l, m, fila);
        // LA REGLA VA EN TODAS LAS FILAS, también en la seleccionada, salvo
        // cuando la selección invierte: ahí la regla saldría en blanco dentro
        // de la barra negra y parecería un corte.
        //
        // Antes se saltaba siempre la de la fila seleccionada, y eso tenía un
        // coste escondido: mover el cursor una fila quitaba una línea de 452 px
        // de ancho y ponía otra, o sea que cambiaba la pantalla DE LADO A LADO
        // aunque el acuse fuese una cuña de 10 px. La ventana se calculaba
        // entera y no se ahorraba nada.
        if (m->regla_filas && (!sel || !m->sel_invertida)) {
            n0_hlinea(l, m->margen_x, (int16_t)(y + m->alto_fila - 1), fila.w, N0_TINTA);
        }
        y = (int16_t)(y + m->alto_fila);
        pintadas++;
    }

}

// Parte un texto en líneas que quepan en ancho_max y las pinta centradas, o
// solo las cuenta si lienzo es nulo. Devuelve cuántas líneas salen.
//
// Hace falta porque los textos de "no hay nada" y de error son FRASES, no
// etiquetas: "Añade cosas desde la consola de la Pi" no cabe en 480 px, y
// antes se pintaba centrada a su ancho natural, o sea saliéndose por los dos
// lados a la vez. Recortarla con puntos suspensivos tampoco valdría: es justo
// el texto que dice QUÉ HACER, que el brief exige que esté entero.
//
// El corte es por espacios. En UTF-8 un 0x20 no puede aparecer dentro de un
// carácter de varios bytes, así que partir ahí nunca parte un carácter.
static int lineas_envueltas(n0_lienzo_t *lienzo, const n0_fuente_t *f, int16_t y,
                            int16_t ancho_max, const char *txt) {
    if (!txt || !txt[0]) return 0;
    char linea[192];
    size_t n_linea = 0;
    int lineas = 0;
    const char *p = txt;
    while (*p) {
        // Siguiente palabra, con el espacio que la precede.
        const char *ini = p;
        if (*p == ' ') p++;
        while (*p && *p != ' ') p++;
        size_t n_pal = (size_t)(p - ini);
        if (n_pal == 0) break;

        if (n_linea + n_pal < sizeof(linea)) {
            char prueba[192];
            for (size_t i = 0; i < n_linea; i++) prueba[i] = linea[i];
            for (size_t i = 0; i < n_pal; i++) prueba[n_linea + i] = ini[i];
            prueba[n_linea + n_pal] = 0;
            // Una palabra sola que no quepa se deja igualmente: partirla por
            // la mitad sería peor que dejar que se recorte al pintarla.
            if (n_linea == 0 || n0_texto_ancho(f, prueba) <= ancho_max) {
                for (size_t i = 0; i < n_pal; i++) linea[n_linea + i] = ini[i];
                n_linea += n_pal;
                linea[n_linea] = 0;
                continue;
            }
        }
        // No cabe: se cierra la línea y la palabra abre la siguiente.
        linea[n_linea] = 0;
        if (lienzo) {
            int16_t w = n0_texto_ancho(f, linea);
            n0_texto_pintar_ancho(lienzo, f, (int16_t)((lienzo->ancho - w) / 2), y,
                                  linea, ancho_max, N0_TINTA);
        }
        y = (int16_t)(y + f->alto_linea);
        lineas++;
        n_linea = 0;
        while (*ini == ' ') ini++;   // la nueva línea no empieza por espacio
        n_pal = (size_t)(p - ini);
        if (n_pal >= sizeof(linea)) n_pal = sizeof(linea) - 1;
        for (size_t i = 0; i < n_pal; i++) linea[i] = ini[i];
        n_linea = n_pal;
        linea[n_linea] = 0;
    }
    if (n_linea > 0) {
        linea[n_linea] = 0;
        if (lienzo) {
            int16_t w = n0_texto_ancho(f, linea);
            n0_texto_pintar_ancho(lienzo, f, (int16_t)((lienzo->ancho - w) / 2), y,
                                  linea, ancho_max, N0_TINTA);
        }
        lineas++;
    }
    return lineas;
}

static void bloque_centrado(n0_lienzo_t *l, const n0_maqueta_t *m, int16_t y0, int16_t alto,
                            const char *l1, const char *l2, const char *l3) {
    const char *ls[3] = {l1, l2, l3};
    const int16_t ancho_max = (int16_t)(l->ancho - 2 * m->margen_x);
    // Primero se cuenta cuántas líneas salen de verdad, para poder centrar el
    // bloque entero en vertical; luego se pintan.
    int n = 0;
    for (int i = 0; i < 3; i++) n += lineas_envueltas(NULL, m->f_cuerpo, 0, ancho_max, ls[i]);
    int16_t h = (int16_t)(n * m->f_cuerpo->alto_linea);
    int16_t y = (int16_t)(y0 + (alto - h) / 2 + m->f_cuerpo->ascenso);
    for (int i = 0; i < 3; i++) {
        int usadas = lineas_envueltas(l, m->f_cuerpo, y, ancho_max, ls[i]);
        y = (int16_t)(y + usadas * m->f_cuerpo->alto_linea);
    }
}


// --- El tablero de inicio ----------------------------------------------------
//
// No pasa por cabecera/cuerpo/barra: es una maqueta propia, en coordenadas
// absolutas sobre 480x800. Lo que no hay se dibuja como HUECO MARCADO, nunca
// como un valor de ejemplo.

#define TAB_MARGEN 16
#define TAB_SIN_DATO "—"

// La fuente del porcentaje de batería. Va aquí y no en la maqueta porque no
// es una decisión de maqueta: el tablero tiene un diseño y es el mismo en las
// tres: la pila se lee de un vistazo o no sirve de nada.
extern const n0_fuente_t n0_fuente_pila;

static void linea_punteada(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t paso) {
    for (int16_t i = 0; i < w; i += paso) {
        int16_t t = (int16_t)(w - i < paso / 2 ? w - i : paso / 2);
        if (t > 0) n0_hlinea(l, (int16_t)(x + i), y, t, N0_TINTA);
    }
}

static void caja_punteada(n0_lienzo_t *l, n0_rect_t r) {
    linea_punteada(l, r.x, r.y, r.w, 6);
    linea_punteada(l, r.x, (int16_t)(r.y + r.h - 1), r.w, 6);
    for (int16_t i = 0; i < r.h; i += 6) {
        int16_t t = (int16_t)(r.h - i < 3 ? r.h - i : 3);
        if (t > 0) {
            n0_vlinea(l, r.x, (int16_t)(r.y + i), t, N0_TINTA);
            n0_vlinea(l, (int16_t)(r.x + r.w - 1), (int16_t)(r.y + i), t, N0_TINTA);
        }
    }
}

// Rótulo de sección: el cuadradito de tinta, el título a la izquierda y el
// contador a la derecha. Devuelve la y de debajo.
static int16_t rotulo(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                      int16_t w, const char *titulo, const char *contador) {
    int16_t base = (int16_t)(y + f->ascenso);
    n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(base - 8), 8, 8}, N0_TINTA);
    if (titulo) n0_texto_pintar(l, f, (int16_t)(x + 14), base, titulo, N0_TINTA);
    if (contador) {
        int16_t aw = n0_texto_ancho(f, contador);
        n0_texto_pintar(l, f, (int16_t)(x + w - aw), base, contador, N0_TINTA);
    }
    return (int16_t)(y + f->alto_linea);
}

// El rótulo de una celda de la rejilla, centrado abajo. Si no cabe en una
// línea se parte por el último espacio que quepa y se pinta en dos: "Tests
// UNED" cabe partido y no cabe entero, y un "Tests UN…" no dice qué app es.
static void rotulo_celda(n0_lienzo_t *l, const n0_fuente_t *f, n0_rect_t celda,
                         const char *nom) {
    int16_t disp = (int16_t)(celda.w - 6);
    int16_t aw = n0_texto_ancho(f, nom);
    if (aw <= disp) {
        n0_texto_pintar(l, f, (int16_t)(celda.x + (celda.w - aw) / 2),
                        (int16_t)(celda.y + celda.h - 9), nom, N0_TINTA);
        return;
    }
    int corte = 0;
    for (int i = 0; nom[i]; i++)
        if (nom[i] == ' ' && n0_texto_ancho_n(f, nom, i) <= disp) corte = i;
    if (corte == 0) {
        // Una sola palabra que no cabe: se recorta, que es lo único que queda.
        n0_texto_pintar_ancho(l, f, (int16_t)(celda.x + 3),
                              (int16_t)(celda.y + celda.h - 9), nom, disp, N0_TINTA);
        return;
    }
    int16_t y2 = (int16_t)(celda.y + celda.h - 7);
    int16_t y1 = (int16_t)(y2 - f->alto_linea);
    int16_t w1 = n0_texto_ancho_n(f, nom, corte);
    n0_texto_pintar_n(l, f, (int16_t)(celda.x + (celda.w - w1) / 2), y1, nom, corte, N0_TINTA);
    const char *resto = nom + corte + 1;
    int16_t w2 = n0_texto_ancho(f, resto);
    int16_t x2 = (int16_t)(celda.x + (celda.w - w2) / 2);
    if (w2 > disp) x2 = (int16_t)(celda.x + 3);
    n0_texto_pintar_ancho(l, f, x2, y2, resto, disp, N0_TINTA);
}

// --- Escribir ----------------------------------------------------------------
//
// Lo que se pinta aquí es LA REJILLA DEL APARATO. El nodo no la menciona: dice
// qué se escribe y por dónde va el cursor, y esto decide que eso se ve como
// diez columnas por cinco filas. En el móvil el mismo nodo es un <input>.
//
// Y hay un hecho del panel detrás de la disposición: en el UC8279 el coste de
// un refresco escala con el ANCHO de la ventana, porque una compuerta es una
// COLUMNA del lienzo. Por eso el cursor es una celda invertida —dos celdas
// contiguas al moverse, 45 o 90 px de ancho— y por eso el texto crece hacia la
// derecha en una sola línea: las dos cosas que cambian al escribir son
// estrechas en X. Lo caro es abrir y cerrar el teclado, que pasa una vez.

static int16_t celda_teclado(const n0_maqueta_t *m, int16_t ancho) {
    int16_t w = (int16_t)(ancho - 2 * m->margen_x);
    int16_t c = (int16_t)(w / N0_TECLADO_COLS);
    return c > 0 ? c : 1;
}

static const n0_fuente_t *f_tecla(const n0_maqueta_t *m) {
    return m->f_titulo ? m->f_titulo : m->f_cuerpo;
}
static const n0_fuente_t *f_alt(const n0_maqueta_t *m) {
    return m->f_barra ? m->f_barra : m->f_cuerpo;
}

// Lo que ocupa el nodo de entrada: la línea de lo escrito más la rejilla.
static int16_t alto_entrada(const n0_maqueta_t *m, int16_t ancho) {
    const n0_fuente_t *ft = f_tecla(m);
    return (int16_t)(ft->alto_linea + 16 + N0_TECLADO_FILAS * celda_teclado(m, ancho));
}

// La flecha de borrar. Se dibuja y no se escribe porque la tipografía no
// tiene el glifo, y poner «<-» en una tecla de 45 px se lee peor que esto.
static void flecha_borrar(n0_lienzo_t *l, n0_rect_t c, uint8_t tinta) {
    int16_t cx = (int16_t)(c.x + c.w / 2), cy = (int16_t)(c.y + c.h / 2);
    int16_t r = (int16_t)(c.w / 5);
    if (r < 3) r = 3;
    for (int16_t t = 0; t < 2; t++)
        n0_hlinea(l, (int16_t)(cx - r), (int16_t)(cy + t), (int16_t)(2 * r), tinta);
    for (int16_t k = 0; k <= r; k++)
        for (int16_t t = 0; t < 2; t++) {
            n0_punto(l, (int16_t)(cx - r + k + t), (int16_t)(cy - k), tinta);
            n0_punto(l, (int16_t)(cx - r + k + t), (int16_t)(cy + k + 1), tinta);
        }
}

// El visto de «ya está». Mismo motivo que la flecha.
static void visto(n0_lienzo_t *l, n0_rect_t c, uint8_t tinta) {
    int16_t cx = (int16_t)(c.x + c.w / 2), cy = (int16_t)(c.y + c.h / 2);
    int16_t r = (int16_t)(c.w / 5);
    if (r < 3) r = 3;
    for (int16_t t = 0; t < 2; t++) {
        n0_linea(l, (int16_t)(cx - r), (int16_t)(cy + t), (int16_t)(cx - r / 3),
                 (int16_t)(cy + r - 1 + t), tinta);
        n0_linea(l, (int16_t)(cx - r / 3), (int16_t)(cy + r - 1 + t), (int16_t)(cx + r),
                 (int16_t)(cy - r + t), tinta);
    }
}

// La barra espaciadora: el glifo del espacio de toda la vida, un canalón.
static void canalon(n0_lienzo_t *l, n0_rect_t c, uint8_t tinta) {
    int16_t w = (int16_t)(c.w / 3), x = (int16_t)(c.x + (c.w - w) / 2);
    int16_t y = (int16_t)(c.y + c.h / 2 + 4), h = 8;
    for (int16_t t = 0; t < 2; t++) {
        n0_hlinea(l, x, (int16_t)(y + h + t), w, tinta);
        n0_vlinea(l, (int16_t)(x + t), y, h, tinta);
        n0_vlinea(l, (int16_t)(x + w - 1 - t), y, h, tinta);
    }
}

static void entrada(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0) {
    const n0_fuente_t *ft = f_tecla(m);
    const n0_fuente_t *fa = f_alt(m);
    int16_t cel = celda_teclado(m, l->ancho);
    int16_t gx = (int16_t)((l->ancho - cel * N0_TECLADO_COLS) / 2);
    int16_t gy = (int16_t)(y0 + ft->alto_linea + 16);

    n0_hlinea(l, m->margen_x, y0, (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);

    // --- La línea de lo escrito ---
    char cuenta[16];
    snprintf(cuenta, sizeof(cuenta), "%d/%d", n->pagina, n->paginas);
    int16_t cw = n0_texto_ancho(fa, cuenta);
    int16_t base = (int16_t)(y0 + 10 + ft->ascenso);
    n0_texto_pintar(l, fa, (int16_t)(l->ancho - m->margen_x - cw), base, cuenta, N0_TINTA);

    const char *txt = n->b ? n->b : "";
    int16_t caret = (int16_t)(ft->ascenso / 2);
    int16_t hueco = (int16_t)(l->ancho - 2 * m->margen_x - cw - 10 - caret - 4);
    // Se enseña la COLA del texto, no la cabeza: se escribe por el final y el
    // cursor tiene que verse. Cuando se ha comido el principio lo dice con
    // puntos suspensivos, que es más honrado que recortar en silencio.
    int16_t ini = 0;
    while (txt[ini] && n0_texto_ancho(ft, txt + ini) > hueco) {
        ini++;
        while (txt[ini] && ((unsigned char)txt[ini] & 0xC0u) == 0x80u) ini++;
    }
    int16_t x = m->margen_x;
    if (ini > 0) {
        n0_texto_pintar(l, ft, x, base, "…", N0_TINTA);
        x = (int16_t)(x + n0_texto_ancho(ft, "…"));
    }
    n0_texto_pintar(l, ft, x, base, txt + ini, N0_TINTA);
    x = (int16_t)(x + n0_texto_ancho(ft, txt + ini));
    // Cursor de bloque: en tinta electrónica no puede parpadear, así que es
    // un bloque fijo pegado al final de lo escrito.
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 2), (int16_t)(base - ft->ascenso + 2),
                                 caret, (int16_t)(ft->ascenso)}, N0_TINTA);

    // --- La rejilla ---
    int16_t sel = n->sel;
    if (sel < 0 || sel >= N0_TECLADO_CELDAS) sel = 0;
    int16_t sel_f = (int16_t)(sel / N0_TECLADO_COLS), sel_c = (int16_t)(sel % N0_TECLADO_COLS);
    bool sel_espacio = sel_f == N0_TECLADO_FILAS - 1 && sel_c < N0_TECLADO_ESPACIO_COLS;

    for (int16_t i = 0; i < N0_TECLADO_CELDAS; i++) {
        int16_t f = (int16_t)(i / N0_TECLADO_COLS), c = (int16_t)(i % N0_TECLADO_COLS);
        const n0_celda_t *k = n0_teclado_celda(i);
        n0_rect_t r = {(int16_t)(gx + c * cel), (int16_t)(gy + f * cel), cel, cel};
        if (k->tipo == N0_CELDA_ESPACIO) {
            if (c != 0) continue;  // la barra se dibuja una vez, entera
            r.w = (int16_t)(cel * N0_TECLADO_ESPACIO_COLS);
            canalon(l, r, N0_TINTA);
        } else if (k->tipo == N0_CELDA_BORRAR) {
            flecha_borrar(l, r, N0_TINTA);
        } else if (k->tipo == N0_CELDA_HECHO) {
            visto(l, r, N0_TINTA);
        } else {
            int16_t w = n0_texto_ancho(ft, k->car);
            n0_texto_pintar(l, ft, (int16_t)(r.x + (cel - w) / 2),
                            (int16_t)(r.y + cel / 2 + ft->ascenso / 2 + 2), k->car, N0_TINTA);
            if (k->alt) {
                int16_t aw = n0_texto_ancho(fa, k->alt);
                n0_texto_pintar(l, fa, (int16_t)(r.x + cel - aw - 3),
                                (int16_t)(r.y + fa->ascenso + 1), k->alt, N0_TINTA);
            }
        }
        bool esta = sel_espacio ? (k->tipo == N0_CELDA_ESPACIO && c == 0) : (i == sel);
        if (esta) n0_invertir(l, r);
    }
}

static void tablero(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    // Las fuentes salen de la MAQUETA, no de un accesor global: quien decide
    // los tamaños sigue siendo ella, igual que en el resto del renderizador.
    const n0_fuente_t *fp = m->f_valor ? m->f_valor : m->f_cuerpo;
    const n0_fuente_t *fc = m->f_cuerpo;
    const n0_fuente_t *ft = m->f_titulo ? m->f_titulo : m->f_cuerpo;
    const n0_fuente_t *fr = m->f_reloj ? m->f_reloj : ft;
    const n0_fuente_t *fl = m->f_logo ? m->f_logo : fp;
    const n0_nodo_t *t = &v->nodos[0];
    const int16_t x0 = TAB_MARGEN;
    const int16_t w = (int16_t)(l->ancho - 2 * TAB_MARGEN);
    int16_t y = TAB_MARGEN;

    // 1. Franja de estado: marca y estado a la izquierda, batería a la derecha.
    // La marca va en su propia fuente y manda ella en dónde cae la línea
    // base: es la pieza más alta de la franja, y apoyar el resto en la suya
    // es lo que hace que «nitr0S · OK» se lea como una sola cosa.
    int16_t alto_franja = fl->alto_linea > fp->alto_linea ? fl->alto_linea : fp->alto_linea;
    int16_t base = (int16_t)(y + (fl->ascenso > fp->ascenso ? fl->ascenso : fp->ascenso));
    int16_t cx = x0;
    if (t->a) cx = (int16_t)(cx + n0_texto_pintar(l, fl, cx, base, t->a, N0_TINTA) + 8);
    if (t->b) n0_texto_pintar(l, fp, cx, base, t->b, N0_TINTA);
    {
        // EL PORCENTAJE VA EN NEGRITA Y A 20 px, no en la fuente pequeña.
        //
        // A 16 px y peso medio se leía fino: es un dato de una sola ojeada,
        // puesto en la esquina y rodeado de blanco, y a esa distancia un trazo
        // de un píxel en tinta electrónica se pierde. En negrita de 20 px
        // además empareja con el logotipo del otro extremo de la franja, que
        // es la otra cosa que se mira sin leer.
        //
        // La fuente solo lleva dígitos y el signo de tanto por ciento. El
        // guion de «no lo sé» no está en ella, así que ese sigue yendo en la
        // pequeña: no es un dato, es la ausencia de uno, y no tiene por qué
        // pesar lo mismo.
        const char *bat = t->c ? t->c : TAB_SIN_DATO;
        const n0_fuente_t *fb = t->c ? &n0_fuente_pila : fp;
        int16_t pilas_w = 30;
        int16_t aw = n0_texto_ancho(fb, bat);
        n0_rect_t caja = {(int16_t)(x0 + w - pilas_w), (int16_t)(base - 12), pilas_w, 14};

        // EL RAYO DE CARGANDO, a la izquierda de la pila.
        //
        // Va fuera de la caja y no dentro, que es donde lo pintan los
        // teléfonos: dentro tendría que ir encima de las barritas, y en un
        // panel de un bit eso no son dos cosas superpuestas, es una mancha.
        // Fuera se lee de un vistazo que hay dos datos, cuánto queda y que
        // está entrando corriente.
        int16_t hueco_rayo = 0;
        if (t->cargando) {
            static const uint8_t RAYO[14] = {0x06, 0x0C, 0x18, 0x30, 0x7E, 0x7C,
                                             0x18, 0x30, 0x60, 0x40, 0x00, 0x00,
                                             0x00, 0x00};
            int16_t rx = (int16_t)(caja.x - 11), ry = (int16_t)(caja.y);
            for (int16_t fy = 0; fy < 10; fy++)
                for (int16_t fx = 0; fx < 7; fx++)
                    if (RAYO[fy] & (0x40 >> fx))
                        n0_punto(l, (int16_t)(rx + fx), (int16_t)(ry + fy + 2), N0_TINTA);
            hueco_rayo = 13;
        }

        n0_texto_pintar(l, fb, (int16_t)(x0 + w - pilas_w - 6 - hueco_rayo - aw),
                        (int16_t)(base), bat, N0_TINTA);
        n0_rect_borde(l, caja, N0_TINTA);
        // Sin medida de batería no se pintan barritas: una caja vacía dice
        // «no lo sé», y cuatro barritas llenas dirían «lleno», que es mentira.
        //
        // Y CON MEDIDA SE PINTAN LAS QUE TOCAN. Cuatro barritas son cuatro
        // cuartos, y se redondea HACIA ARRIBA mientras quede algo: con un 5%
        // sale una barrita, no ninguna. Una pila dibujada vacía con el aparato
        // todavía encendido se lee como «se ha roto el dibujo», no como «queda
        // poco», y lo de «queda poco» ya lo dice el número de al lado.
        if (t->sel >= 0) {
            int barras = (t->sel * 4 + 99) / 100;
            if (barras > 4) barras = 4;
            for (int k = 0; k < barras; k++)
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(caja.x + 3 + k * 6),
                                             (int16_t)(caja.y + 3), 4, 8}, N0_TINTA);
        }
    }
    y = (int16_t)(y + alto_franja + 10);

    // 2. El titular: reloj grande a la izquierda, tiempo y fecha a la derecha.
    //
    // Las dos columnas se apoyan en la MISMA línea de abajo, no en la de
    // arriba. Es lo que hace que un bloque de tres renglones pequeños y un
    // número enorme parezcan una sola pieza en vez de dos cosas sueltas.
    const n0_nodo_t *reloj = NULL, *tiempo = NULL;
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo == N0_NODO_RELOJ) reloj = &v->nodos[i];
        if (v->nodos[i].tipo == N0_NODO_TIEMPO) tiempo = &v->nodos[i];
    }
    {
        const char *hora = (reloj && reloj->a) ? reloj->a : "--:--";
        const char *lugar = reloj ? reloj->b : NULL;
        const char *temp = (tiempo && tiempo->a) ? tiempo->a : TAB_SIN_DATO;
        const char *cielo = (tiempo && tiempo->b) ? tiempo->b : "SIN DATOS DE TIEMPO";
        const char *fecha = (reloj && reloj->c) ? reloj->c : TAB_SIN_DATO;

        // La altura la fija un DÍGITO, no la cadena de hoy: con "--:--" los
        // guiones suben poco y el titular entero se encogería, así que el
        // bloque daría un salto al llegar la hora de verdad.
        int16_t subida = n0_texto_subida(fr, "0");
        int16_t alto_izq = (int16_t)(subida + (lugar ? 6 + fp->alto_linea : 0));
        // La temperatura va en la fuente del titular, no en la del cuerpo: en
        // la maqueta es la segunda pieza en tamaño después del reloj, y con la
        // del cuerpo quedaba al mismo peso que el cielo y la fecha de debajo.
        int16_t alto_der = (int16_t)(ft->alto_linea + 2 * fp->alto_linea);
        // Las dos columnas se apoyan en la MISMA línea de abajo, y quien manda
        // es la más alta. Es lo que hace que un número enorme y tres renglones
        // pequeños parezcan una sola pieza en vez de dos cosas sueltas.
        int16_t fondo = (int16_t)(y + (alto_izq > alto_der ? alto_izq : alto_der));

        int16_t base_reloj = (int16_t)(fondo - (lugar ? 6 + fp->alto_linea : 0));
        n0_texto_pintar(l, fr, x0, base_reloj, hora, N0_TINTA);
        if (lugar) {
            // El sitio que deja la fecha, que comparte renglón con el lugar.
            // Medio ancho a ojo recortaba "GRANADA · ESTACIÓN CENTRAL" aunque
            // sobrara hueco a su derecha.
            int16_t libre_lugar = (int16_t)(w - n0_texto_ancho(fp, fecha) - 16);
            if (libre_lugar < 40) libre_lugar = 40;
            n0_texto_pintar_ancho(l, fp, x0, (int16_t)(fondo - fp->alto_linea + fp->ascenso),
                                  lugar, libre_lugar, N0_TINTA);
        }

        // Columna derecha: temperatura, cielo y fecha, alineadas a la derecha.
        int16_t yd = (int16_t)(fondo - alto_der);
        int16_t aw = n0_texto_ancho(ft, temp);
        n0_texto_pintar(l, ft, (int16_t)(x0 + w - aw), (int16_t)(yd + ft->ascenso), temp, N0_TINTA);
        // EL DIBUJO DEL TIEMPO, a la izquierda del número y a su misma altura.
        //
        // A la izquierda y no encima porque la cabecera reparte el ancho entre
        // dos columnas y el alto ya está contado: meterlo arriba obligaría a
        // recalcular `alto_der` y empujaría el reloj de al lado hacia abajo
        // para que las dos columnas siguieran apoyadas en la misma línea.
        //
        // Cuadrado del alto del renglón de la temperatura: así el icono y el
        // número son la misma pieza y no un dibujo con un número al lado.
        if (tiempo && tiempo->c) {
            int16_t lado = ft->alto_linea;
            int16_t ix = (int16_t)(x0 + w - aw - 8 - lado);
            if (ix > x0) n0_icono(l, tiempo->c, (n0_rect_t){ix, yd, lado, lado}, N0_TINTA);
        }
        yd = (int16_t)(yd + ft->alto_linea);
        aw = n0_texto_ancho(fp, cielo);
        n0_texto_pintar(l, fp, (int16_t)(x0 + w - aw), (int16_t)(yd + fp->ascenso), cielo, N0_TINTA);
        yd = (int16_t)(yd + fp->alto_linea);
        aw = n0_texto_ancho(fp, fecha);
        n0_texto_pintar(l, fp, (int16_t)(x0 + w - aw), (int16_t)(yd + fp->ascenso), fecha, N0_TINTA);

        y = (int16_t)(fondo + 14);
    }

    // 3. La regla gruesa que separa la cabecera del resto.
    n0_rect_lleno(l, (n0_rect_t){x0, y, w, 2}, N0_TINTA);
    y = (int16_t)(y + 14);

    // 4. El panel de borde discontinuo.
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        if (n->tipo != N0_NODO_PANEL) continue;
        int filas = 0;
        for (int16_t k = n->hijo; k >= 0; k = v->nodos[k].hermano) filas++;
        int16_t alto_filas = (int16_t)((filas ? filas : 1) * (fc->alto_linea + 6));
        int16_t alto_pie = (int16_t)(n->c ? fp->alto_linea + 4 : 0);
        n0_rect_t caja = {x0, y, w,
                          (int16_t)(10 + fp->alto_linea + 6 + alto_filas + alto_pie + 10)};
        caja_punteada(l, caja);
        int16_t yi = (int16_t)(y + 10);
        yi = rotulo(l, fp, (int16_t)(x0 + 10), yi, (int16_t)(w - 20), n->a, n->b);
        n0_hlinea(l, (int16_t)(x0 + 10), yi, (int16_t)(w - 20), N0_TINTA);
        yi = (int16_t)(yi + 6);
        if (filas == 0) {
            // HUECO MARCADO. No hay de dónde leer todavía, y decirlo es más
            // honrado que dejar el panel vacío como si no hubiera nada que ver.
            n0_texto_pintar(l, fc, (int16_t)(x0 + 10), (int16_t)(yi + fc->ascenso),
                            TAB_SIN_DATO "  sin datos todavía", N0_TINTA);
            yi = (int16_t)(yi + fc->alto_linea + 6);
        }
        for (int16_t k = n->hijo; k >= 0; k = v->nodos[k].hermano) {
            const n0_nodo_t *f = &v->nodos[k];
            n0_rect_t mk = {(int16_t)(x0 + 10), (int16_t)(yi + 6), 12, 12};
            n0_rect_borde(l, mk, N0_TINTA);
            if (f->marca == N0_MARCA_HECHO)
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(mk.x + 3), (int16_t)(mk.y + 3), 6, 6}, N0_TINTA);
            int16_t sw = f->b ? n0_texto_ancho(fp, f->b) : 0;
            n0_texto_pintar_ancho(l, fc, (int16_t)(x0 + 30), (int16_t)(yi + fc->ascenso),
                                  f->a ? f->a : "", (int16_t)(w - 50 - sw), N0_TINTA);
            if (f->b)
                n0_texto_pintar(l, fp, (int16_t)(x0 + w - 10 - sw), (int16_t)(yi + fc->ascenso),
                                f->b, N0_TINTA);
            yi = (int16_t)(yi + fc->alto_linea + 6);
        }
        if (n->c) {
            int16_t aw = n0_texto_ancho(fp, n->c);
            n0_texto_pintar(l, fp, (int16_t)(x0 + w - 10 - aw), (int16_t)(yi + 4 + fp->ascenso),
                            n->c, N0_TINTA);
        }
        y = (int16_t)(caja.y + caja.h + 16);
    }

    // 5. El pie, que se calcula ANTES de la rejilla porque la rejilla se
    // reparte el hueco que queda entre el panel y él.
    int16_t y_pie = (int16_t)(l->alto - TAB_MARGEN - fp->alto_linea);
    n0_hlinea(l, x0, (int16_t)(y_pie - 10), w, N0_TINTA);
    {
        // Sin pie tampoco se deja el hueco en blanco: una franja vacía parece
        // una pantalla a medio pintar, y esto dice que falta el dato.
        const char *pie = t->d ? t->d : TAB_SIN_DATO "  SIN SINCRONIZAR";
        int16_t aw = n0_texto_ancho(fp, pie);
        n0_texto_pintar(l, fp, (int16_t)(x0 + (w - aw) / 2), (int16_t)(y_pie + fp->ascenso),
                        pie, N0_TINTA);
    }

    // 6. La rejilla de apps. Cuatro columnas; la enfocada invierte.
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        if (n->tipo != N0_NODO_REJILLA) continue;
        int celdas = 0;
        for (int16_t c = n->hijo; c >= 0; c = v->nodos[c].hermano) celdas++;
        const int16_t cols = N0_REJILLA_COLS, hueco = 10;
        int16_t lado = (int16_t)((w - (cols - 1) * hueco) / cols);
        int16_t filas_rej = (int16_t)((celdas + cols - 1) / cols);
        int16_t alto_rej = (int16_t)(fp->alto_linea + 6 + filas_rej * lado +
                                     (filas_rej - 1) * hueco);
        // Centrada en lo que sobra. El día que el panel de recordatorios tenga
        // contenido de verdad sobrará menos y la rejilla subirá sola.
        int16_t libre = (int16_t)((y_pie - 10 - 16) - y - alto_rej);
        if (libre > 0) y = (int16_t)(y + libre / 2);
        y = rotulo(l, fp, x0, y, w, n->a, n->b);
        y = (int16_t)(y + 6);
        int16_t k = 0;
        for (int16_t c = n->hijo; c >= 0; c = v->nodos[c].hermano, k++) {
            const n0_nodo_t *cel = &v->nodos[c];
            int16_t col = (int16_t)(k % cols), fil = (int16_t)(k / cols);
            n0_rect_t celda = {(int16_t)(x0 + col * (lado + hueco)),
                               (int16_t)(y + fil * (lado + hueco)), lado, lado};
            n0_rect_borde(l, celda, N0_TINTA);
            // Icono arriba, rótulo abajo, como en la maqueta. El icono ocupa
            // poco más de la mitad del lado para que el rótulo respire.
            int16_t lado_ico = (int16_t)(lado * 7 / 16);
            n0_icono(l, cel->d,
                     (n0_rect_t){(int16_t)(celda.x + (lado - lado_ico) / 2),
                                 (int16_t)(celda.y + 10), lado_ico, lado_ico},
                     N0_TINTA);
            rotulo_celda(l, fp, celda, cel->a ? cel->a : "");
            // La celda enfocada invierte ELLA SOLA, no la pantalla entera: es
            // la región más pequeña que acusa la pulsación (brief §12.1) y en
            // el panel real es la diferencia entre un barrido y un parpadeo.
            if (k == n->sel) n0_invertir(l, celda);
        }
        y = (int16_t)(y + filas_rej * lado + (filas_rej - 1) * hueco + 8);
    }
}

n0_vista_err_t n0_render(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    n0_vista_err_t e = n0_vista_validar(v);
    if (e != N0_VISTA_OK) return e;

    n0_limpiar(l);
    const n0_nodo_t *p = &v->nodos[0];

    // El tablero de inicio tiene maqueta propia y no pasa por lo de abajo.
    if (p->tipo == N0_NODO_TABLERO) {
        tablero(l, v, m);
        return N0_VISTA_OK;
    }

    int16_t y_cab = m->barra_arriba ? (int16_t)(m->margen_y + alto_barra(m)) : m->margen_y;
    int16_t y_barra = m->barra_arriba ? m->margen_y : (int16_t)(l->alto - m->margen_y - m->alto_barra);
    int16_t y_cuerpo = (int16_t)(y_cab + m->alto_cabecera);
    // La barra ocupa UNA franja, arriba o abajo, no las dos. Restarla siempre
    // del alto del cuerpo le robaba una fila a la maqueta de barra arriba.
    int16_t fin_cuerpo = m->barra_arriba ? (int16_t)(l->alto - m->margen_y) : y_barra;
    int16_t alto_cuerpo = (int16_t)(fin_cuerpo - y_cuerpo);

    int16_t pagina = 0, paginas = 0;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo == N0_NODO_LISTA || v->nodos[i].tipo == N0_NODO_TEXTO) {
            pagina = v->nodos[i].pagina;
            paginas = v->nodos[i].paginas;
            break;
        }
    }
    cabecera(l, m, p->a ? p->a : "", y_cab, pagina, paginas);

    // El teclado se queda con la franja de abajo del cuerpo y la lista con lo
    // que sobra. La lista NO se tapa a propósito: ver lo que ya hay mientras
    // se escribe es lo que evita apuntar dos veces la misma cosa.
    int16_t y_entrada = 0;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo == N0_NODO_ENTRADA) {
            int16_t h = alto_entrada(m, l->ancho);
            if (h < alto_cuerpo) {
                alto_cuerpo = (int16_t)(alto_cuerpo - h);
                y_entrada = (int16_t)(y_cuerpo + alto_cuerpo);
            } else {
                // No cabe con la lista: se la queda entera. Un teclado
                // recortado no se puede usar; una lista escondida sí se puede
                // volver a mirar.
                y_entrada = y_cuerpo;
                alto_cuerpo = 0;
            }
            break;
        }
    }

    int16_t barra = -1;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        switch (n->tipo) {
            case N0_NODO_LISTA:
                if (alto_cuerpo >= m->alto_fila) lista(l, v, m, i, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_PREGUNTA: {
                // Enunciado arriba, opciones debajo como filas seleccionables.
                // La opción marcada se acusa como en cualquier lista, por
                // acuse_seleccion: con el mismo gesto, para que elegir aquí se
                // parezca a elegir en cualquier otro sitio del aparato.
                //
                // EL ENUNCIADO SE PARTE EN VARIOS RENGLONES. Antes se pintaba
                // con un solo n0_texto_pintar_ancho, o sea en UNA línea y con
                // elipsis: «En el condicionamiento clásico, ¿…». En una app de
                // tests eso no es un texto recortado, es una pregunta que no
                // se puede responder, y pasaba con cualquier enunciado de más
                // de una línea, que son casi todos. El validador del servidor
                // admite 1024 bytes y el aparato 320: ninguno de los dos cabe
                // en un renglón de 480 px.
                //
                // Se le da lo que sobra después de reservar las opciones, no
                // una altura fija: una pregunta de dos líneas no tiene por qué
                // dejar el hueco de una de cuatro, y una de cuatro no puede
                // comerse las opciones.
                int16_t ancho_cuerpo = (int16_t)(l->ancho - 2 * m->margen_x);
                int16_t n_op = 0;
                for (int16_t o = n->hijo; o >= 0; o = v->nodos[o].hermano) n_op++;
                int16_t reservado = (int16_t)(n_op * m->alto_fila + 10);
                int16_t hueco = (int16_t)(alto_cuerpo - reservado);
                if (hueco < m->f_cuerpo->alto_linea) hueco = m->f_cuerpo->alto_linea;
                int16_t usado = 0;
                parrafo(l, m->f_cuerpo, n->a ? n->a : "", m->margen_x,
                        (int16_t)(y_cuerpo + 4), ancho_cuerpo, hueco, &usado);
                // La regla entre la pregunta y las respuestas, la misma que
                // separa la cabecera del cuerpo en todas las pantallas: dice
                // «aquí se acaba lo que se lee y empieza lo que se elige».
                int16_t y_regla = (int16_t)(y_cuerpo + 4 + usado + 4);
                n0_hlinea(l, m->margen_x, y_regla, ancho_cuerpo, N0_TINTA);
                int16_t y = (int16_t)(y_regla + 10 + m->f_cuerpo->ascenso);
                int16_t k = 0;
                for (int16_t o = n->hijo; o >= 0; o = v->nodos[o].hermano, k++) {
                    n0_rect_t fila = {m->margen_x, (int16_t)(y - m->f_cuerpo->ascenso),
                                      (int16_t)(l->ancho - 2 * m->margen_x), m->alto_fila};
                    char letra[8];
                    snprintf(letra, sizeof(letra), "%c)", (char)('a' + k));
                    n0_texto_pintar(l, m->f_cuerpo, (int16_t)(m->margen_x + 6), y, letra,
                                    N0_TINTA);
                    // La sangría de la opción se mide con la letra, no con la
                    // de la marca de una lista: `sangria_marca` reserva el
                    // hueco de un punto, y «a)» es más ancho, así que el texto
                    // salía pegado a él —«a)El Gobierno»—. Se mide el glifo
                    // que de verdad hay delante y se le deja un espacio.
                    int16_t sangria = (int16_t)(6 + n0_texto_ancho(m->f_cuerpo, "a)") +
                                                n0_texto_ancho(m->f_cuerpo, " "));
                    if (sangria < m->sangria_marca) sangria = m->sangria_marca;
                    n0_texto_pintar_ancho(l, m->f_cuerpo,
                                          (int16_t)(m->margen_x + sangria), y,
                                          v->nodos[o].a ? v->nodos[o].a : "",
                                          (int16_t)(fila.w - sangria - 6), N0_TINTA);
                    if (k == n->sel) acuse_seleccion(l, m, fila);
                    y = (int16_t)(y + m->alto_fila);
                }
                break;
            }
            case N0_NODO_VACIO:
                bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->a, "", n->c);
                break;
            case N0_NODO_ERROR:
                bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->b, n->c, n->a);
                break;
            case N0_NODO_OCUPADO: {
                char buf[48];
                if (n->paginas > 0) {
                    snprintf(buf, sizeof(buf), "%d de %d", n->pagina, n->paginas);
                    bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->a, buf, "");
                } else {
                    bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->a, "", "");
                }
                break;
            }
            case N0_NODO_TEXTO:
                parrafo(l, m->f_cuerpo, n->a, m->margen_x, y_cuerpo,
                        (int16_t)(l->ancho - 2 * m->margen_x), alto_cuerpo, NULL);
                break;
            case N0_NODO_ENTRADA:
                entrada(l, m, n, y_entrada);
                break;
            case N0_NODO_BARRA:
                barra = i;
                break;
            default:
                break;
        }
    }
    if (!m->sin_barra) barra_acciones(l, v, m, barra, y_barra);
    return N0_VISTA_OK;
}

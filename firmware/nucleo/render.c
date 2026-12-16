#include "render.h"
#include "iconos.h"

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

static void barra_acciones(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                           int16_t barra, int16_t y0) {
    if (barra < 0) return;
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : m->f_cuerpo;
    int n = 0;
    for (int16_t i = v->nodos[barra].hijo; i >= 0; i = v->nodos[i].hermano) n++;
    if (n == 0) return;

    int16_t ancho = (int16_t)((l->ancho - 2 * m->margen_x) / N0_BARRA_HUECOS);
    int16_t base = (int16_t)(y0 + (m->alto_barra + fb->ascenso) / 2);
    if (m->regla_cabecera) n0_hlinea(l, m->margen_x, y0, (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);

    const n0_teclas_t *t = mapa(m);
    for (int16_t i = v->nodos[barra].hijo; i >= 0; i = v->nodos[i].hermano) {
        // En qué hueco va: el de la tecla que produce esta acción. Si no la
        // produce ninguna tecla de abajo —las laterales, o nada— la etiqueta
        // NO se pinta. Pintarla en el primer hueco libre sería peor que no
        // pintarla: diría que ese botón hace algo que no hace.
        int tecla = n0_tecla_de_accion(t, (n0_accion_t)v->nodos[i].accion);
        int k = tecla - (int)N0_TECLA_INF_1;
        if (k < 0 || k >= N0_BARRA_HUECOS) continue;

        const char *et = v->nodos[i].a ? v->nodos[i].a : "";
        int16_t cx = (int16_t)(m->margen_x + k * ancho);
        int16_t w = n0_texto_ancho(fb, et);
        // Centrado dentro de su hueco. Si no cabe se recorta con elipsis en
        // vez de invadir al vecino, que sería invadir el botón de al lado.
        if (w > ancho - 6) {
            n0_texto_pintar_ancho(l, fb, (int16_t)(cx + 3), base, et, (int16_t)(ancho - 6), N0_TINTA);
        } else {
            n0_texto_pintar(l, fb, (int16_t)(cx + (ancho - w) / 2), base, et, N0_TINTA);
        }
    }
}

static void lista(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                  int16_t nodo, int16_t y0, int16_t alto) {
    const n0_nodo_t *ln = &v->nodos[nodo];
    int16_t fpp = n0_filas_por_pagina(m, l->alto);
    int16_t y = y0;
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

        // Si la selección se marca con cuña, la cuña ocupa el borde izquierdo,
        // así que la marca de estado se corre para no quedar debajo.
        int16_t mx = (int16_t)(m->margen_x + (m->sel_invertida ? 2 : N0_ANCHO_CUNA + 6));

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

        if (sel) {
            if (m->sel_invertida) {
                // Una barra de selección invertida es todo el truco: es el
                // acuse de recibo más barato que admite un e-ink.
                n0_invertir(l, fila);
            } else {
                n0_rect_lleno(l, (n0_rect_t){m->margen_x, y, N0_ANCHO_CUNA, m->alto_fila}, N0_TINTA);
            }
        }
        if (m->regla_filas && !sel) {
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
        const char *bat = t->c ? t->c : TAB_SIN_DATO;
        int16_t pilas_w = 30;
        int16_t aw = n0_texto_ancho(fp, bat);
        n0_texto_pintar(l, fp, (int16_t)(x0 + w - pilas_w - 6 - aw), base, bat, N0_TINTA);
        n0_rect_t caja = {(int16_t)(x0 + w - pilas_w), (int16_t)(base - 12), pilas_w, 14};
        n0_rect_borde(l, caja, N0_TINTA);
        // Sin medida de batería no se pintan barritas: una caja vacía dice
        // «no lo sé», y cuatro barritas llenas dirían «lleno», que es mentira.
        if (t->c) {
            for (int k = 0; k < 4; k++)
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
        const int16_t cols = 4, hueco = 10;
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

    int16_t barra = -1;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        switch (n->tipo) {
            case N0_NODO_LISTA:
                lista(l, v, m, i, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_PREGUNTA: {
                // Enunciado arriba, opciones debajo como filas seleccionables.
                // La opción marcada se acusa invirtiendo su fila, que es el
                // acuse más barato que admite un e-ink.
                int16_t y = (int16_t)(y_cuerpo + m->f_cuerpo->ascenso + 4);
                n0_texto_pintar_ancho(l, m->f_cuerpo, m->margen_x, y, n->a ? n->a : "",
                                      (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);
                y = (int16_t)(y + m->f_cuerpo->alto_linea + 10);
                int16_t k = 0;
                for (int16_t o = n->hijo; o >= 0; o = v->nodos[o].hermano, k++) {
                    n0_rect_t fila = {m->margen_x, (int16_t)(y - m->f_cuerpo->ascenso),
                                      (int16_t)(l->ancho - 2 * m->margen_x), m->alto_fila};
                    char letra[8];
                    snprintf(letra, sizeof(letra), "%c)", (char)('a' + k));
                    n0_texto_pintar(l, m->f_cuerpo, (int16_t)(m->margen_x + 6), y, letra, N0_TINTA);
                    n0_texto_pintar_ancho(l, m->f_cuerpo, (int16_t)(m->margen_x + m->sangria_marca),
                                          y, v->nodos[o].a ? v->nodos[o].a : "",
                                          (int16_t)(fila.w - m->sangria_marca - 6), N0_TINTA);
                    if (k == n->sel) n0_invertir(l, fila);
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

#include "render.h"

#include <stdio.h>
#include <string.h>

int16_t n0_hueco_barra(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones) {
    if (n_acciones <= 0) return 0;
    return (int16_t)((ancho_lienzo - 2 * m->margen_x) / n_acciones);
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

    int16_t ancho = (int16_t)((l->ancho - 2 * m->margen_x) / n);
    int16_t base = (int16_t)(y0 + (m->alto_barra + fb->ascenso) / 2);
    if (m->regla_cabecera) n0_hlinea(l, m->margen_x, y0, (int16_t)(l->ancho - 2 * m->margen_x), N0_TINTA);

    int k = 0;
    for (int16_t i = v->nodos[barra].hijo; i >= 0; i = v->nodos[i].hermano, k++) {
        const char *et = v->nodos[i].a ? v->nodos[i].a : "";
        int16_t cx = (int16_t)(m->margen_x + k * ancho);
        int16_t w = n0_texto_ancho(fb, et);
        // Centrado dentro de su hueco: la etiqueta se alinea con su botón, y
        // cuántos botones hay sigue siendo Q7. Si aun así no cabe, se recorta
        // con elipsis en vez de invadir al vecino.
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
        const n0_fuente_t *fv = m->f_valor ? m->f_valor : m->f_cuerpo;
        const int16_t SEPARACION = 10;
        int16_t disponible = (int16_t)(fila.w - m->sangria_marca);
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
            n0_texto_pintar_ancho(l, fv, (int16_t)(fila.x + fila.w - w_sec), base,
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

n0_vista_err_t n0_render(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    n0_vista_err_t e = n0_vista_validar(v);
    if (e != N0_VISTA_OK) return e;

    n0_limpiar(l);
    const n0_nodo_t *p = &v->nodos[0];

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

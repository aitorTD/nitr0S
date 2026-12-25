#include "render.h"
#include "cielo.h"
#include "mar.h"
#include "surcos.h"
#include "patio.h"
#include "menhir.h"
#include "iconos.h"
#include "lectura.h"
#include "logo.h"
#include "teclado.h"
#include "trozos.h"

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

// Lo que un botón de la barra le deja a su vecino, sombra incluida.
#define BOTON_AIRE 5

int16_t n0_hueco_barra(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones) {
    (void)n_acciones;
    return (int16_t)((ancho_lienzo - 2 * m->margen_x) / N0_BARRA_HUECOS);
}

int n0_etiqueta_cabe(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones,
                     const char *etiqueta) {
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : m->f_cuerpo;
    int16_t hueco = n0_hueco_barra(m, ancho_lienzo, n_acciones);
    // Dentro del botón y sin tocar su borde, y medida como se pinta: en versales, menos
    // en los temas que las dejan tal cual.
    char txt[48];
    if (m->minusculas) snprintf(txt, sizeof(txt), "%s", etiqueta);
    else n0_mayusculas(txt, (int)sizeof(txt), etiqueta);
    return n0_texto_ancho(fb, txt) <= hueco - BOTON_AIRE - 4;
}

int16_t n0_cuerpo_y(const n0_maqueta_t *m) {
    int16_t y_cab = m->margen_y;
    return (int16_t)(y_cab + m->alto_cabecera);
}

void n0_caja_cuerpo(const n0_maqueta_t *m, int16_t ancho_lienzo, int16_t alto_lienzo,
                    int16_t *ancho, int16_t *alto) {
    if (ancho) *ancho = (int16_t)(ancho_lienzo - 2 * m->margen_x);
    if (alto)
        *alto = (int16_t)(alto_lienzo - m->alto_cabecera - m->alto_barra - 2 * m->margen_y);
}

int16_t n0_titulares_por_pagina(const n0_maqueta_t *m, int16_t alto_lienzo) {
    return (int16_t)((alto_lienzo - m->alto_cabecera - m->alto_rotulo - m->alto_barra -
                      2 * m->margen_y) / N0_TITULAR_ALTO);
}

int16_t n0_filas_por_pagina(const n0_maqueta_t *m, int16_t alto_lienzo) {
    int16_t util = (int16_t)(alto_lienzo - m->alto_cabecera - m->alto_rotulo - m->alto_barra -
                             2 * m->margen_y);
    if (util <= 0 || m->alto_fila <= 0) return 0;
    return (int16_t)(util / m->alto_fila);
}

// --- LA LÍNEA DE DISEÑO -------------------------------------------------------
//
// La eligió el autor el 22-12-2026 con una maqueta de la lista de la compra y
// una frase: «vamos a usar esta línea de diseño a partir de ahora para todas
// las apps y pantallas». Por eso vive aquí, en piezas que usan todas las
// pantallas, y no dentro de Compra. Las reglas están en
// diseno/linea-de-diseno.md; en una frase:
//
//   borde de 2 px + sombra dura de 2 px = una cosa que se puede tocar
//   negro entero                        = hecho (o, en el inicio, elegido)
//   entre corchetes y en monoespaciada  = un dato del sistema
#define GRUESO 2
#define SOMBRA 2
#define HUECO_TARJETAS 8

// La fuente del porcentaje de batería. Va aquí y no en la maqueta porque no es
// una decisión de maqueta: la pila se lee de un vistazo o no sirve de nada.
extern const n0_fuente_t n0_fuente_pila;
extern const n0_fuente_t n0_fuente_mes, n0_fuente_mes_titulo;  // solo las usa el calendario
extern const n0_fuente_t n0_fuente_titular, n0_fuente_papel_dato;  // las Noticias, en todos los temas

static void visto(n0_lienzo_t *l, n0_rect_t c, uint8_t tinta);
static int16_t base_en(const n0_fuente_t *f, int16_t cy);

static const n0_fuente_t *f_fuerte(const n0_maqueta_t *m) {
    return m->f_fuerte ? m->f_fuerte : m->f_cuerpo;
}
static const n0_fuente_t *f_valor(const n0_maqueta_t *m) {
    return m->f_valor ? m->f_valor : m->f_cuerpo;
}

void n0_mayusculas(char *dst, int cap, const char *src) {
    if (!dst || cap <= 0) return;
    int o = 0;
    for (int i = 0; src && src[i];) {
        uint32_t cp = 0;
        int k = n0_utf8(src + i, &cp);
        if (k <= 0 || o + k >= cap) break;
        for (int j = 0; j < k; j++) dst[o + j] = src[i + j];
        if (cp >= 'a' && cp <= 'z') dst[o] = (char)(src[i] - 32);
        // De à (U+E0) a þ (U+FE) la mayúscula está 32 más abajo en el mismo
        // segundo byte. La excepción es U+F7, que es el signo de dividir.
        else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7)
            dst[o + 1] = (char)((unsigned char)src[i + 1] - 32);
        o += k;
        i += k;
    }
    dst[o] = 0;
}

// El tema con el que se está pintando. Lo pone n0_render: lo miran las cuatro piezas de
// abajo, que se llaman desde sesenta sitios.
static const n0_maqueta_t DE_FABRICA;
static const n0_maqueta_t *g_tema = &DE_FABRICA;

// Las portadas, que en un tema en negro no se invierten con lo demás.
static n0_rect_t g_fotos[N0_LIBROS_POR_PAGINA];
static int g_n_fotos;

static void disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t tinta);
static void anillo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t va_mil,
                   bool trama, uint8_t tinta);
static void agrisar(n0_lienzo_t *l, n0_rect_t r);
static void linea_punteada(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t paso);

// Los temas donde lo hecho se apaga en vez de ponerse en negativo.
static bool suave(void) { return g_tema->cajas == N0_CAJA_GRUPO || g_tema->cajas == N0_CAJA_CHAPA || g_tema->cajas == N0_CAJA_MAR || g_tema->cajas == N0_CAJA_SURCO || g_tema->cajas == N0_CAJA_CARTELA || g_tema->cajas == N0_CAJA_LOSA; }
static bool marino(void) { return g_tema->cajas == N0_CAJA_MAR; }
static bool vinilo(void) { return g_tema->cajas == N0_CAJA_SURCO; }
// Los que reparten la pantalla igual: sin cajas y con el inicio de noche.
static bool nazari(void) { return g_tema->cajas == N0_CAJA_CARTELA; }
static bool petreo(void) { return g_tema->cajas == N0_CAJA_LOSA; }
static bool suelto(void) { return marino() || vinilo() || nazari() || petreo(); }
// Los dos ordenadores: iconos a píxeles gordos y las filas dentro de una sola caja.
static bool antiguo(void) { return g_tema->cajas == N0_CAJA_VENTANA || g_tema->cajas == N0_CAJA_BISEL; }

static void dibujo(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta) {
    if (antiguo() && caja.w >= 24) n0_icono_gordo(l, id, caja, tinta);
    else n0_icono(l, id, caja, tinta);
}

// La forma del cuadro de la S, que es la de las cajas del tema.
static int forma_logo(void) {
    switch (g_tema->cajas) {
        case N0_CAJA_SOMBRA: return N0_LOGO_MUESCA;
        case N0_CAJA_GRUPO: return N0_LOGO_REDONDO;
        case N0_CAJA_RAYA:
        case N0_CAJA_MAR:
        case N0_CAJA_CHAPA: return N0_LOGO_DISCO;
        default: return N0_LOGO_CUADRO;
    }
}

// UNA CAJA CON LA ESQUINA MORDIDA, un cuadrado de `q`: el píxel del logotipo.
static void mordida(n0_lienzo_t *l, n0_rect_t r, int16_t q, uint8_t v) {
    if (r.w <= 2 * q || r.h <= 2 * q) { n0_rect_lleno(l, r, v); return; }
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + q), r.y, (int16_t)(r.w - 2 * q), r.h}, v);
    n0_rect_lleno(l, (n0_rect_t){r.x, (int16_t)(r.y + q), r.w, (int16_t)(r.h - 2 * q)}, v);
}
static int16_t muerde(n0_rect_t r) { return r.h < 40 ? 3 : 4; }

// Un biselado: `hunde` lo mete hacia dentro.
static void bisel(n0_lienzo_t *l, n0_rect_t r, bool hunde) {
    n0_rect_lleno(l, r, N0_TINTA);
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + (hunde ? 3 : 1)), (int16_t)(r.y + (hunde ? 3 : 1)), (int16_t)(r.w - 4), (int16_t)(r.h - 4)}, N0_PAPEL);
}

// Un contorno de puntos de 2 px, y un mundo pequeño parado en él.
static void orbita_caja(n0_lienzo_t *l, n0_rect_t r) {
    const int16_t x1 = (int16_t)(r.x + r.w - 2), y1 = (int16_t)(r.y + r.h - 2);
    for (int16_t x = (int16_t)(r.x + 8); x <= x1 - 8; x = (int16_t)(x + 6)) {
        n0_rect_lleno(l, (n0_rect_t){x, r.y, 2, 2}, N0_TINTA);
        n0_rect_lleno(l, (n0_rect_t){x, y1, 2, 2}, N0_TINTA);
    }
    for (int16_t y = (int16_t)(r.y + 8); y <= y1 - 8; y = (int16_t)(y + 6)) {
        n0_rect_lleno(l, (n0_rect_t){r.x, y, 2, 2}, N0_TINTA);
        n0_rect_lleno(l, (n0_rect_t){x1, y, 2, 2}, N0_TINTA);
    }
    for (int k = 0; k < 4; k++)
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(k & 1 ? x1 - 3 : r.x + 3), (int16_t)(k & 2 ? y1 - 3 : r.y + 3), 2, 2}, N0_TINTA);
}

// Un fondo limpio para un texto que cae sobre el cielo.
static void placa(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t h) {
    if (g_tema->fondo >= N0_FONDO_CIELO)
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x - 6), (int16_t)(y - 3), (int16_t)(w + 12), (int16_t)(h + 6)}, N0_PAPEL);
}

// Un rótulo que viene en versales, dicho como una frase: solo la primera. Lo que ya trae
// minúsculas se respeta.
void n0_frase(char *dst, int cap, const char *src) {
    if (dst != src) snprintf(dst, (size_t)cap, "%s", src ? src : "");
    for (const char *q = dst; *q; q++)
        if (*q >= 'a' && *q <= 'z') return;
    for (int i = 0, n = 0; dst[i]; n++) {
        uint32_t cp = 0;
        const int k = n0_utf8(dst + i, &cp);
        if (k <= 0) return;
        if (n && cp >= 'A' && cp <= 'Z') dst[i] = (char)(dst[i] + 32);
        else if (n && cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) dst[i + 1] = (char)((unsigned char)dst[i + 1] + 32);
        i += k;
    }
}
static void en_medio(n0_lienzo_t *l, const n0_fuente_t *f, int16_t base, const char *s, uint8_t tinta);

// El texto de un nombre o de un título, como lo quiera el tema.
static void rotular(char *dst, int cap, const char *src) {
    if (g_tema->minusculas) snprintf(dst, (size_t)cap, "%s", src ? src : "");
    else n0_mayusculas(dst, cap, src);
}

static void marco(n0_lienzo_t *l, n0_rect_t r, uint8_t tinta) {
    for (int16_t g = 0; g < GRUESO; g++)
        n0_rect_borde(l, (n0_rect_t){(int16_t)(r.x + g), (int16_t)(r.y + g),
                                     (int16_t)(r.w - 2 * g), (int16_t)(r.h - 2 * g)}, tinta);
}

#define RADIO_GRUPO(r) ((int16_t)((r).h < 60 ? 14 : 22))
// La caja de todo: relleno, borde y sombra desplazada, sin difuminar porque
// aquí no hay con qué. `r` es la caja SIN la sombra, que sale por fuera.
#define HILO (g_tema->cajas == N0_CAJA_GRUPO ? 2 : 1)
static void hilo_redondo(n0_lienzo_t *l, n0_rect_t r, int16_t radio, bool negra) {
    n0_rect_redondo(l, r, radio, N0_TINTA);
    if (!negra)
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + HILO), (int16_t)(r.y + HILO), (int16_t)(r.w - 2 * HILO), (int16_t)(r.h - 2 * HILO)},
                (int16_t)(radio - HILO), N0_PAPEL);
}

static bool g_inicio;  // se está pintando el inicio
#define RADIO_MAR(r) ((r).h < 36 ? (int16_t)((r).h / 2) : 18)
#define RADIO_SURCO(r) ((r).w < 60 ? ((r).h < 40 ? 6 : 12) : (r).h < 52 ? (int16_t)((r).h / 2) : 24)
static bool g_opcion;  // las respuestas de un test: todas iguales, sean de una línea o de tres
static void tarjeta(n0_lienzo_t *l, n0_rect_t r, bool negra) {
    const bool grande = r.h > 80 && r.w > 200 && !g_opcion;
    switch (g_tema->cajas) {
        case N0_CAJA_REDONDA:
            // Sin caja: la separan el sitio y la letra. Salvo un cuadro que hay que contar.
            if (r.w <= 40 && r.h <= 40) {
                n0_rect_redondo(l, r, 11, N0_TINTA);
                if (!negra) n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(r.w - 4), (int16_t)(r.h - 4)}, 9, N0_PAPEL);
                return;
            }
            n0_rect_redondo(l, r, 11, negra ? N0_TINTA : N0_PAPEL);
            return;
        case N0_CAJA_RAYA:
            n0_rect_lleno(l, r, negra ? N0_TINTA : N0_PAPEL);
            if (negra) return;
            if (r.w > 200) {  // un filete: grueso donde empieza algo, fino donde acaba
                if (grande) n0_rect_lleno(l, (n0_rect_t){r.x, r.y, r.w, 3}, N0_TINTA);
                n0_hlinea(l, r.x, (int16_t)(r.y + r.h - 1), r.w, N0_TINTA);
            } else if (r.h >= 48) {  // una columna: la raya va entre ella y la anterior
                if (r.x > 60) n0_vlinea(l, (int16_t)(r.x - (r.w > 80 ? 7 : 5)), (int16_t)(r.y + 4), (int16_t)(r.h - 8), N0_TINTA);
            } else {
                n0_rect_borde(l, r, N0_TINTA);
            }
            return;
        case N0_CAJA_GRUPO:
            hilo_redondo(l, r, RADIO_GRUPO(r), negra);
            return;
        case N0_CAJA_MAR:
            if (!negra && grande && g_inicio) return;  // debajo está el agua
            if (!negra && (grande || (r.w > 400 && !g_opcion))) n0_rect_lleno(l, r, N0_PAPEL);
            else hilo_redondo(l, r, RADIO_MAR(r), negra);
            return;
        case N0_CAJA_SURCO:
            if (!negra && grande && g_inicio) return;
            if (negra) n0_rect_redondo(l, r, RADIO_SURCO(r), N0_TINTA);
            else {
                n0_rect_lleno(l, r, N0_PAPEL);
                if (!grande && (r.w <= 400 || g_opcion)) hilo_redondo(l, r, RADIO_SURCO(r), false);
            }
            return;
        case N0_CAJA_CARTELA:
            if (!negra && grande && g_inicio) return;
            if (negra) n0_patio_cartela(l, r, N0_TINTA);
            else {
                n0_rect_lleno(l, r, N0_PAPEL);
                if (!grande && (r.w <= 400 || g_opcion)) n0_patio_marco(l, r, N0_TINTA);
            }
            return;
        case N0_CAJA_LOSA:
            if (!negra && grande && g_inicio) return;
            if (negra) n0_menhir_losa(l, r, N0_TINTA);
            else {
                n0_rect_lleno(l, r, N0_PAPEL);
                if (!grande && (r.w <= 400 || g_opcion)) n0_menhir_marco(l, r, N0_TINTA);
            }
            return;
        case N0_CAJA_BISEL:
            if (negra) n0_rect_lleno(l, r, N0_TINTA);
            else bisel(l, r, false);
            return;
        case N0_CAJA_CHAPA:
            if (grande && !negra) {
                n0_rect_lleno(l, r, N0_PAPEL);
                orbita_caja(l, r);
                return;
            }
            n0_rect_redondo(l, r, 9, N0_TINTA);
            if (!negra) n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(r.w - 4), (int16_t)(r.h - 4)}, 7, N0_PAPEL);
            return;
        case N0_CAJA_VENTANA: {
            const int16_t s = grande ? 4 : 2;
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + s), (int16_t)(r.y + s), r.w, r.h}, N0_TINTA);
            n0_rect_lleno(l, r, negra ? N0_TINTA : N0_PAPEL);
            marco(l, r, N0_TINTA);
            return;
        }
        default: {
            const int16_t q = muerde(r), s = r.h < 40 ? 3 : 4;
            mordida(l, (n0_rect_t){(int16_t)(r.x + s), (int16_t)(r.y + s), r.w, r.h}, q, N0_TINTA);
            mordida(l, r, q, N0_TINTA);
            if (!negra) mordida(l, (n0_rect_t){(int16_t)(r.x + GRUESO), (int16_t)(r.y + GRUESO), (int16_t)(r.w - 2 * GRUESO), (int16_t)(r.h - 2 * GRUESO)}, q, N0_PAPEL);
        }
    }
}

static void invertir_redonda(n0_lienzo_t *l, n0_rect_t r, int16_t radio) {
    if (vinilo()) radio = RADIO_SURCO(r);
    if (nazari()) { n0_patio_invertir(l, r); return; }
    if (petreo()) { n0_menhir_invertir(l, r); return; }
    for (int16_t y = 0; y < r.h; y++) {
        const int16_t q = n0_quita_esquina(r, radio, y);
        n0_invertir(l, (n0_rect_t){(int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), 1});
    }
}

// Pone en negativo lo de dentro de una `tarjeta`, siguiendo sus esquinas. Con `alto` menor
// que ella, solo la parte de arriba.
static void invertir_tarjeta(n0_lienzo_t *l, n0_rect_t r, int16_t alto) {
    const int c = g_tema->cajas;
    if (c == N0_CAJA_SURCO) {
        for (int16_t y = 0; y < r.h && y < alto; y++) {
            const int16_t q = n0_quita_esquina(r, RADIO_SURCO(r), y);
            n0_invertir(l, (n0_rect_t){(int16_t)(r.x + q), (int16_t)(r.y + y), (int16_t)(r.w - 2 * q), 1});
        }
        return;
    }
    if (c == N0_CAJA_CARTELA) {
        n0_patio_invertir(l, (n0_rect_t){r.x, r.y, r.w, alto < r.h ? alto : r.h});
        return;
    }
    if (c == N0_CAJA_LOSA) {
        n0_menhir_invertir(l, (n0_rect_t){r.x, r.y, r.w, alto < r.h ? alto : r.h});
        return;
    }
    const int16_t radio = c == N0_CAJA_REDONDA ? 11 : c == N0_CAJA_GRUPO ? RADIO_GRUPO(r) : c == N0_CAJA_CHAPA ? 9 : c == N0_CAJA_MAR ? RADIO_MAR(r) : 0;
    const int16_t g = c == N0_CAJA_REDONDA || c == N0_CAJA_RAYA || c == N0_CAJA_MAR ? 0 : GRUESO;
    const n0_rect_t d = {(int16_t)(r.x + g), (int16_t)(r.y + g), (int16_t)(r.w - 2 * g), (int16_t)(r.h - 2 * g)};
    for (int16_t y = 0; y < d.h && y < alto - 2 * g; y++) {
        int16_t q = radio ? n0_quita_esquina(d, (int16_t)(radio - g), y) : 0;
        if (c == N0_CAJA_SOMBRA && (y < muerde(r) || y >= d.h - muerde(r))) q = muerde(r);
        n0_invertir(l, (n0_rect_t){(int16_t)(d.x + q), (int16_t)(d.y + y), (int16_t)(d.w - 2 * q), 1});
    }
}

static void separador(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w);
// Una fila de una lista: una tarjeta, o con el tema de rayas, solo la de debajo.
static void fila(n0_lienzo_t *l, n0_rect_t r, bool negra) {
    if (g_tema->cajas == N0_CAJA_GRUPO) return;  // la caja es una para todas: ver `lista`
    if (g_tema->cajas == N0_CAJA_CHAPA) {  // cada fila, en su órbita
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x - 2), (int16_t)(r.y - 2), (int16_t)(r.w + 6), (int16_t)(r.h + 10)}, N0_PAPEL);
        // Si la lista llega hasta el campamento, no se dibuja medio campamento.
        const int16_t suelo = (int16_t)(l->alto - g_tema->margen_y - g_tema->alto_barra);
        if (r.y + r.h + 4 > suelo - 140 && r.y < suelo) n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(r.y - 2), l->ancho, (int16_t)(suelo - r.y + 2)}, N0_PAPEL);
        separador(l, r.x, (int16_t)(r.y + r.h + 4), (int16_t)(r.w + SOMBRA));
        return;
    }
    if (suelto()) {
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x - 2), (int16_t)(r.y - 2), (int16_t)(r.w + 6), (int16_t)(r.h + 10)}, N0_PAPEL);
        // Si la lista llega hasta el animal —o el disco—, se van: a medias no se dibujan.
        const int16_t suelo = (int16_t)(l->alto - g_tema->margen_y - g_tema->alto_barra), fin = (int16_t)(r.y + r.h + 6);
        if (fin > suelo - N0_MAR_ALTO && r.y < suelo) n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(r.y - 2), l->ancho, (int16_t)(suelo - r.y + 2)}, N0_PAPEL);
        separador(l, r.x, (int16_t)(r.y + r.h + 4), (int16_t)(r.w + SOMBRA));
        return;
    }
    if (g_tema->cajas != N0_CAJA_RAYA) {
        tarjeta(l, r, negra);
        return;
    }
    n0_rect_lleno(l, r, negra ? N0_TINTA : N0_PAPEL);
    n0_hlinea(l, r.x, (int16_t)(r.y + r.h + 4), (int16_t)(r.w + SOMBRA), N0_TINTA);
}

// Un botón de la barra.
static int16_t radio_boton(void) {
    if (vinilo()) return 24;
    return g_tema->cajas == N0_CAJA_REDONDA || g_tema->cajas == N0_CAJA_GRUPO || suelto() ? 14 : g_tema->cajas == N0_CAJA_VENTANA ? 8 : g_tema->cajas == N0_CAJA_CHAPA ? 9 : 0;
}
static void boton_de(n0_lienzo_t *l, n0_rect_t r) {
    switch (g_tema->cajas) {
        case N0_CAJA_MAR:
        case N0_CAJA_SURCO:
        case N0_CAJA_CARTELA:
        case N0_CAJA_LOSA:
        case N0_CAJA_REDONDA: return;  // solo la palabra
        case N0_CAJA_RAYA:             // y aquí, la raya con el de al lado
            if (r.x > 60) n0_vlinea(l, (int16_t)(r.x - 4), r.y, r.h, N0_TINTA);
            return;
        case N0_CAJA_GRUPO: hilo_redondo(l, r, 14, false); return;
        case N0_CAJA_VENTANA:
            n0_rect_redondo(l, r, 8, N0_TINTA);
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(r.w - 4), (int16_t)(r.h - 4)}, 6, N0_PAPEL);
            return;
        default: tarjeta(l, r, false);
    }
}
// El que se pulsa casi siempre, con otro cerco por fuera.
static void cerco_boton(n0_lienzo_t *l, n0_rect_t r) {
    const int16_t e = g_tema->cajas == N0_CAJA_VENTANA ? 3 : 2;
    const n0_rect_t c = {(int16_t)(r.x - e), (int16_t)(r.y - e), (int16_t)(r.w + 2 * e), (int16_t)(r.h + 2 * e)};
    if (g_tema->cajas == N0_CAJA_VENTANA) {
        n0_rect_redondo(l, c, 11, N0_TINTA);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(c.x + 2), (int16_t)(c.y + 2), (int16_t)(c.w - 4), (int16_t)(c.h - 4)}, 9, N0_PAPEL);
    } else {
        n0_rect_lleno(l, c, N0_TINTA);
    }
    boton_de(l, r);
}

// CUÁNTO VA DE ALGO, de 0 a 1000: lo leído de un libro, lo que queda de un rato. Cada tema
// la suya, y en todas lo mismo: lo lleno es lo que va.
static void barra_de(n0_lienzo_t *l, n0_rect_t r, int32_t mil) {
    if (mil < 0) mil = 0;
    if (mil > 1000) mil = 1000;
    const int16_t cy = (int16_t)(r.y + r.h / 2), va = (int16_t)(r.w * mil / 1000), x1 = (int16_t)(r.x + r.w);
    switch (g_tema->cajas) {
        case N0_CAJA_REDONDA:
        case N0_CAJA_GRUPO: {
            const int16_t tope = g_tema->cajas == N0_CAJA_GRUPO ? 14 : 8, h = r.h < tope ? r.h : tope;
            const n0_rect_t b = {r.x, (int16_t)(cy - h / 2), r.w, h};
            hilo_redondo(l, b, (int16_t)(h / 2), false);
            if (va > 0) n0_rect_redondo(l, (n0_rect_t){b.x, b.y, va < h ? h : va, h}, (int16_t)(h / 2), N0_TINTA);
            return;
        }
        case N0_CAJA_RAYA:
            n0_hlinea(l, r.x, cy, r.w, N0_TINTA);
            n0_vlinea(l, r.x, (int16_t)(cy - 4), 9, N0_TINTA);
            n0_vlinea(l, (int16_t)(x1 - 1), (int16_t)(cy - 4), 9, N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){r.x, (int16_t)(cy - 2), va, 5}, N0_TINTA);
            return;
        case N0_CAJA_BISEL: {
            // A bloques, como al copiar un archivo.
            const int16_t aire = r.h < 10 ? 2 : 3, paso = r.h > 20 ? 16 : 10;
            const int16_t sobra = (int16_t)((r.w - 2 * aire + 2) % paso);  // que el último quepa entero
            r.x = (int16_t)(r.x + sobra / 2);
            r.w = (int16_t)(r.w - sobra);
            n0_rect_lleno(l, r, N0_PAPEL);
            n0_rect_borde(l, r, N0_TINTA);
            for (int16_t x = (int16_t)(r.x + aire); x + paso - 2 <= r.x + r.w - aire && x - r.x < va; x = (int16_t)(x + paso))
                n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(r.y + aire), (int16_t)(paso - 2), (int16_t)(r.h - 2 * aire)}, N0_TINTA);
            return;
        }
        case N0_CAJA_MAR: {
            // Una línea de puntos, y la burbuja por donde va.
            const int16_t radio = r.h < 12 ? 4 : 7, x = (int16_t)(r.x + radio + (r.w - 2 * radio) * mil / 1000);
            linea_punteada(l, r.x, cy, r.w, 6);
            n0_rect_redondo(l, (n0_rect_t){r.x, (int16_t)(cy - 2), (int16_t)(x - r.x), 4}, 2, N0_TINTA);
            disco(l, x, cy, radio + 2, N0_PAPEL);
            disco(l, x, cy, radio, N0_TINTA);
            if (radio > 4) disco(l, x, cy, radio - 2, N0_PAPEL);
            return;
        }
        case N0_CAJA_SURCO: n0_surcos_onda(l, r, mil, N0_TINTA); return;
        case N0_CAJA_CARTELA: n0_patio_barra(l, r, mil, N0_TINTA); return;
        case N0_CAJA_LOSA: n0_menhir_muescas(l, r, mil, N0_TINTA); return;
        case N0_CAJA_CHAPA: {
            // Una órbita, y el mundo por donde va.
            const int16_t radio = r.h < 12 ? 4 : 6, x = (int16_t)(r.x + radio + (r.w - 2 * radio) * mil / 1000);
            linea_punteada(l, r.x, cy, r.w, 6);
            n0_rect_lleno(l, (n0_rect_t){r.x, (int16_t)(cy - 1), (int16_t)(x - r.x), 3}, N0_TINTA);
            disco(l, x, cy, radio + 2, N0_PAPEL);
            disco(l, x, cy, radio, N0_TINTA);
            if (radio > 4) disco(l, x - 2, cy - 2, 1, N0_PAPEL);
            return;
        }
        default: {
            const bool fina = g_tema->cajas == N0_CAJA_VENTANA;
            const int16_t aire = fina ? 3 : 4;
            if (r.h < 12) {  // sin sitio para el marco
                n0_hlinea(l, r.x, cy, r.w, N0_TINTA);
                n0_rect_lleno(l, (n0_rect_t){r.x, (int16_t)(cy - 1), va, 3}, N0_TINTA);
                return;
            }
            if (fina) n0_rect_borde(l, r, N0_TINTA);
            else marco(l, r, N0_TINTA);
            const int16_t lleno = (int16_t)((r.w - 2 * aire) * mil / 1000);
            if (lleno > 0)
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + aire), (int16_t)(r.y + aire), lleno, (int16_t)(r.h - 2 * aire)}, N0_TINTA);
        }
    }
}

// La raya entre dos cosas de una lista sin cajas.
static void separador(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w) {
    if (g_tema->cajas == N0_CAJA_BISEL) linea_punteada(l, x, y, w, 4);
    else if (marino()) {  // la luz se pierde al bajar: los puntos se van separando
        const int16_t paso = (int16_t)(3 + y / 90);
        for (int16_t i = 0; i < w; i = (int16_t)(i + paso)) n0_punto(l, (int16_t)(x + i), y, N0_TINTA);
    }
    else if (nazari()) n0_patio_hilo(l, x, y, w, N0_TINTA);
    else if (petreo()) n0_menhir_picado(l, x, y, w, N0_TINTA);
    else if (g_tema->cajas == N0_CAJA_CHAPA) {
        linea_punteada(l, x, y, w, 8);
        disco(l, x + w - 3, y, 3, N0_TINTA);
    } else n0_hlinea(l, x, y, w, N0_TINTA);
}

// Una ficha pequeña —el día de hoy, la inicial de una cita— con la forma del tema.
static void ficha(n0_lienzo_t *l, int16_t cx, int16_t cy, int16_t r, uint8_t tinta) {
    if (nazari()) { n0_patio_estrella(l, cx, cy, r + r / 5, 0, tinta); return; }
    if (petreo()) { n0_menhir_canto(l, cx, cy, r + 1, tinta); return; }
    if (g_tema->cajas == N0_CAJA_SOMBRA || suave()) {
        disco(l, cx, cy, r, tinta);
        return;
    }
    n0_rect_redondo(l, (n0_rect_t){(int16_t)(cx - r), (int16_t)(cy - r), (int16_t)(2 * r + 1), (int16_t)(2 * r + 1)},
                    g_tema->cajas == N0_CAJA_REDONDA ? (int16_t)(r / 2) : 0, tinta);
}

// Una banda negra de un renglón.
static void banda(n0_lienzo_t *l, n0_rect_t r) {
    if (vinilo()) { n0_rect_redondo(l, r, (int16_t)(r.h / 2), N0_TINTA); return; }
    if (nazari()) { n0_patio_cartela(l, r, N0_TINTA); return; }
    if (petreo()) { n0_menhir_losa(l, r, N0_TINTA); return; }
    n0_rect_redondo(l, r, g_tema->cajas == N0_CAJA_REDONDA || g_tema->cajas == N0_CAJA_GRUPO || marino() ? 9 :
                          g_tema->cajas == N0_CAJA_CHAPA ? 5 : 0, N0_TINTA);
}

// Una línea de 2 px de punto a punto, para la cabecera y el pie.
static void regla(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w) {
    const bool fina = g_tema->cajas == N0_CAJA_REDONDA || g_tema->cajas == N0_CAJA_VENTANA ||
                      g_tema->cajas == N0_CAJA_GRUPO || g_tema->cajas == N0_CAJA_BISEL;
    if (marino()) {
        n0_mar_ola(l, x, y, w, 2, N0_TINTA);
        return;
    }
    if (vinilo()) {
        n0_surcos_regla(l, x, y, w, N0_TINTA);
        return;
    }
    if (nazari()) {
        n0_patio_cenefa(l, x, (int16_t)(y - 4), w, N0_TINTA);
        return;
    }
    if (petreo()) {
        n0_menhir_surco(l, x, y, w, N0_TINTA);
        return;
    }
    if (g_tema->cajas == N0_CAJA_RAYA) {  // corondel de periódico: gruesa y fina
        n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(y - 3), w, 4}, N0_TINTA);
        n0_hlinea(l, x, (int16_t)(y + 3), w, N0_TINTA);
        return;
    }
    if (g_tema->cajas == N0_CAJA_CHAPA) {
        for (int16_t i = 0; i < w; i = (int16_t)(i + 6)) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + i), y, 2, 2}, N0_TINTA);
        return;
    }
    n0_rect_lleno(l, (n0_rect_t){x, y, w, (int16_t)(fina && g_tema->cajas != N0_CAJA_VENTANA ? 1 : GRUESO)}, N0_TINTA);
}

// Un triángulo de pasar página. `dir` -1 mira a la izquierda y 1 a la derecha.
// Se dibuja porque ninguna de las tipografías trae el glifo.
#define TRIANGULO_ANCHO 7
static void triangulo(n0_lienzo_t *l, int16_t x, int16_t cy, int dir) {
    for (int16_t k = 0; k < TRIANGULO_ANCHO; k++) {
        int16_t col = (int16_t)(dir < 0 ? x + k : x + TRIANGULO_ANCHO - 1 - k);
        n0_vlinea(l, col, (int16_t)(cy - k * 5 / 6), (int16_t)(2 * (k * 5 / 6) + 1), N0_TINTA);
    }
}

// La casilla de marcar, de 24 px. Marcada es un visto en negativo.
#define CASILLA 24
static void casilla(n0_lienzo_t *l, int16_t x, int16_t y, bool marcada, bool negativo) {
    n0_rect_t r = {x, y, CASILLA, CASILLA};
    uint8_t tinta = negativo ? N0_PAPEL : N0_TINTA;
    if (nazari()) {
        n0_patio_estrella(l, x + 12, y + 12, 15, 0, N0_TINTA);
        if (!marcada) n0_patio_estrella(l, x + 12, y + 12, 12, 0, N0_PAPEL);
        tinta = N0_PAPEL;
    } else if (petreo()) {  // un canto
        n0_menhir_canto(l, x + 12, y + 12, 13, N0_TINTA);
        if (!marcada) n0_menhir_canto(l, x + 12, y + 12, 11, N0_PAPEL);
        tinta = N0_PAPEL;
    } else if (vinilo() && !negativo) {  // un disco: por poner, o puesto
        disco(l, x + 12, y + 12, 12, N0_TINTA);
        disco(l, x + 12, y + 12, marcada ? 5 : 10, N0_PAPEL);
        if (marcada) disco(l, x + 12, y + 12, 1, N0_TINTA);
        return;
    } else if (suave()) {
        disco(l, x + 12, y + 12, 12, N0_TINTA);
        if (!marcada) disco(l, x + 12, y + 12, 10, N0_PAPEL);
        if (!marcada && marino())  // una burbuja, con su brillo
            for (int16_t k = 0; k < 5; k++) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 6 + (k < 2 ? 0 : k - 1)), (int16_t)(y + 10 - (k > 2 ? 4 : k + 1)), 2, 2}, N0_TINTA);
        tinta = N0_PAPEL;
    } else if (g_tema->cajas == N0_CAJA_REDONDA) {
        n0_rect_lleno(l, r, tinta);
        if (!marcada || negativo) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 2), (int16_t)(y + 2), CASILLA - 4, CASILLA - 4}, !tinta);
        else tinta = N0_PAPEL;
    } else if (g_tema->cajas == N0_CAJA_BISEL) {  // hundida
        n0_rect_lleno(l, r, tinta);
        const int16_t g = negativo ? 2 : 3;
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + g), (int16_t)(y + g), (int16_t)(CASILLA - g - (negativo ? 2 : 1)), (int16_t)(CASILLA - g - (negativo ? 2 : 1))}, !tinta);
    } else {
        const bool nitro = g_tema->cajas == N0_CAJA_SOMBRA;
        const int16_t g = nitro ? 3 : 2;
        mordida(l, r, nitro ? 3 : 0, tinta);
        mordida(l, (n0_rect_t){(int16_t)(x + g), (int16_t)(y + g), (int16_t)(CASILLA - 2 * g), (int16_t)(CASILLA - 2 * g)}, 0, !tinta);
    }
    if (!marcada) return;
    if (g_tema->cajas == N0_CAJA_SOMBRA || antiguo()) {  // el visto, a píxeles
        static const int8_t P[][2] = {{5, 11}, {7, 13}, {9, 15}, {11, 13}, {13, 11}, {15, 9}, {17, 7}};
        for (int k = 0; k < 7; k++) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + P[k][0] - 1), (int16_t)(y + P[k][1] - 2), 3, 4}, tinta);
        return;
    }
    for (int16_t g = 0; g < 3; g++) {
        // Más grueso que el visto del teclado: uno fino en blanco sobre
        // negro se cierra solo en este panel.
        n0_linea(l, (int16_t)(x + 5), (int16_t)(y + 11 + g), (int16_t)(x + 10), (int16_t)(y + 16 + g), tinta);
        n0_linea(l, (int16_t)(x + 10), (int16_t)(y + 16 + g), (int16_t)(x + 18), (int16_t)(y + 6 + g), tinta);
    }
}

// En Outer Wilds, lo que está por hacer es un mundo: uno de cinco, según la altura.
static void mundo_de_fila(n0_lienzo_t *l, int16_t cx, int16_t cy) {
    static const uint8_t CUAL[] = {N0_ASTRO_LUMBRE, N0_ASTRO_GIGANTE, N0_ASTRO_LUNA, N0_ASTRO_HUECO, N0_ASTRO_ZARZA};
    n0_cielo_astro(l, CUAL[cy / 64 % 5], cx, cy, 12, N0_TINTA);
}

static void linea_punteada(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t paso) {
    for (int16_t i = 0; i < w; i += paso) {
        int16_t t = (int16_t)(w - i < paso / 2 ? w - i : paso / 2);
        if (t > 0) n0_hlinea(l, (int16_t)(x + i), y, t, N0_TINTA);
    }
}

static void linea_vertical_punteada(n0_lienzo_t *l, int16_t x, int16_t y, int16_t h) {
    for (int16_t k = 0; k < h; k = (int16_t)(k + 4)) n0_punto(l, x, (int16_t)(y + k), N0_TINTA);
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

// EL RELIEVE DEL FONDO. Curvas de nivel punteadas, como las de la maqueta.
//
// Se calcula y no se guarda como imagen: 48 KB de flash por un adorno son
// muchos. Es ruido de valores con enteros —una rejilla de alturas inventadas,
// interpolada— y se pinta un punto donde la altura cruza un escalón. No hay
// azar: sale SIEMPRE el mismo dibujo, y tiene que ser así, porque un fondo que
// cambiara entre dos pintados obligaría a refrescar la pantalla entera cada
// vez que se mueve el cursor.
//
// El mapa se calcula una vez y se queda: un bit por celda de 4 px.
#define REL_CELDA 4
#define REL_COLS 120
#define REL_FILAS 200
#define REL_PASO 20   // celdas entre dos alturas de la rejilla
static uint8_t g_relieve[REL_COLS / 8 * REL_FILAS];
static bool g_relieve_hecho;

static int32_t altura_nudo(int32_t x, int32_t y) {
    // Se repite cada REL_FILAS hacia abajo.
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)(y % (REL_FILAS / REL_PASO)) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (int32_t)((h ^ (h >> 16)) & 1023u);
}

static int32_t altura(int32_t cx, int32_t cy) {
    int32_t x = cx / REL_PASO, y = cy / REL_PASO;
    int32_t fx = cx % REL_PASO, fy = cy % REL_PASO;
    // Curva suave (3t² - 2t³) en 0..1024: con la recta se verían las esquinas
    // de la rejilla y dejaría de parecer un mapa.
    int32_t p2 = REL_PASO * REL_PASO, p3 = p2 * REL_PASO;
    int32_t sx = (3 * fx * fx * REL_PASO - 2 * fx * fx * fx) * 1024 / p3;
    int32_t sy = (3 * fy * fy * REL_PASO - 2 * fy * fy * fy) * 1024 / p3;
    int32_t a = altura_nudo(x, y), b = altura_nudo(x + 1, y);
    int32_t c = altura_nudo(x, y + 1), d = altura_nudo(x + 1, y + 1);
    int32_t arriba = a + (b - a) * sx / 1024, abajo = c + (d - c) * sx / 1024;
    return arriba + (abajo - arriba) * sy / 1024;
}

static void relieve(n0_lienzo_t *l, int16_t y0, int16_t y1) {
    if (g_tema->fondo != N0_FONDO_RELIEVE) {
        // Cada cuántas filas y cada cuántas columnas va un punto, al tresbolillo.
        const int16_t f = 8, c = 16;  // uno de cada 128: se ve escritorio y apenas deja fantasma
        for (int16_t y = (int16_t)((y0 + f - 1) / f * f); y < y1; y = (int16_t)(y + f))
            for (int16_t x = (int16_t)(y / f & 1 ? f : 0); x < l->ancho; x = (int16_t)(x + c)) n0_punto(l, x, y, N0_TINTA);
        return;
    }
    const int32_t ESCALON = 110;
    if (!g_relieve_hecho) {
        for (int32_t y = 0; y < REL_FILAS; y++)
            for (int32_t x = 0; x < REL_COLS; x++) {
                int32_t n = altura(x, y) / ESCALON;
                if (n != altura(x + 1, y) / ESCALON || n != altura(x, y + 1) / ESCALON)
                    g_relieve[y * (REL_COLS / 8) + x / 8] |= (uint8_t)(0x80u >> (x % 8));
            }
        g_relieve_hecho = true;
    }
    for (int16_t y = (int16_t)((y0 + REL_CELDA - 1) / REL_CELDA); y * REL_CELDA < y1; y++)
        for (int16_t x = 0; x < REL_COLS && x * REL_CELDA < l->ancho; x++) {
            int16_t f = (int16_t)(y % REL_FILAS);
            if (g_relieve[f * (REL_COLS / 8) + x / 8] & (0x80u >> (x % 8)))
                n0_punto(l, (int16_t)(x * REL_CELDA + 1), (int16_t)(y * REL_CELDA + 1), N0_TINTA);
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
    int16_t x = (int16_t)((m->margen_x - N0_ANCHO_CUNA) / 2);
    if (x < 1) x = 1;
    const n0_rect_t c = {x, fila.y, N0_ANCHO_CUNA, fila.h};
    const int16_t cy = (int16_t)(fila.y + fila.h / 2);
    // La marca, con la forma del tema. Nunca sale de estas diez columnas.
    if (m->cajas == N0_CAJA_REDONDA) n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(cy - 12), N0_ANCHO_CUNA, 24}, N0_TINTA);
    else if (m->cajas == N0_CAJA_MAR) {  // tres burbujas que suben
        n0_rect_redondo(l, (n0_rect_t){x, (int16_t)(cy + 5), 10, 10}, 5, N0_TINTA);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(x + 2), (int16_t)(cy - 7), 8, 8}, 4, N0_TINTA);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(x + 1), (int16_t)(cy - 17), 6, 6}, 3, N0_TINTA);
    }
    else if (m->cajas == N0_CAJA_CARTELA) n0_patio_rombo(l, x + N0_ANCHO_CUNA / 2, cy, N0_ANCHO_CUNA / 2, 18, N0_TINTA);
    else if (petreo()) n0_menhir_piedra(l, x, cy - 16, N0_ANCHO_CUNA, 32, N0_TINTA);
    else if (vinilo()) n0_surcos_toca(l, x, cy, N0_ANCHO_CUNA, 20, N0_TINTA);
    else if (m->cajas == N0_CAJA_VENTANA)
        for (int16_t k = 0; k < N0_ANCHO_CUNA; k = (int16_t)(k + 2)) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + k), (int16_t)(cy - 12 + k * 6 / 5), 2, (int16_t)(24 - 2 * (k * 6 / 5))}, N0_TINTA);
    else if (suave()) n0_rect_redondo(l, c, N0_ANCHO_CUNA / 2, N0_TINTA);
    else n0_rect_lleno(l, c, N0_TINTA);
}

static n0_rect_t g_radio;

// La batería: el número, el rayo si está cargando y la pila. La misma en el
// tablero y en la cabecera de las apps. Se alinea por la DERECHA, contra
// `x_der`, y devuelve dónde empieza lo que ha pintado.
static int16_t pila(n0_lienzo_t *l, const n0_fuente_t *fp, int16_t x_der, int16_t base,
                    const n0_nodo_t *t) {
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
    const char *bat = t->c ? t->c : "—";
    const n0_fuente_t *fb = t->c ? &n0_fuente_pila : fp;
    int16_t pilas_w = 30;
    int16_t aw = n0_texto_ancho(fb, bat);
    n0_rect_t caja = {(int16_t)(x_der - pilas_w), (int16_t)(base - 12), pilas_w, 14};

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

    n0_texto_pintar(l, fb, (int16_t)(x_der - pilas_w - 6 - hueco_rayo - aw),
                    (int16_t)(base), bat, N0_TINTA);
    if (g_tema->cajas == N0_CAJA_GRUPO) {
        // La del teléfono: redonda, con su pezón, y llena en proporción.
        const n0_rect_t b = {(int16_t)(caja.x - 1), (int16_t)(caja.y - 1), 28, 15};
        hilo_redondo(l, b, 5, false);
        n0_vlinea(l, (int16_t)(b.x + 29), (int16_t)(b.y + 5), 5, N0_TINTA);
        n0_vlinea(l, (int16_t)(b.x + 30), (int16_t)(b.y + 5), 5, N0_TINTA);
        if (t->sel >= 0)
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(b.x + 3), (int16_t)(b.y + 3), (int16_t)(2 + t->sel * 20 / 100), 9}, 3, N0_TINTA);
    } else {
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
    const int16_t x_izq = (int16_t)(x_der - pilas_w - 6 - hueco_rayo - aw);
    // El sitio del wifi, justo al lado y a múltiplo de ocho: es una ventana del panel.
    g_radio = (n0_rect_t){(int16_t)((x_izq - 6 - N0_RADIO_ANCHO) & ~7), (int16_t)(base - 15),
                          N0_RADIO_ANCHO, 16};
    return x_izq;
}

bool n0_radio_sitio(n0_rect_t *r) {
    *r = g_radio;
    return g_radio.w > 0 && g_radio.y >= 0;
}

void n0_radio_pintar(n0_lienzo_t *l, n0_rect_t r, bool encendida) {
    // Va suelto, sobre una pantalla que en un tema en negro ya está del revés.
    const uint8_t TINTA = g_tema->noche || g_tema->cabeza == N0_CABEZA_BARRA || g_tema->cabeza == N0_CABEZA_MARCA ? N0_PAPEL : N0_TINTA;
    n0_rect_lleno(l, r, TINTA ? N0_PAPEL : N0_TINTA);
    if (!encendida) return;
    // Un punto y dos arcos, en el ángulo recto que mira hacia arriba.
    const int cx = r.x + r.w / 2, cy = r.y + 14;
    for (int dy = 0; dy <= 12; dy++)
        for (int dx = -dy; dx <= dy; dx++) {
            const int d2 = dx * dx + dy * dy;
            if (d2 <= 6 || (d2 >= 26 && d2 <= 56) || (d2 >= 100 && d2 <= 156))
                n0_punto(l, (int16_t)(cx + dx), (int16_t)(cy - dy), TINTA);
        }
}

// LA CABECERA: franja blanca a sangre, el título en versales con su cuadradito,
// la batería a la derecha y la regla de 2 px.
//
// SIN FLECHA DE «ATRÁS». La maqueta la traía y estuvo unas horas: sin táctil
// parece un botón que no se puede pulsar, y lo quitó el autor al verla en el
// cristal. Salir sigue siendo la primera tecla de abajo en todas.
//
// Los tres botones de una ventana, pegados a `x1`. Devuelve dónde empiezan. Son de adorno.
static int16_t botones_ventana(n0_lienzo_t *l, int16_t x1, int16_t cy, int cuantos) {
    enum { LADO = 22 };
    int16_t x = x1;
    for (int k = 0; k < cuantos; k++) {
        x = (int16_t)(x - LADO - (k == 1 ? 3 : 0));
        const n0_rect_t b = {x, (int16_t)(cy - 10), LADO, 20};
        tarjeta(l, b, false);
        const int16_t cx = (int16_t)(x + LADO / 2 - 1), y = (int16_t)(cy - 1);
        if (k == 0) {
            for (int16_t g = 0; g < 2; g++) {
                n0_linea(l, (int16_t)(cx - 4 + g), (int16_t)(y - 4), (int16_t)(cx + 3 + g), (int16_t)(y + 3), N0_TINTA);
                n0_linea(l, (int16_t)(cx + 3 + g), (int16_t)(y - 4), (int16_t)(cx - 4 + g), (int16_t)(y + 3), N0_TINTA);
            }
        } else if (k == 1) {
            n0_rect_borde(l, (n0_rect_t){(int16_t)(cx - 5), (int16_t)(y - 5), 11, 10}, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx - 5), (int16_t)(y - 4), 11, N0_TINTA);
        } else {
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - 5), (int16_t)(y + 2), 7, 2}, N0_TINTA);
        }
    }
    return x;
}

static void cabecera(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *p, int16_t y0) {
    const bool ventana = m->cabeza == N0_CABEZA_BARRA, grande = m->cabeza == N0_CABEZA_GRANDE || m->cabeza == N0_CABEZA_LISA;
    const n0_fuente_t *f = ventana || grande || m->cabeza == N0_CABEZA_CENTRADA || m->cabeza >= N0_CABEZA_MAR ? m->f_titulo : f_fuerte(m);
    {  // un título que no cabe en grande va en la letra de las filas, y se lee entero
        char largo[96];
        rotular(largo, (int)sizeof(largo), p->a);
        if (f != f_fuerte(m) && n0_texto_ancho(f, largo) > l->ancho - m->margen_x - (ventana ? 200 : 130)) f = f_fuerte(m);
    }
    // Debajo de la regla queda aire hasta el cuerpo; eso ya no es franja.
    int16_t alto = (int16_t)(m->alto_cabecera - 8);
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, alto}, N0_PAPEL);
    if (!grande) regla(l, 0, (int16_t)(y0 + alto - GRUESO), l->ancho);
    int16_t cy = (int16_t)(y0 + (alto - GRUESO) / 2);

    int16_t base = (int16_t)(cy + n0_texto_subida(f, "X") / 2);
    pila(l, f_valor(m), (int16_t)(l->ancho - (ventana ? 84 : m->margen_x)), (int16_t)(cy + 7), p);

    int16_t x = m->margen_x;
    char titulo[96];
    rotular(titulo, (int)sizeof(titulo), p->a);
    if (m->cabeza == N0_CABEZA_MARCA) {
        n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(cy - 5), 10, 10}, N0_TINTA);
        x = (int16_t)(x + 18);
    } else if (m->cabeza == N0_CABEZA_PLANETA) {
        // Un mundo con su anillo de puntos.
        for (int16_t k = -13; k <= 13; k = (int16_t)(k + 2)) n0_punto(l, (int16_t)(x + 12 + k), (int16_t)(cy - k / 3), N0_TINTA);
        disco(l, x + 12, cy, 8, N0_PAPEL);
        disco(l, x + 12, cy, 7, N0_TINTA);
        disco(l, x + 9, cy - 2, 2, N0_PAPEL);
        x = (int16_t)(x + 34);
    } else if (m->cabeza == N0_CABEZA_CENTRADA || m->cabeza == N0_CABEZA_RAYAS) {
        // Centrado en la pantalla si la batería deja, y si no, en lo que queda.
        const int16_t tw = n0_texto_ancho(f, titulo), fin = (int16_t)(g_radio.x - 4);
        const bool rayas = m->cabeza == N0_CABEZA_RAYAS;
        if (rayas) {
            // Tres y no seis: una raya sí y otra no es lo que más fantasma deja en la tinta.
            for (int16_t k = 0; k < 3; k++)
                n0_rect_lleno(l, (n0_rect_t){6, (int16_t)(cy - 9 + 8 * k), (int16_t)(fin - 6), 2}, N0_TINTA);
            // El cuadrito de cerrar, que aquí es de adorno.
            n0_rect_t c = {16, (int16_t)(cy - 9), 18, 18};
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(c.x - 4), (int16_t)(c.y - 4), 26, 26}, N0_PAPEL);
            marco(l, c, N0_TINTA);
            x = 46;
        }
        int16_t tx = (int16_t)((l->ancho - tw) / 2);
        if (tx + tw > fin - 10) tx = (int16_t)(fin - 10 - tw);
        if (tx > x) x = tx;
        if (rayas) {
            int16_t hw = (int16_t)((tw < fin - x ? tw : fin - x) + 20);
            // Un cabo de rayas a la derecha parecería un fallo: o caben bien o ninguna.
            if (fin - (x - 10 + hw) < 24) hw = (int16_t)(fin - x + 10);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x - 10), (int16_t)(cy - 14), hw, 28}, N0_PAPEL);
        }
    }
    n0_texto_pintar_ancho(l, f, x, base, titulo, (int16_t)(g_radio.x - 4 - x), N0_TINTA);
    if (ventana) {
        n0_invertir(l, (n0_rect_t){3, (int16_t)(y0 + 3), (int16_t)(l->ancho - 6), (int16_t)(alto - 8)});
        botones_ventana(l, (int16_t)(l->ancho - 8), cy, 3);
    }
    // La de nitr0S, entera en negro: es el campo de color del panel web.
    if (m->cabeza == N0_CABEZA_MARCA) n0_invertir(l, (n0_rect_t){0, y0, l->ancho, (int16_t)(alto - GRUESO)});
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
    if (w > ancho - 4)
        n0_texto_pintar_ancho(l, f, (int16_t)(cx + 3), base, et, (int16_t)(ancho - 6), N0_TINTA);
    else
        n0_texto_pintar(l, f, (int16_t)(cx + (ancho - w) / 2), base, et, N0_TINTA);
}

static void barra_acciones(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                           int16_t barra, int16_t y0, int16_t pagina, int16_t paginas,
                           bool leyendo) {
    if (barra < 0) return;
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : m->f_cuerpo;
    int16_t ancho = (int16_t)((l->ancho - 2 * m->margen_x) / N0_BARRA_HUECOS);

    // Franja blanca a sangre, con la regla en el lado que toca el cuerpo.
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, m->alto_barra}, N0_PAPEL);
    const bool capsula = m->cajas == N0_CAJA_GRUPO, mar = suelto(), sin_caja = m->cajas == N0_CAJA_REDONDA || mar;
    if (!capsula && !sin_caja) regla(l, 0, y0, l->ancho);

    // DOS ALTURAS Y SIEMPRE LAS MISMAS: arriba el botón, con lo que hace
    // pulsarlo; debajo, sin caja, lo que hace MANTENERLO. Los botones no se
    // mueven de sitio según haya o no segunda línea, porque senan a cuatro
    // teclas de plástico que tampoco se mueven.
    const int16_t ALTO_BOTON = 28;
    int16_t yb = (int16_t)(y0 + (m->alto_barra - ALTO_BOTON - fb->alto_linea) / 2);
    int16_t cy = (int16_t)(yb + ALTO_BOTON / 2);
    int16_t base_1 = (int16_t)(cy + n0_texto_subida(fb, "X") / 2);
    int16_t base_2 = (int16_t)(yb + ALTO_BOTON + 4 + fb->ascenso);

    const n0_teclas_t *t = mapa(m);
    int16_t hueco_ant = -1, hueco_sig = -1;
    bool larga_en_paginas = false;
    bool letras = false;  // el teclado rápido
    for (int16_t i = v->nodos[0].hijo; i >= 0; i = v->nodos[i].hermano)
        letras = letras || (v->nodos[i].tipo == N0_NODO_ENTRADA && v->nodos[i].modo == 1);
    for (int16_t k = 0; k < N0_BARRA_HUECOS; k++) {
        int16_t tecla = (int16_t)(N0_TECLA_INF_1 + k);
        const char *corta = etiqueta_de(v, barra, t->corta[tecla]);
        const char *larga = NULL;
        // Mantener un botón es invisible si no se escribe. Solo sale si la
        // pantalla lo declara y si no es lo mismo que la pulsación corta: las
        // teclas de mover repiten, y «·Abajo» bajo «Abajo» sería ruido.
        if (t->larga[tecla] != t->corta[tecla])
            larga = etiqueta_de(v, barra, t->larga[tecla]);
        int16_t cx = (int16_t)(m->margen_x + k * ancho);

        if (corta && corta[0]) {
            bool ant = strcmp(corta, N0_ETQ_PAG_ANT) == 0;
            bool sig = strcmp(corta, N0_ETQ_PAG_SIG) == 0;
            n0_rect_t boton = {(int16_t)(cx + 1), yb, (int16_t)(ancho - BOTON_AIRE), ALTO_BOTON};
            // Sin página a la que ir, el botón se queda sin cuerpo: borde
            // punteado y sin sombra. La maqueta lo pone gris, y gris no hay.
            // Entre páginas se da la vuelta: solo sobran los botones si no hay más que una.
            bool muerto = !leyendo && (ant || sig) && paginas <= 1;
            const bool apagado = muerto && (capsula || sin_caja || m->cajas == N0_CAJA_BISEL || m->cajas == N0_CAJA_RAYA);
            const bool principal = !letras && t->corta[tecla] == N0_ACT_ELEGIR;
            if (apagado) {
                if (m->cajas == N0_CAJA_BISEL || m->cajas == N0_CAJA_RAYA) boton_de(l, boton);
            } else if (muerto) {
                caja_punteada(l, boton);
            } else if (principal && antiguo()) {
                cerco_boton(l, boton);
            } else if (!capsula) {
                boton_de(l, boton);
            }
            // En Limpio, una marca encima de la palabra hace de botón.
            if (sin_caja && !mar && !muerto) {
                const int16_t tw = principal ? 56 : 20;
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(boton.x + (boton.w - tw) / 2), y0, tw, 4}, N0_TINTA);
            }

            char txt[32];
            rotular(txt, (int)sizeof(txt), corta);
            if (ant || sig) {
                int16_t w = (int16_t)(n0_texto_ancho(fb, txt) + 6 + TRIANGULO_ANCHO);
                int16_t x = (int16_t)(boton.x + (boton.w - w) / 2);
                if (ant) {
                    hueco_ant = k;
                    triangulo(l, x, cy, -1);
                    n0_texto_pintar(l, fb, (int16_t)(x + TRIANGULO_ANCHO + 6), base_1, txt, N0_TINTA);
                } else {
                    hueco_sig = k;
                    n0_texto_pintar(l, fb, x, base_1, txt, N0_TINTA);
                    triangulo(l, (int16_t)(x + w - TRIANGULO_ANCHO), cy, 1);
                }
            } else {
                etiqueta_en(l, fb, boton.x, boton.w, base_1, txt);
                // La letra subrayada, como si hubiera teclado.
                const int16_t tw = n0_texto_ancho(fb, txt);
                uint32_t cp = 0;
                if (m->cajas == N0_CAJA_BISEL && tw <= boton.w - 4 && txt[0] != '-' && txt[0] != '+')
                    n0_hlinea(l, (int16_t)(boton.x + (boton.w - tw) / 2), (int16_t)(base_1 + 2),
                              (int16_t)(n0_texto_ancho_n(fb, txt, n0_utf8(txt, &cp)) - 1), N0_TINTA);
            }
            if (apagado)
                agrisar(l, (n0_rect_t){(int16_t)(boton.x + 4), (int16_t)(boton.y + 4), (int16_t)(boton.w - 8), (int16_t)(boton.h - 8)});
            // El de elegir, lleno: es el que se pulsa casi siempre. Si es una letra más, no.
            // La cápsula se da la vuelta al final, así que aquí en blanco es lo contrario.
            if (mar && principal) invertir_redonda(l, boton, 14);
            if (capsula && principal) invertir_redonda(l, (n0_rect_t){(int16_t)(boton.x + 2), (int16_t)(boton.y + 3), (int16_t)(boton.w - 4), (int16_t)(boton.h - 6)}, 11);
        }
        if (larga) {
            // El punto delante distingue «mantener» de «pulsar» sin gastar una
            // palabra.
            char buf[32];
            snprintf(buf, sizeof(buf), "·%s", larga);
            etiqueta_en(l, fb, cx, ancho, base_2, buf);
            if (k == hueco_ant || k == hueco_sig) larga_en_paginas = true;
        }
    }

    if (capsula) invertir_redonda(l, (n0_rect_t){m->margen_x, yb, (int16_t)(l->ancho - 2 * m->margen_x), ALTO_BOTON}, 14);

    // «PÁGINA 1 / 2», debajo de los dos botones que la cambian. En la maqueta
    // va entre ellos; aquí ANT y SIG son dos teclas seguidas, y entre ellas no
    // hay sitio sin despegar la etiqueta de su tecla.
    if (paginas > 0 && hueco_ant >= 0 && hueco_sig == hueco_ant + 1 && !larga_en_paginas) {
        char buf[32];
        const char *que = m->minusculas ? "Página" : "PÁGINA";
        for (int16_t i = v->nodos[0].hijo; i >= 0; i = v->nodos[i].hermano) {
            if (v->nodos[i].tipo == N0_NODO_FICHA) que = "App";
            if (v->nodos[i].tipo == N0_NODO_CLIMA) que = m->minusculas ? "Día" : "DÍA";
            if (v->nodos[i].tipo == N0_NODO_HORARIO || v->nodos[i].tipo == N0_NODO_SEMANA)
                que = m->minusculas ? "Semana" : "SEMANA";
        }
        snprintf(buf, sizeof(buf), "%s %d / %d", que, pagina + 1, paginas);
        etiqueta_en(l, fb, (int16_t)(m->margen_x + hueco_ant * ancho), (int16_t)(2 * ancho),
                    base_2, buf);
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

// El encabezado de un bloque: etiqueta en negativo y dato a la derecha. Lo
// usan el tablero de inicio y las listas de las apps, y está declarado aquí
// arriba porque la lista se pinta antes de que lo defina.
static int16_t rotulo(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                      int16_t w, const char *titulo, const char *contador);

// LA ESTANTERÍA: una lista cuyas filas son libros.
//
// Es una lista de verdad —lleva su selección, su página y su cuenta— y por eso
// entra por el mismo nodo que las demás; lo único que cambia es que cada fila
// es alta y lleva portada. Hacerlo así es lo que le da gratis la paginación,
// el cursor y la barra de acciones, que ya funcionan.
// SIN PORTADA SE COMPONE UNA, con el título dentro. Dice «este libro no trae portada» y no
// «aquí falta algo», y sirve para reconocerlo.
static void tapa_inventada(n0_lienzo_t *l, const n0_fuente_t *f, n0_rect_t t, const char *titulo) {
    int16_t x = (int16_t)(t.x + 12), y = (int16_t)(t.y + 14), w = (int16_t)(t.w - 22), h = (int16_t)(t.h - 28);
    const int16_t cx = (int16_t)(t.x + t.w / 2), x1 = (int16_t)(t.x + t.w), y1 = (int16_t)(t.y + t.h);
    uint32_t suma = 0;
    for (const char *q = titulo; *q; q++) suma = suma * 33 + (uint8_t)*q;
    switch (g_tema->cajas) {
        case N0_CAJA_REDONDA:
            n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(y1 - 18), 32, 4}, N0_TINTA);
            h = (int16_t)(h - 14);
            break;
        case N0_CAJA_RAYA:  // un libro viejo: orla y un rombo
            n0_rect_borde(l, (n0_rect_t){(int16_t)(t.x + 5), (int16_t)(t.y + 5), (int16_t)(t.w - 10), (int16_t)(t.h - 10)}, N0_TINTA);
            n0_rect_borde(l, (n0_rect_t){(int16_t)(t.x + 7), (int16_t)(t.y + 7), (int16_t)(t.w - 14), (int16_t)(t.h - 14)}, N0_TINTA);
            for (int16_t k = -6; k <= 6; k++) {
                const int16_t a = (int16_t)(6 - (k < 0 ? -k : k));
                n0_hlinea(l, (int16_t)(cx - a), (int16_t)(y1 - 28 + k), (int16_t)(2 * a + 1), N0_TINTA);
            }
            x = (int16_t)(x + 3);
            w = (int16_t)(w - 6);
            y = (int16_t)(y + 4);
            h = (int16_t)(h - 28);
            break;
        case N0_CAJA_VENTANA:  // un documento, con su esquina doblada
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x1 - 24), t.y, 24, 24}, N0_PAPEL);
            n0_linea(l, (int16_t)(x1 - 24), t.y, (int16_t)(x1 - 1), (int16_t)(t.y + 23), N0_TINTA);
            n0_vlinea(l, (int16_t)(x1 - 24), t.y, 24, N0_TINTA);
            n0_hlinea(l, (int16_t)(x1 - 24), (int16_t)(t.y + 23), 24, N0_TINTA);
            y = (int16_t)(y + 18);
            h = (int16_t)(h - 18);
            break;
        case N0_CAJA_GRUPO:  // una tapa lisa, en negro
            parrafo(l, f, titulo, x, y, w, h, NULL);
            n0_invertir(l, t);
            return;
        case N0_CAJA_BISEL:  // una ventanita
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(t.x + 3), (int16_t)(t.y + 3), (int16_t)(t.w - 6), 16}, N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x1 - 16), (int16_t)(t.y + 6), 10, 10}, N0_PAPEL);
            y = (int16_t)(y + 14);
            h = (int16_t)(h - 14);
            break;
        case N0_CAJA_MAR:  // el título, sobre el agua
            for (int16_t k = 0; k < 40; k++) n0_mar_ola(l, t.x, (int16_t)(y1 - 41 + k), t.w, k < 37 ? 1 : 0, N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){t.x, (int16_t)(y1 - 34), t.w, 34}, N0_TINTA);
            h = (int16_t)(h - 38);
            break;
        case N0_CAJA_SURCO: {  // cada tapa, su disco, asomando por una esquina
            const int32_t rd = 62 + (int32_t)(suma % 4) * 9;
            n0_recorte(l, (n0_rect_t){(int16_t)(t.x + 1), (int16_t)(t.y + 1), (int16_t)(t.w - 2), (int16_t)(t.h - 2)});
            n0_surcos_disco(l, suma % 2 ? x1 - 14 : t.x + 14, y1 - 8, rd, 20, suma % 2 ? -100 : 100, -80, N0_TINTA);
            n0_sin_recorte(l);
            h = (int16_t)(h - 60);
            break;
        }
        case N0_CAJA_CARTELA:  // cada tapa, su alicatado
            n0_patio_azulejos(l, (n0_rect_t){(int16_t)(t.x + 1), (int16_t)(y1 - 55), (int16_t)(t.w - 2), 54}, 18 + (int32_t)(suma % 3) * 6, cx, y1 - 28, 0, N0_TINTA);
            n0_hlinea(l, t.x, (int16_t)(y1 - 57), t.w, N0_TINTA);
            h = (int16_t)(h - 60);
            break;
        case N0_CAJA_LOSA:  // cada tapa, su grabado
            n0_recorte(l, (n0_rect_t){(int16_t)(t.x + 1), (int16_t)(t.y + 1), (int16_t)(t.w - 2), (int16_t)(t.h - 2)});
            n0_menhir_cazoleta(l, suma % 2 ? x1 - 42 : t.x + 40, y1 - 36, 24 + (int32_t)(suma % 3) * 6, 6 + (int32_t)(suma % 2) * 2, 2, N0_TINTA);
            n0_menhir_cazoleta(l, suma % 2 ? t.x + 22 : x1 - 22, y1 - 16 - (int32_t)(suma % 4) * 5, 8, 7, 2, N0_TINTA);
            n0_sin_recorte(l);
            h = (int16_t)(h - 60);
            break;
        case N0_CAJA_CHAPA:  // cada uno, un mundo
            n0_cielo_astro(l, N0_ASTRO_GEMELOS + (int)(suma % 5), cx, y1 - 36, 22, N0_TINTA);
            h = (int16_t)(h - 52);
            break;
        default:
            n0_vlinea(l, (int16_t)(t.x + 8), t.y, t.h, N0_TINTA);
            n0_vlinea(l, (int16_t)(t.x + 11), t.y, t.h, N0_TINTA);
            x = (int16_t)(t.x + 18);
            y = (int16_t)(t.y + 12);
            w = (int16_t)(t.w - 24);
            h = (int16_t)(t.h - 24);
    }
    parrafo(l, f, titulo, x, y, w, h, NULL);
}

static void estanteria(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                       int16_t nodo, int16_t y0, int16_t alto) {
    const n0_nodo_t *ln = &v->nodos[nodo];
    const int16_t ancho = (int16_t)(l->ancho - 2 * m->margen_x);
    if (ln->a && ln->a[0]) rotulo(l, f_valor(m), m->margen_x, y0, ancho, ln->a, ln->b);
    y0 = (int16_t)(y0 + m->alto_rotulo);
    alto = (int16_t)(alto - m->alto_rotulo);
    int16_t fpp = (int16_t)(alto / N0_LIBRO_ALTO);
    if (fpp < 1) fpp = 1;
    // El tope de la app, que es el de las portadas que se guardan a la vez.
    if (fpp > N0_LIBROS_POR_PAGINA) fpp = N0_LIBROS_POR_PAGINA;
    int16_t y = y0, idx = 0, pintadas = 0;

    // Solo se cuelgan los de esta página: pueden ser cientos.
    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        if (pintadas >= fpp || y + N0_LIBRO_ALTO > y0 + alto) break;
        const n0_nodo_t *b = &v->nodos[i];
        n0_rect_t caja = {m->margen_x, y, (int16_t)(ancho - SOMBRA),
                          N0_LIBRO_ALTO - HUECO_TARJETAS - SOMBRA};
        fila(l, caja, false);

        const n0_fuente_t *fp = f_valor(m);
        const n0_fuente_t *fn = f_fuerte(m);
        const char *titulo = b->a ? b->a : "";
        n0_rect_t tapa = {(int16_t)(caja.x + 9), (int16_t)(y + 9), N0_PORTADA_ANCHO,
                          N0_PORTADA_ALTO};
        if (b->sel >= 0 && b->sel < v->n_imagenes && v->imagenes[b->sel]) {
            const uint8_t *bits = v->imagenes[b->sel];
            const int16_t paso = (N0_PORTADA_ANCHO + 7) / 8;
            for (int16_t py = 0; py < N0_PORTADA_ALTO; py++)
                for (int16_t px = 0; px < N0_PORTADA_ANCHO; px++)
                    if (bits[py * paso + px / 8] & (0x80 >> (px % 8)))
                        n0_punto(l, (int16_t)(tapa.x + px), (int16_t)(tapa.y + py), N0_TINTA);
            if (g_n_fotos < N0_LIBROS_POR_PAGINA) g_fotos[g_n_fotos++] = tapa;
        } else {
            tapa_inventada(l, fp, tapa, titulo);
        }
        // El marco va SIEMPRE: es lo que dice dónde acaba el libro, y sin él una
        // portada clara se derrama sobre la tarjeta.
        n0_rect_borde(l, tapa, N0_TINTA);

        int16_t tx = (int16_t)(tapa.x + N0_PORTADA_ANCHO + 16);
        int16_t tw = (int16_t)(caja.x + caja.w - tx - 12);
        // El título entero, en los renglones que haga falta hasta tres.
        int16_t usado = 0;
        parrafo(l, fn, titulo, tx, (int16_t)(tapa.y + 2), tw, (int16_t)(3 * (fn->alto_linea + 4)),
                &usado);
        if (b->b && b->b[0])
            n0_texto_pintar_ancho(l, fp, tx, (int16_t)(tapa.y + 2 + usado + 2 + fp->ascenso), b->b,
                                  tw, N0_TINTA);

        // POR DÓNDE VAS: una barra y el número. La barra sola no sirve —a
        // medio libro, media barra y media barra se parecen demasiado— y el
        // número solo tampoco: lo que se mira de reojo es la barra. Sin empezar
        // y acabado se dicen con palabras, que son otra cosa que un 0 y un 100.
        char pct[24];
        if (b->pagina <= 0) snprintf(pct, sizeof(pct), "SIN EMPEZAR");
        else if (b->pagina >= 100) snprintf(pct, sizeof(pct), "TERMINADO");
        else snprintf(pct, sizeof(pct), "LEÍDO %d%%", b->pagina);
        if (g_tema->minusculas) n0_frase(pct, (int)sizeof(pct), pct);
        int16_t by = (int16_t)(tapa.y + N0_PORTADA_ALTO - 14);
        n0_texto_pintar(l, fp, tx, (int16_t)(by - 8 - fp->alto_linea + fp->ascenso), pct, N0_TINTA);
        barra_de(l, (n0_rect_t){tx, by, tw, 14}, b->pagina * 10);

        if (idx == ln->sel) acuse_seleccion(l, m, caja);
        y = (int16_t)(y + N0_LIBRO_ALTO);
        pintadas++;
    }
}

// Los renglones de un texto, `n` como mucho. Si no cabe se corta por una palabra y con
// puntos suspensivos: entero está al abrirlo.
static void renglones(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, int16_t x, int16_t y, int16_t w,
                      int n, int16_t salto) {
    uint32_t i = 0;
    for (int k = 0; k < n && s[i]; k++, y = (int16_t)(y + salto)) {
        uint32_t fin = i, sig = i;
        while (s[sig]) {
            while (s[sig] && s[sig] != ' ') sig++;
            if (n0_texto_ancho_n(f, s + i, (int)(sig - i)) > w) break;
            fin = sig;
            while (s[sig] == ' ') sig++;
        }
        uint32_t resto = fin;
        while (s[resto] == ' ') resto++;
        if (fin == i || (k == n - 1 && s[resto])) {
            n0_texto_pintar_ancho(l, f, x, (int16_t)(y + f->ascenso), s + i, w, N0_TINTA);
            return;
        }
        n0_texto_pintar_n(l, f, x, (int16_t)(y + f->ascenso), s + i, (int)(fin - i), N0_TINTA);
        for (i = fin; s[i] == ' ';) i++;
    }
}

// LOS TITULARES, COMO UN PERIÓDICO: sin cajas, con rayas entre uno y otro. Arriba de dónde
// sale y cuándo, el titular en letra de libro y cómo empieza. La que está sin leer lleva
// un cuadrado delante; la leída pierde la negrita.
static void lista_apps(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *ln, int16_t y, int16_t fin);
static void titulares(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                      const n0_nodo_t *ln, int16_t y, int16_t fin) {
    const int c = m->cajas;
    const n0_fuente_t *fd = c == N0_CAJA_SOMBRA ? &n0_fuente_papel_dato : f_valor(m);
    const n0_fuente_t *fe = m->f_resumen ? m->f_resumen : n0_letra(0);
    const int16_t fpp = n0_titulares_por_pagina(m, l->alto);
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x);
    int16_t idx = 0;
    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        if (idx < ln->pagina * fpp) continue;
        if (idx >= (ln->pagina + 1) * fpp || y + N0_TITULAR_ALTO > fin) break;
        const n0_nodo_t *f = &v->nodos[i];
        const bool leida = f->marca == N0_MARCA_HECHO;
        const n0_fuente_t *ft = leida ? (m->f_leida ? m->f_leida : n0_letra(2)) : m->f_titular ? m->f_titular : &n0_fuente_titular;
        const n0_rect_t caja = {x0, y, w, N0_TITULAR_ALTO - 8};
        const int16_t base = (int16_t)(y + fd->ascenso);
        int16_t x = x0;
        if (!leida) {
            const int16_t cy = (int16_t)(base - 6);
            if (c == N0_CAJA_BISEL) {  // un sobre sin abrir
                n0_rect_borde(l, (n0_rect_t){x, (int16_t)(cy - 6), 18, 13}, N0_TINTA);
                n0_linea(l, x, (int16_t)(cy - 6), (int16_t)(x + 8), (int16_t)(cy + 1), N0_TINTA);
                n0_linea(l, (int16_t)(x + 17), (int16_t)(cy - 6), (int16_t)(x + 9), (int16_t)(cy + 1), N0_TINTA);
                x = (int16_t)(x + 8);
            } else if (c == N0_CAJA_CHAPA) {
                n0_cielo_astro(l, N0_ASTRO_LUNA, x + 6, cy, 6, N0_TINTA);
            } else if (c == N0_CAJA_CARTELA) {
                n0_patio_estrella(l, x + 5, cy, 7, 0, N0_TINTA);
            } else if (c == N0_CAJA_LOSA) {
                n0_menhir_canto(l, x + 6, cy, 6, N0_TINTA);
            } else if (c == N0_CAJA_REDONDA || c == N0_CAJA_GRUPO || c == N0_CAJA_MAR || c == N0_CAJA_SURCO) {
                disco(l, x + 5, cy, 5, N0_TINTA);
            } else {
                n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(base - 11), 10, 10}, N0_TINTA);
            }
            x = (int16_t)(x + 18);
        }
        // «Fuente · 22 dic»: cada cosa a un lado.
        const char *det = f->b ? f->b : "", *punto = NULL;
        for (const char *p = det; (p = strstr(p, " · ")); p += 4) punto = p;
        const char *fecha = punto ? punto + 4 : det;
        n0_texto_pintar(l, fd, (int16_t)(x0 + w - n0_texto_ancho(fd, fecha)), base, fecha, N0_TINTA);
        if (punto) n0_texto_pintar_n(l, fd, x, base, det, (int)(punto - det), N0_TINTA);
        renglones(l, ft, f->a ? f->a : "", x0, (int16_t)(y + 26), w, 2, 32);
        if (f->c) {
            // Con el titular en un renglón, el resumen sube. Una letra pequeña se separa más.
            const int16_t baja = (int16_t)(fe->alto_linea < 24 ? 24 - fe->alto_linea + 2 : 0);
            const bool uno = n0_texto_ancho(ft, f->a) <= w;
            renglones(l, fe, f->c, x0, (int16_t)(y + (uno ? 60 : 92) + baja), w, uno ? 3 : 2, 27);
        }
        if (idx == ln->sel) acuse_seleccion(l, m, caja);
        y = (int16_t)(y + N0_TITULAR_ALTO);
        if (v->nodos[i].hermano >= 0 && idx + 1 < (ln->pagina + 1) * fpp)
            if (c != N0_CAJA_REDONDA) separador(l, x0, (int16_t)(y - 6), w);
    }
}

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
    // La etiqueta de sección, la misma que en la pantalla de inicio. Su hueco
    // se reserva SIEMPRE, la haya o no: el número de filas por página se
    // calculó contándolo (n0_filas_por_pagina), y las tarjetas tienen que
    // empezar a la misma altura en todas las pantallas.
    int16_t fpp = n0_filas_por_pagina(m, l->alto);
    const int16_t ancho = (int16_t)(l->ancho - 2 * m->margen_x);
    if (ln->a && ln->a[0]) rotulo(l, f_valor(m), m->margen_x, y0, ancho, ln->a, ln->b);
    const int16_t fin = (int16_t)(y0 + alto);
    int16_t y = (int16_t)(y0 + m->alto_rotulo);
    if (ln->modo == N0_LISTA_TITULARES) {
        titulares(l, v, m, ln, y, fin);
        return;
    }
    if (ln->modo == N0_LISTA_APPS) {
        lista_apps(l, v, m, ln, y0, fin);
        return;
    }

    const n0_fuente_t *fn = f_fuerte(m);
    const n0_fuente_t *fv = f_valor(m);
    const bool casillas = ln->modo == N0_LISTA_MARCA;
    // Fuera de las listas de marcar, el hueco de la marca solo existe si
    // alguna fila la lleva: si no, el texto empieza donde empieza la tarjeta.
    bool sangrar = casillas;
    for (int16_t i = ln->hijo; i >= 0 && !sangrar; i = v->nodos[i].hermano)
        if (v->nodos[i].marca != N0_MARCA_NINGUNA || v->nodos[i].d) sangrar = true;
    const int16_t sangria = casillas ? m->sangria_marca : (int16_t)(ln->hijo >= 0 && v->nodos[ln->hijo].d ? 52 : sangrar ? 34 : 14);

    int16_t idx = 0;
    int16_t pintadas = 0;
    const bool grupo = m->cajas == N0_CAJA_GRUPO, junta = grupo || antiguo(), abre = grupo && ln->modo == N0_LISTA_ABRE && ln->sel >= 0;
    if (junta) {
        int16_t n = 0;
        for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano) n++;
        n = (int16_t)(n - ln->pagina * fpp);
        if (n > fpp) n = fpp;
        while (n > 0 && y + n * m->alto_fila > fin) n--;
        const n0_rect_t todas = {m->margen_x, (int16_t)(y - 5), (int16_t)(ancho - (m->cajas == N0_CAJA_VENTANA ? 4 : 0)), (int16_t)(n * m->alto_fila + (grupo ? 0 : 2))};
        if (n > 0) {
            if (grupo) hilo_redondo(l, todas, 22, false);
            else if (m->cajas == N0_CAJA_BISEL) bisel(l, todas, true);
            else tarjeta(l, todas, false);
        }
        for (int16_t k = 1; k < n; k++)
            if (m->cajas == N0_CAJA_BISEL) linea_punteada(l, (int16_t)(todas.x + 3), (int16_t)(y - 5 + k * m->alto_fila), (int16_t)(todas.w - 4), 4);
            else if (!grupo) n0_hlinea(l, todas.x, (int16_t)(y - 5 + k * m->alto_fila), todas.w, N0_TINTA);
            else n0_hlinea(l, (int16_t)(m->margen_x + sangria), (int16_t)(y - 5 + k * m->alto_fila), (int16_t)(ancho - sangria), N0_TINTA);
    }
    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        if (ln->pagina > 0 && idx < ln->pagina * fpp) continue;
        if (pintadas >= fpp || y + m->alto_fila > fin) break;
        const n0_nodo_t *f = &v->nodos[i];

        n0_rect_t caja = {m->margen_x, y, (int16_t)(ancho - SOMBRA),
                          (int16_t)(m->alto_fila - HUECO_TARJETAS - SOMBRA)};
        // LO HECHO VA EN NEGATIVO Y TACHADO, la tarjeta entera. Por eso el
        // cursor no puede ser una inversión: serían la misma sen para dos
        // cosas distintas. El cursor es la cuña del margen.
        const bool hecha = casillas && f->marca == N0_MARCA_HECHO;
        const bool negra = hecha && !suave() && m->cajas != N0_CAJA_REDONDA;
        const uint8_t tinta = negra ? N0_PAPEL : N0_TINTA;
        if (!junta) fila(l, caja, negra);
        else if (negra) n0_rect_lleno(l, (n0_rect_t){(int16_t)(caja.x + 2), (int16_t)(caja.y - 5), (int16_t)(ancho - (m->cajas == N0_CAJA_VENTANA ? 8 : 4)), (int16_t)(m->alto_fila + 1)}, N0_TINTA);

        const int16_t cy = (int16_t)(caja.y + caja.h / 2);
        const int16_t base = (int16_t)(cy + n0_texto_subida(fn, "X") / 2);
        if (casillas) {
            if (m->cajas == N0_CAJA_CHAPA && !hecha) mundo_de_fila(l, (int16_t)(caja.x + 22), cy);
            else casilla(l, (int16_t)(caja.x + 10), (int16_t)(cy - CASILLA / 2), hecha, negra);
        } else if (f->d && grupo) {
            // En blanco sobre su cuadradito.
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(caja.x + 9), (int16_t)(cy - 17), 34, 34}, 9, N0_TINTA);
            dibujo(l, f->d, (n0_rect_t){(int16_t)(caja.x + 14), (int16_t)(cy - 12), 24, 24}, N0_PAPEL);
        } else if (f->d) {
            dibujo(l, f->d, (n0_rect_t){(int16_t)(caja.x + 12), (int16_t)(cy - 14), 28, 28}, N0_TINTA);
        } else if (f->marca == N0_MARCA_HECHO) {
            visto(l, (n0_rect_t){(int16_t)(caja.x + 6), (int16_t)(cy - 12), 24, 24}, N0_TINTA);
        } else if (f->marca != N0_MARCA_NINGUNA) {
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(caja.x + 14), (int16_t)(cy - 4), 8, 8}, N0_TINTA);
        }

        // EN LAS LISTAS DE MARCAR EL NOMBRE VA EN VERSALES; en las demás, tal
        // cual viene. No es capricho: en la lista de redes, «MiCasa» y
        // «MICASA» son dos redes distintas.
        char versales[128];
        const char *txt = f->a ? f->a : "";
        if (casillas) {
            rotular(versales, (int)sizeof(versales), txt);
            txt = versales;
        }

        // Reparto del ancho entre el nombre y su dato. Cada uno pide lo que
        // mide y solo se acota si los dos juntos no caben; entonces les toca
        // media fila, pero el que necesita menos de su mitad cede el resto.
        const int16_t SEPARACION = 10;
        const int16_t RESPIRO = 12;
        const int16_t borde = (int16_t)(caja.x + caja.w - RESPIRO - (abre ? 14 : 0));
        if (abre)
            for (int16_t g = 0; g < 2; g++) {
                n0_linea(l, (int16_t)(borde + 8 + g), (int16_t)(cy - 6), (int16_t)(borde + 14 + g), cy, N0_TINTA);
                n0_linea(l, (int16_t)(borde + 14 + g), cy, (int16_t)(borde + 8 + g), (int16_t)(cy + 6), N0_TINTA);
            }
        const int16_t tx = (int16_t)(caja.x + sangria);
        // El dato puede traer dos renglones: la hora y cada cuánto se repite.
        const char *dos = f->b ? strchr(f->b, '\n') : NULL;
        char uno[48];
        const char *dato = f->b;
        if (dos) {
            snprintf(uno, sizeof(uno), "%.*s", (int)(dos - f->b), f->b);
            dato = uno;
            dos++;
        }
        int16_t w_sec = (dato && dato[0]) ? n0_texto_ancho(fv, dato) : 0;
        if (dos && n0_texto_ancho(fv, dos) > w_sec) w_sec = n0_texto_ancho(fv, dos);
        int16_t w_pri = n0_texto_ancho(fn, txt);
        int16_t hueco = (int16_t)(borde - tx);
        if (w_sec > 0) {
            int16_t sobra = (int16_t)(hueco - SEPARACION);
            int16_t mitad = (int16_t)(sobra / 2);
            if (w_pri + w_sec <= sobra || w_sec <= mitad) {
                hueco = (int16_t)(sobra - w_sec);
            } else if (w_pri <= mitad) {
                hueco = w_pri;
                w_sec = (int16_t)(sobra - w_pri);
            } else {
                hueco = mitad;
                w_sec = (int16_t)(sobra - mitad);
            }
        }
        n0_texto_pintar_ancho(l, fn, tx, base, txt, hueco, tinta);
        if (hecha) {
            int16_t w = w_pri < hueco ? w_pri : hueco;
            if (suave()) agrisar(l, (n0_rect_t){tx, (int16_t)(cy - 16), w, 34});
            // Un píxel, no dos: con dos el nombre deja de leerse, y en la lista
            // de completados hay que leerlo para saber qué se devuelve.
            n0_hlinea(l, (int16_t)(tx - 3), cy, (int16_t)(w + 6), tinta);
        }
        // El dato se apoya en la MISMA línea base que el nombre: centrar cada
        // tamaño por su lado los deja desalineados.
        if (dos) {
            const char *r[2] = {dato, dos};
            for (int k = 0; k < 2; k++) {
                const int16_t aw = n0_texto_ancho(fv, r[k]);
                n0_texto_pintar_ancho(l, fv, (int16_t)(borde - (aw < w_sec ? aw : w_sec)),
                                      base_en(fv, (int16_t)(cy + (k ? 11 : -11))), r[k], w_sec, tinta);
            }
        } else if (w_sec > 0) {
            n0_texto_pintar_ancho(l, fv, (int16_t)(borde - w_sec), base, f->b, w_sec, tinta);
        }

        if (idx == ln->sel) acuse_seleccion(l, m, caja);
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

// Lo que hay que LEER —un vacío, un error, una espera— va en una tarjeta
// centrada en el cuerpo. Con `encima`, la pantalla tiene además una lista
// debajo y esto se pone sobre ella: entonces lleva borde doble, que es lo que
// separa «esto te lo están diciendo ahora» de una tarjeta más.
static void bloque_centrado(n0_lienzo_t *l, const n0_maqueta_t *m, int16_t y0, int16_t alto,
                            const char *l1, const char *l2, const char *l3, bool encima) {
    const char *ls[3] = {l1, l2, l3};
    const int16_t AIRE = 24;
    const int16_t ancho_max = (int16_t)(l->ancho - 2 * m->margen_x - 2 * AIRE);
    // Primero se cuenta cuántas líneas salen de verdad, para poder centrar el
    // bloque entero en vertical; luego se pintan. El primer texto es el que
    // dice qué pasa y va en la fuente fuerte; los otros, qué hacer.
    const n0_fuente_t *fs[3] = {f_fuerte(m), m->f_cuerpo, m->f_cuerpo};
    int16_t h = 0, huecos = 0;
    for (int i = 0; i < 3; i++) {
        int n = lineas_envueltas(NULL, fs[i], 0, ancho_max, ls[i]);
        if (n > 0 && h > 0) huecos = (int16_t)(huecos + 10);
        h = (int16_t)(h + n * fs[i]->alto_linea);
    }
    h = (int16_t)(h + huecos);
    if (h <= 0) return;
    n0_rect_t caja = {m->margen_x, (int16_t)(y0 + (alto - h) / 2 - AIRE),
                      (int16_t)(l->ancho - 2 * m->margen_x - SOMBRA), (int16_t)(h + 2 * AIRE)};
    if (m->etiqueta == N0_ETIQUETA_BARRA) {
        const n0_rect_t v = {caja.x, (int16_t)(caja.y - 28), caja.w, (int16_t)(caja.h + 28)};
        tarjeta(l, v, false);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(v.x + 4), (int16_t)(v.y + 4), (int16_t)(v.w - 9), 28}, N0_TINTA);
        n0_logo(l, (int16_t)(v.x + 12), (int16_t)(v.y + 27), 1, forma_logo(), N0_PAPEL);
        botones_ventana(l, (int16_t)(v.x + v.w - 9), (int16_t)(v.y + 18), 1);
    } else {
        tarjeta(l, caja, false);
    }
    if (encima && m->etiqueta != N0_ETIQUETA_BARRA)
        marco(l, (n0_rect_t){(int16_t)(caja.x + 5), (int16_t)(caja.y + 5),
                             (int16_t)(caja.w - 10), (int16_t)(caja.h - 10)}, N0_TINTA);
    int16_t y = (int16_t)(caja.y + AIRE);
    bool primero = true;
    for (int i = 0; i < 3; i++) {
        if (!ls[i] || !ls[i][0]) continue;
        if (!primero) y = (int16_t)(y + 10);
        primero = false;
        int usadas = lineas_envueltas(l, fs[i], (int16_t)(y + fs[i]->ascenso), ancho_max, ls[i]);
        y = (int16_t)(y + usadas * fs[i]->alto_linea);
    }
}


// --- El tablero de inicio ----------------------------------------------------
//
// No pasa por cabecera/cuerpo/barra: es una maqueta propia, en coordenadas
// absolutas sobre 480x800. Lo que no hay se dibuja como HUECO MARCADO, nunca
// como un valor de ejemplo.

#define TAB_MARGEN 16
#define TAB_SIN_DATO "—"
// La celda de una app: ocupa el ancho de su columna y es algo más baja que
// ancha. Cada píxel de alto que no gasta se multiplica por tres filas, y es
// sitio para recordatorios.
#define TAB_CELDA_ALTO 86
#define TAB_CELDA_ICONO 40
#define TAB_CELDA_HUECO 10
#define TAB_AIRE_PIE 10

static int16_t rejilla_alto(const n0_vista_t *v, const n0_nodo_t *n, const n0_fuente_t *f);

// Dónde empieza la rejilla de apps: PEGADA AL PIE, no centrada en lo que
// sobra. Lo que sobra es para los recordatorios, y así además las apps no se
// mueven de sitio cuando entra o sale uno.
static int16_t rejilla_y(const n0_vista_t *v, const n0_nodo_t *t, const n0_fuente_t *f,
                         int16_t y_regla_pie) {
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo != N0_NODO_REJILLA) continue;
        return (int16_t)(y_regla_pie + (suelto() ? 2 : -TAB_AIRE_PIE) - rejilla_alto(v, &v->nodos[i], f));
    }
    return y_regla_pie;
}

// La barra de título de una ventana pequeña: el nombre, el dato y el aspa.
static void barra_titulo(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y, int16_t w,
                         const char *titulo, const char *dato) {
    const int16_t cy = (int16_t)(y + f->alto_linea / 2);
    char buf[64];
    n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(cy - 13), w, 26}, N0_TINTA);
    int16_t fin = (int16_t)(botones_ventana(l, (int16_t)(x + w - 3), cy, 1) - 8);
    if (dato) {
        fin = (int16_t)(fin - n0_texto_ancho(f, dato));
        n0_texto_pintar(l, f, fin, base_en(f, cy), dato, N0_PAPEL);
        fin = (int16_t)(fin - 8);
    }
    n0_frase(buf, (int)sizeof(buf), titulo);
    n0_texto_pintar_ancho(l, f, (int16_t)(x + 8), base_en(f, cy), buf, (int16_t)(fin - x - 8), N0_PAPEL);
}

// La etiqueta de sección: el nombre en negativo a la izquierda, con su
// cuadradito, el dato entre corchetes a la derecha y la regla de 2 px debajo.
// Devuelve la y de debajo de la regla.
static int16_t rotulo(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y,
                      int16_t w, const char *titulo, const char *contador) {
    int16_t alto = f->alto_linea;
    int16_t base = (int16_t)(y + f->ascenso);
    int16_t cw = 0;
    char buf[64];
    if (contador && contador[0]) {
        if (g_tema->etiqueta == N0_ETIQUETA_FRASE || g_tema->etiqueta == N0_ETIQUETA_BARRA) n0_frase(buf, (int)sizeof(buf), contador);
        else snprintf(buf, sizeof(buf), g_tema->etiqueta ? "%s" : "[%s]", contador);
        cw = n0_texto_ancho(f, buf);
        if (g_tema->etiqueta == N0_ETIQUETA_BARRA) {
            barra_titulo(l, f, x, y, w, titulo, buf);
            return (int16_t)(y + alto + 2 + GRUESO);
        }
        // El dato va sobre blanco: detrás puede estar el relieve.
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + w - cw - 4), y, (int16_t)(cw + 4), alto},
                      N0_PAPEL);
        n0_texto_pintar(l, f, (int16_t)(x + w - cw), base, buf, N0_TINTA);
        cw = (int16_t)(cw + 12);
    }
    if (g_tema->etiqueta == N0_ETIQUETA_BARRA) {
        if (titulo && titulo[0]) barra_titulo(l, f, x, y, w, titulo, NULL);
        return (int16_t)(y + alto + 2 + GRUESO);
    }
    if (titulo && titulo[0]) {
        if (g_tema->etiqueta == N0_ETIQUETA_FRASE) n0_frase(buf, (int)sizeof(buf), titulo);
        else n0_mayusculas(buf, (int)sizeof(buf), titulo);
        int16_t libre = (int16_t)(w - cw - 28);
        int16_t tw = n0_texto_ancho(f, buf);
        if (tw > libre) tw = libre;
        if (g_tema->etiqueta == N0_ETIQUETA_ORBITA) {
            const int16_t cy = (int16_t)(y + alto / 2);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x - 2), (int16_t)(y - 2), (int16_t)(tw + 30), (int16_t)(alto + 4)}, N0_PAPEL);
            n0_cielo_espiral(l, x + 9, cy, 9, N0_TINTA);
            n0_texto_pintar_ancho(l, f, (int16_t)(x + 24), base, buf, tw, N0_TINTA);
            // La raya es una órbita, con su mundo al final.
            linea_punteada(l, x, (int16_t)(y + alto + 3), (int16_t)(w - 12), 4);
            disco(l, x + w - 6, y + alto + 3, 3, N0_TINTA);
            return (int16_t)(y + alto + 2 + GRUESO);
        }
        if (g_tema->etiqueta) {
            const bool caja = g_tema->etiqueta == N0_ETIQUETA_RECUADRO;
            const n0_rect_t r = {x, y, (int16_t)(tw + (caja ? 18 : 8)), alto};
            n0_rect_lleno(l, r, N0_PAPEL);
            if (caja) n0_rect_borde(l, r, N0_TINTA);
            n0_texto_pintar_ancho(l, f, (int16_t)(x + (caja ? 9 : 2)), base, buf, tw, N0_TINTA);
            if (g_tema->cajas == N0_CAJA_RAYA) n0_hlinea(l, x, (int16_t)(y + alto + 3), w, N0_TINTA);
            else if (g_tema->cajas != N0_CAJA_REDONDA && g_tema->cajas != N0_CAJA_GRUPO && !suelto()) regla(l, x, (int16_t)(y + alto + 2), w);
            return (int16_t)(y + alto + 2 + GRUESO);
        }
        n0_rect_lleno(l, (n0_rect_t){x, y, (int16_t)(tw + 28), alto}, N0_TINTA);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 7), (int16_t)(y + alto / 2 - 4), 8, 8}, N0_PAPEL);
        n0_texto_pintar_ancho(l, f, (int16_t)(x + 21), base, buf, tw, N0_PAPEL);
    }
    regla(l, x, (int16_t)(y + alto + 2), w);
    return (int16_t)(y + alto + 2 + GRUESO);
}

// Cuánto sitio tiene el nombre de una app: con caja, lo de dentro; suelto, hasta el de al lado.
extern const n0_fuente_t n0_fuente_pequena, n0_fuente_estrecha, n0_fuente_hoguera_dato, n0_fuente_hoguera_estrecha,
    n0_fuente_limpia_dato, n0_fuente_limpia_estrecha, n0_fuente_papel_dato, n0_fuente_papel_estrecha;
static const n0_fuente_t *const ESTRECHAS[][2] = {
    {&n0_fuente_pequena, &n0_fuente_estrecha}, {&n0_fuente_hoguera_dato, &n0_fuente_hoguera_estrecha},
    {&n0_fuente_limpia_dato, &n0_fuente_limpia_estrecha}, {&n0_fuente_papel_dato, &n0_fuente_papel_estrecha},
};
static int16_t sitio_nombre(n0_rect_t celda) {
    return (int16_t)(suave() || antiguo() ? celda.w + SOMBRA + TAB_CELDA_HUECO - 1 : celda.w - 4);
}

// Un nombre de una sola palabra que quepa entero. Si no cabe por poco se aprietan las letras un
// punto, y si no, va en la misma letra más estrecha, que tienen los temas que la necesitan: con la
// de otro tema, «Recordatorios» desentonaba en el inicio. Devuelve lo que ocupa.
static int16_t nombre_app(const n0_fuente_t **f, const char *nom, int16_t sitio, int16_t *aprieta) {
    int letras = 0;
    for (int i = 0; nom[i]; i++) letras += (nom[i] & 0xC0) != 0x80;
    int16_t w = n0_texto_ancho(*f, nom);
    *aprieta = 0;
    if (w <= sitio - 2) return w;
    if (w - letras + 1 > sitio) {
        for (size_t i = 0; i < sizeof(ESTRECHAS) / sizeof(ESTRECHAS[0]); i++)
            if (*f == ESTRECHAS[i][0]) { *f = ESTRECHAS[i][1]; break; }
        w = n0_texto_ancho(*f, nom);
    }
    if (w <= sitio) return w;
    *aprieta = 1;
    return (int16_t)(w - letras + 1);
}
static void nombre_pintar(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t base, const char *nom, int16_t aprieta, uint8_t c) {
    for (int i = 0; nom[i];) {
        uint32_t cp = 0;
        const int k = n0_utf8(nom + i, &cp);
        n0_texto_pintar_n(l, f, x, base, nom + i, k, c);
        x = (int16_t)(x + n0_texto_ancho_n(f, nom + i, k) - aprieta);
        i += k;
    }
}

// El rótulo de una celda de la rejilla, centrado abajo. Si no cabe en una
// línea se parte por el último espacio que quepa y se pinta en dos: "Tests
// UNED" cabe partido y no cabe entero, y un "Tests UN…" no dice qué app es.
static void rotulo_celda(n0_lienzo_t *l, const n0_fuente_t *f, n0_rect_t celda,
                         const char *nom) {
    int16_t disp = (int16_t)(celda.w - 6);
    int corte = 0;
    if (n0_texto_ancho(f, nom) > disp)
        for (int i = 0; nom[i]; i++)
            if (nom[i] == ' ' && n0_texto_ancho_n(f, nom, i) <= disp) corte = i;
    if (corte == 0) {
        int16_t aprieta;
        const int16_t sitio = sitio_nombre(celda), w = nombre_app(&f, nom, sitio, &aprieta), base = (int16_t)(celda.y + celda.h - 9);
        const int16_t x = (int16_t)(celda.x + (celda.w - w) / 2);
        if (w <= sitio) nombre_pintar(l, f, x, base, nom, aprieta, N0_TINTA);
        // Si ni así, se recorta, que es lo único que queda.
        else n0_texto_pintar_ancho(l, f, (int16_t)(celda.x + 3), base, nom, disp, N0_TINTA);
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
// diez columnas por cinco filas.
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

// EL TECLADO RÁPIDO ocupa lo mismo que la rejilla: arriba lo escrito, en varios renglones, y
// debajo las seis opciones. Las letras las lleva la barra, cada grupo encima de su tecla.
static void entrada_rapida(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0) {
    enum { ALTO = 38, HUECO = 9, RENGLONES = 40 };
    const n0_fuente_t *f = m->f_cuerpo, *fa = f_alt(m);
    const int16_t alto = alto_entrada(m, l->ancho), x0 = m->margen_x, ancho = (int16_t)(l->ancho - 2 * x0);
    const int16_t y_op = (int16_t)(y0 + alto - 3 * ALTO - 2 * HUECO - 12), salto = (int16_t)(f->alto_linea + 4);
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, alto}, N0_PAPEL);
    regla(l, 0, y0, l->ancho);

    // --- Lo escrito: los últimos renglones que quepan, partidos por palabras ---
    const char *txt = n->b ? n->b : "";
    const int16_t caret = (int16_t)(f->ascenso / 2);
    int ini[RENGLONES + 1] = {0}, k = 1;
    for (int i = 0, corte = 0; txt[i];) {
        uint32_t cp = 0;
        const int va = n0_utf8(txt + i, &cp), sig = i + (va > 0 ? va : 1), de = ini[k - 1];
        if (txt[i] != ' ' && n0_texto_ancho_n(f, txt + de, sig - de) > ancho - caret - 4 && k < RENGLONES) {
            ini[k++] = corte > de ? corte : i;
            if (corte <= de) corte = i;
            continue;
        }
        if (txt[i] == ' ') corte = sig;
        i = sig;
    }
    ini[k] = (int)strlen(txt);
    int caben = (y_op - y0 - 22) / salto;
    if (caben < 1) caben = 1;
    const int de = k > caben ? k - caben : 0;
    int16_t base = (int16_t)(y0 + 10 + f->ascenso);
    for (int r = de; r < k; r++, base = (int16_t)(base + salto)) {
        const int a = ini[r], b = ini[r + 1];
        n0_texto_pintar_n(l, f, x0, base, txt + a, b - a, N0_TINTA);
        // Subrayado, lo que todavía puede cambiar.
        const int c = n->c ? (int)(n->c - txt) : b;
        if (c < b) {
            const int d = c > a ? c : a;
            const int16_t xa = (int16_t)(x0 + n0_texto_ancho_n(f, txt + a, d - a)), xb = (int16_t)(x0 + n0_texto_ancho_n(f, txt + a, b - a));
            n0_rect_lleno(l, (n0_rect_t){xa, (int16_t)(base + 5), (int16_t)(xb - xa), 2}, N0_TINTA);
        }
        if (r == k - 1)
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x0 + n0_texto_ancho_n(f, txt + a, b - a) + 2), (int16_t)(base - f->ascenso + 2), caret, (int16_t)f->ascenso}, N0_TINTA);
    }
    // El contador solo cuando se acaba el sitio.
    if (n->paginas - n->pagina < 20) {
        char cuenta[16];
        snprintf(cuenta, sizeof(cuenta), "%d/%d", n->pagina, n->paginas);
        n0_texto_pintar(l, fa, (int16_t)(l->ancho - x0 - n0_texto_ancho(fa, cuenta)), (int16_t)(y_op - 7), cuenta, N0_TINTA);
    }

    // --- Las opciones ---
    const int16_t w = (int16_t)((ancho - HUECO) / 2);
    int i = 0;
    for (int16_t h = n->hijo; h >= 0; h = v->nodos[h].hermano, i++) {
        const n0_nodo_t *o = &v->nodos[h];
        if (!o->a) {
            n0_texto_pintar_ancho(l, f, x0, (int16_t)(y_op + i * (ALTO + HUECO) + (ALTO + n0_texto_subida(f, "X")) / 2), o->b, ancho, N0_TINTA);
            continue;
        }
        const n0_rect_t r = {(int16_t)(x0 + (i % 2) * (w + HUECO)), (int16_t)(y_op + i / 2 * (ALTO + HUECO)), (int16_t)(w - SOMBRA), ALTO};
        // En negro, la puesta; componiendo, la que se pondría.
        const bool esta = i == (n->sel < 0 ? 0 : n->sel);
        tarjeta(l, r, false);
        n0_texto_pintar_ancho(l, f, (int16_t)(r.x + 12), (int16_t)(r.y + (ALTO + n0_texto_subida(f, "X")) / 2), o->a, (int16_t)(r.w - 24), N0_TINTA);
        if (esta) invertir_tarjeta(l, r, ALTO);
    }
}

static void entrada(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0) {
    if (n->modo) {
        entrada_rapida(l, v, m, n, y0);
        return;
    }
    const n0_fuente_t *ft = f_tecla(m);
    const n0_fuente_t *fa = f_alt(m);
    int16_t cel = celda_teclado(m, l->ancho);
    int16_t gx = (int16_t)((l->ancho - cel * N0_TECLADO_COLS) / 2);
    int16_t gy = (int16_t)(y0 + ft->alto_linea + 16);

    // Franja blanca a sangre, como la cabecera y la barra: el teclado es una
    // pieza del aparato y no una tarjeta más.
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, alto_entrada(m, l->ancho)}, N0_PAPEL);
    regla(l, 0, y0, l->ancho);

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

// --- Los paneles: los trozos de cada app (trozos.h) ---
// Lo que mide una fila: apretada, para que quepan más, y como mucho suelta, para que tres
// cosas en una pantalla entera no queden cada una en una punta. A partir de FILA_GRANDE la
// letra también crece.
#define FILA_MIN 28
#define FILA_GRANDE 46
#define FILA_MAX 84
#define FILA_VACIA 32
#define MAX_PANELES N0_TROZOS_APAGADO

static int16_t fijo_panel(const n0_maqueta_t *m, const n0_nodo_t *n) {
    const n0_fuente_t *fp = f_valor(m);
    return (int16_t)(10 + fp->alto_linea + 2 + GRUESO + 6 + (n->c ? fp->alto_linea + 4 : 0) + 8);
}

typedef struct {
    int n;
    const n0_nodo_t *p[MAX_PANELES];
    int filas[MAX_PANELES], cols[MAX_PANELES];
    int16_t cuerpo[MAX_PANELES];  // lo que mide sin lo fijo
    int16_t fila;                 // lo que mide cada fila, igual en todos
    int16_t alto;                 // de todos, con el hueco de después
} paneles_t;

// Reparte el sitio que hay de `y` a `fin`, y lo llena. Si no cabe todo, las filas se aprietan,
// las listas sin nada a la derecha se ponen en dos columnas y lo que queda va por turnos:
// ninguno se queda sin una fila. Si sobra, se sueltan. Un panel sin nada que enseñar ocupa un
// renglón, que el sitio les sirve más a los otros.
static paneles_t repartir_paneles(const n0_vista_t *v, const n0_maqueta_t *m, int16_t y, int16_t fin) {
    paneles_t r = {.n = 0};
    int quieren[MAX_PANELES], total = 0, usadas = 0;
    int32_t sitio = fin - 12 - y + 14;
    for (int16_t i = v->nodos[0].hijo; i >= 0 && r.n < MAX_PANELES; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo != N0_NODO_PANEL) continue;
        const n0_nodo_t *n = &v->nodos[i];
        int q = 0;
        bool sola = !n->modo;
        for (int16_t k = n->hijo; k >= 0; k = v->nodos[k].hermano, q++) sola = sola && !v->nodos[k].b;
        quieren[r.n] = q;
        r.p[r.n] = n;
        r.cols[r.n] = sola ? 2 : 1;
        r.filas[r.n] = q ? 1 : 0;
        total += q;
        usadas += r.filas[r.n++];
        sitio -= fijo_panel(m, n) + 14 + (q ? 0 : FILA_VACIA);
    }
    for (int k = 0; k < r.n; k++) {
        if (total * FILA_MIN <= sitio) r.cols[k] = 1;
        quieren[k] = (quieren[k] + r.cols[k] - 1) / r.cols[k];
    }
    for (bool dado = true; dado;) {
        dado = false;
        for (int k = 0; k < r.n && (usadas + 1) * FILA_MIN <= sitio; k++) {
            if (r.filas[k] >= quieren[k]) continue;
            r.filas[k]++;
            usadas++;
            dado = true;
        }
    }
    int32_t fila = usadas ? sitio / usadas : FILA_MIN;
    r.fila = (int16_t)(fila < FILA_MIN ? FILA_MIN : fila > FILA_MAX ? FILA_MAX : fila);
    int32_t sobra = sitio - usadas * r.fila;
    if (sobra < 0) sobra = 0;
    for (int k = 0; k < r.n; k++) {
        // Lo que aún sobra se lo reparten según lo que enseñan, sin perder un píxel.
        const int32_t suyo = usadas ? sobra * r.filas[k] / usadas : 0;
        sobra -= suyo;
        usadas -= r.filas[k];
        r.cuerpo[k] = (int16_t)(r.filas[k] ? r.filas[k] * r.fila + suyo : FILA_VACIA);
        r.alto = (int16_t)(r.alto + fijo_panel(m, r.p[k]) + r.cuerpo[k] + 14);
    }
    return r;
}

// Un panel: una tarjeta con su etiqueta dentro. Enseña las filas que le han tocado y ni una
// más; el total ya lo dice el contador. Devuelve dónde empieza el siguiente.
static int16_t panel(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const paneles_t *r, int cual,
                     int16_t x0, int16_t w, int16_t y) {
    const n0_nodo_t *n = r->p[cual];
    const int filas = r->filas[cual], cols = r->cols[cual];
    const int16_t fila = r->fila;
    const n0_fuente_t *fp = f_valor(m), *fc = m->f_cuerpo, *fn = f_fuerte(m), *fd = fp;
    const n0_rect_t caja = {x0, y, (int16_t)(w - SOMBRA), (int16_t)(fijo_panel(m, n) + r->cuerpo[cual])};
    tarjeta(l, caja, false);
    const int16_t xt = (int16_t)(caja.x + 10), wt = (int16_t)(caja.w - 20);
    int16_t yi = (int16_t)(m->cabeza == N0_CABEZA_BARRA
                               ? rotulo(l, fp, (int16_t)(caja.x + 4), (int16_t)(y + 8), (int16_t)(caja.w - 9), n->a, n->b) + 8
                               : rotulo(l, fp, xt, (int16_t)(y + 10), wt, n->a, n->b) + 6);
    if (filas == 0) {
        n0_texto_pintar_ancho(l, fc, xt, (int16_t)(yi + 23), TAB_SIN_DATO "  sin datos todavía", wt, N0_TINTA);
    }
    const int16_t wi = (int16_t)((wt - (cols - 1) * 16) / cols);
    char txt[128];
    // Con sitio, todo a la letra grande; si una sola fila no cabe así, ninguna, que dos
    // tamaños en la misma lista parecen dos cosas distintas.
    const bool grande = fila >= FILA_GRANDE;
    const int16_t lado = grande ? 36 : 26, marca = grande ? 22 : 16;
    if (grande && m->f_titulo) {
        bool caben = true;
        int k = 0;
        for (int16_t i = n->hijo; i >= 0 && k < filas * cols; i = v->nodos[i].hermano, k++) {
            const n0_nodo_t *f = &v->nodos[i];
            rotular(txt, (int)sizeof(txt), f->a);
            const int sangria = f->d ? lado + 12 : n->modo ? 0 : marca + 12;
            caben = caben && sangria + n0_texto_ancho(m->f_titulo, txt) + (f->b ? 16 + n0_texto_ancho(fn, f->b) : 0) <= wi;
        }
        if (caben) {
            fd = fn;
            fn = m->f_titulo;
        }
    }
    int puestas = 0;
    for (int16_t k = n->hijo; k >= 0 && puestas < filas * cols; k = v->nodos[k].hermano, puestas++) {
        const n0_nodo_t *f = &v->nodos[k];
        const int16_t xi = (int16_t)(xt + puestas / filas * (wi + 16));
        const int16_t cy = (int16_t)(yi + puestas % filas * fila + fila / 2);
        const int16_t base_f = base_en(fn, cy);
        if (grande && puestas % filas) separador(l, xi, (int16_t)(cy - fila / 2), wi);
        int16_t sangria = (int16_t)(marca + (grande ? 12 : 10));
        if (f->d) {
            dibujo(l, f->d, (n0_rect_t){xi, (int16_t)(cy - lado / 2), lado, lado}, N0_TINTA);
            sangria = (int16_t)(lado + (grande ? 12 : 10));
        } else if (n->modo) {
            sangria = 0;
        } else if (suave()) {
            disco(l, xi + marca / 2, cy, marca / 2, N0_TINTA);
            disco(l, xi + marca / 2, cy, marca / 2 - 2, N0_PAPEL);
        } else {
            marco(l, (n0_rect_t){xi, (int16_t)(cy - marca / 2), marca, marca}, N0_TINTA);
        }
        rotular(txt, (int)sizeof(txt), f->a);
        int16_t sw = f->b ? n0_texto_ancho(fd, f->b) : 0;
        int16_t hueco = (int16_t)(wi - sangria - (sw ? sw + 12 : 0));
        const int16_t xf = (int16_t)(xi + sangria);
        // Lo que no cabe en un renglón va en dos, si la fila da para ellos.
        if (n0_texto_ancho(fn, txt) > hueco && fila >= 2 * (fn->alto_linea - 2))
            renglones(l, fn, txt, xf, (int16_t)(cy - fn->alto_linea + 2), hueco, 2, (int16_t)(fn->alto_linea - 2));
        else
            n0_texto_pintar_ancho(l, fn, xf, base_f, txt, hueco, N0_TINTA);
        if (sw) {
            int16_t sx = (int16_t)(xi + wi - sw);
            const int16_t base_d = fd == fp ? base_f : base_en(fd, cy);
            if (f->marca == N0_MARCA_VENCIDO) {
                // EN NEGATIVO, lo que llega tarde y lo que toca ahora mismo.
                const int16_t h = (int16_t)(fd == fp ? 24 : fd->alto_linea + 2);
                if (vinilo() || nazari() || petreo()) banda(l, (n0_rect_t){(int16_t)(sx - 5), (int16_t)(cy - h / 2), (int16_t)(sw + 11), h});
                else
                n0_rect_redondo(l, (n0_rect_t){(int16_t)(sx - (suave() ? 9 : 5)), (int16_t)(cy - h / 2 + (g_tema->cajas == N0_CAJA_CHAPA ? 3 : 0)),
                                             (int16_t)(sw + (suave() ? 13 : 5)), h}, suave() ? 12 : 0, N0_TINTA);
                n0_texto_pintar(l, fd, (int16_t)(sx - 2), base_d, f->b, N0_PAPEL);
            } else {
                n0_texto_pintar(l, fd, sx, base_d, f->b, N0_TINTA);
            }
        }
    }
    if (n->c) {
        int16_t aw = n0_texto_ancho(fp, n->c);
        n0_texto_pintar(l, fp, (int16_t)(xt + wt - aw), (int16_t)(yi + r->cuerpo[cual] + 4 + fp->ascenso),
                        n->c, N0_TINTA);
    }
    return (int16_t)(caja.y + caja.h + 14);
}

// LA PANTALLA DE APAGADO CON COSAS. Se queda puesta horas, así que lleva arriba el día en que
// se escribió y va en blanco: lo negro de la portada, aquí, es solo la franja que dice que
// está apagado.
n0_vista_err_t n0_render_hoja(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    const n0_vista_err_t e = n0_vista_validar(v);
    if (e != N0_VISTA_OK) return e;
    if (v->nodos[0].tipo != N0_NODO_TABLERO) return N0_VISTA_SIN_PANTALLA;
    g_tema = m;
    n0_limpiar(l);
    const n0_nodo_t *t = &v->nodos[0];
    const n0_fuente_t *fp = f_valor(m), *ft = m->f_titulo ? m->f_titulo : fp;
    const int16_t x0 = TAB_MARGEN, w = (int16_t)(l->ancho - 2 * TAB_MARGEN), FRANJA = 48;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, FRANJA}, N0_TINTA);
    n0_logo(l, x0, FRANJA / 2 + 9, 1, forma_logo(), N0_PAPEL);
    const char *estado = t->b ? t->b : "";
    n0_texto_pintar(l, fp, (int16_t)(x0 + w - n0_texto_ancho(fp, estado)), base_en(fp, FRANJA / 2), estado, N0_PAPEL);
    int16_t y = FRANJA + 14;
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *r = &v->nodos[i];
        if (r->tipo != N0_NODO_RELOJ || !r->c) continue;
        n0_texto_pintar_ancho(l, ft, x0, (int16_t)(y + ft->ascenso), r->c, w, N0_TINTA);
        y = (int16_t)(y + ft->alto_linea + 12);
    }
    const int16_t y_pie = (int16_t)(l->alto - TAB_MARGEN - fp->alto_linea);
    const paneles_t r = repartir_paneles(v, m, y, y_pie);
    for (int k = 0; k < r.n; k++) y = panel(l, v, m, &r, k, x0, w, y);
    if (t->d) n0_texto_pintar(l, fp, x0, (int16_t)(y_pie + fp->ascenso), t->d, N0_TINTA);
    if (m->noche) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
    return N0_VISTA_OK;
}

// La cabecera del teléfono: la fecha, la hora en grande y el tiempo, centrados. `y` es donde
// acaba la franja de estado; devuelve dónde acaba esto, que es donde acaba en los demás.
static int16_t cabecera_telefono(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *reloj,
                                 const n0_nodo_t *tiempo, int16_t y) {
    const n0_fuente_t *fp = f_valor(m), *ff = f_fuerte(m);
    char buf[160];
    const char *fecha = reloj && reloj->c ? reloj->c : TAB_SIN_DATO;
    en_medio(l, fp, (int16_t)(y - 14 + fp->ascenso), fecha, N0_TINTA);
    const int16_t base = (int16_t)(y + 66);
    en_medio(l, m->f_reloj, base, reloj && reloj->a ? reloj->a : "--:--", N0_TINTA);
    char cielo[48];
    n0_frase(cielo, (int)sizeof(cielo), tiempo && tiempo->b ? tiempo->b : "Sin datos de tiempo");
    char lugar[48] = "";
    if (reloj && reloj->b) n0_frase(lugar, (int)sizeof(lugar), reloj->b);
    snprintf(buf, sizeof(buf), "%s%s%s%s%s", tiempo && tiempo->a ? tiempo->a : "", tiempo && tiempo->a ? "  " : "", cielo,
             lugar[0] ? " · " : "", lugar);
    const int16_t ico = tiempo && tiempo->c ? 32 : 0, libre = (int16_t)(l->ancho - 2 * TAB_MARGEN - ico);
    int16_t w = n0_texto_ancho(ff, buf);
    if (w > libre) w = libre;
    const int16_t x = (int16_t)((l->ancho - w - ico) / 2), cy = (int16_t)(base + 21);
    if (ico) dibujo(l, tiempo->c, (n0_rect_t){x, (int16_t)(cy - 13), 26, 26}, N0_TINTA);
    n0_texto_pintar_ancho(l, ff, (int16_t)(x + ico), base_en(ff, cy), buf, libre, N0_TINTA);
    return (int16_t)(base + 26);
}

// Una app sin tarjeta: el icono, el rótulo debajo y, si es la elegida, el icono lleno.
static void celda_suelta(n0_lienzo_t *l, const n0_fuente_t *f, n0_rect_t c, const n0_nodo_t *n, bool elegida) {
    const int16_t cx = (int16_t)(c.x + c.w / 2);
    const char *nom = n->a ? n->a : "";
    if (g_tema->cajas == N0_CAJA_CHAPA) {
        // Un mundo por app.
        const int16_t cy = (int16_t)(c.y + 31);
        placa(l, c.x, (int16_t)(c.y + c.h - 23), c.w, 18);
        disco(l, cx, cy, 34, N0_PAPEL);
        disco(l, cx, cy, 31, N0_TINTA);
        disco(l, cx, cy, 29, N0_PAPEL);
        dibujo(l, n->d, (n0_rect_t){(int16_t)(cx - 17), (int16_t)(cy - 17), 34, 34}, N0_TINTA);
        if (elegida) invertir_redonda(l, (n0_rect_t){(int16_t)(cx - 27), (int16_t)(cy - 27), 55, 55}, 27);
    } else if (suelto()) {
        const int16_t cy = (int16_t)(c.y + 23);
        dibujo(l, n->d, (n0_rect_t){(int16_t)(cx - 18), (int16_t)(cy - 18), 36, 36}, N0_TINTA);
        if (elegida && nazari()) n0_patio_invertir_estrella(l, cx, (int16_t)(cy - 2), 27);
        else if (elegida && petreo()) n0_menhir_invertir_canto(l, cx, (int16_t)(cy - 1), 27);
        else if (elegida) invertir_redonda(l, (n0_rect_t){(int16_t)(cx - 25), (int16_t)(cy - 25), 51, 51}, 25);
    } else if (g_tema->cajas == N0_CAJA_GRUPO) {
        // En hueco, y llena la elegida: así se la ve de lejos.
        const n0_rect_t r = {(int16_t)(cx - 29), (int16_t)(c.y - 1), 58, 58};
        hilo_redondo(l, r, 18, elegida);
        dibujo(l, n->d, (n0_rect_t){(int16_t)(cx - 18), (int16_t)(c.y + 10), 36, 36}, elegida ? N0_PAPEL : N0_TINTA);
        if (elegida) {
            int16_t aprieta;
            const int16_t tw = nombre_app(&f, nom, sitio_nombre(c), &aprieta), h = (int16_t)(f->ascenso + 7);
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(cx - tw / 2 - 8), (int16_t)(c.y + c.h - 9 - f->ascenso - 3), (int16_t)(tw + 16), h}, 10, N0_TINTA);
            nombre_pintar(l, f, (int16_t)(cx - tw / 2), (int16_t)(c.y + c.h - 9), nom, aprieta, N0_PAPEL);
            return;
        }
    } else {
        dibujo(l, n->d, (n0_rect_t){(int16_t)(cx - 20), (int16_t)(c.y + 12), 40, 40}, N0_TINTA);
        if (elegida) {
            n0_invertir(l, (n0_rect_t){(int16_t)(cx - 24), (int16_t)(c.y + 8), 48, 48});
            const n0_fuente_t *g = f;
            int16_t aprieta;
            const int16_t w = (int16_t)(nombre_app(&g, nom, sitio_nombre(c), &aprieta) + 6);
            const n0_rect_t b = {(int16_t)(cx - w / 2), (int16_t)(c.y + c.h - 9 - f->ascenso - 1), w, (int16_t)(f->ascenso + 6)};
            rotulo_celda(l, f, c, nom);
            n0_invertir(l, b);
            return;
        }
    }
    rotulo_celda(l, f, c, nom);
}

// De una fila a la siguiente. Con cuatro se juntan, que si no se comen los widgets.
#define ALTO_CELDA (suelto() ? 76 : TAB_CELDA_ALTO)
static bool sin_rotulo(const n0_nodo_t *n) { return suelto() && g_inicio && !(n->b && n->b[0]); }
static int16_t fila_celdas(const n0_vista_t *v, const n0_nodo_t *n, int *filas) {
    int celdas = 0;
    for (int16_t c = n->hijo; c >= 0; c = v->nodos[c].hermano) celdas++;
    *filas = (celdas + N0_REJILLA_COLS - 1) / N0_REJILLA_COLS;
    return (int16_t)(ALTO_CELDA + (*filas > 3 || suelto() ? 4 : TAB_CELDA_HUECO));
}

// Lo que mide la rejilla con su rótulo.
static int16_t rejilla_alto(const n0_vista_t *v, const n0_nodo_t *n, const n0_fuente_t *f) {
    int filas;
    const int16_t salto = fila_celdas(v, n, &filas);
    return (int16_t)((sin_rotulo(n) ? 0 : f->alto_linea + 2 + GRUESO + 8) + (filas > 0 ? (filas - 1) * salto + ALTO_CELDA : 0));
}

// La rejilla de apps, de `y` a `fin`. Cuatro columnas; la enfocada invierte. La pintan el
// inicio y la pantalla que las ordena, que por eso es lo que se va a ver.
static void rejilla(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y, int16_t fin) {
    const n0_fuente_t *fp = f_valor(m);
    const int16_t x0 = TAB_MARGEN, w = (int16_t)(l->ancho - 2 * TAB_MARGEN);
    const int16_t cols = N0_REJILLA_COLS, hueco = TAB_CELDA_HUECO;
    const int16_t lado = (int16_t)((w - (cols - 1) * hueco) / cols);
    int filas;
    const int16_t salto = fila_celdas(v, n, &filas);
    const bool sueltas = suave() || antiguo(), ventana = m->cabeza == N0_CABEZA_BARRA;
    if (ventana)
        tarjeta(l, (n0_rect_t){(int16_t)(x0 - 6), (int16_t)(y - 7), (int16_t)(w + 12), (int16_t)(fin - y + 3)}, false);
    if (sin_rotulo(n)) y = (int16_t)(y - 8);
    else y = ventana ? rotulo(l, fp, (int16_t)(x0 - 2), y, (int16_t)(w + 3), n->a, n->b) : rotulo(l, fp, x0, y, w, n->a, n->b);
    if (m->cajas == N0_CAJA_CHAPA) {
        // Las apps de una fila comparten órbita.
        for (int f = 0; f < filas; f++) {
            const int16_t yo = (int16_t)(y + 8 + f * salto);
            n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(yo - 2), l->ancho, TAB_CELDA_ALTO}, N0_PAPEL);
            for (int32_t x = 0; x < l->ancho; x += 6)
                n0_punto(l, (int16_t)x, (int16_t)(yo + 25 + (x - l->ancho / 2) * (x - l->ancho / 2) / 5200), N0_TINTA);
        }
    }
    y = (int16_t)(y + 8);
    int16_t k = 0;
    for (int16_t c = n->hijo; c >= 0; c = v->nodos[c].hermano, k++) {
        const n0_nodo_t *cel = &v->nodos[c];
        const int16_t col = (int16_t)(k % cols), fil = (int16_t)(k / cols);
        const n0_rect_t celda = {(int16_t)(x0 + col * (lado + hueco)), (int16_t)(y + fil * salto),
                                 (int16_t)(lado - SOMBRA), (int16_t)(ALTO_CELDA - SOMBRA)};
        if (sueltas) {
            celda_suelta(l, fp, celda, cel, k == n->sel);
        } else {
            tarjeta(l, celda, false);
            // Icono arriba, rótulo abajo, como en la maqueta.
            const int16_t lado_ico = TAB_CELDA_ICONO;
            dibujo(l, cel->d, (n0_rect_t){(int16_t)(celda.x + (lado - lado_ico) / 2), (int16_t)(celda.y + 9), lado_ico, lado_ico},
                     N0_TINTA);
            rotulo_celda(l, fp, celda, cel->a ? cel->a : "");
            // La celda enfocada invierte ELLA SOLA, no la pantalla entera: es
            // la región más pequeña que acusa la pulsación (brief §12.1) y en
            // el panel real es la diferencia entre un barrido y un parpadeo.
            // Por dentro del borde: invertir también el borde dejaba un filete
            // blanco suelto entre la celda y su sombra.
            if (k == n->sel) invertir_tarjeta(l, celda, celda.h);
        }
        if (n->modo && k == n->sel) {
            // Cogida: se puede llevar a los lados.
            const int16_t cy = (int16_t)(celda.y + (suelto() ? 23 : 31));
            triangulo(l, (int16_t)(celda.x - 2 - TRIANGULO_ANCHO), cy, -1);
            triangulo(l, (int16_t)(celda.x + celda.w + SOMBRA + 1), cy, 1);
        }
    }
}

// En los temas del mar, del disco, de la Alhambra y de las piedras el inicio es de noche, como la pantalla de apagado.
#define MAR_AGUA 152
static const int8_t AIRE_X[8] = {-4, -3, 0, 3, 4, 3, 0, -3}, AIRE_Y[8] = {0, -3, -4, -3, 0, 3, 4, 3};

// Un texto que cae sobre la escena, con su hueco alrededor.
static void con_aire(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t base, const char *s) {
    if (suelto())
        for (int k = 0; k < 8; k++) n0_texto_pintar(l, f, (int16_t)(x + AIRE_X[k]), (int16_t)(base + AIRE_Y[k]), s, N0_PAPEL);
    n0_texto_pintar(l, f, x, base, s, N0_TINTA);
}

// Dónde empiezan los widgets para que quepa la ballena encima: ninguno pierde un renglón por
// ella, y si le sobra sitio a la lista, es la ballena la que crece. Vale igual para el disco.
static int16_t sitio_ballena(const n0_vista_t *v, const n0_maqueta_t *m, int16_t y, int16_t rej, int16_t cerca, int16_t entera) {
    const paneles_t antes = repartir_paneles(v, m, y, rej);
    int16_t mejor = y;
    if (antes.n == 0) return rej;
    for (int16_t a = (int16_t)(y + cerca); a < rej; a = (int16_t)(a + 4)) {
        const paneles_t r = repartir_paneles(v, m, a, rej);
        bool igual = r.fila >= FILA_MIN && a + r.alto <= rej + 14;
        for (int k = 0; k < r.n; k++) igual = igual && r.filas[k] * r.cols[k] >= antes.filas[k] * antes.cols[k] && r.cols[k] == antes.cols[k];
        if (!igual) break;
        mejor = a;
        if (r.fila < 42 || a - y >= entera) break;
    }
    return mejor;
}

static void tablero(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    // Las fuentes salen de la MAQUETA, no de un accesor global: quien decide
    // los tamaños sigue siendo ella, igual que en el resto del renderizador.
    const n0_fuente_t *fp = m->f_valor ? m->f_valor : m->f_cuerpo;
    const n0_fuente_t *ft = m->f_titulo ? m->f_titulo : m->f_cuerpo;
    const n0_fuente_t *fr = m->f_reloj ? m->f_reloj : ft;
    const n0_nodo_t *t = &v->nodos[0];
    const int16_t x0 = TAB_MARGEN;
    const int16_t w = (int16_t)(l->ancho - 2 * TAB_MARGEN);
    int16_t y = TAB_MARGEN;

    // 1. Franja de estado: marca y estado a la izquierda, batería a la derecha.
    // Manda el logotipo en dónde cae la línea base: es la pieza más alta de la franja, y
    // apoyar el resto en la suya hace que «nitr0S · OK» se lea como una sola cosa.
    int16_t alto_franja = fp->alto_linea > 27 ? fp->alto_linea : 27;
    int16_t base = (int16_t)(y + (fp->ascenso > 21 ? fp->ascenso : 21));
    int16_t cx = x0;
    const bool ventana = m->cabeza == N0_CABEZA_BARRA;
    if (m->fondo == N0_FONDO_CIELO) {
        // Los planetas, según los minutos del día que enseña el reloj.
        uint32_t minutos = 0;
        for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano) {
            const char *h = v->nodos[i].tipo == N0_NODO_RELOJ ? v->nodos[i].a : NULL;
            if (h && strlen(h) == 5 && h[0] >= '0' && h[0] <= '9')
                minutos = (uint32_t)(((h[0] - '0') * 10 + h[1] - '0') * 60 + (h[3] - '0') * 10 + h[4] - '0');
        }
        n0_cielo_estrellas(l, (n0_rect_t){0, 4, l->ancho, (int16_t)(l->alto - 60)}, 41, N0_TINTA);
        // Con sitio debajo de los recordatorios, el sistema entero va ahí; si no, en
        // miniatura entre la hora y el tiempo, que está siempre libre.
        const int16_t rej = rejilla_y(v, t, fp, (int16_t)(l->alto - TAB_MARGEN - fp->alto_linea - 10));
        const int16_t fin = (int16_t)(164 + repartir_paneles(v, m, 164, rej).alto), sitio = (int16_t)(rej - 4 - fin);
        const uint32_t vuelta = minutos / N0_CIELO_BUCLE;
        if (sitio >= 130) {
            const n0_rect_t tapa[] = {{0, 0, l->ancho, fin}, {0, (int16_t)(rej - 4), l->ancho, l->alto}};
            n0_cielo_sistema(l, l->ancho / 2, fin + sitio / 2, 860, vuelta, tapa, 2, N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, 156}, N0_PAPEL);
            n0_cielo_estrellas(l, (n0_rect_t){0, 4, l->ancho, 150}, 41, N0_TINTA);
        } else {
            n0_cielo_miniatura(l, 274, 66, vuelta, N0_TINTA);
        }
        placa(l, x0, y, 126, alto_franja);
        placa(l, 330, y, (int16_t)(x0 + w - 330), alto_franja);
    }
    g_inicio = true;
    if (m->fondo == N0_FONDO_MAR) {
        // El cielo, detrás de la hora: la Vía Láctea, o la lluvia si llueve de verdad.
        const char *c = "";
        for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano)
            if (v->nodos[i].tipo == N0_NODO_TIEMPO && v->nodos[i].c) c = v->nodos[i].c;
        if (strstr(c, "lluvia") || strstr(c, "llovizna") || strstr(c, "chubascos") || strstr(c, "tormenta"))
            n0_mar_lluvia(l, (n0_rect_t){0, 0, l->ancho, MAR_AGUA - 4}, N0_TINTA);
        else
            n0_mar_via_lactea(l, MAR_AGUA - 4, 190, N0_TINTA);
        placa(l, x0 + w - 86, y, 86, alto_franja);
        if (t->a)
            for (int k = 0; k < 8; k++) n0_logo(l, (int16_t)(cx + AIRE_X[k]), (int16_t)(base + AIRE_Y[k]), 1, forma_logo(), N0_PAPEL);
    }
    if (t->a) cx = (int16_t)(cx + n0_logo(l, cx, base, 1, forma_logo(), N0_TINTA) + 8);
    if (t->b) n0_texto_pintar(l, fp, cx, base, t->b, N0_TINTA);
    pila(l, fp, (int16_t)(x0 + w - (ventana ? 70 : 0)), base, t);
    if (ventana) {
        n0_invertir(l, (n0_rect_t){3, 3, (int16_t)(l->ancho - 6), (int16_t)(y + alto_franja)});
        botones_ventana(l, (int16_t)(l->ancho - 8), (int16_t)(3 + (y + alto_franja) / 2), 3);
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
    if (m->cabeza == N0_CABEZA_GRANDE) {
        y = cabecera_telefono(l, m, reloj, tiempo, y);
    } else {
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
        if (!suelto()) placa(l, x0, (int16_t)(base_reloj - subida), n0_texto_ancho(fr, hora), subida);
        con_aire(l, fr, x0, base_reloj, hora);
        if (lugar) {
            // El sitio que deja la fecha, que comparte renglón con el lugar.
            // Medio ancho a ojo recortaba "GRANADA · ESTACIÓN CENTRAL" aunque
            // sobrara hueco a su derecha.
            int16_t libre_lugar = (int16_t)(w - n0_texto_ancho(fp, fecha) - 16);
            if (libre_lugar < 40) libre_lugar = 40;
            const int16_t lw = n0_texto_ancho(fp, lugar);
            placa(l, x0, (int16_t)(fondo - fp->alto_linea), lw < libre_lugar ? lw : libre_lugar, fp->alto_linea);
            n0_texto_pintar_ancho(l, fp, x0, (int16_t)(fondo - fp->alto_linea + fp->ascenso),
                                  lugar, libre_lugar, N0_TINTA);
        }

        // Columna derecha: temperatura, cielo y fecha, alineadas a la derecha.
        int16_t yd = (int16_t)(fondo - alto_der);
        int16_t aw = n0_texto_ancho(ft, temp);
        {
            const int16_t ico = tiempo && tiempo->c ? (int16_t)(8 + ft->alto_linea) : 0;
            if (!suelto()) placa(l, (int16_t)(x0 + w - aw - ico), yd, (int16_t)(aw + ico), ft->alto_linea);
        }
        con_aire(l, ft, (int16_t)(x0 + w - aw), (int16_t)(yd + ft->ascenso), temp);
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
            for (int k = 0; k < 8 && suelto() && ix > x0; k++) dibujo(l, tiempo->c, (n0_rect_t){(int16_t)(ix + AIRE_X[k]), (int16_t)(yd + AIRE_Y[k]), lado, lado}, N0_PAPEL);
            if (ix > x0) dibujo(l, tiempo->c, (n0_rect_t){ix, yd, lado, lado}, N0_TINTA);
        }
        yd = (int16_t)(yd + ft->alto_linea);
        aw = n0_texto_ancho(fp, cielo);
        // Si pisa el reloj se queda en lo de hace cuánto: el cielo ya lo dice el dibujo.
        const char *edad = strstr(cielo, " · ");
        if (edad && aw > w - n0_texto_ancho(fr, hora) - 12) {
            cielo = edad + strlen(" · ");
            aw = n0_texto_ancho(fp, cielo);
        }
        if (!suelto()) placa(l, (int16_t)(x0 + w - aw), yd, aw, fp->alto_linea);
        con_aire(l, fp, (int16_t)(x0 + w - aw), (int16_t)(yd + fp->ascenso), cielo);
        yd = (int16_t)(yd + fp->alto_linea);
        aw = n0_texto_ancho(fp, fecha);
        if (!suelto()) placa(l, (int16_t)(x0 + w - aw), yd, aw, fp->alto_linea);
        con_aire(l, fp, (int16_t)(x0 + w - aw), (int16_t)(yd + fp->ascenso), fecha);

        y = (int16_t)(fondo + 14);
    }

    // 3. La regla que separa la cabecera del resto, a sangre como en las apps,
    // y el relieve de ahí para abajo. La hora y el tiempo se quedan sobre
    // blanco: son lo que se lee de lejos.
    if (m->cabeza == N0_CABEZA_MARCA) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, (int16_t)(y + GRUESO)});
    else if (m->cabeza == N0_CABEZA_SURCO) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, y});
    else if (m->cabeza == N0_CABEZA_CENEFA) n0_patio_cabecera(l, y);
    else if (m->cabeza == N0_CABEZA_SURCO_ROTO) n0_menhir_cabecera(l, y);
    else if (m->fondo != N0_FONDO_CIELO && m->cabeza != N0_CABEZA_GRANDE && m->cabeza != N0_CABEZA_LISA) regla(l, 0, y, l->ancho);
    const int16_t y_pie = (int16_t)(l->alto - TAB_MARGEN - fp->alto_linea);
    if (m->fondo && m->fondo < N0_FONDO_CIELO) relieve(l, (int16_t)(y + GRUESO), (int16_t)(y_pie - 10));
    y = (int16_t)(y + 14);

    const int16_t y_rej = rejilla_y(v, t, fp, (int16_t)(y_pie - 10));

    if (m->fondo == N0_FONDO_MAR) {
        const int16_t desde = sitio_ballena(v, m, y, y_rej, N0_MAR_CERCA, N0_MAR_ENTERA);
        if (desde - y >= N0_MAR_CERCA) n0_mar_pasa(l, (int16_t)(y - 1), desde, N0_TINTA);
        y = desde;
    } else if (m->fondo == N0_FONDO_DISCO) {
        const int16_t desde = sitio_ballena(v, m, y, y_rej, N0_SURCOS_CERCA, N0_SURCOS_ENTERO);
        n0_surcos_inicio(l, (int16_t)(y - 14), (int16_t)(desde - y >= N0_SURCOS_CERCA ? desde - 8 : y));
        y = desde;
    } else if (m->fondo == N0_FONDO_PATIO) {
        const int16_t desde = sitio_ballena(v, m, y, y_rej, N0_PATIO_CERCA, N0_PATIO_ENTERO);
        if (desde - y >= N0_PATIO_CERCA) n0_patio_toques(l, (int16_t)(y - 14), (int16_t)(desde - 6));
        else n0_patio_cenefa(l, 0, (int16_t)(y - 10), l->ancho, N0_TINTA);
        y = desde;
    } else if (m->fondo == N0_FONDO_PRADO) {
        const int16_t desde = sitio_ballena(v, m, y, y_rej, N0_MENHIR_CERCA, N0_MENHIR_ENTERO);
        if (desde - y >= N0_MENHIR_CERCA) n0_menhir_inicio(l, (int16_t)(y - 14), (int16_t)(desde - 2));
        else n0_menhir_surco(l, 0, (int16_t)(y - 9), l->ancho, N0_TINTA);
        y = desde;
    }

    // 4. Los paneles, ANTES de las apps.
    const paneles_t pn = repartir_paneles(v, m, y, y_rej);
    for (int k = 0; k < pn.n; k++) y = panel(l, v, m, &pn, k, x0, w, y);

    // 5. El pie, a sangre. Va ANTES de la rejilla porque la rejilla se reparte
    // el hueco que queda entre el panel y él.
    if (m->fondo == N0_FONDO_CIELO)
        n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(y_pie - 10), l->ancho, (int16_t)(l->alto - y_pie + 10)}, N0_PAPEL);
    if (m->cabeza != N0_CABEZA_GRANDE && m->cabeza != N0_CABEZA_LISA && m->cabeza < N0_CABEZA_MAR) regla(l, 0, (int16_t)(y_pie - 10), l->ancho);
    if (ventana) {
        // La barra de tareas: el botón de siempre y, hundido, lo último que ha pasado.
        const int16_t h = (int16_t)(l->alto - y_pie), cy = (int16_t)(y_pie - 9 + (l->alto - y_pie + 9) / 2);
        const n0_rect_t b = {6, (int16_t)(cy - h / 2 - 1), 94, h}, c = {106, b.y, (int16_t)(l->ancho - 112), h};
        const n0_fuente_t *fv = f_valor(m);
        tarjeta(l, b, false);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(b.x + 8), (int16_t)(cy - 13), 19, 23}, N0_TINTA);
        n0_logo_s(l, (int16_t)(b.x + 11), (int16_t)(cy + 8), 1, N0_PAPEL);
        n0_texto_pintar(l, fv, (int16_t)(b.x + 34), base_en(fv, (int16_t)(cy - 1)), "Inicio", N0_TINTA);
        n0_rect_borde(l, c, N0_TINTA);
        for (int16_t x = c.x; x < c.x + c.w; x = (int16_t)(x + 2)) n0_punto(l, x, (int16_t)(c.y + 1), N0_TINTA);
        for (int16_t k = c.y; k < c.y + c.h; k = (int16_t)(k + 2)) n0_punto(l, (int16_t)(c.x + 1), k, N0_TINTA);
        char pie[64];
        n0_frase(pie, (int)sizeof(pie), t->d ? t->d : TAB_SIN_DATO "  SIN SINCRONIZAR");
        n0_texto_pintar_ancho(l, fv, (int16_t)(c.x + 12), base_en(fv, cy), pie, (int16_t)(c.w - 20), N0_TINTA);
    } else {
        // Sin pie tampoco se deja el hueco en blanco: una franja vacía parece
        // una pantalla a medio pintar, y esto dice que falta el dato.
        const char *pie = t->d ? t->d : TAB_SIN_DATO "  SIN SINCRONIZAR";
        char natural[64];
        if (m->etiqueta == N0_ETIQUETA_FRASE) {
            n0_frase(natural, (int)sizeof(natural), pie);
            pie = natural;
        }
        int16_t aw = n0_texto_ancho(fp, pie);
        n0_texto_pintar(l, fp, (int16_t)(x0 + (w - aw) / 2), (int16_t)(y_pie + fp->ascenso),
                        pie, N0_TINTA);
    }

    // 6. La rejilla de apps.
    for (int16_t i = t->hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == N0_NODO_REJILLA) rejilla(l, v, m, &v->nodos[i], y_rej > y ? y_rej : y, (int16_t)(y_pie - 10));
    g_inicio = false;
    if (m->fondo == N0_FONDO_MAR) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});  // y se hace de noche
}

// --- El clima -------------------------------------------------------------------
//
// Tres bloques: el día elegido, sus horas y la semana. Las medidas son para 480x800, y
// las alturas se reparten lo que sobra para que en otra maqueta no se solapen.

// La lluvia de una columna: la barra se llena con la probabilidad y debajo va el número.
// Con un cero no se pinta nada: siete «0%» seguidos esconden el día que sí llueve.
static void lluvia(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t y, int16_t w,
                   int16_t prob, uint8_t tinta) {
    if (prob <= 0) return;
    const n0_rect_t b = {(int16_t)(x + 6), y, (int16_t)(w - 12), 8};
    if (g_tema->cajas == N0_CAJA_SOMBRA) {
        n0_rect_borde(l, b, tinta);
        n0_rect_lleno(l, (n0_rect_t){b.x, b.y, (int16_t)((b.w * prob + 99) / 100), b.h}, tinta);
    } else {
        barra_de(l, b, prob * 10);
    }
    char t[8];
    snprintf(t, sizeof(t), "%d%%", prob);
    n0_texto_pintar(l, f, (int16_t)(x + (w - n0_texto_ancho(f, t)) / 2),
                    (int16_t)(y + 11 + f->ascenso), t, tinta);
}

static void centrado(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t w, int16_t base,
                     const char *s) {
    n0_texto_pintar(l, f, (int16_t)(x + (w - n0_texto_ancho(f, s)) / 2), base, s, N0_TINTA);
}

static void clima(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                  int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m), *fr = m->f_reloj;
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x);
    const int16_t rot = (int16_t)(fp->alto_linea + 2 + GRUESO + 6);
    enum { DIBUJO = 104, DATO = 32, COL_TRAMO = 136, COL_DIA = 164 };
    const int16_t h1 = (int16_t)(10 + rot + 2 + DIBUJO + 10 + 2 * DATO + 8);
    int16_t aire = (int16_t)((alto - h1 - 2 * rot - COL_TRAMO - COL_DIA) / 4);
    if (aire < 4) aire = 4;
    if (aire > 16) aire = 16;

    // 1. El día elegido.
    int16_t y = (int16_t)(y0 + aire);
    const char *medido = NULL;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == N0_NODO_KV && v->nodos[i].c && !v->nodos[i].c[0])
            medido = v->nodos[i].b;
    char dato[40];
    if (medido) snprintf(dato, sizeof(dato), "DATOS: %s", medido);
    n0_rect_t c = {x0, y, (int16_t)(w - SOMBRA), h1};
    tarjeta(l, c, false);
    const int16_t xi = (int16_t)(x0 + 10), wi = (int16_t)(c.w - 20);
    int16_t yi = (int16_t)(rotulo(l, fp, xi, (int16_t)(y + 10), wi, n->d, medido ? dato : NULL) + 8);
    dibujo(l, n->c, (n0_rect_t){(int16_t)(xi + 4), yi, DIBUJO, DIBUJO}, N0_TINTA);

    // El número grande. Su fuente solo tiene cifras, así que el grado se dibuja.
    char num[8];
    snprintf(num, sizeof(num), "%s", n->a ? n->a : "");
    char *grado = strstr(num, "°");
    if (grado) *grado = 0;
    const int16_t xn = (int16_t)(xi + DIBUJO + 24);
    const int16_t base = (int16_t)(yi + (vinilo() ? -4 : 8) + n0_texto_subida(fr, "0"));
    int16_t ancho = n0_texto_pintar(l, fr, xn, base, num, N0_TINTA);
    if (grado) {
        const n0_rect_t g = {(int16_t)(xn + ancho + 2), (int16_t)(yi + 8), 14, 14};
        if (nazari()) {  // un rombo, como los puntos de su letra
            n0_patio_rombo(l, g.x + 8, g.y + 7, 8, 8, N0_TINTA);
            n0_patio_rombo(l, g.x + 8, g.y + 7, 3, 3, N0_PAPEL);
        } else if (petreo()) {  // tallado, como los números
            n0_menhir_canto(l, g.x + 9, g.y + 4, 9, N0_TINTA);
            n0_menhir_canto(l, g.x + 9, g.y + 4, 4, N0_PAPEL);
        } else if (vinilo()) {  // redondo, como el de Inter
            n0_surcos_llena(l, g.x + 8, yi + 4, 8, N0_TINTA);
            n0_surcos_llena(l, g.x + 8, yi + 4, 4, N0_PAPEL);
        } else for (int16_t k = 0; k < 4; k++)
            n0_rect_borde(l, (n0_rect_t){(int16_t)(g.x + k), (int16_t)(g.y + k),
                                         (int16_t)(g.w - 2 * k), (int16_t)(g.h - 2 * k)}, N0_TINTA);
    }
    n0_texto_pintar_ancho(l, fg, xn, (int16_t)(yi + DIBUJO - 8), n->b ? n->b : "",
                          (int16_t)(xi + wi - xn), N0_TINTA);

    // Los datos: los que no llevan dibujo, a la derecha del número; los demás, de tres
    // en tres debajo.
    int16_t k = 0, s = 0;
    const int16_t yd = (int16_t)(yi + DIBUJO + 10), tercio = (int16_t)(wi / 3);
    n0_hlinea(l, xi, (int16_t)(yd - 4), wi, N0_TINTA);
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *d = &v->nodos[i];
        if (d->tipo != N0_NODO_KV || (d->c && !d->c[0])) continue;
        if (!d->c) {
            const int16_t bs = (int16_t)(yi + 8 + fg->ascenso + s++ * (fg->alto_linea + 2));
            const int16_t aw = n0_texto_ancho(fg, d->b);
            n0_texto_pintar(l, fg, (int16_t)(xi + wi - aw), bs, d->b, N0_TINTA);
            n0_texto_pintar(l, fp, (int16_t)(xi + wi - 92), bs, d->a, N0_TINTA);
            continue;
        }
        const int16_t x = (int16_t)(xi + k % 3 * tercio), yy = (int16_t)(yd + k / 3 * DATO);
        dibujo(l, d->c, (n0_rect_t){(int16_t)(x + 2), (int16_t)(yy + 2), 28, 28}, N0_TINTA);
        n0_texto_pintar_ancho(l, m->f_cuerpo, (int16_t)(x + 36),
                              (int16_t)(yy + 16 + n0_texto_subida(m->f_cuerpo, "0") / 2), d->b,
                              (int16_t)(tercio - 38), N0_TINTA);
        k++;
    }

    // 2. Las horas, en una tarjeta con ocho columnas.
    y = (int16_t)(y + h1 + aire + SOMBRA);
    y = (int16_t)(rotulo(l, fp, x0, y, w, "Por horas", NULL) + 6);
    c = (n0_rect_t){x0, y, (int16_t)(w - SOMBRA), COL_TRAMO};
    tarjeta(l, c, false);
    int16_t cw = (int16_t)((c.w - 4) / 8);
    k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *t = &v->nodos[i];
        if (t->tipo != N0_NODO_TRAMO) continue;
        const int16_t x = (int16_t)(c.x + 2 + (c.w - 4 - 8 * cw) / 2 + k * cw);
        if (k > 0) linea_vertical_punteada(l, x, (int16_t)(y + 8), COL_TRAMO - 16);
        centrado(l, fp, x, cw, (int16_t)(y + 6 + fp->ascenso), t->a);
        dibujo(l, t->c, (n0_rect_t){(int16_t)(x + (cw - 40) / 2), (int16_t)(y + 28), 40, 40}, N0_TINTA);
        centrado(l, m->f_cuerpo, x, cw, (int16_t)(y + 70 + m->f_cuerpo->ascenso), t->b);
        lluvia(l, fp, x, (int16_t)(y + COL_TRAMO - 32), cw, t->pagina, N0_TINTA);
        k++;
    }

    // 3. La semana. Cada día su tarjeta, y el elegido en negativo, como en el inicio.
    y = (int16_t)(y + COL_TRAMO + aire + SOMBRA);
    y = (int16_t)(rotulo(l, fp, x0, y, w, "La semana", NULL) + 6);
    const int16_t hueco = 6;
    cw = (int16_t)((w - 6 * hueco) / 7);
    k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *d = &v->nodos[i];
        if (d->tipo != N0_NODO_DIA) continue;
        const n0_rect_t r = {(int16_t)(x0 + k * (cw + hueco)), y, (int16_t)(cw - SOMBRA), COL_DIA};
        tarjeta(l, r, false);
        // «MAR 22», en dos renglones.
        char nom[12];
        n0_mayusculas(nom, (int)sizeof(nom), d->a);
        char *dia = strchr(nom, ' ');
        if (dia) *dia++ = 0;
        centrado(l, fp, r.x, r.w, (int16_t)(y + 5 + fp->ascenso), nom);
        centrado(l, fp, r.x, r.w, (int16_t)(y + 23 + fp->ascenso), dia ? dia : "");
        dibujo(l, d->c, (n0_rect_t){(int16_t)(r.x + (r.w - 40) / 2), (int16_t)(y + 46), 40, 40}, N0_TINTA);
        centrado(l, fg, r.x, r.w, (int16_t)(y + 86 + fg->ascenso), d->b);
        centrado(l, fp, r.x, r.w, (int16_t)(y + 110 + fp->ascenso), d->d);
        lluvia(l, fp, r.x, (int16_t)(y + COL_DIA - 32), r.w, d->pagina, N0_TINTA);
        if (k == n->sel)
            invertir_tarjeta(l, r, r.h);
        k++;
    }
}

// --- El horario ------------------------------------------------------------------
//
// Lo de arriba contesta «¿qué me toca?» sin leer nada más: una tarjeta negra con lo de
// ahora y cuánto queda, y debajo lo siguiente. El resto es el día hora a hora, a escala,
// siempre entero en una pantalla: las horas libres se encogen y lo corto se estira lo
// justo para que se lea.

#define N0_BLOQUES_DIA 24

static const n0_nodo_t *hijo_de(const n0_vista_t *v, const n0_nodo_t *n, uint8_t tipo) {
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == tipo) return &v->nodos[i];
    return NULL;
}

static int los_bloques(const n0_vista_t *v, const n0_nodo_t *n, const n0_nodo_t **out) {
    int k = 0;
    for (int16_t i = n->hijo; i >= 0 && k < N0_BLOQUES_DIA; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == N0_NODO_BLOQUE) out[k++] = &v->nodos[i];
    return k;
}

// «AHORA», y debajo lo siguiente. Devuelve la y donde acaba.
static int16_t lo_de_ahora(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m,
                           const n0_nodo_t *n, int16_t y) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m);
    const n0_fuente_t *ft = m->f_titulo ? m->f_titulo : m->f_cuerpo;
    const n0_nodo_t *luego = hijo_de(v, n, N0_NODO_KV);
    const int16_t FILA = 38, x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x - SOMBRA);
    const int16_t xi = (int16_t)(x0 + 12), wi = (int16_t)(w - 24);
    const int16_t va = n->pagina;
    const int16_t alto = (int16_t)(12 + fp->alto_linea + 10 + ft->alto_linea + fp->alto_linea +
                                   (va >= 0 ? 20 : 0) + 10);
    tarjeta(l, (n0_rect_t){x0, y, w, (int16_t)(alto + (luego ? FILA : 0))}, false);
    int16_t yy = (int16_t)(rotulo(l, fp, xi, (int16_t)(y + 10), wi, "Ahora", n->c) + 4);
    // El nombre, tan grande como quepa.
    const n0_fuente_t *fn = n0_texto_ancho(ft, n->a) <= wi ? ft : fg;
    n0_texto_pintar_ancho(l, fn, xi, base_en(fn, (int16_t)(yy + ft->alto_linea / 2)), n->a, wi,
                          N0_TINTA);
    yy = (int16_t)(yy + ft->alto_linea);
    n0_texto_pintar_ancho(l, fp, xi, (int16_t)(yy + fp->ascenso), n->b ? n->b : "", wi, N0_TINTA);
    if (va >= 0) {
        const n0_rect_t b = {xi, (int16_t)(yy + fp->alto_linea + 6), wi, 12};
        if (m->cajas == N0_CAJA_SOMBRA) {
            marco(l, b, N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){b.x, b.y, (int16_t)((int32_t)b.w * va / 1000), b.h}, N0_TINTA);
        } else {
            barra_de(l, b, va);
        }
        // Negra solo si toca algo: de lejos, negro es «estás en ello».
        if (suelto()) invertir_redonda(l, (n0_rect_t){x0, y, w, (int16_t)(alto - 4)}, 18);
        else invertir_tarjeta(l, (n0_rect_t){x0, y, w, (int16_t)(alto + (luego ? FILA : 0))}, alto);
    }
    if (luego) {
        const int16_t base = base_en(fp, (int16_t)(y + alto + FILA / 2 - 1));
        if (!suelto()) regla(l, x0, (int16_t)(y + alto - GRUESO), w);
        int16_t x = (int16_t)(xi + n0_texto_pintar(l, fp, xi, base, luego->a, N0_TINTA) + 12);
        char txt[96];
        rotular(txt, (int)sizeof(txt), luego->b);
        n0_texto_pintar_ancho(l, fg, x, base_en(fg, (int16_t)(y + alto + FILA / 2 - 1)), txt,
                              (int16_t)(xi + wi - x), N0_TINTA);
    }
    return (int16_t)(y + alto + (luego ? FILA : 0) + SOMBRA);
}

// A qué altura cae cada hora. Los puntos son las horas en punto y los límites de los
// bloques; entre dos puntos la escala es la misma.
typedef struct {
    int n;
    int16_t min[25 + 2 * N0_BLOQUES_DIA];
    int16_t y[25 + 2 * N0_BLOQUES_DIA];
} escala_t;

static void punto_de(escala_t *e, int16_t minuto) {
    int i = e->n;
    while (i > 0 && e->min[i - 1] >= minuto) i--;
    if (i < e->n && e->min[i] == minuto) return;
    for (int k = e->n++; k > i; k--) e->min[k] = e->min[k - 1];
    e->min[i] = minuto;
}

static int16_t cae(const escala_t *e, int16_t minuto) {
    int i = 0;
    while (i + 2 < e->n && e->min[i + 1] <= minuto) i++;
    const int32_t d = e->min[i + 1] - e->min[i];
    return (int16_t)(e->y[i] + (int32_t)(minuto - e->min[i]) * (e->y[i + 1] - e->y[i]) / d);
}

// Reparte `alto` con `hora` píxeles por hora y ningún bloque más bajo que `minimo`.
// Devuelve lo que ocupa.
static int16_t repartir(escala_t *e, const n0_nodo_t *const *b, int nb, int16_t hora,
                        int16_t minimo) {
    int k = 0;
    e->y[0] = 0;
    for (int i = 0; i + 1 < e->n;) {
        while (k < nb && b[k]->paginas <= e->min[i]) k++;
        const bool ocupado = k < nb && b[k]->pagina <= e->min[i];
        int fin = i + 1;
        if (ocupado)
            while (e->min[fin] < b[k]->paginas) fin++;
        const int32_t dur = e->min[fin] - e->min[i];
        // Libre, o ya pasado: la mitad.
        const bool encoge = !ocupado || b[k]->modo == N0_BLOQUE_PASADO;
        int32_t h = dur * hora / (encoge ? 120 : 60);
        if (ocupado && h < minimo) h = minimo;
        for (int j = i + 1; j <= fin; j++)
            e->y[j] = (int16_t)(e->y[i] + h * (e->min[j] - e->min[i]) / dur);
        i = fin;
    }
    return e->y[e->n - 1];
}

static void bloque(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *b, n0_rect_t r) {
    const n0_fuente_t *fp = f_valor(m);
    const bool ya = b->modo == N0_BLOQUE_PASADO, es = b->modo == N0_BLOQUE_AHORA;
    const n0_fuente_t *fg = ya ? fp : f_fuerte(m);
    const uint8_t tinta = es ? N0_PAPEL : N0_TINTA;
    if (ya) {
        n0_rect_lleno(l, r, N0_PAPEL);
        caja_punteada(l, r);
    } else if (!es && (m->cajas == N0_CAJA_REDONDA || m->cajas == N0_CAJA_RAYA || suelto())) {
        // Sin caja, lo que dura se ve en una barra a la izquierda.
        n0_rect_lleno(l, r, N0_PAPEL);
        if (vinilo()) {
            n0_rect_lleno(l, (n0_rect_t){r.x, r.y, 3, r.h}, N0_TINTA);
            n0_vlinea(l, (int16_t)(r.x + 5), r.y, r.h, N0_TINTA);
        }
        else if (nazari()) {
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + 1), r.y, 2, r.h}, N0_TINTA);
            n0_patio_rombo(l, r.x + 2, r.y + r.h / 2, 4, r.h > 30 ? 9 : 6, N0_TINTA);
        }
        else if (petreo()) n0_menhir_piedra(l, r.x, r.y, 6, r.h, N0_TINTA);
        else n0_rect_lleno(l, (n0_rect_t){r.x, r.y, 4, r.h}, N0_TINTA);
        if (suelto()) n0_rect_lleno(l, (n0_rect_t){(int16_t)(r.x + r.w), r.y, 6, r.h}, N0_PAPEL);
    } else {
        tarjeta(l, r, es);
    }

    char txt[96];
    rotular(txt, (int)sizeof(txt), b->a);
    const int16_t xi = (int16_t)(r.x + 10), hw = n0_texto_ancho(fp, b->b);
    const int16_t libre = (int16_t)(r.w - 20 - hw - 12), tw = n0_texto_ancho(fg, txt);
    // Con sitio, dónde es va en su renglón; si no, detrás del nombre.
    const bool dos = b->c && b->c[0] && r.h >= 52;
    const int16_t cy = (int16_t)(r.y + r.h / 2 - (dos ? 11 : 0));
    n0_texto_pintar_ancho(l, fg, xi, base_en(fg, cy), txt, libre, tinta);
    n0_texto_pintar(l, fp, (int16_t)(r.x + r.w - 10 - hw), base_en(fp, cy), b->b, tinta);
    if (dos)
        n0_texto_pintar_ancho(l, fp, xi, base_en(fp, (int16_t)(cy + 24)), b->c,
                              (int16_t)(r.w - 20), tinta);
    else if (b->c && b->c[0] && tw + 12 + n0_texto_ancho(fp, b->c) <= libre)
        n0_texto_pintar(l, fp, (int16_t)(xi + tw + 12), base_en(fp, cy), b->c, tinta);
}

static void horario(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                    int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m);
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x), CANAL = 34;
    int16_t y = y0;
    const n0_nodo_t *ahora = hijo_de(v, n, N0_NODO_AHORA);
    if (ahora) y = (int16_t)(lo_de_ahora(l, v, m, ahora, y) + 14);
    y = (int16_t)(rotulo(l, fp, x0, y, w, n->a, n->b) + 14);

    const n0_nodo_t *b[N0_BLOQUES_DIA];
    const int nb = los_bloques(v, n, b);
    if (nb == 0) return;
    const int16_t hasta = (int16_t)(y0 + alto - 14);
    const int16_t h0 = (int16_t)(b[0]->pagina / 60), h1 = (int16_t)((b[nb - 1]->paginas + 59) / 60);
    static escala_t e;
    e.n = 0;
    for (int16_t h = h0; h <= h1; h++) punto_de(&e, (int16_t)(h * 60));
    for (int k = 0; k < nb; k++) {
        punto_de(&e, b[k]->pagina);
        punto_de(&e, b[k]->paginas);
    }
    for (int16_t minimo = 30; minimo >= 18; minimo = (int16_t)(minimo - 4)) {
        int16_t hora = 84;
        while (hora > 12 && repartir(&e, b, nb, hora, minimo) > hasta - y) hora = (int16_t)(hora - 2);
        if (repartir(&e, b, nb, hora, minimo) <= hasta - y) break;
    }

    // Las horas, cada una con su raya. Donde se juntan demasiado, el número se salta.
    const int16_t JUNTAS = 17;
    const bool en_hoy = n->sel >= h0 * 60 && n->sel <= h1 * 60;
    const int16_t yn = en_hoy ? (int16_t)(y + cae(&e, n->sel)) : -100;
    int16_t ultima = -100;
    for (int16_t h = h0; h <= h1; h++) {
        const int16_t yh = (int16_t)(y + cae(&e, (int16_t)(h * 60)));
        linea_punteada(l, (int16_t)(x0 + CANAL), yh, (int16_t)(w - CANAL), 4);
        // Ni debajo de la flecha de ahora.
        if (yh - ultima < JUNTAS || (yh - yn < JUNTAS && yn - yh < JUNTAS)) continue;
        char t[8];
        snprintf(t, sizeof(t), "%02d", h);
        n0_rect_lleno(l, (n0_rect_t){x0, (int16_t)(yh - 8), 24, 16}, N0_PAPEL);
        n0_texto_pintar(l, fp, (int16_t)(x0 + 2), base_en(fp, yh), t, N0_TINTA);
        ultima = yh;
    }
    for (int k = 0; k < nb; k++) {
        const int16_t ya = (int16_t)(y + cae(&e, b[k]->pagina)), yb = (int16_t)(y + cae(&e, b[k]->paginas));
        bloque(l, m, b[k], (n0_rect_t){(int16_t)(x0 + CANAL), (int16_t)(ya + 1),
                                       (int16_t)(w - CANAL - SOMBRA), (int16_t)(yb - ya - 4)});
    }
    // Por dónde va el día: una flecha en el margen.
    if (en_hoy) {
        n0_rect_lleno(l, (n0_rect_t){x0, (int16_t)(yn - 8), (int16_t)(CANAL - 3), 16}, N0_PAPEL);
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x0 + 2), (int16_t)(yn - 1), 20, 3}, N0_TINTA);
        triangulo(l, (int16_t)(x0 + CANAL - 4 - TRIANGULO_ANCHO), yn, 1);
    }
}

// Un texto en una columna estrecha, partido por letras: «PSICO» y «LOGÍA».
static void en_columna(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, n0_rect_t r, uint8_t tinta) {
    char txt[96];
    n0_mayusculas(txt, (int)sizeof(txt), s);
    const char *p = txt;
    for (int16_t y = r.y; *p && y + f->alto_linea - 4 <= r.y + r.h; y = (int16_t)(y + f->alto_linea - 3)) {
        while (*p == ' ') p++;
        int n = 0, palabra = 0;
        while (p[n]) {
            uint32_t cp;
            const int k = n0_utf8(p + n, &cp);
            if (k <= 0 || n0_texto_ancho_n(f, p, n + k) > r.w) break;
            if (cp == ' ') palabra = n;
            n += k;
        }
        if (p[n] && p[n] != ' ' && palabra) n = palabra;
        if (n == 0) break;
        n0_texto_pintar_n(l, f, r.x, (int16_t)(y + f->ascenso - 2), p, n, tinta);
        p += n;
    }
}

static void semana(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                   int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m);
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x);
    enum { CANAL = 28, HUECO = 4, FILAS = 6, FILA = 28 };
    const int16_t cw = (int16_t)((w - CANAL - 6 * HUECO) / 7);
    const int16_t hd = (int16_t)(10 + fp->alto_linea + 10 + FILAS * FILA + 8);
    const n0_nodo_t *b[N0_BLOQUES_DIA], *elegido = NULL;

    int16_t y = (int16_t)(rotulo(l, fp, x0, y0, w, n->a, NULL) + 8);
    int16_t h0 = 24, h1 = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const int nb = los_bloques(v, &v->nodos[i], b);
        if (nb && b[0]->pagina / 60 < h0) h0 = (int16_t)(b[0]->pagina / 60);
        if (nb && (b[nb - 1]->paginas + 59) / 60 > h1) h1 = (int16_t)((b[nb - 1]->paginas + 59) / 60);
    }
    if (h1 <= h0) { h0 = 8; h1 = 20; }

    // Los nombres de los días; el elegido, en negativo, como en el inicio.
    const int16_t CAB = 48, yg = (int16_t)(y + CAB + 10);
    const int16_t hg = (int16_t)(y0 + alto - 12 - hd - 14 - yg);
    int16_t k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano, k++) {
        const n0_nodo_t *d = &v->nodos[i];
        const n0_rect_t r = {(int16_t)(x0 + CANAL + k * (cw + HUECO)), y, (int16_t)(cw - SOMBRA), CAB};
        tarjeta(l, r, false);
        char nom[16];
        snprintf(nom, sizeof(nom), "%s", d->a);
        char *num = strchr(nom, ' ');
        if (num) *num++ = 0;
        centrado(l, fp, r.x, r.w, (int16_t)(y + 2 + fp->ascenso), nom);
        centrado(l, fp, r.x, r.w, (int16_t)(y + 23 + fp->ascenso), num ? num : "");
        if (k != n->sel) continue;
        elegido = d;
        invertir_tarjeta(l, r, r.h);
    }

    // La rejilla: aquí todas las horas miden lo mismo, que es lo que deja comparar días.
    const int16_t cada = hg / (h1 - h0) >= fp->alto_linea ? 1 : 2;
    for (int16_t h = h0; h <= h1; h++) {
        const int16_t yh = (int16_t)(yg + (int32_t)hg * (h - h0) / (h1 - h0));
        linea_punteada(l, (int16_t)(x0 + CANAL), yh, (int16_t)(w - CANAL), 4);
        if ((h - h0) % cada) continue;
        char t[8];
        snprintf(t, sizeof(t), "%02d", h);
        n0_rect_lleno(l, (n0_rect_t){x0, (int16_t)(yh - 10), 24, 20}, N0_PAPEL);
        n0_texto_pintar(l, fp, (int16_t)(x0 + 2), base_en(fp, yh), t, N0_TINTA);
    }
    k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano, k++) {
        const int nb = los_bloques(v, &v->nodos[i], b);
        for (int j = 0; j < nb; j++) {
            const int32_t t = 60 * (h1 - h0);
            const int16_t ya = (int16_t)(yg + (int32_t)hg * (b[j]->pagina - h0 * 60) / t);
            const int16_t yb = (int16_t)(yg + (int32_t)hg * (b[j]->paginas - h0 * 60) / t);
            const n0_rect_t r = {(int16_t)(x0 + CANAL + k * (cw + HUECO)), ya, cw,
                                 (int16_t)(yb - ya - 1 < 5 ? 5 : yb - ya - 1)};
            const bool es = b[j]->modo == N0_BLOQUE_AHORA;
            const int cj = m->cajas;
            if (cj == N0_CAJA_SURCO) {
                hilo_redondo(l, r, r.h < 20 ? 4 : 10, es);
            } else if (cj == N0_CAJA_CARTELA) {
                n0_rect_lleno(l, r, N0_PAPEL);
                if (es) n0_patio_cartela(l, r, N0_TINTA);
                else n0_patio_marco(l, r, N0_TINTA);
            } else if (cj == N0_CAJA_LOSA) {
                n0_rect_lleno(l, r, N0_PAPEL);
                if (es) n0_menhir_losa(l, r, N0_TINTA);
                else n0_menhir_marco(l, r, N0_TINTA);
            } else if (cj == N0_CAJA_REDONDA || cj == N0_CAJA_GRUPO || cj == N0_CAJA_CHAPA || cj == N0_CAJA_MAR) {
                hilo_redondo(l, r, 6, es);
            } else {
                n0_rect_lleno(l, r, es ? N0_TINTA : N0_PAPEL);
                if (cj == N0_CAJA_SOMBRA) marco(l, r, N0_TINTA);
                else n0_rect_borde(l, r, N0_TINTA);
                if (cj == N0_CAJA_RAYA) n0_rect_lleno(l, (n0_rect_t){r.x, r.y, 3, r.h}, N0_TINTA);
                if (cj == N0_CAJA_BISEL || cj == N0_CAJA_VENTANA) {
                    n0_hlinea(l, (int16_t)(r.x + 1), (int16_t)(r.y + r.h), r.w, N0_TINTA);
                    n0_vlinea(l, (int16_t)(r.x + r.w), (int16_t)(r.y + 1), r.h, N0_TINTA);
                }
            }
            en_columna(l, fp, b[j]->a, (n0_rect_t){(int16_t)(r.x + 4), (int16_t)(r.y + 2),
                                                   (int16_t)(r.w - 7), (int16_t)(r.h - 3)},
                       es ? N0_PAPEL : N0_TINTA);
        }
    }

    // El día elegido, que en la rejilla no se lee entero.
    if (!elegido) return;
    const n0_rect_t c = {x0, (int16_t)(y0 + alto - 12 - hd), (int16_t)(w - SOMBRA), hd};
    tarjeta(l, c, false);
    const int16_t xi = (int16_t)(c.x + 10), wi = (int16_t)(c.w - 20);
    y = (int16_t)(rotulo(l, fp, xi, (int16_t)(c.y + 10), wi, elegido->b, elegido->c) + 6);
    const int nb = los_bloques(v, elegido, b);
    if (nb == 0)
        n0_texto_pintar(l, m->f_cuerpo, xi, base_en(m->f_cuerpo, (int16_t)(y + FILA / 2)),
                        "Sin actividades.", N0_TINTA);
    // Si no caben, se empieza por lo que toca ahora: lo pasado sobra.
    int desde = 0;
    while (nb - desde > FILAS && b[desde]->modo == N0_BLOQUE_PASADO) desde++;
    for (int j = desde; j < nb && j < desde + FILAS; j++, y = (int16_t)(y + FILA)) {
        const int16_t cy = (int16_t)(y + FILA / 2);
        if (j == desde + FILAS - 1 && nb > desde + FILAS) {
            char t[24];
            snprintf(t, sizeof(t), "Y %d MÁS", nb - j);
            n0_texto_pintar(l, fp, xi, base_en(fp, cy), t, N0_TINTA);
            break;
        }
        const bool es = b[j]->modo == N0_BLOQUE_AHORA;
        const uint8_t tinta = es ? N0_PAPEL : N0_TINTA;
        if (es) banda(l, (n0_rect_t){(int16_t)(xi - 4), (int16_t)(y + 1), (int16_t)(wi + 8), FILA - 2});
        const int16_t x = (int16_t)(xi + n0_texto_pintar(l, fp, xi, base_en(fp, cy), b[j]->b, tinta) + 12);
        char txt[96];
        rotular(txt, (int)sizeof(txt), b[j]->a);
        n0_texto_pintar_ancho(l, fg, x, base_en(fg, cy), txt, (int16_t)(xi + wi - x), tinta);
    }
}

// --- El calendario ---------------------------------------------------------------
//
// El mes arriba y lo del día elegido debajo, como el calendario del iPhone, que es lo que
// pidió el autor (23-12-2026): sin cajas ni sombras, una raya fina entre semanas, el fin de
// semana en gris, hoy en un círculo negro y un punto bajo los días que tienen algo.
//
// ASÍ ES EN NITR0S Y EN CUPERTINO. Los demás temas cambian las rayas, la ficha del día y las
// letras, y no dónde está cada cosa: hoy es siempre lo macizo y el elegido lo que lleva cerco.

// Gris con lo que hay: se quita un punto de cada dos.
static void agrisar(n0_lienzo_t *l, n0_rect_t r) {
    for (int16_t y = r.y; y < r.y + r.h; y++)
        for (int16_t x = (int16_t)(r.x + ((r.x + y) & 1)); x < r.x + r.w; x = (int16_t)(x + 2))
            n0_punto(l, x, y, N0_PAPEL);
}

static void en_medio(n0_lienzo_t *l, const n0_fuente_t *f, int16_t base, const char *s, uint8_t tinta);
static int16_t en_el_centro(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, int16_t cx, int16_t y, int16_t w);

// Una campana de 2·r de alto, centrada.
static void campana(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t tinta) {
    const int32_t arriba = cy - r, falda = r * 13 / 10, cuello = r * 6 / 10;
    disco(l, cx, arriba + r / 6, r / 6 > 0 ? r / 6 : 1, tinta);  // el asa
    for (int32_t k = 0; k <= falda; k++) {
        int32_t s;
        if (k < cuello) {
            for (s = 0; (s + 1) * (s + 1) + (cuello - k) * (cuello - k) <= cuello * cuello;) s++;
        } else {  // y se abre al bajar
            const int32_t q = k - cuello, t = falda - cuello;
            s = cuello + (r * 85 / 100 - cuello) * q * q / (t * t);
        }
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - s), (int16_t)(arriba + r / 5 + k), (int16_t)(2 * s + 1), 1}, tinta);
    }
    const int32_t borde = arriba + r / 5 + falda, g = r / 6 > 1 ? r / 6 : 1;
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - r), (int16_t)borde, (int16_t)(2 * r + 1), (int16_t)g}, tinta);
    const int32_t b = r / 4 > 1 ? r / 4 : 1;
    for (int32_t k = 0; k <= b; k++) {  // el badajo, que asoma
        int32_t s = 0;
        while ((s + 1) * (s + 1) + k * k <= b * b + 1) s++;
        n0_hlinea(l, (int16_t)(cx - s), (int16_t)(borde + g + g / 2 + k), (int16_t)(2 * s + 1), tinta);
    }
}

static void calendario(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                       int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m);
    const int cj = m->cajas;
    const bool telefono = cj == N0_CAJA_SOMBRA || cj == N0_CAJA_GRUPO;
    const bool ventana = cj == N0_CAJA_VENTANA || cj == N0_CAJA_BISEL, gris = telefono || cj == N0_CAJA_REDONDA || suelto();
    const n0_fuente_t *fc = telefono ? &n0_fuente_mes : m->f_cuerpo, *ft = telefono ? &n0_fuente_mes_titulo : m->f_titulo;
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x);
    enum { FILA = 60, RADIO = 18, CITA = 54 };
    const int dias = (int)strlen(n->d);
    #define COLUMNA(k) ((int16_t)(x0 + (int32_t)w * (k) / 7))

    int16_t y = (int16_t)(y0 + 2), base = (int16_t)(y + ft->ascenso);
    if (ventana) {
        // El mes entero en su ventana.
        const int16_t filas = (int16_t)((n->pagina + dias - 1) / 7 + 1);
        const n0_rect_t v = {x0, (int16_t)(y0 - 2), (int16_t)(w - SOMBRA),
                             (int16_t)(ft->alto_linea + fp->alto_linea + 10 + filas * FILA)};
        tarjeta(l, v, false);
        if (cj == N0_CAJA_BISEL) n0_rect_lleno(l, (n0_rect_t){(int16_t)(v.x + 3), (int16_t)(v.y + 3), (int16_t)(v.w - 8), (int16_t)(ft->alto_linea - 1)}, N0_TINTA);
        else n0_hlinea(l, v.x, (int16_t)(y + ft->alto_linea), v.w, N0_TINTA);
    }
    int16_t x = (int16_t)(x0 + 4);
    if (ventana || cj == N0_CAJA_RAYA) {
        char t[40];
        snprintf(t, sizeof(t), "%s %s", n->a, n->b);
        const uint8_t tinta = cj == N0_CAJA_BISEL ? N0_PAPEL : N0_TINTA;
        const int16_t bt = cj == N0_CAJA_BISEL ? base_en(ft, (int16_t)(y0 + ft->alto_linea / 2)) : base;
        n0_texto_pintar(l, ft, (int16_t)((l->ancho - n0_texto_ancho(ft, t)) / 2), bt, t, tinta);
    } else {
        // «Diciembre 2026», el año en gris.
        x = (int16_t)(x + n0_texto_pintar(l, ft, x, base, n->a, N0_TINTA) + 12);
        const int16_t aw = n0_texto_pintar(l, ft, x, base, n->b, N0_TINTA);
        if (gris) agrisar(l, (n0_rect_t){x, y, aw, ft->alto_linea});
    }
    y = (int16_t)(y + ft->alto_linea + 2);

    static const char *const LETRAS[7] = {"L", "M", "X", "J", "V", "S", "D"};
    for (int k = 0; k < 7; k++) {
        const int16_t a = COLUMNA(k), b = COLUMNA(k + 1);
        centrado(l, fp, a, (int16_t)(b - a), (int16_t)(y + fp->ascenso), LETRAS[k]);
        if (k >= 5 && gris) agrisar(l, (n0_rect_t){a, y, (int16_t)(b - a), fp->alto_linea});
    }
    y = (int16_t)(y + fp->alto_linea + 4);

    int16_t fila = 0;
    for (int d = 1; d <= dias; d++) {
        const int col = (n->pagina + d - 1) % 7;
        fila = (int16_t)((n->pagina + d - 1) / 7);
        const int16_t yf = (int16_t)(y + fila * FILA);
        const int16_t a = COLUMNA(col), b = COLUMNA(col + 1), cx = (int16_t)((a + b) / 2);
        const int16_t cy = (int16_t)(yf + 5 + RADIO);
        // La raya de la semana, solo sobre los días que tiene.
        if (d == 1 || col == 0) {
            const int quedan = dias - d, cols = quedan < 6 - col ? quedan + 1 : 7 - col;
            const int16_t rw = (int16_t)(COLUMNA(col + cols) - a);
            if (telefono) n0_hlinea(l, a, yf, rw, N0_TINTA);
            else if (cj == N0_CAJA_CHAPA) linea_punteada(l, a, yf, rw, 8);
            else if (cj == N0_CAJA_RAYA) n0_rect_lleno(l, (n0_rect_t){x0, yf, w, (int16_t)(fila ? 1 : 3)}, N0_TINTA);
            else if (cj == N0_CAJA_VENTANA) n0_hlinea(l, x0, yf, (int16_t)(w - SOMBRA), N0_TINTA);
            else if (cj == N0_CAJA_BISEL && !fila) n0_hlinea(l, (int16_t)(x0 + 10), yf, (int16_t)(w - 22), N0_TINTA);
        }
        // Y las de los días, si es una cuadrícula.
        if (cj == N0_CAJA_VENTANA && col) n0_vlinea(l, a, yf, FILA, N0_TINTA);
        char t[4];
        snprintf(t, sizeof(t), "%d", d % 100);
        const bool hoy = d == n->modo, elegido = d == n->sel;
        if (elegido) {
            ficha(l, cx, cy, RADIO + 3, N0_TINTA);
            ficha(l, cx, cy, RADIO + 1, N0_PAPEL);
        }
        if (hoy) ficha(l, cx, cy, elegido ? RADIO - 1 : RADIO, N0_TINTA);
        if (elegido && cj == N0_CAJA_CHAPA) {  // el cerco es una órbita, con su luna
            disco(l, cx + 16, cy - 14, 6, N0_PAPEL);
            disco(l, cx + 16, cy - 14, 4, N0_TINTA);
        }
        const int16_t tw = n0_texto_ancho(fc, t);
        n0_texto_pintar(l, fc, (int16_t)(cx - tw / 2), (int16_t)(cy + (n0_texto_subida(fc, "8") + (telefono ? 0 : 1)) / 2), t, hoy ? N0_PAPEL : N0_TINTA);
        if (col >= 5 && !hoy && gris) agrisar(l, (n0_rect_t){(int16_t)(cx - 15), (int16_t)(cy - 14), 30, 28});
        // Los eventos, macizos y más anchos cuantos más hay; los recordatorios, un aro.
        const int c = (n->d[d - 1] - '0') & 3;
        const bool avisa = (n->d[d - 1] - '0') & 4;
        const int16_t pw = (int16_t)(c ? 7 * c : 0), aw = avisa ? 9 : 0;
        int16_t px = (int16_t)(cx - (pw + aw + (pw && aw ? 4 : 0)) / 2);
        if (pw) {
            n0_rect_redondo(l, (n0_rect_t){px, (int16_t)(yf + FILA - 11), pw, 7}, 3, N0_TINTA);
            px = (int16_t)(px + pw + 4);
        }
        if (avisa) {
            disco(l, px + 4, yf + FILA - 8, 4, N0_TINTA);
            disco(l, px + 4, yf + FILA - 8, 2, N0_PAPEL);
        }
    }
    y = (int16_t)(y + (fila + 1) * FILA + 2);
    if (cj == N0_CAJA_SOMBRA || cj == N0_CAJA_GRUPO || cj == N0_CAJA_RAYA) regla(l, x0, y, w);
    #undef COLUMNA

    // Lo del día elegido.
    y = (int16_t)(y + 10);
    char dia[48];
    n0_mayusculas(dia, (int)sizeof(dia), n->c ? n->c : "");
    if (telefono) n0_texto_pintar(l, fp, (int16_t)(x0 + 4), (int16_t)(y + fp->ascenso), dia, N0_TINTA);
    else rotulo(l, fp, x0, y, w, dia, NULL);
    y = (int16_t)(y + fp->alto_linea + 6);
    const int16_t fin = (int16_t)(y0 + alto - 6);
    if (n->paginas < 0) return;
    if (n->hijo < 0) {
        n0_texto_pintar(l, m->f_cuerpo, (int16_t)(x0 + 4), base_en(m->f_cuerpo, (int16_t)(y + CITA / 2)),
                        "Sin eventos.", N0_TINTA);
        return;
    }
    int faltan = n->paginas;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) faltan++;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano, faltan--, y = (int16_t)(y + CITA)) {
        const n0_nodo_t *c = &v->nodos[i];
        const int16_t cy = (int16_t)(y + CITA / 2);
        // Un renglón se guarda para decir que hay más.
        if (y + CITA + (faltan > 1 ? fp->alto_linea : -4) > fin) {
            char t[24];
            snprintf(t, sizeof(t), "Y %d MÁS", faltan);
            n0_texto_pintar(l, fp, (int16_t)(x0 + 4), (int16_t)(y + fp->ascenso), t, N0_TINTA);
            return;
        }
        // La inicial en un círculo, donde el iPhone pone el icono.
        char ini[8] = "", may[8];
        uint32_t cp = 0;
        const int k = n0_utf8(c->a, &cp);
        if (k > 0 && k < (int)sizeof(ini)) memcpy(ini, c->a, (size_t)k);
        n0_mayusculas(may, (int)sizeof(may), ini);
        const int16_t cx = (int16_t)(x0 + 20);
        // Un recordatorio lleva una campana, y su ficha es la contraria de la de un evento.
        const bool avisa = c->modo != 0, hueca = (ventana || cj == N0_CAJA_RAYA) != avisa;
        if (avisa && (ventana || cj == N0_CAJA_RAYA)) tarjeta(l, (n0_rect_t){(int16_t)(cx - 16), (int16_t)(cy - 16), 33, 33}, true);
        else if (avisa) {
            ficha(l, cx, cy, 16, N0_TINTA);
            ficha(l, cx, cy, 14, N0_PAPEL);
        }
        else if (hueca) tarjeta(l, (n0_rect_t){(int16_t)(cx - 16), (int16_t)(cy - 16), 33, 33}, false);
        else ficha(l, cx, cy, 16, N0_TINTA);
        if (avisa) campana(l, cx, cy, 9, hueca ? N0_TINTA : N0_PAPEL);
        else n0_texto_pintar(l, fg, (int16_t)(cx - n0_texto_ancho(fg, may) / 2), base_en(fg, cy), may, hueca ? N0_TINTA : N0_PAPEL);

        const bool dos = c->d && c->d[0];
        const int16_t w1 = n0_texto_ancho(fp, c->b), w2 = dos ? n0_texto_ancho(fp, c->d) : 0;
        const int16_t hw = w1 > w2 ? w1 : w2, xd = (int16_t)(x0 + w - 4);
        n0_texto_pintar(l, fp, (int16_t)(xd - w1), base_en(fp, (int16_t)(cy - (dos ? 11 : 0))), c->b, N0_TINTA);
        if (dos) {
            const int16_t yb = (int16_t)(cy + 11);
            n0_texto_pintar(l, fp, (int16_t)(xd - w2), base_en(fp, yb), c->d, N0_TINTA);
        }
        const int16_t xt = (int16_t)(x0 + 46), libre = (int16_t)(xd - hw - 12 - xt);
        const bool lugar = c->c && c->c[0];
        n0_texto_pintar_ancho(l, fg, xt, base_en(fg, (int16_t)(cy - (lugar ? 11 : 0))), c->a, libre, N0_TINTA);
        if (lugar) n0_texto_pintar_ancho(l, fp, xt, base_en(fp, (int16_t)(cy + 13)), c->c, libre, N0_TINTA);
        if (v->nodos[i].hermano >= 0) n0_hlinea(l, xt, (int16_t)(y + CITA - 1), (int16_t)(xd - xt), N0_TINTA);
    }
}

// --- La batería ------------------------------------------------------------------

static int hexa(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }

static void bateria(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                    int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m), *fr = m->f_reloj;
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x - SOMBRA);
    enum { ALTO_NIVEL = 104, ALTO_DATO = 40, AIRE = 12 };

    // 1. El nivel de ahora. La fuente grande solo tiene cifras: el % va con la otra.
    int16_t y = (int16_t)(y0 + 6);
    tarjeta(l, (n0_rect_t){x0, y, w, ALTO_NIVEL}, false);
    const int16_t base = (int16_t)(y + (ALTO_NIVEL + n0_texto_subida(fr, "0")) / 2);
    int16_t x = (int16_t)(x0 + 14);
    x = (int16_t)(x + n0_texto_pintar(l, fr, x, base, n->a, N0_TINTA) + 6);
    x = (int16_t)(x + n0_texto_pintar(l, fg, x, base, "%", N0_TINTA) + 18);
    n0_texto_pintar_ancho(l, fg, x, base, n->d ? n->d : "", (int16_t)(x0 + w - 12 - x), N0_TINTA);
    y = (int16_t)(y + ALTO_NIVEL + SOMBRA + AIRE);

    // 3. Los datos, que se miden primero para saber qué le queda a la gráfica.
    int16_t datos = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) datos += v->nodos[i].tipo == N0_NODO_KV;
    const int16_t hd = (int16_t)(datos * ALTO_DATO);
    int16_t yd = (int16_t)(y0 + alto - hd - SOMBRA - AIRE);

    // 2. La gráfica.
    const int puntos = n->b ? (int)(strlen(n->b) / 2) : 0, tramos = puntos > 1 ? puntos - 1 : 1;
    bool cable = false;
    for (int i = 0; i < puntos; i++) cable |= (hexa(n->b[2 * i]) & 8) != 0;
    y = (int16_t)(rotulo(l, fp, x0, y, (int16_t)(w + SOMBRA), "Últimos días", cable ? "GRIS: EN CARGA" : NULL) + 6);
    int16_t hg = (int16_t)(yd - AIRE - SOMBRA - y);
    if (hg > 320) hg = 320;
    yd = (int16_t)(y + hg + SOMBRA + AIRE);
    tarjeta(l, (n0_rect_t){x0, y, w, hg}, false);
    const int16_t gx = (int16_t)(x0 + 12 + n0_texto_ancho(fp, "100") + 6);
    const int16_t gw = (int16_t)(x0 + w - 14 - gx);
    const int16_t gy = (int16_t)(y + 18), gh = (int16_t)(hg - 18 - 12 - fp->alto_linea - 6);
    const int16_t suelo = (int16_t)(gy + gh);
#define X_DE(i) ((int16_t)(gx + (int32_t)(i) * gw / tramos))
    // Con cable, tramado: el gris de aquí.
    for (int i = 0; i < puntos; i++) {
        const int b = hexa(n->b[2 * i]) * 16 + hexa(n->b[2 * i + 1]);
        if (!(b & 0x80)) continue;
        const int16_t fin = i + 1 < puntos ? X_DE(i + 1) : (int16_t)(gx + gw + 1);
        for (int16_t py = gy; py < suelo; py++)
            for (int16_t px = X_DE(i); px < fin; px++)
                if (px % 2 == 0 && py % 2 == 0) n0_punto(l, px, py, N0_TINTA);
    }
    for (int k = 0; k <= 2; k++) {
        const int16_t py = (int16_t)(suelo - gh * k / 2);
        char t[8];
        snprintf(t, sizeof(t), "%d", 50 * k);
        n0_texto_pintar(l, fp, (int16_t)(gx - 6 - n0_texto_ancho(fp, t)),
                        (int16_t)(py + n0_texto_subida(fp, "0") / 2), t, N0_TINTA);
        if (k == 0) n0_hlinea(l, gx, py, gw, N0_TINTA);
        else for (int16_t px = gx; px < gx + gw; px = (int16_t)(px + 6)) n0_hlinea(l, px, py, 2, N0_TINTA);
    }
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *d = &v->nodos[i];
        if (d->tipo != N0_NODO_DIA) continue;
        const int16_t px = (int16_t)(gx + (int32_t)d->pagina * gw / 1000);
        n0_vlinea(l, px, suelo, 6, N0_TINTA);
        const int16_t aw = n0_texto_ancho(fp, d->a), tx = (int16_t)(px - aw / 2);
        if (aw > 0 && tx >= x0 + 6 && tx + aw <= x0 + w - 6)
            n0_texto_pintar(l, fp, tx, (int16_t)(suelo + 9 + fp->ascenso), d->a, N0_TINTA);
    }
    int16_t ax = -1, ay = 0;
    for (int i = 0; i < puntos; i++) {
        const int b = (hexa(n->b[2 * i]) * 16 + hexa(n->b[2 * i + 1])) & 0x7F;
        if (b == 0) continue;  // dormido entre dos: se unen con una recta
        const int16_t px = X_DE(i), py = (int16_t)(suelo - (int32_t)gh * (b - 1) / 100);
        if (ax >= 0)
            for (int16_t k = -1; k <= 1; k++) {
                n0_linea(l, ax, (int16_t)(ay + k), px, (int16_t)(py + k), N0_TINTA);
                n0_linea(l, (int16_t)(ax + k), ay, (int16_t)(px + k), py, N0_TINTA);
            }
        ax = px;
        ay = py;
    }
    // Dónde está ahora.
    if (ax >= 0) n0_rect_lleno(l, (n0_rect_t){(int16_t)(ax - 5), (int16_t)(ay - 5), 10, 10}, N0_TINTA);
#undef X_DE

    if (!datos) return;
    tarjeta(l, (n0_rect_t){x0, yd, w, hd}, false);
    for (int16_t i = n->hijo, k = 0; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *d = &v->nodos[i];
        if (d->tipo != N0_NODO_KV) continue;
        const int16_t yy = (int16_t)(yd + k++ * ALTO_DATO);
        if (k > 1) n0_hlinea(l, (int16_t)(x0 + 12), yy, (int16_t)(w - 24), N0_TINTA);
        const int16_t b = (int16_t)(yy + (ALTO_DATO + n0_texto_subida(fg, "0")) / 2);
        n0_texto_pintar(l, fg, (int16_t)(x0 + 14), b, d->a, N0_TINTA);
        n0_texto_pintar(l, fp, (int16_t)(x0 + w - 14 - n0_texto_ancho(fp, d->b)), b, d->b, N0_TINTA);
    }
}

// Seno por la aproximación de Bhaskara, en milésimas: el núcleo no enlaza con libm, y
// aquí sobra con acertar un punto en doscientos. `g` en décimas de grado, de 0 a 1800.
static int32_t seno_mil(int32_t g) {
    int64_t p = (int64_t)g * (1800 - g);
    return (int32_t)(4000 * p / (4050000 - p));
}

// El punto de un aro que está a tantas milésimas de vuelta, desde las doce.
typedef struct { int32_t x, y; } punto_t;
static punto_t en_aro(int32_t cx, int32_t cy, int32_t r, int32_t mil) {
    const int32_t g = mil * 3600 / 1000 % 3600, h = (g + 900) % 3600;
    const int32_t s = g <= 1800 ? seno_mil(g) : -seno_mil(g - 1800);
    const int32_t c = h <= 1800 ? seno_mil(h) : -seno_mil(h - 1800);
    return (punto_t){cx + r * s / 1000, cy - r * c / 1000};
}

// --- La nota de un test -----------------------------------------------------------

static void nota(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                 int16_t y0, int16_t alto) {
    const n0_fuente_t *fp = f_valor(m), *fg = f_fuerte(m), *fr = m->f_reloj;
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x - SOMBRA);
    enum { RADIO = 104, ALTO_NOTA = 332, ALTO_DATO = 48 };
    int16_t datos = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) datos++;
    int16_t y = (int16_t)(y0 + (alto - ALTO_NOTA - 14 - datos * ALTO_DATO) / 3);
    if (y < y0 + 4) y = (int16_t)(y0 + 4);
    tarjeta(l, (n0_rect_t){x0, y, w, ALTO_NOTA}, false);

    const int16_t cx = (int16_t)(l->ancho / 2), cy = (int16_t)(y + 26 + RADIO);
    if (n->sel < 0) {
        n0_texto_pintar(l, fg, (int16_t)(cx - n0_texto_ancho(fg, n->a) / 2), base_en(fg, cy), n->a, N0_TINTA);
    } else if (m->cajas == N0_CAJA_RAYA || m->cajas == N0_CAJA_VENTANA || m->cajas == N0_CAJA_BISEL) {
        // El número a lo grande. En el papel, subrayado dos veces, como la nota de un
        // examen; en los ordenadores, con su barra.
        const bool papel = m->cajas == N0_CAJA_RAYA;
        const n0_fuente_t *fc = m->f_contador;
        const int16_t a = n0_texto_ancho(fc, n->a), p = n0_texto_ancho(m->f_titulo, "%");
        const int16_t x = (int16_t)(cx - (a + 6 + p) / 2), base = (int16_t)(y + 42 + n0_texto_subida(fc, "0"));
        n0_texto_pintar(l, fc, x, base, n->a, N0_TINTA);
        n0_texto_pintar(l, m->f_titulo, (int16_t)(x + a + 6), base, "%", N0_TINTA);
        if (papel) {
            const int16_t rw = (int16_t)(a + p + 60);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - rw / 2), (int16_t)(base + 28), rw, 4}, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx - rw / 2), (int16_t)(base + 36), rw, N0_TINTA);
        } else {
            barra_de(l, (n0_rect_t){(int16_t)(x0 + 40), (int16_t)(base + 34), (int16_t)(w - 80), 28}, n->sel * 10);
        }
    } else if (m->cajas == N0_CAJA_MAR) {
        // Un vaso con agua hasta donde llega la nota.
        const int16_t a = n0_texto_ancho(fr, n->a), p = n0_texto_ancho(fg, "%");
        const int16_t x = (int16_t)(cx - (a + 4 + p) / 2), base = (int16_t)(cy + n0_texto_subida(fr, "0") / 2);
        anillo(l, cx, cy, RADIO, RADIO - 2, 0, false, N0_TINTA);
        n0_texto_pintar(l, fr, x, base, n->a, N0_TINTA);
        n0_texto_pintar(l, fg, (int16_t)(x + a + 4), base, "%", N0_TINTA);
        n0_mar_vaso(l, cx, cy, RADIO - 5, n->sel * 10, false, false, -1, -1);
    } else if (m->cajas == N0_CAJA_CARTELA || m->cajas == N0_CAJA_LOSA) {
        // Un corro de veinte estrellas —o piedras—: cada una, cinco puntos de la nota.
        const int16_t a = n0_texto_ancho(fr, n->a), p = n0_texto_ancho(fg, "%");
        const int16_t x = (int16_t)(cx - (a + 4 + p) / 2), base = (int16_t)(cy + n0_texto_subida(fr, "0") / 2);
        if (petreo()) n0_menhir_corro(l, cx, cy, RADIO - 14, 30, 20, n->sel * 10, false, N0_TINTA);
        else n0_patio_corona(l, cx, cy, RADIO - 14, 14, 20, n->sel * 10, false, N0_TINTA);
        n0_texto_pintar(l, fr, x, base, n->a, N0_TINTA);
        n0_texto_pintar(l, fg, (int16_t)(x + a + 4), base, "%", N0_TINTA);
    } else if (m->cajas == N0_CAJA_SURCO) {
        // Un surco en redondo, con el mismo trazo que los números, hasta donde llega la nota.
        const int16_t a = n0_texto_ancho(fr, n->a), p = n0_texto_ancho(fg, "%");
        const int16_t x = (int16_t)(cx - (a + 4 + p) / 2), base = (int16_t)(cy + n0_texto_subida(fr, "0") / 2);
        n0_surcos_arco(l, cx, cy, RADIO, n->sel * 10, N0_TINTA);
        n0_texto_pintar(l, fr, x, base, n->a, N0_TINTA);
        n0_texto_pintar(l, fg, (int16_t)(x + a + 4), base, "%", N0_TINTA);
    } else {
        // El aro: entero de un hilo y grueso hasta donde llega la nota.
        const int16_t g = m->cajas == N0_CAJA_REDONDA ? 8 : m->cajas == N0_CAJA_CHAPA ? 6 : 16;
        const int32_t rm = RADIO - g / 2;
        anillo(l, cx, cy, RADIO, RADIO - 2, 0, false, N0_TINTA);
        if (n->sel > 0) {
            disco(l, cx, cy, RADIO, N0_TINTA);
            // Lo que falta, en blanco: `anillo` pinta de la aguja en adelante.
            anillo(l, cx, cy, RADIO - 2, 0, n->sel * 10, false, N0_PAPEL);
            disco(l, cx, cy, RADIO - g, N0_PAPEL);
        }
        if (g == 16) anillo(l, cx, cy, RADIO - 14, RADIO - 16, 0, false, N0_TINTA);
        const punto_t fin = en_aro(cx, cy, rm, n->sel * 10);
        if (m->cajas == N0_CAJA_GRUPO && n->sel > 0 && n->sel < 100) {  // con las puntas redondas
            disco(l, cx, cy - rm, g / 2, N0_TINTA);
            disco(l, fin.x, fin.y, g / 2, N0_TINTA);
        } else if (m->cajas == N0_CAJA_CHAPA) {
            disco(l, fin.x, fin.y, 16, N0_PAPEL);
            n0_cielo_astro(l, N0_ASTRO_LUMBRE, fin.x, fin.y, 14, N0_TINTA);
        }
        // La fuente grande solo tiene cifras: el % va con la otra.
        const int16_t a = n0_texto_ancho(fr, n->a), p = n0_texto_ancho(fg, "%");
        const int16_t x = (int16_t)(cx - (a + 4 + p) / 2), base = (int16_t)(cy + n0_texto_subida(fr, "0") / 2);
        n0_texto_pintar(l, fr, x, base, n->a, N0_TINTA);
        n0_texto_pintar(l, fg, (int16_t)(x + a + 4), base, "%", N0_TINTA);
    }
    en_medio(l, fg, (int16_t)(y + ALTO_NOTA - 38), n->b, N0_TINTA);

    if (!datos) return;
    y = (int16_t)(y + ALTO_NOTA + SOMBRA + 14);
    tarjeta(l, (n0_rect_t){x0, y, w, (int16_t)(datos * ALTO_DATO)}, false);
    for (int16_t i = n->hijo, k = 0; i >= 0; i = v->nodos[i].hermano, k++) {
        const n0_nodo_t *d = &v->nodos[i];
        const int16_t yy = (int16_t)(y + k * ALTO_DATO), dw = n0_texto_ancho(fp, d->b);
        if (k) n0_hlinea(l, (int16_t)(x0 + 12), yy, (int16_t)(w - 24), N0_TINTA);
        const int16_t b = base_en(fg, (int16_t)(yy + ALTO_DATO / 2));
        n0_texto_pintar_ancho(l, fg, (int16_t)(x0 + 14), b, d->a, (int16_t)(w - 44 - dw), N0_TINTA);
        n0_texto_pintar(l, fp, (int16_t)(x0 + w - 14 - dw), b, d->b, N0_TINTA);
    }
}

// --- Leer ----------------------------------------------------------------------
//
// LA PÁGINA SE QUEDA CON TODO. Ni cabecera ni botones: solo el texto y un pie con
// el título y por dónde vas. Lo que hacen las teclas se enseña al abrir el menú,
// que es la segunda de abajo.
static void lectura(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *p,
                    const n0_nodo_t *n) {
    const n0_fuente_t *fp = f_valor(m);
    n0_lectura_pagina_en(l, n->sel, n->c ? n0_lectura_cabeza(l, l->ancho, n->c, n->d) : 0, l->ancho, l->alto, n->a);

    const int16_t x0 = 24, w = (int16_t)(l->ancho - 48);
    int16_t y = (int16_t)(l->alto - N0_LEC_PIE + 8);
    // La raya del avance: fina hasta el final y gruesa hasta donde vas.
    barra_de(l, (n0_rect_t){x0, (int16_t)(y - 3), w, 9}, n->pagina * 10);
    char pct[8];
    snprintf(pct, sizeof(pct), "%d%%", n->pagina);
    int16_t pw = n0_texto_ancho(fp, pct);
    int16_t base = (int16_t)(y + 6 + fp->ascenso);
    n0_texto_pintar(l, fp, (int16_t)(x0 + w - pw), base, pct, N0_TINTA);
    n0_texto_pintar_ancho(l, fp, x0, base, n->b ? n->b : "", (int16_t)(w - pw - 16), N0_TINTA);
    if (!n->modo) return;

    // EL MENÚ, tapando el final de la página y no la página: al cambiar la letra
    // se ve el cambio justo encima.
    const int16_t ALTO = 150;
    int16_t y_barra = (int16_t)(l->alto - m->margen_y - m->alto_barra);
    int16_t ym = (int16_t)(y_barra - ALTO);
    n0_rect_lleno(l, (n0_rect_t){0, ym, l->ancho, (int16_t)(l->alto - ym)}, N0_PAPEL);
    regla(l, 0, ym, l->ancho);
    const int16_t xm = m->margen_x, wm = (int16_t)(l->ancho - 2 * m->margen_x);
    pila(l, fp, (int16_t)(xm + wm), (int16_t)(ym + 12 + fp->ascenso), p);
    int16_t yc = (int16_t)(rotulo(l, fp, xm, (int16_t)(ym + 12), wm, "Tamaño de letra", NULL) + 12);
    const int16_t hueco = 10;
    int16_t cw = (int16_t)((wm - (N0_LETRAS - 1) * hueco) / N0_LETRAS);
    for (int16_t k = 0; k < N0_LETRAS; k++) {
        n0_rect_t c = {(int16_t)(xm + k * (cw + hueco)), yc, (int16_t)(cw - SOMBRA),
                       (int16_t)(y_barra - yc - 14)};
        tarjeta(l, c, false);
        const n0_fuente_t *f = n0_letra(k);
        int16_t aw = n0_texto_ancho(f, "Aa");
        n0_texto_pintar(l, f, (int16_t)(c.x + (c.w - aw) / 2),
                        (int16_t)(c.y + c.h / 2 + n0_texto_subida(f, "A") / 2), "Aa", N0_TINTA);
        if (k == n->sel)
            invertir_tarjeta(l, c, c.h);
    }
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == N0_NODO_BARRA)
            barra_acciones(l, v, m, i, y_barra, 0, 0, true);
}

// --- El Pomodoro -----------------------------------------------------------------
//
// EL ESTILO LO PUSO EL AUTOR (22-12-2026) con una captura de su Pomodoro de escritorio:
// fondo negro, una esfera con una marca por minuto, un aro con su bolita, y todo en
// píldoras y tarjetas redondeadas. Allí lo apagado va en gris; aquí no hay gris, así que
// lo gastado se dice adelgazando: aro de un hilo y marcas cortas. Las otras dos pantallas
// de la app van igual. ESO ES NITR0S, y Outer Wilds le pone el cielo.
#define NOCHE_X 16       // margen
#define NOCHE_BARRA 86   // lo que se guarda abajo para los botones
#define ESFERA_CY 330
#define ESFERA_R 168     // el aro
#define ESFERA_GROSOR 10

// Un anillo entre dos radios, del que solo se pinta lo que queda por delante de `va_mil`
// (0 a 1000, desde las doce). Con `trama` va a cuadros, que es el gris de este panel.
static void anillo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t va_mil,
                   bool trama, uint8_t tinta) {
    if (va_mil >= 1000) return;
    const int32_t g = va_mil * 3600 / 1000;  // décimas de grado
    int32_t dx = g <= 1800 ? seno_mil(g) : -seno_mil(g - 1800);
    int32_t c = g + 900 >= 3600 ? g + 900 - 3600 : g + 900;
    int32_t dy = -(c <= 1800 ? seno_mil(c) : -seno_mil(c - 1800));
    for (int32_t y = -r1; y <= r1; y++) {
        int32_t desde = 1;
        bool abierto = false;
        for (int32_t x = -r1; x <= r1 + 1; x++) {
            int32_t d2 = x * x + y * y;
            bool pinta = d2 <= r1 * r1 && d2 >= r0 * r0;
            if (pinta && va_mil > 0) {
                // `x >= 0` es estar en la primera mitad de la vuelta.
                bool pasado = dx * y - dy * x < 0;  // más allá de la aguja, en contra del reloj
                bool gastado = g <= 1800 ? (x >= 0 && pasado) : (x >= 0 || pasado);
                pinta = !gastado;
            }
            if (pinta && trama) {
                if (((x ^ y) & 1) == 0) n0_punto(l, (int16_t)(cx + x), (int16_t)(cy + y), tinta);
                continue;
            }
            if (pinta && !abierto) desde = x;
            if (!pinta && abierto)
                n0_hlinea(l, (int16_t)(cx + desde), (int16_t)(cy + y), (int16_t)(x - desde), tinta);
            abierto = pinta;
        }
    }
}

static void disco(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t tinta) {
    anillo(l, cx, cy, r, 0, 0, false, tinta);
}

static void en_medio(n0_lienzo_t *l, const n0_fuente_t *f, int16_t base, const char *s, uint8_t tinta) {
    if (s) n0_texto_pintar(l, f, (int16_t)((l->ancho - n0_texto_ancho(f, s)) / 2), base, s, tinta);
}

// En los demás temas va en claro y con sus cajas, sus botones y sus letras: con la tiza se
// pinta y la pizarra es el fondo.
static bool de_noche(void) { return g_tema->noche || g_tema->cajas == N0_CAJA_SOMBRA; }
#define TIZA (de_noche() ? N0_PAPEL : N0_TINTA)
#define PIZARRA (de_noche() ? N0_TINTA : N0_PAPEL)

static void tarjeta_noche(n0_lienzo_t *l, n0_rect_t r, int16_t radio, bool maciza) {
    if (!de_noche()) {
        // Sin sitio para el marco del tema, un hilo y ya.
        if (r.w < 12 || r.h < 12) hilo_redondo(l, r, suave() || g_tema->cajas == N0_CAJA_REDONDA ? 4 : 1, maciza);
        else tarjeta(l, r, maciza);
        return;
    }
    if (g_tema->cajas == N0_CAJA_SOMBRA) {  // con la esquina mordida, como todo en nitr0S
        const int16_t q = r.h < 12 || r.w < 12 ? 1 : radio > 14 ? 6 : 4;
        mordida(l, r, q, TIZA);
        if (!maciza) mordida(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(r.w - 4), (int16_t)(r.h - 4)}, q, PIZARRA);
        return;
    }
    if (g_tema->cajas == N0_CAJA_CHAPA && radio > 8) radio = 8;
    n0_rect_redondo(l, r, radio, TIZA);
    if (!maciza)
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(r.w - 4), (int16_t)(r.h - 4)},
                (int16_t)(radio - 2), PIZARRA);
}

static int16_t base_en(const n0_fuente_t *f, int16_t cy) {
    return (int16_t)(cy + n0_texto_subida(f, "X") / 2);
}

// Una raya gruesa hacia fuera del centro, entre dos radios y a tantas décimas de grado.
static void marca_esfera(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t g, int32_t r0, int32_t r1,
                         int32_t grueso, uint8_t tinta) {
    int32_t s = g <= 1800 ? seno_mil(g) : -seno_mil(g - 1800);
    int32_t h = g + 900 >= 3600 ? g + 900 - 3600 : g + 900;
    int32_t c = h <= 1800 ? seno_mil(h) : -seno_mil(h - 1800);
    for (int32_t r = r0 * 2; r <= r1 * 2; r++) {  // de medio en medio: sin huecos al sesgo
        int32_t x = cx * 1000 + r * s / 2, y = cy * 1000 - r * c / 2;
        for (int32_t k = 0; k < grueso; k++) {
            int32_t d = 2 * k - (grueso - 1);  // en medios puntos, a los dos lados
            n0_punto(l, (int16_t)((x + d * c / 2 + 500) / 1000), (int16_t)((y + d * s / 2 + 500) / 1000), tinta);
        }
    }
}

// --- Elegir una hora ---------------------------------------------------------------
//
// La esfera arriba, que se entiende de un vistazo, y debajo las cifras, cada una en su caja:
// en negativo, la que están moviendo los botones.
static void reloj_elegir(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0, int16_t alto) {
    enum { R = 124, CAJA_W = 196, HUECO = 40, AIRE = 30 };
    const n0_fuente_t *fc = m->f_contador ? m->f_contador : m->f_titulo, *fp = f_valor(m);
    const int16_t cifra = n0_texto_subida(fc, "0"), caja_h = (int16_t)(cifra + 44);
    const int16_t pie = n->c && n->c[0] ? (int16_t)(18 + fp->alto_linea) : 0;
    const int16_t cx = (int16_t)(l->ancho / 2);
    int16_t y = (int16_t)(y0 + (alto - (2 * R + AIRE + caja_h + pie)) / 2);

    const int32_t h = (n->a[0] - '0') * 10 + n->a[1] - '0', min = (n->b[0] - '0') * 10 + n->b[1] - '0';
    const int32_t cy = y + R;
    const bool papel = m->cajas == N0_CAJA_RAYA;
    disco(l, cx, cy, R, N0_PAPEL);
    anillo(l, cx, cy, R, R - (papel ? 2 : 4), 0, false, N0_TINTA);
    if (papel) anillo(l, cx, cy, R - 6, R - 7, 0, false, N0_TINTA);
    for (int32_t k = 0; k < 12; k++) marca_esfera(l, cx, cy, k * 300, k % 3 ? R - 20 : R - 28, R - 12, k % 3 ? 2 : 5, N0_TINTA);
    marca_esfera(l, cx, cy, h % 12 * 300 + min * 5, 0, 60, 9, N0_TINTA);
    marca_esfera(l, cx, cy, min * 60, 0, 92, 5, N0_TINTA);
    disco(l, cx, cy, 9, N0_TINTA);
    disco(l, cx, cy, 3, N0_PAPEL);
    y = (int16_t)(y + 2 * R + AIRE);

    for (int k = 0; k < 2; k++) {
        const char *t = k ? n->b : n->a;
        const n0_rect_t r = {(int16_t)(k ? cx + HUECO / 2 : cx - HUECO / 2 - CAJA_W), y, CAJA_W, caja_h};
        if (!papel) tarjeta(l, r, false);
        n0_texto_pintar(l, fc, (int16_t)(r.x + (r.w - n0_texto_ancho(fc, t)) / 2), (int16_t)(y + 22 + cifra), t, N0_TINTA);
        if (k == n->sel) invertir_tarjeta(l, r, caja_h);
        disco(l, cx, y + caja_h * (k ? 7 : 4) / 11, 6, N0_TINTA);  // los dos puntos
    }
    if (pie) en_medio(l, fp, (int16_t)(y + caja_h + 18 + fp->ascenso), n->c, N0_TINTA);
}

// La franja de arriba, en los temas que son un ordenador.
static void titulo_ventana(n0_lienzo_t *l, const char *titulo) {
    const n0_fuente_t *f = f_valor(g_tema);
    if (g_tema->cajas == N0_CAJA_BISEL) {
        barra_titulo(l, f, 3, (int16_t)(16 - f->alto_linea / 2), (int16_t)(l->ancho - 6), titulo, NULL);
        return;
    }
    for (int16_t k = 0; k < 3; k++) n0_hlinea(l, 6, (int16_t)(8 + 7 * k), (int16_t)(l->ancho - 12), N0_TINTA);
    const int16_t tw = n0_texto_ancho(f, titulo);
    n0_rect_lleno(l, (n0_rect_t){(int16_t)((l->ancho - tw) / 2 - 10), 0, (int16_t)(tw + 20), 30}, N0_PAPEL);
    en_medio(l, f, base_en(f, 15), titulo, N0_TINTA);
    regla(l, 0, 30, l->ancho);
}

// La píldora de pestañas de arriba. Cada una ocupa lo que mide su nombre.
static void pildora(n0_lienzo_t *l, const n0_maqueta_t *m, const char *app, const char *const *nombres, int n, int sel) {
    const n0_fuente_t *f = f_fuerte(m);
    const int16_t y = 34, alto = 50, w = (int16_t)(l->ancho - 2 * NOCHE_X);
    int16_t texto = 0;
    for (int k = 0; k < n; k++) texto = (int16_t)(texto + n0_texto_ancho(f, nombres[k]));
    const int16_t aire = (int16_t)((w - 12 - texto) / n);
    const int c = g_tema->cajas;
    const n0_rect_t caja = {NOCHE_X, y, w, alto};
    const bool ventana = c == N0_CAJA_BISEL || c == N0_CAJA_VENTANA;
    if (ventana) titulo_ventana(l, app);
    if (de_noche()) tarjeta_noche(l, caja, 25, false);
    else if (c == N0_CAJA_GRUPO) hilo_redondo(l, caja, 25, false);
    else if (c == N0_CAJA_CHAPA) {
        n0_rect_redondo(l, caja, 25, N0_TINTA);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(caja.x + 2), (int16_t)(caja.y + 2), (int16_t)(caja.w - 4), (int16_t)(caja.h - 4)}, 23, N0_PAPEL);
    }
    else if (c == N0_CAJA_VENTANA) tarjeta(l, (n0_rect_t){NOCHE_X, (int16_t)(y + 4), w, (int16_t)(alto - 4)}, false);
    else if (c == N0_CAJA_RAYA) separador(l, NOCHE_X, (int16_t)(y + alto), w);
    else if (c == N0_CAJA_BISEL)  // la hoja de la que salen las pestañas
        tarjeta(l, (n0_rect_t){6, (int16_t)(y + alto - 1), (int16_t)(l->ancho - 12), (int16_t)(l->alto - NOCHE_BARRA - 12 - y - alto)}, false);
    int16_t x = (int16_t)(NOCHE_X + 6 + (w - 12 - texto - aire * n) / 2);
    for (int k = 0; k < n; k++) {
        const int16_t tw = n0_texto_ancho(f, nombres[k]), cw = (int16_t)(tw + aire);
        bool negra = k == sel;
        if (c == N0_CAJA_BISEL) {
            // La elegida sube un poco y no tiene raya debajo: es la de delante.
            const int16_t sube = negra ? 0 : 5;
            const n0_rect_t t = {(int16_t)(x - 1), (int16_t)(y + 2 + sube), (int16_t)(cw + 1), (int16_t)(alto - 2 - sube)};
            n0_rect_redondo(l, (n0_rect_t){t.x, t.y, t.w, 12}, 4, N0_TINTA);
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(t.x + 1), (int16_t)(t.y + 1), (int16_t)(t.w - 2), 12}, 3, N0_PAPEL);
            n0_vlinea(l, t.x, (int16_t)(t.y + 4), (int16_t)(t.h - 5), N0_TINTA);
            n0_vlinea(l, (int16_t)(t.x + t.w - 1), (int16_t)(t.y + 4), (int16_t)(t.h - 5), N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(t.x + 1), (int16_t)(t.y + 8), (int16_t)(t.w - 2), (int16_t)(t.h - 8 - (negra ? 0 : 1))}, N0_PAPEL);
            if (negra) n0_rect_lleno(l, (n0_rect_t){(int16_t)(t.x + 5), (int16_t)(t.y + 3), (int16_t)(t.w - 10), 4}, N0_TINTA);
            negra = false;
        } else if (c == N0_CAJA_RAYA) {
            if (negra) n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(y + alto - 6), cw, 6}, N0_TINTA);
            negra = false;
        } else if (c == N0_CAJA_VENTANA) {
            const n0_rect_t t = {x, (int16_t)(y + 8), cw, (int16_t)(alto - 12)};
            if (negra) n0_rect_lleno(l, t, N0_TINTA);
        } else if (negra && c == N0_CAJA_SOMBRA) {
            mordida(l, (n0_rect_t){x, (int16_t)(y + 6), cw, (int16_t)(alto - 12)}, 4, TIZA);
        } else if (negra && c == N0_CAJA_CARTELA) {
            n0_patio_cartela(l, (n0_rect_t){x, (int16_t)(y + 6), cw, (int16_t)(alto - 12)}, N0_TINTA);
        } else if (negra && c == N0_CAJA_LOSA) {
            n0_menhir_losa(l, (n0_rect_t){x, (int16_t)(y + 6), cw, (int16_t)(alto - 12)}, N0_TINTA);
        } else if (negra) {
            n0_rect_redondo(l, (n0_rect_t){x, (int16_t)(y + 6), cw, (int16_t)(alto - 12)}, c == N0_CAJA_REDONDA ? 11 : 19, TIZA);
        }
        n0_texto_pintar(l, f, (int16_t)(x + aire / 2), base_en(f, (int16_t)(y + alto / 2 + (ventana ? 2 : 0))), nombres[k],
                        negra ? PIZARRA : TIZA);
        x = (int16_t)(x + cw);
    }
}

// Las cuatro teclas de abajo, cada una encima de la suya. ELEGIR es el botón principal, y
// va macizo; con `icono`, 1 es el triángulo de empezar y 2 las dos rayas de pausar.
static void botones_noche(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *p,
                          int icono) {
    int16_t barra = -1;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano)
        if (v->nodos[i].tipo == N0_NODO_BARRA) barra = i;
    if (barra < 0) return;
    const n0_fuente_t *fb = m->f_barra ? m->f_barra : f_valor(m);
    const n0_teclas_t *t = mapa(m);
    const int16_t ancho = (int16_t)((l->ancho - 2 * m->margen_x) / N0_BARRA_HUECOS), ALTO = 48;
    const int16_t y0 = (int16_t)(l->alto - NOCHE_BARRA);
    for (int16_t k = 0; k < N0_BARRA_HUECOS; k++) {
        const uint8_t ac = t->corta[N0_TECLA_INF_1 + k], al = t->larga[N0_TECLA_INF_1 + k];
        const char *corta = etiqueta_de(v, barra, ac);
        const char *larga = al != ac ? etiqueta_de(v, barra, al) : NULL;
        const int16_t bx = (int16_t)(m->margen_x + k * ancho);
        if (corta && corta[0]) {
            const n0_rect_t b = {(int16_t)(bx + 3), y0, (int16_t)(ancho - 6), ALTO};
            const bool principal = ac == N0_ACT_ELEGIR;
            uint8_t tinta = principal ? PIZARRA : TIZA;
            if (de_noche()) {
                tarjeta_noche(l, b, 14, principal);
            } else {
                if (principal && antiguo()) {  // el de por defecto: otro marco
                    cerco_boton(l, b);
                    tinta = N0_TINTA;
                } else {
                    boton_de(l, b);
                    if (principal && nazari()) n0_patio_cartela(l, b, N0_TINTA);
                    else if (principal && petreo()) n0_menhir_losa(l, b, N0_TINTA);
                    else if (principal) n0_rect_redondo(l, b, radio_boton(), N0_TINTA);
                }
            }
            const int16_t cy = (int16_t)(y0 + ALTO / 2), ico = principal && icono ? 18 : 0;
            int16_t x = (int16_t)(b.x + (b.w - n0_texto_ancho(fb, corta) - ico) / 2);
            if (ico && icono == 1)
                for (int16_t q = 0; q < 12; q++)
                    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + q), (int16_t)(cy - 7 + q * 7 / 12), 1,
                                                 (int16_t)(14 - 2 * (q * 7 / 12))}, tinta);
            else if (ico) {
                n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(cy - 7), 4, 14}, tinta);
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 7), (int16_t)(cy - 7), 4, 14}, tinta);
            }
            n0_texto_pintar(l, fb, (int16_t)(x + ico), base_en(fb, cy), corta, tinta);
        }
        if (larga && larga[0]) {
            char txt[32];
            snprintf(txt, sizeof(txt), "·%s", larga);
            n0_texto_pintar(l, fb, (int16_t)(bx + (ancho - n0_texto_ancho(fb, txt)) / 2),
                            (int16_t)(y0 + ALTO + 5 + fb->ascenso), txt, TIZA);
        }
    }
}

#define SOL_R 152
// EL ARO es lo que queda; lo gastado, un hilo. En pausa, a cuadros.
static void esfera(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t plan, int32_t va, bool fin, bool pausa) {
    const int c = g_tema->cajas;
    if (c == N0_CAJA_GRUPO || c == N0_CAJA_REDONDA) {
        // Sin marcas: solo el aro. Grueso y de puntas redondas en Cupertino; en Limpio, una
        // línea con su bolita.
        const int32_t R = 184, g = c == N0_CAJA_GRUPO ? 16 : 6, rm = R - g / 2;
        anillo(l, cx, cy, c == N0_CAJA_GRUPO ? R : rm, c == N0_CAJA_GRUPO ? R - 1 : rm - 1, 0, false, TIZA);
        if (c == N0_CAJA_GRUPO) anillo(l, cx, cy, R - g + 1, R - g, 0, false, TIZA);
        anillo(l, cx, cy, R, R - g, va, pausa, TIZA);
        if (c == N0_CAJA_GRUPO) {
            disco(l, cx, cy, SOL_R, TIZA);
            for (int32_t b = 0, y = cy + 92; y < cy + SOL_R; b++, y += 16) {
                int16_t s = 0;  // solo la cuerda del disco: el aro no se toca
                while ((s + 1) * (s + 1) + (y - cy) * (y - cy) <= (SOL_R + 1) * (SOL_R + 1)) s++;
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - s), (int16_t)y, (int16_t)(2 * s + 1), (int16_t)(4 + 2 * b)}, PIZARRA);
            }
        }
        if (fin) return;
        const punto_t p = en_aro(cx, cy, rm, va);
        if (c == N0_CAJA_REDONDA) {
            disco(l, p.x, p.y, 14, PIZARRA);
            disco(l, p.x, p.y, 10, TIZA);
        } else if (va > 0 && !pausa) {
            disco(l, cx, cy - rm, g / 2, TIZA);
            disco(l, p.x, p.y, g / 2, TIZA);
        }
        return;
    }
    const bool papel = c == N0_CAJA_RAYA;
    if (papel) {  // un reloj de bolsillo: la caja por fuera y las marcas por dentro
        anillo(l, cx, cy, 208, 204, 0, false, TIZA);
        anillo(l, cx, cy, 200, 199, 0, false, TIZA);
    }
    // UNA MARCA POR MINUTO, larga cada cinco. Con más de una hora no caben y van de dos en
    // dos; con menos de un cuarto quedarían sueltas, y cada minuto se parte en cinco.
    const int32_t marcas = plan > 60 ? plan / 2 : plan < 15 ? plan * 5 : plan;
    for (int32_t k = 0; k < marcas; k++) {
        const bool larga = k % 5 == 0;
        const bool gastada = k * 1000 < va * marcas;
        const int32_t g = k * 3600 / marcas;
        if (papel) marca_esfera(l, cx, cy, g, larga ? 180 : 188, 196, larga ? 4 : 2, TIZA);
        else marca_esfera(l, cx, cy, g, 188, gastada ? 192 : larga ? 214 : 204, gastada ? 2 : larga ? 5 : 3, TIZA);
    }
    const int32_t grueso = papel ? 8 : ESFERA_GROSOR, rm = ESFERA_R - grueso / 2;
    anillo(l, cx, cy, rm + 1, papel ? rm : rm - 1, 0, false, TIZA);
    anillo(l, cx, cy, ESFERA_R, ESFERA_R - grueso, va, pausa, TIZA);
    if (fin) return;
    const punto_t p = en_aro(cx, cy, rm, va);
    if (papel) {  // la aguja, corta: el centro es del número
        const punto_t a = en_aro(cx, cy, 150, va), b = en_aro(cx, cy, 196, va);
        for (int32_t dx = -2; dx <= 2; dx++)
            for (int32_t dy = -2; dy <= 2; dy++)
                n0_linea(l, (int16_t)(a.x + dx), (int16_t)(a.y + dy), (int16_t)(b.x + dx), (int16_t)(b.y + dy), TIZA);
        return;
    }
    disco(l, p.x, p.y, 17, PIZARRA);
    if (g_tema->fondo == N0_FONDO_CIELO) n0_cielo_astro(l, N0_ASTRO_LUMBRE, p.x, p.y, 16, TIZA);
    else mordida(l, (n0_rect_t){(int16_t)(p.x - 11), (int16_t)(p.y - 11), 23, 23}, 4, TIZA);
}

static void pomodoro(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *p,
                     const n0_nodo_t *n) {
    static const char *const FASES[] = {"Enfoque", "Descanso", "Descanso largo"};
    const n0_fuente_t *fp = f_valor(m), *ff = f_fuerte(m);
    const n0_fuente_t *fc = m->f_contador ? m->f_contador : m->f_titulo;
    const int16_t cx = (int16_t)(l->ancho / 2), cy = ESFERA_CY;
    const bool fin = n->modo == N0_POMO_V_FIN;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, PIZARRA);
    if (g_tema->fondo == N0_FONDO_CIELO) {
        // La cuenta atrás, entre estrellas; las de dentro de la esfera se tapan.
        n0_cielo_estrellas(l, (n0_rect_t){0, 80, l->ancho, 610}, 22, TIZA);
        disco(l, cx, cy, 220, PIZARRA);
    }
    pildora(l, m, "Pomodoro", FASES, 3, n->sel);

    const int32_t va = fin ? 0 : 1000 - n->pagina;
    const bool pausa = n->modo == N0_POMO_V_PAUSA;
    const bool ordenador = m->cajas == N0_CAJA_VENTANA || m->cajas == N0_CAJA_BISEL;
    int16_t y_ciclo = 612;
    if (ordenador) {
        // Los minutos en su visor y lo que queda en una barra.
        const n0_rect_t visor = {(int16_t)(cx - 150), 140, 300, 176};
        const bool negro = m->cajas == N0_CAJA_BISEL;
        tarjeta(l, visor, negro);
        en_medio(l, fc, (int16_t)(visor.y + (visor.h + n0_texto_subida(fc, "0")) / 2), n->a, negro ? N0_PAPEL : N0_TINTA);
        en_medio(l, ff, (int16_t)(visor.y + visor.h + 26 + ff->ascenso), n->b, N0_TINTA);
        const n0_rect_t b = {40, 400, (int16_t)(l->ancho - 80), 36};
        barra_de(l, b, 1000 - va);
        if (pausa) agrisar(l, (n0_rect_t){(int16_t)(b.x + 3), (int16_t)(b.y + 3), (int16_t)(b.w - 6), (int16_t)(b.h - 6)});
        y_ciclo = 510;
    } else {
        const bool mar = m->cajas == N0_CAJA_MAR;
        if (mar) anillo(l, cx, cy, 190, 188, 0, false, TIZA);
        else if (vinilo()) {
            // Un disco sonando: los surcos son minutos, y la aguja va por el que toca.
            n0_surcos_suena(l, cx, cy, 206, 126, n->paginas, fin ? 0 : 1000 - va, pausa || fin, TIZA);
        }
        else if (nazari()) {
            // Un corro de estrellas, y las que quedan son el tiempo que queda. Dentro, un farol.
            anillo(l, cx, cy, 210, 209, 0, false, TIZA);
            anillo(l, cx, cy, 158, 157, 0, false, TIZA);
            n0_patio_corona(l, cx, cy, 184, 24, 24, 1000 - va, pausa, TIZA);
            n0_patio_farol(l, cx, (int16_t)(cy - 146), TIZA);
        }
        else if (petreo()) {
            // El corro, visto desde arriba: las piedras que siguen en pie son el tiempo que queda, y
            // la luna le va dando la vuelta.
            n0_menhir_corro(l, cx, cy, 172, 50, 24, 1000 - va, pausa, TIZA);
            if (!fin) n0_menhir_luna(l, cx, cy, 212, 1000 - va, TIZA);
        }
        else esfera(l, cx, cy, n->paginas > 0 ? n->paginas : 1, va, fin, pausa);
        const int16_t base = (int16_t)(cy + n0_texto_subida(fc, "0") / 2 - 16);
        const uint8_t dentro = m->cajas == N0_CAJA_GRUPO ? PIZARRA : TIZA;  // en Cupertino, sobre el sol
        en_medio(l, fc, base, n->a, dentro);
        en_medio(l, ff, (int16_t)(base + 18 + ff->ascenso), n->b, dentro);
        // El agua baja con el tiempo, y las letras se leen a los dos lados de la superficie.
        if (mar && !fin) n0_mar_vaso(l, cx, cy, 184, 1000 - va, pausa, true, base + 18, base + 18 + ff->alto_linea);
    }

    // El ciclo: los círculos y al lado lo que significan. Con muchos, debajo.
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *q = &v->nodos[i];
        if (q->tipo != N0_NODO_POMO_CICLO) continue;
        const int16_t PASO = 28, tw = n0_texto_ancho(fp, q->a ? q->a : "");
        const int16_t cw = (int16_t)(q->paginas * PASO);
        const bool juntos = cw + 8 + tw <= l->ancho - 2 * NOCHE_X;
        const int16_t y = (int16_t)(juntos ? y_ciclo : y_ciclo - 16);
        int16_t x = (int16_t)((l->ancho - cw - (juntos ? 8 + tw : 0)) / 2 + PASO / 2);
        for (int16_t k = 0; k < q->paginas; k++, x = (int16_t)(x + PASO)) {
            const bool aqui = k == q->sel && q->marca != N0_MARCA_NINGUNA;
            if (nazari()) {
                n0_patio_estrella(l, x, y, 11, 0, TIZA);
                if (k >= q->sel) n0_patio_estrella(l, x, y, 8, 0, PIZARRA);
                if (aqui) n0_patio_estrella(l, x, y, 4, 0, TIZA);
                continue;
            }
            if (petreo()) {
                n0_menhir_canto(l, x, y, 10, TIZA);
                if (k >= q->sel) n0_menhir_canto(l, x, y, 8, PIZARRA);
                if (aqui) n0_menhir_canto(l, x, y, 4, TIZA);
                continue;
            }
            disco(l, x, y, 9, TIZA);
            if (k < q->sel) continue;
            disco(l, x, y, aqui ? 6 : 7, PIZARRA);
            if (aqui) disco(l, x, y, 3, TIZA);
        }
        if (juntos) n0_texto_pintar(l, fp, (int16_t)(x - PASO / 2 + 8), base_en(fp, y), q->a ? q->a : "", TIZA);
        else en_medio(l, fp, (int16_t)(y + 20 + fp->ascenso), q->a, TIZA);
    }

    if (fin) {
        // Se acabó: la pantalla entera del revés. Se distingue sin leer nada.
        const n0_rect_t b = {NOCHE_X, (int16_t)(l->alto - NOCHE_BARRA - (ordenador ? 6 : 16)), (int16_t)(l->ancho - 2 * NOCHE_X), 64};
        tarjeta_noche(l, b, 18, true);
        en_medio(l, ff, base_en(ff, (int16_t)(b.y + b.h / 2)), "Pulsa cualquier botón", PIZARRA);
        n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
        return;
    }
    botones_noche(l, v, m, p, n->modo == N0_POMO_V_CORRE ? 2 : 1);
}

static void destello(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *grande, const char *titulo) {
    const int32_t cx = l->ancho / 2, cy = l->alto / 2;
    // El círculo revienta: crece hasta llenar la pantalla, y de vuelta en anillos.
    static const int16_t R[N0_POMO_CUADROS] = {150, 300, 480, 480, 390, 210};
    const int k = cuadro % N0_POMO_CUADROS;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);
    if (m->cajas == N0_CAJA_SURCO) {  // un disco que crece hasta comerse la pantalla
        n0_surcos_disco(l, cx, cy, R[k], k == 2 || k == 3 ? 172 : R[k] / 3, 100, -60, N0_PAPEL);
        if (k == 2) {
            en_medio(l, m->f_titulo, (int16_t)(cy + 4), grande, N0_PAPEL);
            en_medio(l, f_fuerte(m), (int16_t)(cy + 42), titulo, N0_PAPEL);
        } else n0_surcos_llena(l, cx, cy, 8, N0_PAPEL);
        if (k == 3) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
        return;
    }
    if (m->cajas == N0_CAJA_CARTELA) {  // la pared se alicata desde el centro, y se vuelve a quedar a oscuras
        n0_patio_azulejos(l, (n0_rect_t){0, 0, l->ancho, l->alto}, 48, cx, cy, R[k], N0_PAPEL);
        if (k == 3) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
        if (k == 2) {
            n0_patio_cartela(l, (n0_rect_t){(int16_t)(cx - 206), (int16_t)(cy - 86), 412, 172}, N0_PAPEL);
            n0_patio_cartela(l, (n0_rect_t){(int16_t)(cx - 200), (int16_t)(cy - 80), 400, 160}, N0_TINTA);
            en_medio(l, m->f_titulo, (int16_t)(cy - 2), grande, N0_PAPEL);
            en_medio(l, f_fuerte(m), (int16_t)(cy + 36), titulo, N0_PAPEL);
        }
        return;
    }
    if (m->cajas == N0_CAJA_LOSA) {  // una cazoleta que se abre, anillo a anillo, y se vuelve a cerrar
        n0_menhir_cazoleta(l, cx, cy, R[k], 46, 20, N0_PAPEL);
        if (k == 3) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
        if (k == 2) {
            n0_menhir_losa(l, (n0_rect_t){(int16_t)(cx - 212), (int16_t)(cy - 92), 424, 184}, N0_TINTA);
            n0_menhir_losa(l, (n0_rect_t){(int16_t)(cx - 200), (int16_t)(cy - 80), 400, 160}, N0_PAPEL);
            en_medio(l, m->f_titulo, (int16_t)(cy - 2), grande, N0_TINTA);
            en_medio(l, f_fuerte(m), (int16_t)(cy + 36), titulo, N0_TINTA);
        }
        return;
    }
    if (k < 3) {
        disco(l, cx, cy, R[k], N0_PAPEL);
        if (k == 2) {
            en_medio(l, m->f_titulo, (int16_t)(cy - 6), grande, N0_TINTA);
            en_medio(l, f_fuerte(m), (int16_t)(cy + 34), titulo, N0_TINTA);
        }
        return;
    }
    for (int32_t r = R[k]; r > 40; r -= 90) anillo(l, cx, cy, r, r - 45, 0, false, N0_PAPEL);
    if (k == 4) n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
}

void n0_pomo_destello(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *titulo) {
    destello(l, m, cuadro, "00:00", titulo);
}

void n0_alarma_destello(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *hora) {
    destello(l, m, cuadro, hora, "Recordatorio");
}

// La hora en grande, con las cifras del Pomodoro, centrada en (cx, cy). Devuelve su alto.
static int16_t hora_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, int32_t cx, int32_t cy, const char *hora, uint8_t tinta) {
    enum { HUECO = 34 };
    const n0_fuente_t *f = m->f_contador ? m->f_contador : m->f_titulo;
    const char h[3] = {hora[0], hora[1], 0}, min[3] = {hora[3], hora[4], 0};
    const int16_t alto = n0_texto_subida(f, "0"), wh = n0_texto_ancho(f, h);
    const int32_t x = cx - (wh + HUECO + n0_texto_ancho(f, min)) / 2;
    const int16_t base = (int16_t)(cy + alto / 2);
    n0_texto_pintar(l, f, (int16_t)x, base, h, tinta);
    n0_texto_pintar(l, f, (int16_t)(x + wh + HUECO), base, min, tinta);
    for (int k = -1; k <= 1; k += 2) disco(l, x + wh + HUECO / 2 - 1, cy + k * alto / 5, 7, tinta);
    return alto;
}

// Los recordatorios dentro de `r`, con la letra más grande con la que quepan. Lo que suena a otra
// hora que la grande la lleva encima, una vez para todos los de esa hora.
static bool con_hora(const n0_alarma_t *q, int i, const char *grande) { return strcmp(q[i].hora, i ? q[i - 1].hora : grande) != 0; }

static void avisos_en(n0_lienzo_t *l, const n0_maqueta_t *m, n0_rect_t r, const n0_alarma_t *q, int n, int total, const char *grande, bool centro) {
    enum { AIRE = 26 };
    const n0_fuente_t *F[] = {m->f_titulo, f_fuerte(m), f_valor(m)}, *fp = f_valor(m);
    const int32_t cx = r.x + r.w / 2;
    int k = 0, van = n;
    for (;;) {
        int16_t alto = 0;
        for (int i = 0; i < van; i++) {
            const bool otra = con_hora(q, i, grande);
            alto = (int16_t)(alto + (i ? AIRE : 0) + (otra ? fp->alto_linea + 2 : 0) + en_el_centro(NULL, F[k], q[i].texto, 0, 0, r.w) - 4);
        }
        if (van < total) alto = (int16_t)(alto + AIRE + fp->alto_linea);
        if (alto > r.h && (k < 2 || van > 1)) {
            if (k < (van > 3 ? 2 : 1)) k++;
            else if (van > 1) van--;
            else k++;
            continue;
        }
        int16_t y = (int16_t)(r.y + (centro && alto < r.h ? (r.h - alto) / 2 : 0));
        for (int i = 0; i < van; i++) {
            if (i) {
                const int16_t w = centro ? 60 : r.w;
                n0_hlinea(l, (int16_t)(centro ? cx - w / 2 : r.x), (int16_t)(y + AIRE / 2), w, N0_TINTA);
                y = (int16_t)(y + AIRE);
            }
            if (con_hora(q, i, grande)) {
                n0_texto_pintar(l, fp, (int16_t)(centro ? cx - n0_texto_ancho(fp, q[i].hora) / 2 : r.x), (int16_t)(y + fp->ascenso), q[i].hora, N0_TINTA);
                y = (int16_t)(y + fp->alto_linea + 2);
            }
            if (centro) y = (int16_t)(y + en_el_centro(l, F[k], q[i].texto, (int16_t)cx, y, r.w) - 4);
            else {
                int16_t h = 0;
                parrafo(l, F[k], q[i].texto, r.x, y, r.w, 2000, &h);
                y = (int16_t)(y + h - 4);
            }
        }
        if (van < total) {
            char t[24];
            snprintf(t, sizeof(t), "y %d más", total - van);
            n0_texto_pintar(l, fp, (int16_t)(centro ? cx - n0_texto_ancho(fp, t) / 2 : r.x), (int16_t)(y + AIRE + fp->ascenso), t, N0_TINTA);
        }
        return;
    }
}

// Abajo, cómo se quita. Apagado no se quita con una tecla: se dice que está apagado, en negativo.
static void pie_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, int16_t cx, int16_t base, uint8_t tinta, bool apagado) {
    const n0_fuente_t *f = apagado ? f_fuerte(m) : f_valor(m);
    const char *t = apagado ? "Apagado" : "Pulsa cualquier botón";
    const int16_t w = n0_texto_ancho(f, t), x = (int16_t)(cx - w / 2);
    if (apagado) n0_rect_redondo(l, (n0_rect_t){(int16_t)(x - 18), (int16_t)(base - n0_texto_subida(f, "A") - 9), (int16_t)(w + 36), (int16_t)(n0_texto_subida(f, "A") + 18)},
                                 m->cajas == N0_CAJA_VENTANA || m->cajas == N0_CAJA_RAYA || m->cajas == N0_CAJA_BISEL ? 0 : 12, tinta);
    n0_texto_pintar(l, f, x, base, t, apagado ? (uint8_t)!tinta : tinta);
}

// UNO POR TEMA. Lo que no cambia: la hora en grande, el texto entero, y abajo cómo se quita.
void n0_alarma_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_alarma_t *q, int n, int total, const char *ahora) {
    static const char QUE[] = "Recordatorio", QUES[] = "Recordatorios";
    if (n <= 0) return;
    g_tema = m;
    const n0_fuente_t *fp = f_valor(m), *ff = f_fuerte(m);
    const int16_t W = l->ancho, H = l->alto, cx = (int16_t)(W / 2);
    const char *hora = ahora ? ahora : q[n - 1].hora, *que = total > 1 ? QUES : QUE;
    const n0_rect_t todo = {0, 0, W, H};
    n0_rect_lleno(l, todo, N0_PAPEL);

    switch (m->cajas) {
        case N0_CAJA_REDONDA:  // la hora y la frase, y nada
            campana(l, 46, 78, 20, N0_TINTA);
            n0_texto_pintar(l, ff, 80, base_en(ff, 78), que, N0_TINTA);
            hora_cartel(l, m, 30 + (2 * n0_texto_ancho(m->f_contador, "00") + 34) / 2, 200, hora, N0_TINTA);
            avisos_en(l, m, (n0_rect_t){30, 316, (int16_t)(W - 60), 390}, q, n, total, hora, false);
            pie_cartel(l, m, ahora ? (int16_t)(30 + n0_texto_ancho(fp, "Pulsa cualquier botón") / 2) : (int16_t)(48 + n0_texto_ancho(ff, "Apagado") / 2), (int16_t)(H - 40), N0_TINTA, !ahora);
            return;
        case N0_CAJA_RAYA: {  // la primera página de una edición especial
            for (int16_t g = 0; g < 3; g++)
                n0_rect_borde(l, (n0_rect_t){(int16_t)(20 + g), (int16_t)(20 + g), (int16_t)(W - 40 - 2 * g), (int16_t)(H - 40 - 2 * g)}, N0_TINTA);
            n0_rect_borde(l, (n0_rect_t){28, 28, (int16_t)(W - 56), (int16_t)(H - 56)}, N0_TINTA);
            en_medio(l, m->f_titulo, (int16_t)(50 + m->f_titulo->ascenso), que, N0_TINTA);
            regla(l, 48, 104, (int16_t)(W - 96));
            hora_cartel(l, m, cx, 196, hora, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx - 140), 296, 110, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx + 30), 296, 110, N0_TINTA);
            campana(l, cx, 296, 15, N0_TINTA);
            avisos_en(l, m, (n0_rect_t){56, 330, (int16_t)(W - 112), 356}, q, n, total, hora, true);
            n0_hlinea(l, 48, (int16_t)(H - 90), (int16_t)(W - 96), N0_TINTA);
            pie_cartel(l, m, cx, (int16_t)(H - 56), N0_TINTA, !ahora);
            return;
        }
        case N0_CAJA_VENTANA:
        case N0_CAJA_BISEL: {  // un aviso en su ventana, en medio del escritorio
            const bool noventa = m->cajas == N0_CAJA_BISEL;
            for (int16_t y = 0; y < H; y++)
                for (int16_t x = (int16_t)((y & 1) + (noventa && (y & 2) ? 2 : 0)); x < W; x = (int16_t)(x + (noventa ? 4 : 2))) n0_punto(l, x, y, N0_TINTA);
            const n0_rect_t v = {26, 90, (int16_t)(W - 56), 600};
            tarjeta(l, v, false);
            if (noventa) barra_titulo(l, ff, (int16_t)(v.x + 4), (int16_t)(v.y + 6), (int16_t)(v.w - 10), que, NULL);
            else {
                for (int16_t k = 0; k < 6; k++) n0_hlinea(l, (int16_t)(v.x + 8), (int16_t)(v.y + 8 + 4 * k), (int16_t)(v.w - 16), N0_TINTA);
                const int16_t tw = n0_texto_ancho(ff, que);
                n0_rect_lleno(l, (n0_rect_t){(int16_t)(cx - 2 - tw / 2 - 10), (int16_t)(v.y + 4), (int16_t)(tw + 20), 30}, N0_PAPEL);
                n0_texto_pintar(l, ff, (int16_t)(cx - 2 - tw / 2), base_en(ff, (int16_t)(v.y + 19)), que, N0_TINTA);
                n0_rect_lleno(l, (n0_rect_t){v.x, (int16_t)(v.y + 36), v.w, 2}, N0_TINTA);
            }
            campana(l, v.x + v.w / 2, v.y + 74, 24, N0_TINTA);
            hora_cartel(l, m, v.x + v.w / 2, v.y + 168, hora, N0_TINTA);
            n0_hlinea(l, (int16_t)(v.x + 24), (int16_t)(v.y + 246), (int16_t)(v.w - 48), N0_TINTA);
            avisos_en(l, m, (n0_rect_t){(int16_t)(v.x + 30), (int16_t)(v.y + 260), (int16_t)(v.w - 60), 244}, q, n, total, hora, true);
            if (ahora) {
                const n0_rect_t b = {(int16_t)(cx - 82), (int16_t)(v.y + v.h - 78), 160, 48};
                cerco_boton(l, b);
                n0_texto_pintar(l, ff, (int16_t)(b.x + (b.w - n0_texto_ancho(ff, "Aceptar")) / 2), base_en(ff, (int16_t)(b.y + 24)), "Aceptar", N0_TINTA);
            }
            const int16_t tw = n0_texto_ancho(ahora ? fp : ff, ahora ? "Pulsa cualquier botón" : "Apagado");
            const n0_rect_t c = {(int16_t)(cx - tw / 2 - (ahora ? 14 : 24)), (int16_t)(H - 78), (int16_t)(tw + (ahora ? 28 : 48)), 44};
            tarjeta(l, c, false);
            pie_cartel(l, m, cx, base_en(ahora ? fp : ff, (int16_t)(c.y + 21)), N0_TINTA, !ahora);
            return;
        }
        case N0_CAJA_GRUPO: {  // la pantalla bloqueada, con sus notificaciones
            n0_rect_lleno(l, todo, N0_TINTA);
            hora_cartel(l, m, cx, 170, hora, N0_PAPEL);
            en_medio(l, ff, 84, que, N0_PAPEL);
            int cartas = n > 4 ? 4 : n;
            int16_t y = 290;
            for (int i = 0; i < cartas; i++) {
                const int16_t x = 20, w = (int16_t)(W - 40), tx = (int16_t)(x + 86), tw = (int16_t)(w - 106);
                const n0_fuente_t *f = cartas == 1 ? m->f_titulo : ff;
                int16_t h = 0;
                parrafo(NULL, f, q[i].texto, 0, 0, tw, cartas == 1 ? 300 : 60, &h);
                int16_t alto = (int16_t)(h + fp->alto_linea + 34);
                if (alto < 88) alto = 88;
                if (y + alto + (i + 1 < total ? 40 : 12) > H - 58 - fp->ascenso) {
                    cartas = i;
                    break;
                }
                n0_rect_redondo(l, (n0_rect_t){x, y, w, alto}, 24, N0_PAPEL);
                n0_rect_redondo(l, (n0_rect_t){(int16_t)(x + 18), (int16_t)(y + 18), 52, 52}, 13, N0_TINTA);
                campana(l, x + 43, y + 44, 16, N0_PAPEL);
                n0_texto_pintar(l, fp, tx, (int16_t)(y + 16 + fp->ascenso), QUES, N0_TINTA);
                n0_texto_pintar(l, fp, (int16_t)(x + w - 20 - n0_texto_ancho(fp, q[i].hora)), (int16_t)(y + 16 + fp->ascenso), q[i].hora, N0_TINTA);
                parrafo(l, f, q[i].texto, tx, (int16_t)(y + 18 + fp->alto_linea), tw, cartas == 1 ? 300 : 60, NULL);
                y = (int16_t)(y + alto + 12);
            }
            if (total > cartas) {
                char t[24];
                snprintf(t, sizeof(t), "y %d más", total - cartas);
                en_medio(l, fp, (int16_t)(y + fp->ascenso), t, N0_PAPEL);
            }
            pie_cartel(l, m, cx, (int16_t)(H - 58), N0_PAPEL, !ahora);
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(cx - 70), (int16_t)(H - 22), 140, 6}, 3, N0_PAPEL);
            return;
        }
        case N0_CAJA_CHAPA: {  // el sol, a punto de estallar, y abajo la hoguera
            n0_rect_lleno(l, todo, N0_TINTA);
            n0_cielo_campamento(l, 0, (int16_t)(H - 56), 3, N0_PAPEL);
            // Más ancho que la pantalla, casi: dentro tienen que caber las cifras.
            for (int32_t k = 0; k < 48; k++) marca_esfera(l, cx, 116, k * 75, 246, k % 4 == 0 ? 306 : k % 2 ? 260 : 280, k % 4 ? 3 : 5, N0_PAPEL);
            disco(l, cx, 116, 242, N0_TINTA);
            disco(l, cx, 116, 232, N0_PAPEL);
            hora_cartel(l, m, cx, 156, hora, N0_TINTA);
            campana(l, cx, 58, 20, N0_TINTA);
            const n0_rect_t r = {24, 440, (int16_t)(W - 48), 184};
            n0_rect_lleno(l, (n0_rect_t){0, 432, W, 196}, N0_PAPEL);
            avisos_en(l, m, r, q, n, total, hora, true);
            n0_invertir(l, (n0_rect_t){0, 432, W, 196});
            n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(H - 56), W, 56}, N0_TINTA);
            pie_cartel(l, m, cx, (int16_t)(H - 22), N0_PAPEL, !ahora);
            return;
        }
        case N0_CAJA_MAR: {  // de noche, y algo muy grande que pasa por debajo
            n0_mar_via_lactea(l, 300, 150, N0_TINTA);
            const n0_fuente_t *f = m->f_contador;
            const int16_t hw = (int16_t)(2 * n0_texto_ancho(f, "00") + 34);
            n0_rect_redondo(l, (n0_rect_t){(int16_t)(cx - hw / 2 - 26), 92, (int16_t)(hw + 52), 156}, 70, N0_PAPEL);
            en_medio(l, ff, 76, que, N0_TINTA);
            hora_cartel(l, m, cx, 170, hora, N0_TINTA);
            n0_mar_ola(l, 0, 312, W, 3, N0_TINTA);
            avisos_en(l, m, (n0_rect_t){30, 340, (int16_t)(W - 60), 230}, q, n, total, hora, true);
            n0_mar_pasa(l, 580, (int16_t)(H - 64), N0_TINTA);
            n0_rect_lleno(l, (n0_rect_t){0, (int16_t)(H - 60), W, 60}, N0_PAPEL);
            pie_cartel(l, m, cx, (int16_t)(H - 26), N0_TINTA, !ahora);
            n0_invertir(l, todo);
            return;
        }
        case N0_CAJA_SURCO:  // el disco, con la hora en la galleta
            n0_surcos_disco(l, cx, 196, 336, 224, 100, -62, N0_TINTA);
            n0_surcos_hilo(l, cx, 196, 216, N0_TINTA);
            hora_cartel(l, m, cx, 196, hora, N0_TINTA);
            en_medio(l, ff, 96, que, N0_TINTA);
            n0_surcos_llena(l, cx, 306, 8, N0_TINTA);
            avisos_en(l, m, (n0_rect_t){28, 552, (int16_t)(W - 56), 178}, q, n, total, hora, true);
            pie_cartel(l, m, cx, (int16_t)(H - 26), N0_TINTA, !ahora);
            return;
        case N0_CAJA_CARTELA: {  // la pared alicatada, y un farol encendido en su cartela
            n0_rect_lleno(l, todo, N0_TINTA);
            n0_patio_azulejos(l, todo, 48, cx, H / 2, 0, N0_PAPEL);
            const n0_rect_t c = {30, 60, (int16_t)(W - 60), (int16_t)(H - 120)};
            n0_patio_cartela(l, c, N0_TINTA);
            n0_patio_cartela(l, (n0_rect_t){(int16_t)(c.x + 7), (int16_t)(c.y + 7), (int16_t)(c.w - 14), (int16_t)(c.h - 14)}, N0_PAPEL);
            n0_patio_marco(l, (n0_rect_t){(int16_t)(c.x + 13), (int16_t)(c.y + 13), (int16_t)(c.w - 26), (int16_t)(c.h - 26)}, N0_TINTA);
            n0_patio_farol(l, cx, (int16_t)(c.y + 26), N0_TINTA);
            hora_cartel(l, m, cx, c.y + 190, hora, N0_TINTA);
            n0_patio_cenefa(l, (int16_t)(c.x + 60), (int16_t)(c.y + 278), (int16_t)(c.w - 120), N0_TINTA);
            avisos_en(l, m, (n0_rect_t){(int16_t)(c.x + 34), (int16_t)(c.y + 304), (int16_t)(c.w - 68), 290}, q, n, total, hora, true);
            pie_cartel(l, m, cx, (int16_t)(c.y + c.h - 34), N0_TINTA, !ahora);
            return;
        }
        case N0_CAJA_LOSA: {  // una losa hincada delante de la cazoleta
            n0_rect_lleno(l, todo, N0_TINTA);
            n0_menhir_cazoleta(l, cx, 180, 700, 46, 20, N0_PAPEL);
            const n0_rect_t c = {14, 60, (int16_t)(W - 28), (int16_t)(H - 120)};
            n0_menhir_losa(l, c, N0_TINTA);
            n0_menhir_losa(l, (n0_rect_t){(int16_t)(c.x + 8), (int16_t)(c.y + 8), (int16_t)(c.w - 16), (int16_t)(c.h - 16)}, N0_PAPEL);
            n0_menhir_corro(l, cx, c.y + 88, 50, 13, 13, 1000, false, N0_TINTA);
            campana(l, cx, c.y + 88, 18, N0_TINTA);
            hora_cartel(l, m, cx, c.y + 216, hora, N0_TINTA);
            n0_menhir_picado(l, (int16_t)(c.x + 40), (int16_t)(c.y + 302), (int16_t)(c.w - 80), N0_TINTA);
            avisos_en(l, m, (n0_rect_t){(int16_t)(c.x + 32), (int16_t)(c.y + 320), (int16_t)(c.w - 64), 276}, q, n, total, hora, true);
            pie_cartel(l, m, cx, (int16_t)(c.y + c.h - 34), N0_TINTA, !ahora);
            return;
        }
        default: {  // en negro, con la tarjeta de siempre
            n0_rect_lleno(l, todo, N0_TINTA);
            campana(l, cx, 66, 24, N0_PAPEL);
            hora_cartel(l, m, cx, 190, hora, N0_PAPEL);
            const n0_rect_t c = {24, 296, (int16_t)(W - 48), 396};
            mordida(l, c, 8, N0_PAPEL);
            rotulo(l, fp, (int16_t)(c.x + 20), (int16_t)(c.y + 20), (int16_t)(c.w - 40), que, NULL);
            avisos_en(l, m, (n0_rect_t){(int16_t)(c.x + 24), (int16_t)(c.y + 66), (int16_t)(c.w - 48), (int16_t)(c.h - 90)}, q, n, total, hora, true);
            pie_cartel(l, m, cx, (int16_t)(H - 44), N0_PAPEL, !ahora);
        }
    }
}

// Un relleno a cuadros: el gris de aquí.
static void a_cuadros(n0_lienzo_t *l, n0_rect_t r, int16_t radio) {
    if (radio > r.w / 2) radio = (int16_t)(r.w / 2);
    if (radio > r.h / 2) radio = (int16_t)(r.h / 2);
    for (int16_t y = r.y; y < r.y + r.h; y++) {
        const int16_t q = n0_quita_esquina(r, radio, (int16_t)(y - r.y));
        for (int16_t x = (int16_t)(r.x + q); x < r.x + r.w - q; x++)
            if (((x ^ y) & 1) == 0) n0_punto(l, x, y, TIZA);
    }
}

static void pomo_datos(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *p,
                       const n0_nodo_t *n) {
    static const char *const PERIODO[N0_POMO_PESTANAS] = {"Hoy", "Semana", "Mes", "Todo"};
    static const char *const TITULO[N0_POMO_PESTANAS] = {"Hoy", "Esta semana", "Este mes", "Total"};
    const n0_fuente_t *fp = f_valor(m), *ff = f_fuerte(m);
    const int16_t x0 = NOCHE_X, w = (int16_t)(l->ancho - 2 * NOCHE_X), PAD = 20;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, PIZARRA);
    pildora(l, m, n->d ? n->d : "Pomodoro", PERIODO, N0_POMO_PESTANAS, n->sel);

    // La tarjeta del periodo: qué es, cuánto, y las cifras separadas por hilos.
    const n0_rect_t c = {x0, 104, w, 236};
    tarjeta_noche(l, c, 24, false);
    const int16_t xi = (int16_t)(c.x + PAD), wi = (int16_t)(w - 2 * PAD);
    const char *tit = n->c ? n->c : TITULO[n->sel < 0 || n->sel >= N0_POMO_PESTANAS ? 0 : n->sel];
    int16_t base = (int16_t)(c.y + 18 + ff->ascenso);
    n0_texto_pintar(l, ff, xi, base, tit, TIZA);
    if (n->b) n0_texto_pintar(l, fp, (int16_t)(xi + wi - n0_texto_ancho(fp, n->b)), base, n->b, TIZA);
    if (n->paginas > 0) {
        n0_texto_pintar(l, ff, xi, (int16_t)(c.y + 58 + ff->ascenso), n->a ? n->a : "", TIZA);
        // Una casilla por sesión del objetivo.
        int16_t paso = (int16_t)(wi / n->paginas);
        if (paso > 44) paso = 44;
        const int16_t lado = (int16_t)(paso - (paso > 30 ? 8 : 5));
        for (int16_t k = 0; k < n->paginas; k++)
            tarjeta_noche(l, (n0_rect_t){(int16_t)(xi + k * paso), (int16_t)(c.y + 94), lado, lado},
                          (int16_t)(lado / 4), k < n->pagina);
    } else {
        n0_texto_pintar_ancho(l, m->f_titulo, xi, (int16_t)(c.y + 72 + m->f_titulo->ascenso), n->a ? n->a : "",
                              wi, TIZA);
    }
    n0_hlinea(l, xi, (int16_t)(c.y + 148), wi, TIZA);
    int16_t nk = 0, nb = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo == N0_NODO_KV) nk++;
        if (v->nodos[i].tipo == N0_NODO_POMO_BARRA) nb++;
    }
    int16_t k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *d = &v->nodos[i];
        if (d->tipo != N0_NODO_KV) continue;
        const int16_t x = (int16_t)(xi + k * wi / nk);
        if (k) n0_vlinea(l, (int16_t)(x - 12), (int16_t)(c.y + 162), 56, TIZA);
        n0_texto_pintar(l, fp, x, (int16_t)(c.y + 162 + fp->ascenso), d->a, TIZA);
        n0_texto_pintar(l, ff, x, (int16_t)(c.y + 190 + ff->ascenso), d->b, TIZA);
        k++;
    }

    // Y la de la gráfica, con lo que queda. Lo de ahora, macizo; lo demás, a cuadros.
    const n0_rect_t g = {x0, 356, w, (int16_t)(l->alto - NOCHE_BARRA - 16 - 356)};
    if (nb > 0 && g.h > 120) {
        tarjeta_noche(l, g, 24, false);
        const int16_t arriba = (int16_t)(g.y + 60), suelo = (int16_t)(g.y + g.h - 16 - fp->alto_linea);
        const int16_t cabe = (int16_t)(suelo - arriba), paso = (int16_t)(wi / nb);
        const int16_t bw = (int16_t)(paso - (paso > 24 ? 12 : 4));
        int16_t x = (int16_t)(xi + (wi - paso * nb + paso - bw) / 2);
        for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano) {
            const n0_nodo_t *d = &v->nodos[i];
            if (d->tipo == N0_NODO_POMO_GRAFICA) {
                base = (int16_t)(g.y + 18 + ff->ascenso);
                n0_texto_pintar(l, ff, xi, base, d->a ? d->a : "", TIZA);
                if (d->b) n0_texto_pintar(l, fp, (int16_t)(xi + wi - n0_texto_ancho(fp, d->b)), base, d->b, TIZA);
            }
            if (d->tipo != N0_NODO_POMO_BARRA) continue;
            int16_t h = (int16_t)((int32_t)cabe * d->pagina / 100);
            if (d->pagina > 0 && h < 8) h = 8;
            const n0_rect_t r = {x, (int16_t)(suelo - h), bw, h};
            const int16_t radio = (int16_t)(bw > 20 ? 8 : 3);
            if (h > 0) {
                const bool esta = d->marca != N0_MARCA_NINGUNA;
                if ((nazari() || petreo()) && !esta) n0_rect_borde(l, r, N0_TINTA);
                else tarjeta_noche(l, r, radio, esta);
                if (!esta) a_cuadros(l, (n0_rect_t){(int16_t)(r.x + 3), (int16_t)(r.y + 3), (int16_t)(bw - 6), (int16_t)(h - 6)},
                                     g_tema->cajas == N0_CAJA_REDONDA || g_tema->cajas == N0_CAJA_GRUPO ? 9 : marino() || vinilo() ? 15 : 0);
            } else {
                n0_hlinea(l, x, (int16_t)(suelo - 1), bw, TIZA);
            }
            if (d->a && d->a[0])
                n0_texto_pintar(l, fp, (int16_t)(x + (bw - n0_texto_ancho(fp, d->a)) / 2),
                                (int16_t)(suelo + 6 + fp->ascenso), d->a, TIZA);
            x = (int16_t)(x + paso);
        }
    }
    botones_noche(l, v, m, p, 0);
}

// Una lista con el mismo estilo: tarjetas redondeadas y la elegida, maciza.
static void lista_noche(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *p,
                        const n0_nodo_t *n) {
    const n0_fuente_t *fp = f_valor(m), *ff = f_fuerte(m);
    const int16_t w = (int16_t)(l->ancho - 2 * NOCHE_X), PASO = 82;
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, PIZARRA);
    n0_texto_pintar(l, m->f_titulo, (int16_t)(NOCHE_X + 6), base_en(m->f_titulo, 60), n->a ? n->a : "", TIZA);
    int16_t y = 108, k = 0;
    for (int16_t i = n->hijo; i >= 0; i = v->nodos[i].hermano, k++, y = (int16_t)(y + PASO)) {
        const n0_nodo_t *f = &v->nodos[i];
        const bool esta = k == n->sel;
        const n0_rect_t r = {NOCHE_X, y, w, (int16_t)(PASO - 12)};
        if (y + r.h > l->alto - NOCHE_BARRA) break;
        tarjeta_noche(l, r, 20, esta);
        const uint8_t tinta = esta ? PIZARRA : TIZA;
        const int16_t cy = (int16_t)(y + r.h / 2);
        const int16_t sw = f->b ? n0_texto_ancho(fp, f->b) : 0;
        n0_texto_pintar_ancho(l, ff, (int16_t)(r.x + 22), base_en(ff, cy), f->a ? f->a : "",
                              (int16_t)(w - 56 - sw), tinta);
        if (sw) n0_texto_pintar(l, fp, (int16_t)(r.x + w - 22 - sw), base_en(ff, cy), f->b, tinta);
    }
    botones_noche(l, v, m, p, 0);
}

// La altura de la tarjeta de una opción, con esa letra.
// La cruz del fallo, en el sitio y con el grueso del visto de casilla().
static void casilla_mal(n0_lienzo_t *l, int16_t x, int16_t y) {
    if (nazari()) n0_patio_estrella(l, x + 12, y + 12, 15, 0, N0_TINTA);
    else if (petreo()) n0_menhir_canto(l, x + 12, y + 12, 13, N0_TINTA);
    else if (suave()) disco(l, x + 12, y + 12, 12, N0_TINTA);
    else casilla(l, x, y, false, true);
    for (int16_t g = 0; g < 3; g++) {
        n0_linea(l, (int16_t)(x + 5 + g), (int16_t)(y + 6), (int16_t)(x + 16 + g), (int16_t)(y + 17), N0_PAPEL);
        n0_linea(l, (int16_t)(x + 16 + g), (int16_t)(y + 6), (int16_t)(x + 5 + g), (int16_t)(y + 17), N0_PAPEL);
    }
}

#define ALTO_VEREDICTO 36
static int16_t alto_opcion(const n0_maqueta_t *m, const n0_fuente_t *f, const n0_nodo_t *o, int16_t ancho) {
    int16_t h = 0;
    parrafo(NULL, f, o->a ? o->a : "", 0, 0, ancho, 2000, &h);
    const int16_t minimo = (int16_t)(m->alto_fila - HUECO_TARJETAS - SOMBRA);
    return h + 14 > minimo ? (int16_t)(h + 14) : minimo;
}

static void pregunta(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n,
                     int16_t y0, int16_t alto) {
    const int16_t ancho = (int16_t)(l->ancho - 2 * m->margen_x);
    const int16_t at = (int16_t)(ancho - SOMBRA - m->sangria_marca - 10);
    const n0_fuente_t *f = m->f_cuerpo;
    int16_t opciones = 0, enun = 0;
    if (n->b && n->b[0]) {
        const n0_rect_t r = {m->margen_x, (int16_t)(y0 + 2), ancho, ALTO_VEREDICTO - 8};
        banda(l, r);
        const int16_t cx = (int16_t)(r.x + 8), cy = (int16_t)(r.y + (r.h - CASILLA) / 2);
        if (n->marca == N0_MARCA_HECHO) casilla(l, cx, cy, true, true);
        else if (n->marca == N0_MARCA_MAL) casilla_mal(l, cx, cy);
        const int16_t tx = n->marca == N0_MARCA_NINGUNA ? cx : (int16_t)(cx + CASILLA + 10);
        n0_texto_pintar(l, m->f_cuerpo, tx,
                        (int16_t)(r.y + (r.h + n0_texto_subida(m->f_cuerpo, "X")) / 2), n->b, N0_PAPEL);
    }
    if (n->b) {
        y0 = (int16_t)(y0 + ALTO_VEREDICTO);
        alto = (int16_t)(alto - ALTO_VEREDICTO);
    }
    for (int intento = 0; intento < 2; intento++) {
        if (intento) f = f_valor(m);
        opciones = 0;
        for (int16_t o = n->hijo; o >= 0; o = v->nodos[o].hermano)
            opciones = (int16_t)(opciones + alto_opcion(m, f, &v->nodos[o], at) + HUECO_TARJETAS + SOMBRA);
        parrafo(NULL, f, n->a ? n->a : "", 0, 0, ancho, 2000, &enun);
        if (enun + 24 + opciones <= alto) break;
    }
    int16_t hueco = (int16_t)(alto - opciones - 24);
    if (hueco < f->alto_linea) hueco = f->alto_linea;
    parrafo(l, f, n->a ? n->a : "", m->margen_x, (int16_t)(y0 + 4), ancho, hueco, &enun);
    // La regla entre la pregunta y las respuestas: aquí se acaba lo que se lee y empieza
    // lo que se elige.
    int16_t y = (int16_t)(y0 + 8 + enun), k = 0;
    if (suelto()) separador(l, m->margen_x, y, ancho);
    else regla(l, m->margen_x, y, ancho);
    y = (int16_t)(y + 12);
    const n0_fuente_t *fl = f_valor(m);
    for (int16_t o = n->hijo; o >= 0; o = v->nodos[o].hermano, k++) {
        const n0_nodo_t *op = &v->nodos[o];
        const n0_rect_t caja = {m->margen_x, y, (int16_t)(ancho - SOMBRA), alto_opcion(m, f, op, at)};
        if (caja.y + caja.h > y0 + alto + SOMBRA) break;
        g_opcion = true;
        tarjeta(l, caja, false);
        g_opcion = false;
        const int16_t cy = (int16_t)(y + caja.h / 2);
        // La letra va en la casilla, en el sitio del visto: es la misma pieza que en las
        // listas de marcar.
        const int16_t qx = (int16_t)(caja.x + 10), qy = (int16_t)(cy - CASILLA / 2);
        if (op->marca == N0_MARCA_HECHO) casilla(l, qx, qy, true, true);
        else if (op->marca == N0_MARCA_MAL) casilla_mal(l, qx, qy);
        else {
            casilla(l, qx, qy, false, false);
            const char letra[2] = {(char)('A' + k), 0};
            n0_texto_pintar(l, fl, (int16_t)(qx + (CASILLA - n0_texto_ancho(fl, letra)) / 2),
                            (int16_t)(cy + n0_texto_subida(fl, "X") / 2), letra, N0_TINTA);
        }
        int16_t th = 0;
        parrafo(NULL, f, op->a ? op->a : "", 0, 0, at, 2000, &th);
        const int16_t ty = (int16_t)(y + (caja.h - th) / 2 + 1);
        parrafo(l, f, op->a ? op->a : "", (int16_t)(caja.x + m->sangria_marca), ty, at, 2000, NULL);
        if (k == n->sel) acuse_seleccion(l, m, caja);
        y = (int16_t)(y + caja.h + HUECO_TARJETAS + SOMBRA);
    }
}

// --- La App Store, las tarjetas de estudio y las notas -----------------------------

// El dibujo de una app en su cuadro, con la forma del tema.
static void insignia(n0_lienzo_t *l, int16_t x, int16_t y, int16_t lado, const char *icono) {
    const n0_rect_t r = {x, y, lado, lado};
    const int16_t aire = (int16_t)(lado / 6), d = (int16_t)(lado - 2 * aire);
    const n0_rect_t dentro = {(int16_t)(x + aire), (int16_t)(y + aire), d, d};
    uint8_t tinta = N0_TINTA;
    switch (g_tema->cajas) {
        case N0_CAJA_GRUPO:
            n0_rect_redondo(l, r, (int16_t)(lado / 4), N0_TINTA);
            tinta = N0_PAPEL;
            break;
        case N0_CAJA_MAR:
        case N0_CAJA_CHAPA:
            disco(l, x + lado / 2, y + lado / 2, lado / 2, N0_TINTA);
            disco(l, x + lado / 2, y + lado / 2, lado / 2 - 2, N0_PAPEL);
            break;
        case N0_CAJA_SURCO:
            n0_surcos_llena(l, x + lado / 2, y + lado / 2, lado / 2, N0_TINTA);
            n0_surcos_hilo(l, x + lado / 2, y + lado / 2, lado / 2 - 3, N0_PAPEL);
            tinta = N0_PAPEL;
            break;
        case N0_CAJA_CARTELA:
            n0_patio_cartela(l, r, N0_TINTA);
            tinta = N0_PAPEL;
            break;
        case N0_CAJA_LOSA:
            n0_menhir_losa(l, r, N0_TINTA);
            tinta = N0_PAPEL;
            break;
        case N0_CAJA_REDONDA: hilo_redondo(l, r, (int16_t)(lado / 5), false); break;
        case N0_CAJA_RAYA: n0_rect_borde(l, r, N0_TINTA); break;
        default: tarjeta(l, (n0_rect_t){x, y, (int16_t)(lado - SOMBRA), (int16_t)(lado - SOMBRA)}, false);
    }
    if (g_tema->cajas == N0_CAJA_CHAPA || suelto()) {
        const int16_t q = (int16_t)(lado * 11 / 20);
        dibujo(l, icono, (n0_rect_t){(int16_t)(x + (lado - q) / 2), (int16_t)(y + (lado - q) / 2), q, q}, tinta);
    } else {
        dibujo(l, icono, dentro, tinta);
    }
}

// El botón de una app. Obtener va lleno, que es lo que se viene a hacer; Abrir, en hueco.
// `x` es su lado derecho, o el izquierdo con `a_la_izquierda`. Devuelve lo que mide.
static int16_t boton_app(n0_lienzo_t *l, const n0_fuente_t *f, int16_t x, int16_t cy, bool puesta, bool a_la_izquierda) {
    char t[16];
    rotular(t, (int)sizeof(t), puesta ? "Abrir" : "Obtener");
    const int16_t w = (int16_t)(n0_texto_ancho(f, t) + 26), h = 32;
    const n0_rect_t r = {a_la_izquierda ? x : (int16_t)(x - w), (int16_t)(cy - h / 2), w, h};
    if (g_tema->cajas == N0_CAJA_GRUPO || g_tema->cajas == N0_CAJA_REDONDA || marino() || vinilo()) {
        hilo_redondo(l, r, 16, !puesta);
    } else if (nazari()) {
        if (puesta) n0_patio_marco(l, r, N0_TINTA);
        else n0_patio_cartela(l, r, N0_TINTA);
    } else if (petreo()) {
        if (puesta) n0_menhir_marco(l, r, N0_TINTA);
        else n0_menhir_losa(l, r, N0_TINTA);
    } else {
        n0_rect_redondo(l, r, g_tema->cajas == N0_CAJA_CHAPA ? 6 : 0, N0_TINTA);
        if (puesta) n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 2), (int16_t)(r.y + 2), (int16_t)(w - 4), h - 4}, g_tema->cajas == N0_CAJA_CHAPA ? 4 : 0, N0_PAPEL);
    }
    n0_texto_pintar(l, f, (int16_t)(r.x + 13), base_en(f, cy), t, puesta ? N0_TINTA : N0_PAPEL);
    return w;
}

// LAS DE UNA PÁGINA, por categorías. La app solo cuelga las que caben: ver apps/tienda.c.
#define APP_ALTO 96
#define APP_ICONO 64
static void lista_apps(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *ln, int16_t y, int16_t fin) {
    const n0_fuente_t *fn = f_fuerte(m), *fv = f_valor(m);
    const int16_t x0 = m->margen_x, ancho = (int16_t)(l->ancho - 2 * m->margen_x);
    const bool grupo = m->cajas == N0_CAJA_GRUPO;
    int16_t idx = 0;
    for (int16_t i = ln->hijo; i >= 0; i = v->nodos[i].hermano, idx++) {
        const n0_nodo_t *f = &v->nodos[i];
        if (y + APP_ALTO + (f->c ? m->alto_rotulo : 0) > fin + SOMBRA) break;
        if (f->c) {
            rotulo(l, fv, x0, y, ancho, f->c, NULL);
            y = (int16_t)(y + m->alto_rotulo);
            if (grupo) {
                int16_t k = 1;
                for (int16_t j = f->hermano; j >= 0 && !v->nodos[j].c; j = v->nodos[j].hermano) k++;
                hilo_redondo(l, (n0_rect_t){x0, (int16_t)(y - 5), ancho, (int16_t)(k * APP_ALTO - 4)}, 22, false);
                while (--k > 0) n0_hlinea(l, (int16_t)(x0 + APP_ICONO + 26), (int16_t)(y - 5 + k * APP_ALTO), (int16_t)(ancho - APP_ICONO - 26), N0_TINTA);
            }
        }
        const n0_rect_t caja = {x0, y, (int16_t)(ancho - SOMBRA), APP_ALTO - HUECO_TARJETAS - SOMBRA};
        fila(l, caja, false);
        const int16_t cy = (int16_t)(caja.y + caja.h / 2);
        insignia(l, (int16_t)(x0 + 12), (int16_t)(cy - APP_ICONO / 2), APP_ICONO, f->d);
        const int16_t bw = boton_app(l, fv, (int16_t)(caja.x + caja.w - 12), cy, f->marca == N0_MARCA_HECHO, false);
        const int16_t tx = (int16_t)(x0 + APP_ICONO + 26), tw = (int16_t)(caja.x + caja.w - 22 - bw - tx);
        char nom[48];
        rotular(nom, (int)sizeof(nom), f->a);
        n0_texto_pintar_ancho(l, fn, tx, (int16_t)(cy - 5), nom, tw, N0_TINTA);
        n0_texto_pintar_ancho(l, fv, tx, (int16_t)(cy + 8 + fv->ascenso), f->b ? f->b : "", tw, N0_TINTA);
        if (idx == ln->sel) acuse_seleccion(l, m, caja);
        y = (int16_t)(y + APP_ALTO);
    }
}

// Una captura de apps/capturas.c, desplegada mientras se pinta: ver ahí el formato.
static void captura(n0_lienzo_t *l, const uint8_t *d, int16_t x, int16_t y) {
    int32_t k = 0;
    const int32_t total = N0_CAPTURA_ANCHO / 8 * N0_CAPTURA_ALTO;
    while (k < total) {
        const uint8_t c = *d++;
        const bool igual = c & 0x80;
        for (int n = (c & 0x7F) + 1; n > 0 && k < total; n--, k++) {
            const uint8_t b = igual ? *d : *d++;
            for (int q = 0; b && q < 8; q++)
                if (b & (0x80 >> q))
                    n0_punto(l, (int16_t)(x + k % (N0_CAPTURA_ANCHO / 8) * 8 + q), (int16_t)(y + k / (N0_CAPTURA_ANCHO / 8)), N0_TINTA);
        }
        if (igual) d++;
    }
}

static void ficha_app(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0, int16_t alto) {
    const n0_fuente_t *fn = m->f_titulo ? m->f_titulo : f_fuerte(m), *fv = f_valor(m), *fg = f_fuerte(m);
    const int16_t x0 = m->margen_x, w = (int16_t)(l->ancho - 2 * m->margen_x);
    enum { ICONO = 100, DATOS = 66, HUECO = 14 };
    int16_t y = (int16_t)(y0 + (alto - (ICONO + DATOS + N0_CAPTURA_ALTO + 3 * HUECO)) / 2);
    if (y < y0 + 6) y = (int16_t)(y0 + 6);
    n0_rect_lleno(l, (n0_rect_t){0, y0, l->ancho, alto}, N0_PAPEL);

    // Quién es, y su botón.
    insignia(l, x0, y, ICONO, n->d);
    const int16_t tx = (int16_t)(x0 + ICONO + 18), tw = (int16_t)(x0 + w - tx);
    n0_texto_pintar_ancho(l, fn, tx, (int16_t)(y + fn->ascenso - 2), n->a, tw, N0_TINTA);
    n0_texto_pintar_ancho(l, fv, tx, (int16_t)(y + fn->alto_linea + 1 + fv->ascenso), n->b ? n->b : "", tw, N0_TINTA);
    boton_app(l, fv, tx, (int16_t)(y + ICONO - 17), n->marca == N0_MARCA_HECHO, true);
    y = (int16_t)(y + ICONO + HUECO);

    // Sus datos, en columnas.
    const n0_nodo_t *nov = n->hijo >= 0 ? &v->nodos[n->hijo] : NULL;
    int16_t cuantos = 0;
    for (int16_t i = nov ? nov->hermano : -1; i >= 0; i = v->nodos[i].hermano) cuantos++;
    separador(l, x0, y, w);
    for (int16_t i = nov ? nov->hermano : -1, k = 0; i >= 0; i = v->nodos[i].hermano, k++) {
        const int16_t cw = (int16_t)(w / cuantos), cx = (int16_t)(x0 + k * cw + cw / 2);
        char et[24];
        rotular(et, (int)sizeof(et), v->nodos[i].a);
        n0_texto_pintar(l, fv, (int16_t)(cx - n0_texto_ancho(fv, et) / 2), (int16_t)(y + 8 + fv->ascenso), et, N0_TINTA);
        const n0_fuente_t *fd = n0_texto_ancho(fg, v->nodos[i].b) <= cw - 18 ? fg : fv;
        n0_texto_pintar(l, fd, (int16_t)(cx - n0_texto_ancho(fd, v->nodos[i].b) / 2), (int16_t)(y + 8 + fv->alto_linea + 4 + fg->ascenso - 2), v->nodos[i].b, N0_TINTA);
        if (k) n0_vlinea(l, (int16_t)(x0 + k * cw), (int16_t)(y + 12), DATOS - 24, N0_TINTA);
    }
    separador(l, x0, (int16_t)(y + DATOS), w);
    y = (int16_t)(y + DATOS + HUECO);

    // Una pantalla suya, y al lado lo que hace y lo nuevo.
    int16_t cx = x0;
    if (n->sel >= 0) {
        const n0_rect_t r = {(int16_t)(x0 + 1), y, N0_CAPTURA_ANCHO, N0_CAPTURA_ALTO};
        captura(l, v->imagenes[n->sel], r.x, r.y);
        n0_rect_borde(l, (n0_rect_t){(int16_t)(r.x - 1), (int16_t)(r.y - 1), (int16_t)(r.w + 2), (int16_t)(r.h + 2)}, N0_TINTA);
        n0_rect_borde(l, (n0_rect_t){(int16_t)(r.x - 2), (int16_t)(r.y - 2), (int16_t)(r.w + 4), (int16_t)(r.h + 4)}, N0_TINTA);
        cx = (int16_t)(x0 + N0_CAPTURA_ANCHO + 18);
    }
    const n0_fuente_t *ft = m->f_resumen ? m->f_resumen : fv;
    const int16_t cw = (int16_t)(x0 + w - cx), fin = (int16_t)(y + N0_CAPTURA_ALTO);
    // Si con esa letra no cabe todo, con la pequeña.
    int16_t usado = 0, nuevo_alto = 0;
    parrafo(NULL, ft, n->c ? n->c : "", cx, 0, cw, 2000, &usado);
    if (nov) parrafo(NULL, ft, nov->b, cx, 0, cw, 2000, &nuevo_alto);
    if (usado + nuevo_alto + fv->alto_linea + 34 > fin - y) ft = fv;
    parrafo(l, ft, n->c ? n->c : "", cx, (int16_t)(y - 4), cw, (int16_t)(fin - y), &usado);
    y = (int16_t)(y + usado + 14);
    if (nov && y + fv->alto_linea + 30 < fin) {
        y = (int16_t)(rotulo(l, fv, cx, y, cw, nov->a, NULL) + 8);
        parrafo(l, ft, nov->b, cx, y, cw, (int16_t)(fin - y), NULL);
    }
}

// Un párrafo centrado a lo ancho. Con `l` nulo solo mide lo que ocupa.
static int16_t en_el_centro(n0_lienzo_t *l, const n0_fuente_t *f, const char *s, int16_t cx, int16_t y, int16_t w) {
    const int16_t desde = y, salto = (int16_t)(f->alto_linea + 4);
    for (uint32_t i = 0; s[i]; y = (int16_t)(y + salto)) {
        uint32_t fin = i, sig = i;
        while (s[sig] && s[sig] != '\n') {
            while (s[sig] && s[sig] != ' ' && s[sig] != '\n') sig++;
            if (fin > i && n0_texto_ancho_n(f, s + i, (int)(sig - i)) > w) break;
            fin = sig;
            while (s[sig] == ' ') sig++;
        }
        if (l && fin > i)
            n0_texto_pintar_n(l, f, (int16_t)(cx - n0_texto_ancho_n(f, s + i, (int)(fin - i)) / 2), (int16_t)(y + f->ascenso), s + i, (int)(fin - i), N0_TINTA);
        for (i = fin; s[i] == ' ';) i++;
        if (s[i] == '\n') i++;
    }
    return (int16_t)(y - desde);
}

// UNA TARJETA DE ESTUDIO. La letra es la más grande con la que cabe. Al darle la vuelta el
// anverso se queda arriba, que es de lo que se está hablando.
static void tarjeta_estudio(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_nodo_t *n, int16_t y0, int16_t alto) {
    const n0_rect_t r = {m->margen_x, (int16_t)(y0 + 10), (int16_t)(l->ancho - 2 * m->margen_x - SOMBRA), (int16_t)(alto - 24)};
    const int16_t cx = (int16_t)(r.x + r.w / 2), w = (int16_t)(r.w - 48), pie = 44;
    const n0_fuente_t *F[] = {m->f_titulo, n0_letra(3), n0_letra(2), n0_letra(1), n0_letra(0), f_valor(m)};
    enum { N = sizeof(F) / sizeof(F[0]) };
    const char *a = n->a ? n->a : "";
    tarjeta(l, r, false);
    n0_texto_pintar(l, f_valor(m), (int16_t)(cx - n0_texto_ancho(f_valor(m), n->c ? n->c : "") / 2),
                    base_en(f_valor(m), (int16_t)(r.y + r.h - pie / 2)), n->c ? n->c : "", N0_TINTA);
    if (!n->b) {
        const int16_t h = (int16_t)(r.h - pie - 32);
        int k = 0;
        while (k < N - 1 && (!F[k] || en_el_centro(NULL, F[k], a, cx, 0, w) > h)) k++;
        en_el_centro(l, F[k], a, cx, (int16_t)(r.y + 16 + (h - en_el_centro(NULL, F[k], a, cx, 0, w)) / 2), w);
        return;
    }
    int kb = 1, ka = 2;
    int16_t ha, hb;
    for (;;) {
        ha = en_el_centro(NULL, F[ka], a, cx, 0, w);
        hb = en_el_centro(NULL, F[kb], n->b, cx, 0, w);
        if (ha + hb + pie + 80 <= r.h || (ka == N - 1 && kb == N - 1)) break;
        if (ka < N - 1 && (ka <= kb || kb == N - 1)) ka++;
        else kb++;
    }
    en_el_centro(l, F[ka], a, cx, (int16_t)(r.y + 20), w);
    const int16_t yr = (int16_t)(r.y + 20 + ha + 14);
    separador(l, (int16_t)(r.x + 24), yr, w);
    const int16_t libre = (int16_t)(r.y + r.h - pie - yr);
    en_el_centro(l, F[kb], n->b, cx, (int16_t)(yr + (libre - hb) / 2), w);
}

// Una página de una nota. El título, en la primera.
static int16_t cabeza_texto(n0_lienzo_t *l, const n0_maqueta_t *m, const char *titulo, int16_t y, int16_t ancho) {
    if (!titulo || !titulo[0]) return 0;
    const n0_fuente_t *f = &n0_fuente_titular;  // la misma en todos: la página se mide con la de fábrica
    int16_t h = 0;
    parrafo(l, f, titulo, m->margen_x, (int16_t)(y + 4), ancho, (int16_t)(3 * (f->alto_linea + 4)), &h);
    if (l) separador(l, m->margen_x, (int16_t)(y + 4 + h + 8), ancho);
    return (int16_t)(h + 28);
}

uint32_t n0_texto_pagina(const n0_maqueta_t *m, int16_t ancho_lienzo, int16_t alto_lienzo, const char *titulo, const char *txt) {
    int16_t w, h;
    n0_caja_cuerpo(m, ancho_lienzo, alto_lienzo, &w, &h);
    const int16_t ancho = (int16_t)(ancho_lienzo - 2 * m->margen_x);
    return parrafo(NULL, n0_letra(N0_LETRA_DEFECTO), txt, m->margen_x, 0, ancho, (int16_t)(h - cabeza_texto(NULL, m, titulo, 0, ancho)), NULL);
}

static n0_vista_err_t componer(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m);

n0_vista_err_t n0_render(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    g_radio = (n0_rect_t){0, 0, 0, 0};
    g_n_fotos = 0;
    n0_vista_err_t e = n0_vista_validar(v);
    if (e != N0_VISTA_OK) return e;
    g_tema = m;
    e = componer(l, v, m);
    if (m->cajas == N0_CAJA_VENTANA)  // el cristal de aquellos ordenadores, con las esquinas romas
        for (int16_t y = 0; y < 14; y++) {
            const int16_t q = n0_quita_esquina((n0_rect_t){0, 0, l->ancho, l->alto}, 14, y);
            for (int k = 0; k < 4 && q > 0; k++)
                n0_hlinea(l, k & 1 ? (int16_t)(l->ancho - q) : 0, k & 2 ? (int16_t)(l->alto - 1 - y) : y, q, N0_TINTA);
        }
    if (!m->noche) return e;
    // El Pomodoro ya se pinta en negro.
    for (int16_t i = v->nodos[0].hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        if (n->tipo == N0_NODO_POMODORO || n->tipo == N0_NODO_POMO_DATOS ||
            (n->tipo == N0_NODO_LISTA && n->modo == N0_LISTA_NOCHE))
            return e;
    }
    n0_invertir(l, (n0_rect_t){0, 0, l->ancho, l->alto});
    for (int k = 0; k < g_n_fotos; k++) n0_invertir(l, g_fotos[k]);
    return e;
}

static n0_vista_err_t componer(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m) {
    n0_limpiar(l);
    const n0_nodo_t *p = &v->nodos[0];

    // El tablero de inicio tiene maqueta propia y no pasa por lo de abajo.
    if (p->tipo == N0_NODO_TABLERO) {
        tablero(l, v, m);
        return N0_VISTA_OK;
    }

    // Una página de libro tampoco: va a pantalla entera.
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo != N0_NODO_LECTURA) continue;
        lectura(l, v, m, p, &v->nodos[i]);
        return N0_VISTA_OK;
    }
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        if (n->tipo == N0_NODO_POMODORO) pomodoro(l, v, m, p, n);
        else if (n->tipo == N0_NODO_POMO_DATOS) pomo_datos(l, v, m, p, n);
        else if (n->tipo == N0_NODO_LISTA && n->modo == N0_LISTA_NOCHE) lista_noche(l, v, m, p, n);
        else continue;
        return N0_VISTA_OK;
    }

    int16_t y_cab = m->margen_y;
    int16_t y_barra = (int16_t)(l->alto - m->margen_y - m->alto_barra);
    int16_t y_cuerpo = (int16_t)(y_cab + m->alto_cabecera);
    int16_t alto_cuerpo = (int16_t)(y_barra - y_cuerpo);

    // El relieve va en el cuerpo y nada más. Y NO va detrás de lo que se lee
    // seguido —una página de un libro, el enunciado de una pregunta—: ahí cada
    // punto suelto es una coma que no está.
    bool leer = false, tiene_lista = false;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        uint8_t t = v->nodos[i].tipo;
        if (t == N0_NODO_TEXTO || t == N0_NODO_PREGUNTA || t == N0_NODO_CALENDARIO || t == N0_NODO_FICHA || t == N0_NODO_ESFERA) leer = true;
        // La trama se come las horas del margen, que van sobre el fondo.
        if (m->fondo >= N0_FONDO_ESCRITORIO && (t == N0_NODO_HORARIO || t == N0_NODO_SEMANA)) leer = true;
        if (t == N0_NODO_LISTA) tiene_lista = true;
        if (t == N0_NODO_LISTA && v->nodos[i].modo == N0_LISTA_TITULARES) leer = true;
    }
    if (m->fondo == N0_FONDO_CIELO && !leer) {
        // Cada pantalla tiene su luna: el nombre y la página dicen dónde.
        uint32_t semilla = 5381;
        for (const char *q = p->a ? p->a : ""; *q; q++) semilla = semilla * 33 + (uint8_t)*q;
        for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano)
            if (v->nodos[i].tipo == N0_NODO_LISTA) semilla += (uint32_t)v->nodos[i].pagina * 7919u;
            else if (v->nodos[i].tipo == N0_NODO_REJILLA) semilla += 2;  // una luna que no quede detrás de las apps
        bool lleno = false;  // el clima y las tarjetas ocupan la pantalla: detrás, solo estrellas
        for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano)
            if (v->nodos[i].tipo == N0_NODO_CLIMA || v->nodos[i].tipo == N0_NODO_TARJETA) lleno = true;
        if (lleno) n0_cielo_estrellas(l, (n0_rect_t){0, (int16_t)(y_cuerpo - 8), l->ancho, (int16_t)(y_barra - y_cuerpo + 8)}, semilla, N0_TINTA);
        else n0_cielo_campamento(l, (int16_t)(y_cuerpo - 8), y_barra, semilla, N0_TINTA);
    } else if (m->fondo >= N0_FONDO_MAR) {
        // Un animal por pantalla, según su nombre. Solo donde hay una lista o un aviso: el
        // clima, las tarjetas, el teclado y lo que se lee se quedan en blanco.
        bool hueco = false, ocupa = leer;
        uint32_t semilla = 5381;
        for (const char *q = p->a ? p->a : ""; *q; q++) semilla = semilla * 33 + (uint8_t)*q;
        for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
            const uint8_t t = v->nodos[i].tipo;
            if (t == N0_NODO_LISTA && v->nodos[i].modo == N0_LISTA_APPS) ocupa = true;
            if (t == N0_NODO_LISTA || t == N0_NODO_VACIO || t == N0_NODO_OCUPADO || t == N0_NODO_ERROR) hueco = true;
            else if (t != N0_NODO_BARRA && t != N0_NODO_ACCION) ocupa = true;
        }
        if (hueco && !ocupa && m->fondo == N0_FONDO_DISCO) n0_surcos_pie(l, y_barra, semilla, N0_TINTA);
        else if (hueco && !ocupa && m->fondo == N0_FONDO_PATIO) n0_patio_pie(l, y_barra, semilla, N0_TINTA);
        else if (hueco && !ocupa && m->fondo == N0_FONDO_PRADO) n0_menhir_pie(l, y_barra, semilla, N0_TINTA);
        else if (hueco && !ocupa) n0_mar_animal(l, (int)(semilla % N0_MAR__N), y_barra, semilla, N0_TINTA);
    } else if (m->fondo && !leer) {
        relieve(l, (int16_t)(y_cuerpo - 8), y_barra);
    }

    int16_t pagina = 0, paginas = 0;
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        if (v->nodos[i].tipo == N0_NODO_LISTA || v->nodos[i].tipo == N0_NODO_TEXTO) {
            pagina = v->nodos[i].pagina;
            paginas = v->nodos[i].paginas;
            break;
        }
        if (v->nodos[i].tipo == N0_NODO_HORARIO || v->nodos[i].tipo == N0_NODO_SEMANA || v->nodos[i].tipo == N0_NODO_FICHA) {
            pagina = v->nodos[i].pagina;
            paginas = v->nodos[i].paginas;
        }
        if (v->nodos[i].tipo == N0_NODO_CLIMA) {
            // Las teclas de página pasan de día.
            pagina = v->nodos[i].sel;
            for (int16_t k = v->nodos[i].hijo; k >= 0; k = v->nodos[k].hermano)
                if (v->nodos[k].tipo == N0_NODO_DIA) paginas++;
        }
    }
    cabecera(l, m, p, y_cab);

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
                if (alto_cuerpo >= m->alto_rotulo + m->alto_fila) lista(l, v, m, i, y_cuerpo, alto_cuerpo);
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
                //
                // Y LAS OPCIONES TAMBIÉN: cada tarjeta mide lo que su texto. Iban en un
                // renglón con elipsis, y dos respuestas que solo se distinguen al final
                // se veían iguales. Si todo no cabe con la letra normal, con la pequeña.
                pregunta(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            }
            case N0_NODO_REJILLA: {
                const int16_t y = (int16_t)(y_cuerpo + 8);
                rejilla(l, v, m, n, y, (int16_t)(y + rejilla_alto(v, n, f_valor(m)) + 12));
                break;
            }
            case N0_NODO_CLIMA:
                clima(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_HORARIO:
                horario(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_SEMANA:
                semana(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_CALENDARIO:
                calendario(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_ESFERA:
                reloj_elegir(l, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_NOTA:
                nota(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_BATERIA:
                bateria(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_TEXTO: {
                const int16_t ancho = (int16_t)(l->ancho - 2 * m->margen_x), h = cabeza_texto(l, m, n->b, y_cuerpo, ancho);
                parrafo(l, n0_letra(N0_LETRA_DEFECTO), n->a, m->margen_x, (int16_t)(y_cuerpo + h), ancho, (int16_t)(alto_cuerpo - h), NULL);
                break;
            }
            case N0_NODO_FICHA:
                ficha_app(l, v, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_TARJETA:
                tarjeta_estudio(l, m, n, y_cuerpo, alto_cuerpo);
                break;
            case N0_NODO_ENTRADA:
                entrada(l, v, m, n, y_entrada);
                break;
            case N0_NODO_BARRA:
                barra = i;
                break;
            default:
                break;
        }
    }
    // Los avisos, AL FINAL: si además hay una lista tienen que quedar encima,
    // y el orden en que la app los declare no debería decidir si se ven.
    for (int16_t i = p->hijo; i >= 0; i = v->nodos[i].hermano) {
        const n0_nodo_t *n = &v->nodos[i];
        if (n->tipo == N0_NODO_VACIO) {
            bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->a, n->c, NULL, tiene_lista);
        } else if (n->tipo == N0_NODO_ERROR) {
            bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->b, n->c, n->a, tiene_lista);
        } else if (n->tipo == N0_NODO_OCUPADO) {
            char buf[48];
            snprintf(buf, sizeof(buf), "%d de %d", n->pagina, n->paginas);
            bloque_centrado(l, m, y_cuerpo, alto_cuerpo, n->a, n->paginas > 0 ? buf : NULL,
                            NULL, tiene_lista);
        }
    }
    barra_acciones(l, v, m, barra, y_barra, pagina, paginas, false);
    return N0_VISTA_OK;
}

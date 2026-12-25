// portada — ver portada.h para el porqué.
#include "portada.h"
#include "cielo.h"
#include "mar.h"
#include "surcos.h"
#include "patio.h"
#include "menhir.h"
#include "logo.h"

#include <string.h>

// El margen de la línea de abajo. Es más ancho que el del resto del aparato
// (16 px en el tablero) porque aquí no hay nada más con lo que alinearse: un
// renglón solo pegado a la esquina parece un error de recorte.
#define MARGEN 28

// El cuadradito de tinta que abre la línea, igual que el de los rótulos de
// sección del tablero. Aquí va en papel, porque el fondo es tinta.
#define CUADRO 10

// El logotipo, centrado en `cx` y apoyado en `base`.
static void logo_en(n0_lienzo_t *l, int16_t cx, int16_t base, int k, int forma, uint8_t v) {
    n0_logo(l, (int16_t)(cx - n0_logo_ancho(k, forma) / 2), base, k, forma, v);
}

static void en_medio(n0_lienzo_t *l, const n0_fuente_t *f, int16_t base, const char *s, uint8_t v) {
    n0_texto_pintar(l, f, (int16_t)((l->ancho - n0_texto_ancho(f, s)) / 2), base, s, v);
}

// Lo que va de encender, de mentira: no se sabe cuánto falta, y con esto se ve que no está
// apagado sin leer nada.
static void a_medias(n0_lienzo_t *l, n0_rect_t r, bool bloques, uint8_t v) {
    if (!bloques) {
        const int16_t radio = (int16_t)(r.h / 2);
        n0_rect_redondo(l, r, radio, v);
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(r.x + 1), (int16_t)(r.y + 1), (int16_t)(r.w - 2), (int16_t)(r.h - 2)}, radio, !v);
        n0_rect_redondo(l, (n0_rect_t){r.x, r.y, (int16_t)(r.w * 3 / 5), r.h}, radio, v);
        return;
    }
    n0_rect_borde(l, r, v);
    for (int16_t x = (int16_t)(r.x + 4); x < r.x + r.w * 3 / 5; x = (int16_t)(x + 12))
        n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(r.y + 4), 10, (int16_t)(r.h - 8)}, v);
}

// Este aparato, con cara: dormido si está apagado.
static void carita(n0_lienzo_t *l, int16_t x, int16_t y, bool dormido) {
    n0_rect_redondo(l, (n0_rect_t){x, y, 90, 132}, 10, N0_TINTA);
    n0_rect_redondo(l, (n0_rect_t){(int16_t)(x + 3), (int16_t)(y + 3), 84, 126}, 8, N0_PAPEL);
    n0_rect_borde(l, (n0_rect_t){(int16_t)(x + 10), (int16_t)(y + 10), 70, 92}, N0_TINTA);
    for (int16_t k = 0; k < 4; k++)
        n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 14 + k * 17), (int16_t)(y + 112), 11, 4}, N0_TINTA);
    for (int16_t k = 0; k < 2; k++) {
        const int16_t ox = (int16_t)(x + 27 + k * 30);
        if (dormido) n0_rect_lleno(l, (n0_rect_t){(int16_t)(ox - 4), (int16_t)(y + 48), 14, 3}, N0_TINTA);
        else n0_rect_lleno(l, (n0_rect_t){ox, (int16_t)(y + 36), 5, 16}, N0_TINTA);
    }
    // La boca: una raya, y sonríe si está despierto.
    n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 36), (int16_t)(y + 74), 18, 3}, N0_TINTA);
    if (!dormido)
        for (int16_t k = 0; k < 2; k++)
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(x + 31 + k * 23), (int16_t)(y + 69), 5, 5}, N0_TINTA);
}

// LA DE CADA TEMA. Ninguna lleva nada que cambie solo —ni hora ni batería—, porque se
// comparan: ver pintar_portada() del aparato. Y todas dicen el estado con letras, que en las
// blancas es lo único que las distingue de una pantalla que espera algo.
static void vestida(n0_lienzo_t *l, const char *version, const char *estado, const n0_maqueta_t *t) {
    const n0_fuente_t *fp = t->f_valor;
    const bool apagado = !strcmp(estado, "APAGADO");
    char dice[48];
    n0_frase(dice, (int)sizeof(dice), estado);
    const int16_t w = l->ancho, h = l->alto, cx = (int16_t)(w / 2);
    const int16_t pie = (int16_t)(h - MARGEN - fp->alto_linea + fp->ascenso);
    uint8_t tinta = N0_TINTA;

    switch (t->cajas) {
        case N0_CAJA_REDONDA: {  // la palabra, y nada
            logo_en(l, cx, (int16_t)(h / 2), 3, N0_LOGO_CUADRO, N0_TINTA);
            en_medio(l, t->f_cuerpo, (int16_t)(h / 2 + 60), dice, N0_TINTA);
            break;
        }
        case N0_CAJA_RAYA: {  // la primera página de un libro
            for (int16_t g = 0; g < 3; g++)
                n0_rect_borde(l, (n0_rect_t){(int16_t)(24 + g), (int16_t)(24 + g), (int16_t)(w - 48 - 2 * g), (int16_t)(h - 48 - 2 * g)}, N0_TINTA);
            n0_rect_borde(l, (n0_rect_t){32, 32, (int16_t)(w - 64), (int16_t)(h - 64)}, N0_TINTA);
            const int16_t base = 330;
            logo_en(l, cx, base, 4, N0_LOGO_DISCO, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx - 110), (int16_t)(base + 58), 90, N0_TINTA);
            n0_hlinea(l, (int16_t)(cx + 20), (int16_t)(base + 58), 90, N0_TINTA);
            for (int16_t k = -8; k <= 8; k++) {
                const int16_t a = (int16_t)(8 - (k < 0 ? -k : k));
                n0_hlinea(l, (int16_t)(cx - a), (int16_t)(base + 58 + k), (int16_t)(2 * a + 1), N0_TINTA);
            }
            en_medio(l, t->f_cuerpo, (int16_t)(base + 112), dice, N0_TINTA);
            en_medio(l, fp, (int16_t)(h - 64), version, N0_TINTA);
            return;
        }
        case N0_CAJA_VENTANA: {  // un aviso en su ventana, y las esquinas de la pantalla redondas
            n0_rect_lleno(l, (n0_rect_t){0, 0, w, h}, N0_TINTA);
            n0_rect_redondo(l, (n0_rect_t){6, 6, (int16_t)(w - 12), (int16_t)(h - 12)}, 22, N0_PAPEL);
            const n0_rect_t v = {44, 250, (int16_t)(w - 88), 236};
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(v.x + 3), (int16_t)(v.y + 3), v.w, v.h}, N0_TINTA);
            n0_rect_lleno(l, v, N0_PAPEL);
            n0_rect_borde(l, v, N0_TINTA);
            for (int16_t k = 0; k < 3; k++) n0_hlinea(l, (int16_t)(v.x + 6), (int16_t)(v.y + 9 + 8 * k), (int16_t)(v.w - 12), N0_TINTA);
            n0_hlinea(l, v.x, (int16_t)(v.y + 34), v.w, N0_TINTA);
            carita(l, (int16_t)(v.x + 28), (int16_t)(v.y + 68), apagado);
            const int16_t x = (int16_t)(v.x + 146);
            n0_logo(l, x, (int16_t)(v.y + 144), 3, N0_LOGO_CUADRO, N0_TINTA);
            n0_texto_pintar(l, t->f_cuerpo, x, (int16_t)(v.y + 184), dice, N0_TINTA);
            break;
        }
        case N0_CAJA_GRUPO: {  // el icono de una app en una pantalla apagada
            n0_rect_lleno(l, (n0_rect_t){0, 0, w, h}, N0_TINTA);
            tinta = N0_PAPEL;
            const n0_rect_t c = {(int16_t)(cx - 80), 270, 160, 160};
            n0_rect_redondo(l, c, 38, N0_PAPEL);
            n0_logo_s(l, (int16_t)(cx - 32), (int16_t)(c.y + c.h / 2 + 47), 5, N0_TINTA);  // la S, que es el icono
            if (apagado) en_medio(l, t->f_cuerpo, (int16_t)(c.y + c.h + 56), dice, N0_PAPEL);
            else {
                a_medias(l, (n0_rect_t){(int16_t)(cx - 90), (int16_t)(c.y + c.h + 48), 180, 8}, false, N0_PAPEL);
                en_medio(l, fp, (int16_t)(c.y + c.h + 92), dice, N0_PAPEL);
            }
            break;
        }
        case N0_CAJA_MAR:  // de noche: arriba la Vía Láctea y abajo algo muy grande que pasa
            n0_mar_noche(l);
            tinta = N0_PAPEL;
            logo_en(l, cx, 704, 2, N0_LOGO_DISCO, N0_PAPEL);
            en_medio(l, t->f_cuerpo, 738, dice, N0_PAPEL);
            break;
        case N0_CAJA_SURCO: {  // el disco entero, más ancho que la pantalla, y el nombre en la galleta
            n0_surcos_disco(l, cx, h / 2, 392, 158, 100, -62, N0_TINTA);
            n0_surcos_hilo(l, cx, h / 2, 151, N0_TINTA);
            logo_en(l, cx, (int16_t)(h / 2 - 20), 3, N0_LOGO_CUADRO, N0_TINTA);
            n0_surcos_llena(l, cx, h / 2 + 10, 7, N0_TINTA);
            en_medio(l, t->f_cuerpo, (int16_t)(h / 2 + 62), dice, N0_TINTA);
            en_medio(l, fp, (int16_t)(h / 2 + 92), version, N0_TINTA);
            return;
        }
        case N0_CAJA_CARTELA:  // el Patio de los Leones, de noche
            n0_patio_noche(l);
            tinta = N0_PAPEL;
            logo_en(l, cx, 719, 2, N0_LOGO_CUADRO, N0_PAPEL);
            en_medio(l, t->f_cuerpo, 746, dice, N0_PAPEL);
            break;
        case N0_CAJA_LOSA:  // la luna entre dos piedras grabadas, y el corro al fondo
            n0_menhir_noche(l);
            tinta = N0_PAPEL;
            logo_en(l, cx, 750, 2, N0_LOGO_CUADRO, N0_PAPEL);
            strncat(dice, " \xc2\xb7 ", sizeof(dice) - strlen(dice) - 1);
            strncat(dice, version, sizeof(dice) - strlen(dice) - 1);
            en_medio(l, fp, 780, dice, N0_PAPEL);
            return;
        case N0_CAJA_BISEL: {
            n0_rect_lleno(l, (n0_rect_t){0, 0, w, h}, N0_TINTA);
            tinta = N0_PAPEL;
            if (apagado) {  // la frase con la que se despedía, dicha de este
                logo_en(l, cx, (int16_t)(h / 2 - 84), 3, N0_LOGO_CUADRO, N0_PAPEL);
                en_medio(l, t->f_titulo, (int16_t)(h / 2 - 12), "El dispositivo", N0_PAPEL);
                en_medio(l, t->f_titulo, (int16_t)(h / 2 + 28), "está apagado.", N0_PAPEL);
            } else {
                logo_en(l, cx, (int16_t)(h / 2), 4, N0_LOGO_CUADRO, N0_PAPEL);
                a_medias(l, (n0_rect_t){(int16_t)(cx - 110), (int16_t)(h / 2 + 44), 220, 24}, true, N0_PAPEL);
                en_medio(l, fp, (int16_t)(h / 2 + 104), dice, N0_PAPEL);
            }
            break;
        }
        default:
            break;
    }
    en_medio(l, fp, pie, version, tinta);
}

void n0_portada(n0_lienzo_t *l, const char *version, const char *estado, const n0_maqueta_t *tema) {
    if (!l) return;
    if (!tema) tema = n0_tema(0);
    n0_limpiar(l);
    const bool cielo = tema->fondo == N0_FONDO_CIELO;
    if (!cielo && tema != n0_tema(0)) {
        vestida(l, version ? version : "", estado ? estado : "", tema);
        return;
    }
    const n0_fuente_t *pie = tema->f_valor;

    // nitr0S va en negro y Outer Wilds en claro, como una carta del cielo.
    const uint8_t luz = cielo ? N0_TINTA : N0_PAPEL;
    if (!cielo) n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);

    // El logotipo, centrado en los dos ejes.
    const int k = cielo ? 4 : 5, forma = cielo ? N0_LOGO_DISCO : N0_LOGO_MUESCA;
    const int16_t w = n0_logo_ancho(k, forma), subida = (int16_t)(19 * k), base = (int16_t)((l->alto + subida) / 2);
    if (cielo) {
        const n0_rect_t tapa[] = {{(int16_t)((l->ancho - w) / 2 - 14), (int16_t)(base - subida - 26), (int16_t)(w + 28), (int16_t)(subida + 52)},
                                  {0, (int16_t)(l->alto - 172), l->ancho, 172}};
        n0_cielo_campamento(l, 0, (int16_t)(l->alto - 56), 0, luz);
        n0_cielo_sistema(l, l->ancho / 2, base - subida / 2, 1150, 4, tapa, 2, luz);
        n0_rect_lleno(l, tapa[0], !luz);
    }
    logo_en(l, (int16_t)(l->ancho / 2), base, k, forma, luz);

    // La línea de abajo: cuadradito, versión, punto medio, estado.
    int16_t base_pie = (int16_t)(l->alto - MARGEN - pie->alto_linea + pie->ascenso);
    int16_t x = MARGEN;
    n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(base_pie - CUADRO), CUADRO, CUADRO}, luz);
    x = (int16_t)(x + CUADRO + 8);
    if (version && version[0]) {
        x = (int16_t)(x + n0_texto_pintar(l, pie, x, base_pie, version, luz));
        if (estado && estado[0])
            x = (int16_t)(x + n0_texto_pintar(l, pie, x, base_pie, " \xc2\xb7 ", luz));
    }
    if (estado && estado[0]) {
        // Recortado al ancho que queda: una versión larga no puede empujar el
        // estado fuera de la pantalla sin que se note.
        n0_texto_pintar_ancho(l, pie, x, base_pie, estado,
                              (int16_t)(l->ancho - MARGEN - x), luz);
    }
}

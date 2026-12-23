// portada — ver portada.h para el porqué.
#include "portada.h"
#include "cielo.h"

#include <string.h>

// El margen de la línea de abajo. Es más ancho que el del resto del aparato
// (16 px en el tablero) porque aquí no hay nada más con lo que alinearse: un
// renglón solo pegado a la esquina parece un error de recorte.
#define MARGEN 28

// El cuadradito de tinta que abre la línea, igual que el de los rótulos de
// sección del tablero. Aquí va en papel, porque el fondo es tinta.
#define CUADRO 10

void n0_portada(n0_lienzo_t *l, const n0_fuente_t *marca, const n0_fuente_t *pie,
                const char *version, const char *estado, const n0_maqueta_t *tema) {
    if (!l || !marca || !pie) return;

    // Todo el lienzo en tinta. n0_limpiar deja papel, así que se rellena
    // entero y a partir de aquí se pinta con N0_PAPEL, al revés que siempre.
    n0_limpiar(l);
    n0_rect_lleno(l, (n0_rect_t){0, 0, l->ancho, l->alto}, N0_TINTA);

    // El logotipo, centrado en los dos ejes.
    //
    // En vertical se centra por la SUBIDA REAL de la palabra, no por el alto
    // de línea: el alto de línea reserva sitio para trazos descendentes que
    // «nitr0S» no tiene, y centrar por él deja la palabra visiblemente alta.
    const char *MARCA = "nitr0S";
    int16_t w = n0_texto_ancho(marca, MARCA);
    int16_t subida = n0_texto_subida(marca, MARCA);
    int16_t base = (int16_t)((l->alto + subida) / 2);
    if (tema && tema->fondo == N0_FONDO_CIELO) {
        const n0_rect_t tapa[] = {{(int16_t)((l->ancho - w) / 2 - 14), (int16_t)(base - subida - 16), (int16_t)(w + 28), (int16_t)(subida + 32)},
                                  {0, (int16_t)(l->alto - 172), l->ancho, 172}};
        n0_cielo_campamento(l, 0, (int16_t)(l->alto - 56), 0, N0_PAPEL);
        n0_cielo_sistema(l, l->ancho / 2, base - subida / 2, 1150, 4, tapa, 2, N0_PAPEL);
        n0_rect_lleno(l, tapa[0], N0_TINTA);
    }
    n0_texto_pintar(l, marca, (int16_t)((l->ancho - w) / 2), base, MARCA, N0_PAPEL);
    if (tema && tema->cabeza == N0_CABEZA_BARRA && estado && strcmp(estado, "APAGADO")) {
        const n0_rect_t b = {(int16_t)(l->ancho / 2 - 92), (int16_t)(base + 40), 184, 22};
        n0_rect_borde(l, b, N0_PAPEL);
        for (int16_t k = 0; k < 9; k++)
            n0_rect_lleno(l, (n0_rect_t){(int16_t)(b.x + 4 + k * 12), (int16_t)(b.y + 4), 10, 14}, N0_PAPEL);
    }

    // La línea de abajo: cuadradito, versión, punto medio, estado.
    int16_t base_pie = (int16_t)(l->alto - MARGEN - pie->alto_linea + pie->ascenso);
    int16_t x = MARGEN;
    n0_rect_lleno(l, (n0_rect_t){x, (int16_t)(base_pie - CUADRO), CUADRO, CUADRO}, N0_PAPEL);
    x = (int16_t)(x + CUADRO + 8);
    if (version && version[0]) {
        x = (int16_t)(x + n0_texto_pintar(l, pie, x, base_pie, version, N0_PAPEL));
        if (estado && estado[0])
            x = (int16_t)(x + n0_texto_pintar(l, pie, x, base_pie, " \xc2\xb7 ", N0_PAPEL));
    }
    if (estado && estado[0]) {
        // Recortado al ancho que queda: una versión larga no puede empujar el
        // estado fuera de la pantalla sin que se note.
        n0_texto_pintar_ancho(l, pie, x, base_pie, estado,
                              (int16_t)(l->ancho - MARGEN - x), N0_PAPEL);
    }
}

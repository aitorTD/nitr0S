// consolapantalla — el lienzo en bloques, para verlo por el puerto serie.
#include "consolapantalla.h"

#include <stdio.h>

// Cuatro niveles y no dos. Con uno solo —tinta sí o no— un titular y un cuerpo
// de texto salen igual de negros, y distinguirlos es justo para lo que sirve
// esto: saber si la maqueta está bien antes de que haya panel.
//
// Los cortes están sobre 128 píxeles por bloque (8×16):
//   vacío  0          ' '
//   claro  1..11      '.'   texto pequeño, filas de lista
//   medio  12..39     '+'   cuerpo
//   denso  40..128    '#'   titulares, barras, marcas
static char nivel(int tinta) {
    if (tinta == 0) return ' ';
    if (tinta < 12) return '.';
    if (tinta < 40) return '+';
    return '#';
}

static void borde(int columnas) {
    putchar('+');
    for (int i = 0; i < columnas; i++) putchar('-');
    putchar('+');
    putchar('\n');
}

void consola_pantalla(const uint8_t *bits, int ancho, int alto) {
    if (!bits || ancho <= 0 || alto <= 0) return;
    const int bytes_fila = (ancho + 7) / 8;
    const int columnas = ancho / CONSOLA_BLOQUE_X;

    borde(columnas);
    for (int by = 0; by + CONSOLA_BLOQUE_Y <= alto; by += CONSOLA_BLOQUE_Y) {
        putchar('|');
        for (int bx = 0; bx + CONSOLA_BLOQUE_X <= ancho; bx += CONSOLA_BLOQUE_X) {
            int tinta = 0;
            for (int y = by; y < by + CONSOLA_BLOQUE_Y; y++) {
                const uint8_t *fila = bits + (size_t)y * (size_t)bytes_fila;
                for (int x = bx; x < bx + CONSOLA_BLOQUE_X; x++) {
                    if (fila[x >> 3] & (uint8_t)(0x80 >> (x & 7))) tinta++;
                }
            }
            putchar(nivel(tinta));
        }
        putchar('|');
        putchar('\n');
    }
    borde(columnas);
}

// --- La pantalla exacta, en base64 -------------------------------------------

static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// Se codifica AL VUELO, de tres en tres bytes, sin montar el fichero entero en
// memoria. Un PBM de 480×800 son 48 KB de bits más la cabecera, y 64 KB de
// base64: reservar eso para imprimirlo sería más memoria que todo el lienzo.
static void soltar(const uint8_t *b, int n, int *columna) {
    uint32_t v = (uint32_t)b[0] << 16;
    if (n > 1) v |= (uint32_t)b[1] << 8;
    if (n > 2) v |= b[2];
    char s[4];
    s[0] = B64[(v >> 18) & 63];
    s[1] = B64[(v >> 12) & 63];
    s[2] = n > 1 ? B64[(v >> 6) & 63] : '=';
    s[3] = n > 2 ? B64[v & 63] : '=';
    for (int i = 0; i < 4; i++) {
        putchar(s[i]);
        if (++(*columna) == 76) {
            putchar('\n');
            *columna = 0;
        }
    }
}

void consola_pantalla_base64(const uint8_t *bits, int ancho, int alto) {
    if (!bits || ancho <= 0 || alto <= 0) return;
    const int bytes_fila = (ancho + 7) / 8;

    // P4 es el PBM binario, un bit por píxel y 1 = negro, que es exactamente
    // lo que ya tiene el lienzo: no hay conversión, solo la cabecera delante.
    char cabecera[32];
    int n_cab = snprintf(cabecera, sizeof(cabecera), "P4\n%d %d\n", ancho, alto);
    if (n_cab <= 0) return;

    printf("\n%s %dx%d\n", CONSOLA_MARCA_INICIO, ancho, alto);

    uint8_t tres[3];
    int k = 0, columna = 0;
    for (int i = 0; i < n_cab; i++) {
        tres[k++] = (uint8_t)cabecera[i];
        if (k == 3) { soltar(tres, 3, &columna); k = 0; }
    }
    for (int y = 0; y < alto; y++) {
        const uint8_t *fila = bits + (size_t)y * (size_t)bytes_fila;
        for (int x = 0; x < bytes_fila; x++) {
            tres[k++] = fila[x];
            if (k == 3) { soltar(tres, 3, &columna); k = 0; }
        }
    }
    if (k > 0) soltar(tres, k, &columna);
    if (columna != 0) putchar('\n');

    printf("%s\n", CONSOLA_MARCA_FIN);
}

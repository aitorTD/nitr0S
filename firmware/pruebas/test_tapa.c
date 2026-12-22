// Las portadas: JPEG normal, progresivo, con submuestreo y con reinicios, y PNG.
//
// Los ficheros de pruebas/datos/tapas son todos LA MISMA imagen guardada de
// maneras distintas (los hace pruebas/datos/tapas/hacer.py), así que la prueba es
// que salgan iguales, y no contra una salida guardada que nadie ha mirado.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../esp32/nitr0s/main/tapa.h"

static int comprobadas, fallos;
#define COMPRUEBA(c, ...) \
    do { comprobadas++; if (!(c)) { fallos++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

static uint8_t *leer(const char *nom, size_t *n) {
    char r[160];
    snprintf(r, sizeof(r), "pruebas/datos/tapas/%s", nom);
    FILE *f = fopen(r, "rb");
    if (!f) { *n = 0; return NULL; }
    fseek(f, 0, SEEK_END);
    *n = (size_t)ftell(f);
    rewind(f);
    uint8_t *p = malloc(*n);
    if (fread(p, 1, *n, f) != *n) *n = 0;
    fclose(f);
    return p;
}

#define W 128
#define H 176
#define B (W / 8 * H)

// Tinta por celdas de 16×16: dos tramados de la misma imagen no coinciden punto a
// punto, pero sí en cuánta tinta hay en cada sitio.
static int diferencia(const uint8_t *a, const uint8_t *b) {
    int peor = 0;
    for (int cy = 0; cy < H / 16; cy++)
        for (int cx = 0; cx < W / 16; cx++) {
            int s = 0;
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 2; x++) {
                    int k = (cy * 16 + y) * (W / 8) + cx * 2 + x;
                    s += __builtin_popcount(a[k]) - __builtin_popcount(b[k]);
                }
            if (abs(s) > peor) peor = abs(s);
        }
    return peor;
}

int main(int argc, char **argv) {
    static uint8_t patron[B], otra[B];
    size_t n;
    uint8_t *p = leer("grande.png", &n);
    COMPRUEBA(p && tapa_de_imagen(p, n, patron, W, H), "el PNG no se abre");
    free(p);

    static const char *const IGUALES[] = {"normal.jpg",  "progresivo.jpg", "sin-submuestreo.jpg",
                                          "reinicios.jpg", "gris.jpg", "pequeno.jpg",
                                          "pequeno-progresivo.jpg"};
    for (unsigned i = 0; i < sizeof(IGUALES) / sizeof(IGUALES[0]); i++) {
        p = leer(IGUALES[i], &n);
        COMPRUEBA(p && tapa_de_imagen(p, n, otra, W, H), "%s no se abre", IGUALES[i]);
        int dif = diferencia(patron, otra);
        COMPRUEBA(dif <= 40, "%s se aparta %d puntos de 256 en una celda", IGUALES[i], dif);
        free(p);
    }

    // Lo que no es una imagen, y las imágenes cortadas por cualquier sitio, no
    // tumban nada. Una tarjeta estropeada es un caso real.
    for (unsigned i = 0; i < 3; i++) {
        p = leer(IGUALES[i], &n);
        for (size_t k = 0; p && k < n; k += n / 60 + 1) {
            uint8_t *q = malloc(k + 1);
            memcpy(q, p, k);
            (void)tapa_de_imagen(q, k, otra, W, H);
            free(q);
            comprobadas++;
        }
        unsigned s = 7;
        for (int v = 0; p && v < 60; v++) {
            uint8_t *q = malloc(n);
            memcpy(q, p, n);
            for (int k = 0; k < 20; k++) {
                s = s * 1103515245u + 12345u;
                q[(s >> 8) % n] = (uint8_t)(s >> 3);
            }
            (void)tapa_de_imagen(q, n, otra, W, H);
            free(q);
            comprobadas++;
        }
        free(p);
    }
    COMPRUEBA(!tapa_de_imagen((const uint8_t *)"esto no es una imagen", 21, otra, W, H),
              "se ha tragado un texto como imagen");

    if (argc > 1) {  // para mirarla
        FILE *f = fopen(argv[1], "wb");
        fprintf(f, "P4\n%d %d\n", W, H);
        fwrite(patron, 1, B, f);
        fclose(f);
    }
    printf("%d comprobaciones, %d fallos\n", comprobadas, fallos);
    return fallos != 0;
}

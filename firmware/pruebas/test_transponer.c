// La transposición del lienzo al cristal, comprobada en el ordenador contra su definición: la
// versión que va píxel a píxel.
#include <stdio.h>
#include <string.h>

#include "../esp32/nitr0s/main/panel_transponer.h"

static int hechas, fallos;
#define COMPRUEBA(cond, ...)                               \
    do {                                                   \
        hechas++;                                          \
        if (!(cond)) {                                     \
            fallos++;                                      \
            printf("  FALLO %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                           \
            printf("\n");                                  \
        }                                                  \
    } while (0)

// Un generador de números repetible: la prueba tiene que fallar siempre igual.
static uint32_t semilla = 0x1234567u;
static uint32_t siguiente(void) {
    semilla = semilla * 1664525u + 1013904223u;
    return semilla >> 8;
}

static uint8_t bits[PANEL_BYTES], bueno[PANEL_PLANO_BYTES], plano[PANEL_PLANO_BYTES], antes[PANEL_PLANO_BYTES];

// Lo que no es igual entre dos planos, mirado byte a byte.
static bool caja_lenta(const uint8_t *a, const uint8_t *b, panel_caja_t *c) {
    int p0 = PANEL_PUERTAS_VIS, p1 = 0, f0 = PANEL_FUENTES, f1 = 0;
    for (int p = 0; p < PANEL_PUERTAS_VIS; p++)
        for (int i = 0; i < PANEL_FILA_BYTES; i++) {
            if (a[p * PANEL_FILA_BYTES + i] == b[p * PANEL_FILA_BYTES + i]) continue;
            if (p / 8 * 8 < p0) p0 = p / 8 * 8;
            if (p / 8 * 8 + 8 > p1) p1 = p / 8 * 8 + 8;
            if (i * 8 < f0) f0 = i * 8;
            if (i * 8 + 8 > f1) f1 = i * 8 + 8;
        }
    *c = (panel_caja_t){(int16_t)p0, (int16_t)p1, (int16_t)f0, (int16_t)f1};
    return p1 > p0;
}

static void pasar(const char *que, int c0, int c1) {
    panel_caja_t c, espera;
    memcpy(antes, plano, sizeof(antes));
    const bool cambia = panel_transponer(bits, plano, c0, c1, &c);
    const bool debia = caja_lenta(antes, plano, &espera);
    COMPRUEBA(cambia == debia, "%s: dice que %s", que, cambia ? "cambia" : "no cambia");
    if (cambia && debia)
        COMPRUEBA(!memcmp(&c, &espera, sizeof(c)), "%s: la caja es %d..%d x %d..%d y era %d..%d x %d..%d", que, c.p0, c.p1,
                  c.f0, c.f1, espera.p0, espera.p1, espera.f0, espera.f1);
}
static void entero(const char *que) {
    pasar(que, 0, PANEL_BYTES_POR_FILA);
    panel_transponer_lento(bits, bueno);
    COMPRUEBA(!memcmp(plano, bueno, sizeof(plano)), "%s: no es lo mismo que píxel a píxel", que);
}

int main(void) {
    printf("prueba de la transposición del panel\n");
    memset(plano, 0x5A, sizeof(plano));
    entero("en blanco");
    int mal = 0;
    for (size_t i = 0; i < sizeof(plano); i++) mal += plano[i] != 0xFF;
    COMPRUEBA(mal == 0, "el papel tiene que ser 0xFF");
    entero("en blanco otra vez");

    memset(bits, 0xFF, sizeof(bits));
    entero("todo tinta");
    memset(bits, 0, sizeof(bits));
    // Una esquina: distingue girado de en espejo.
    for (int y = 0; y < 40; y++) memset(bits + y * PANEL_BYTES_POR_FILA, 0xFF, 3);
    entero("una esquina");
    COMPRUEBA(plano[(PANEL_PUERTAS_VIS - 1) * PANEL_FILA_BYTES] == 0 && plano[0] == 0xFF,
              "arriba a la izquierda es la última puerta y la primera fuente");
    bits[13 * PANEL_BYTES_POR_FILA + 5] ^= 0x04;
    entero("un solo píxel");

    for (int k = 0; k < 40; k++) {
        for (size_t i = 0; i < sizeof(bits); i++) bits[i] = (uint8_t)siguiente();
        entero("ruido");
        // Un rectángulo cualquiera, que es una pulsación.
        const int x = (int)(siguiente() % 50), y = (int)(siguiente() % 700);
        for (int j = 0; j < 90; j++) memset(bits + (y + j) * PANEL_BYTES_POR_FILA + x, k & 1 ? 0xFF : 0, 9);
        entero("un trozo");
        // Solo unas columnas: lo de fuera no se toca aunque el lienzo sea otro.
        for (size_t i = 0; i < sizeof(bits); i++) bits[i] = (uint8_t)siguiente();
        const int c0 = (int)(siguiente() % 30), c1 = c0 + 1 + (int)(siguiente() % 30);
        pasar("unas columnas", c0, c1);
        panel_transponer_lento(bits, bueno);
        const size_t p0 = (size_t)(PANEL_PUERTAS_VIS - c1 * 8) * PANEL_FILA_BYTES;
        const size_t p1 = (size_t)(PANEL_PUERTAS_VIS - c0 * 8) * PANEL_FILA_BYTES;
        COMPRUEBA(!memcmp(plano + p0, bueno + p0, p1 - p0), "las columnas pedidas no han pasado");
        COMPRUEBA(!memcmp(plano, antes, p0) && !memcmp(plano + p1, antes + p1, sizeof(plano) - p1),
                  "se han tocado columnas que no tocaban");
    }
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}

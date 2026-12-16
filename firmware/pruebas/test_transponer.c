// La transposición del lienzo al cristal, comprobada en el ordenador.
//
// La versión rápida existe para quitarle unos 100 ms a cada refresco, y una
// optimización que no se comprueba es una apuesta. Aquí se comprueba contra la
// versión obvia, que es la definición: píxel a píxel, sin trucos.
//
// Se prueban las CUATRO orientaciones, no solo la del aparato. Las otras tres
// no se usan hoy, pero el día que haya que girar la imagen el cambio es una
// macro, y si solo estuviera probada una ese cambio sería a ciegas.
#include <stdio.h>
#include <stdlib.h>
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

typedef struct {
    uint8_t *filas;
    int n;
} recogida_t;

static bool recoger(void *ctx, const uint8_t *fila) {
    recogida_t *r = ctx;
    memcpy(r->filas + (size_t)r->n * PANEL_FILA_BYTES, fila, PANEL_FILA_BYTES);
    r->n++;
    return true;
}

// Un generador de números repetible: la prueba tiene que fallar siempre igual.
static uint32_t semilla = 0x1234567u;
static uint32_t siguiente(void) {
    semilla = semilla * 1664525u + 1013904223u;
    return semilla >> 8;
}

static void llenar(uint8_t *bits, int modo) {
    memset(bits, 0, PANEL_BYTES);
    switch (modo) {
        case 0:  // todo blanco
            break;
        case 1:  // todo tinta
            memset(bits, 0xFF, PANEL_BYTES);
            break;
        case 2:  // una esquina: distingue girado de en espejo
            for (int y = 0; y < 40; y++)
                for (int x = 0; x < 24; x++)
                    bits[y * PANEL_BYTES_POR_FILA + (x >> 3)] |= (uint8_t)(0x80u >> (x & 7));
            break;
        case 3:  // un solo píxel, el peor caso para equivocarse de bit
            bits[13 * PANEL_BYTES_POR_FILA + 5] = 0x04;
            break;
        default:  // ruido
            for (int i = 0; i < PANEL_BYTES; i++) bits[i] = (uint8_t)siguiente();
            break;
    }
}

int main(void) {
    printf("prueba de la transposición del panel\n");
    static uint8_t bits[PANEL_BYTES];
    uint8_t *a = malloc((size_t)PANEL_PUERTAS_DIR * PANEL_FILA_BYTES);
    uint8_t *b = malloc((size_t)PANEL_PUERTAS_DIR * PANEL_FILA_BYTES);
    if (!a || !b) return 1;

    for (int modo = 0; modo < 8; modo++) {
        llenar(bits, modo);
        for (int ef = 0; ef < 2; ef++) {
            for (int ep = 0; ep < 2; ep++) {
                for (int inv = 0; inv < 2; inv++) {
                    recogida_t ra = {a, 0}, rb = {b, 0};
                    panel_transponer_lento_con(bits, inv, ef, ep, recoger, &ra);
                    panel_transponer_con(bits, inv, ef, ep, recoger, &rb);
                    COMPRUEBA(ra.n == PANEL_PUERTAS_DIR && rb.n == PANEL_PUERTAS_DIR,
                              "modo %d: %d filas lentas y %d rápidas, se esperaban %d",
                              modo, ra.n, rb.n, PANEL_PUERTAS_DIR);
                    int fila_mala = -1;
                    for (int g = 0; g < PANEL_PUERTAS_DIR && fila_mala < 0; g++)
                        if (memcmp(a + (size_t)g * PANEL_FILA_BYTES,
                                   b + (size_t)g * PANEL_FILA_BYTES, PANEL_FILA_BYTES))
                            fila_mala = g;
                    COMPRUEBA(fila_mala < 0,
                              "modo %d espejos %d%d invertir %d: la puerta %d no coincide",
                              modo, ef, ep, inv, fila_mala);
                }
            }
        }
    }

    // Y que el contenido es el que se espera, no solo que las dos versiones se
    // equivocan igual: con el lienzo entero a tinta el panel tiene que recibir
    // 0x00 en lo visible y 0xFF en las puertas que no existen.
    llenar(bits, 1);
    recogida_t r = {a, 0};
    panel_transponer_con(bits, false, 0, 1, recoger, &r);
    int visibles_negras = 1, padding_blanco = 1;
    for (int g = 0; g < PANEL_PUERTAS_DIR; g++) {
        int dentro = g >= PANEL_PUERTA_PRIMERA && g < PANEL_PUERTA_PRIMERA + PANEL_PUERTAS_VIS;
        for (int i = 0; i < PANEL_FILA_BYTES; i++) {
            uint8_t v = a[(size_t)g * PANEL_FILA_BYTES + i];
            if (dentro && v != 0x00) visibles_negras = 0;
            if (!dentro && v != 0xFF) padding_blanco = 0;
        }
    }
    COMPRUEBA(visibles_negras, "con el lienzo a tinta las puertas visibles no salen a 0x00");
    COMPRUEBA(padding_blanco, "las puertas que no se ven no salen en blanco");

    free(a);
    free(b);
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}

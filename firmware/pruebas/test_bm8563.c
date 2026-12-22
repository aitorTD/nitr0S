// El chip de reloj, sin chip: que la ida y la vuelta den la misma hora y que lo
// que no es una hora buena no se dé por buena.
#include <stdio.h>
#include <string.h>

#include "../esp32/nitr0s/main/bm8563.h"

static int hechas, fallos;
#define COMPRUEBA(c, ...)                                             \
    do {                                                              \
        hechas++;                                                     \
        if (!(c)) { fallos++; printf("FALLO: " __VA_ARGS__); puts(""); } \
    } while (0)

int main(void) {
    uint8_t r[BM8563_N];
    int64_t t;
    // Un paso primo: recorre todas las horas y todos los días, bisiestos y
    // cambios de año incluidos.
    for (int64_t s = 946684800; s < 4102444800; s += 864007) {
        COMPRUEBA(bm8563_codificar(s, r), "no codifica %lld", (long long)s);
        COMPRUEBA(bm8563_descifrar(r, &t) == BM8563_BIEN && t == s, "%lld vuelve %lld",
                  (long long)s, (long long)t);
    }
    // Una fecha conocida, byte a byte: martes 22-12-2026 16:05:09 UTC.
    COMPRUEBA(bm8563_codificar(1797955509, r), "no codifica la conocida");
    static const uint8_t ESPERO[7] = {0x09, 0x05, 0x16, 0x22, 0x02, 0x12, 0x26};
    COMPRUEBA(memcmp(r, ESPERO, 7) == 0, "bytes %02x %02x %02x %02x %02x %02x %02x", r[0], r[1],
              r[2], r[3], r[4], r[5], r[6]);
    uint8_t m[BM8563_N];
    memcpy(m, r, sizeof(m));
    m[0] |= 0x80;
    COMPRUEBA(bm8563_descifrar(m, &t) == BM8563_SIN_CORRIENTE && t == 0, "VL no se respeta");
    memcpy(m, r, sizeof(m));
    memset(&m[7], 0x80, 4);
    COMPRUEBA(bm8563_descifrar(m, &t) == BM8563_SIN_FIRMA && t == 1797955509,
              "una hora ajena se da por nuestra");
    memcpy(m, r, sizeof(m));
    m[5] = 0x13;
    COMPRUEBA(bm8563_descifrar(m, &t) == BM8563_ILEGIBLE, "acepta el mes 13");
    // Los bits que el chip no guarda pueden leerse como sea.
    memcpy(m, r, sizeof(m));
    m[8] ^= 0x40; m[9] ^= 0x40; m[10] ^= 0x78; m[2] |= 0xC0; m[3] |= 0xC0;
    COMPRUEBA(bm8563_descifrar(m, &t) == BM8563_BIEN && t == 1797955509,
              "le afectan los bits sin uso");
    COMPRUEBA(!bm8563_codificar(0, r) && !bm8563_codificar(4102444800, r), "acepta fuera de siglo");
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos ? 1 : 0;
}

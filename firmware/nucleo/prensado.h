// prensado — lo que pesa mucho y no cambia (las letras, los dibujos, el diccionario) va comprimido
// en la flash y se abre en la PSRAM la primera vez que hace falta.
//
// Es deflate, el de siempre: lo escribe herramientas/prensa.py y lo abre n0_inflar. Los mapas de
// bits van por columnas de bytes y no por renglones, que en una letra se parecen más entre sí.
#ifndef NITR0S_PRENSADO_H
#define NITR0S_PRENSADO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// De dónde sale la memoria. En el aparato, de la PSRAM; si no se dice, o si no hay, de malloc.
void n0_prensado_memoria(void *(*pedir)(size_t));
void *n0_prensado_pedir(size_t n);

// Abre `n` octetos en `a`. Falso si está roto o si no salen `m` justos.
bool n0_inflar(const uint8_t *de, size_t n, uint8_t *a, size_t m);

// Abre `n` octetos en un sitio que vale hasta la siguiente vez. NULL si no se puede.
#define N0_PRENSADO_MAX 20480
const uint8_t *n0_prensado_abrir(const uint8_t *de, size_t n, size_t m);

// Un mapa de w x h, de columnas a renglones. Devuelve lo que ocupa.
size_t n0_prensado_mapa(uint8_t *a, const uint8_t *de, int w, int h);

// Un dibujo de un bit por punto. Se abre la primera vez y se queda abierto.
typedef struct {
    int16_t w, h;
    uint16_t n;
    const uint8_t *datos;
    const uint8_t **abierta;
} n0_estampa_t;
// Sus filas, una cada (w+7)/8 octetos. NULL si no hay memoria, que n0_sello se salta.
const uint8_t *n0_estampa_bits(const n0_estampa_t *e);

#endif

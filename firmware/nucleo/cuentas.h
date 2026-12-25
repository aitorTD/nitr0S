// cuentas — las que hacen falta para dibujar, en enteros: el núcleo no enlaza con libm.
#ifndef NITR0S_CUENTAS_H
#define NITR0S_CUENTAS_H

#include <stdint.h>

static inline int32_t n0_abs(int32_t x) { return x < 0 ? -x : x; }

// Seno por mil, con el ángulo en décimas de grado y dando las vueltas que haga falta. Por la
// aproximación de Bhaskara, que se va menos de dos milésimas. La fina redondea una vez menos, y no
// da siempre lo mismo: los dibujos hechos con una no se pasan a la otra.
int32_t n0_seno(int32_t g);
int32_t n0_seno_fino(int32_t g);

// El azar de los dibujos: el mismo número da siempre lo mismo, que un fondo no puede bailar.
static inline uint32_t n0_dado(uint32_t x) {
    x = (x ^ (x >> 15)) * 2246822519u;
    x = (x ^ (x >> 13)) * 3266489917u;
    return x ^ (x >> 16);
}

// La raíz cuadrada, sin decimales.
int32_t n0_raiz(int32_t n);

#endif

#include "cuentas.h"

#include <stdbool.h>

int32_t n0_seno(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const bool menos = g >= 1800;
    if (menos) g -= 1800;
    const int32_t q = g * (1800 - g) / 100, s = 4000 * q / (40500 - q);
    return menos ? -s : s;
}

int32_t n0_seno_fino(int32_t g) {
    g %= 3600;
    if (g < 0) g += 3600;
    const int32_t s = g <= 1800 ? g : g - 1800;
    const int64_t p = (int64_t)s * (1800 - s);
    const int32_t v = (int32_t)(4000 * p / (4050000 - p));
    return g <= 1800 ? v : -v;
}

int32_t n0_raiz(int32_t n) {
    int32_t r = 0;
    for (int32_t b = 1 << 14; b; b >>= 1)
        if ((r + b) * (r + b) <= n) r += b;
    return r;
}

// octetos — números en bytes, con el menor delante: el registro de operaciones, el sobre de
// la sincronización y los ZIP de los libros.
#ifndef NITR0S_OCTETOS_H
#define NITR0S_OCTETOS_H

#include <stdint.h>

static inline void n0_p16(uint8_t *b, uint16_t v) {
    for (int i = 0; i < 2; i++) b[i] = (uint8_t)(v >> (8 * i));
}
static inline void n0_p32(uint8_t *b, uint32_t v) {
    for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> (8 * i));
}
static inline void n0_p64(uint8_t *b, uint64_t v) {
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (8 * i));
}
static inline uint16_t n0_g16(const uint8_t *b) { return (uint16_t)(b[0] | b[1] << 8); }
static inline uint32_t n0_g32(const uint8_t *b) { return n0_g16(b) | (uint32_t)n0_g16(b + 2) << 16; }
static inline uint64_t n0_g64(const uint8_t *b) { return n0_g32(b) | (uint64_t)n0_g32(b + 4) << 32; }

#endif

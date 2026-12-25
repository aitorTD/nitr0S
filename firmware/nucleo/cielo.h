// cielo — el paisaje del tema Outer Wilds: un sistema solar de juguete, una noche de
// acampada y estrellas. Dibujado aquí con círculos y rayas; del juego no hay ni un píxel.
//
// Todo se pinta con `luz` sobre su contrario, porque unas pantallas se invierten al final
// (las del tema) y otras ya van en negro (la portada, el Pomodoro).
#ifndef NITR0S_CIELO_H
#define NITR0S_CIELO_H
#include "gfx.h"

enum {
    N0_ASTRO_SOL = 0,
    N0_ASTRO_GEMELOS,  // dos mundos pequeños y la arena que se pasan
    N0_ASTRO_LUMBRE,   // el de los pinos y los cráteres
    N0_ASTRO_HUECO,    // una cáscara rota alrededor de un agujero negro
    N0_ASTRO_GIGANTE,  // el de los ciclones
    N0_ASTRO_ZARZA,    // el de las espinas
    N0_ASTRO_COMETA,
    N0_ASTRO_LUNA,
};

// Cuántos minutos dura una colocación de los planetas. Veintidós, claro.
#define N0_CIELO_BUCLE 22

void n0_cielo_estrellas(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla, uint8_t luz);
void n0_cielo_astro(n0_lienzo_t *l, int astro, int32_t cx, int32_t cy, int32_t r, uint8_t luz);
// El sol en (cx, cy), las órbitas con `abre` por mil de su tamaño y cada planeta donde le
// toca en esa `vuelta`. Si le toca detrás de algo de `tapado`, sigue hasta que se le vea; si
// no cabe en ningún sitio, no sale.
void n0_cielo_sistema(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t abre, uint32_t vuelta,
                      const n0_rect_t *tapado, int n_tapado, uint8_t luz);
// El mismo, en cien puntos: para donde no cabe el grande.
void n0_cielo_miniatura(n0_lienzo_t *l, int32_t cx, int32_t cy, uint32_t vuelta, uint8_t luz);
// Una hoguera entre pinos, con el suelo en `y1` y las estrellas hasta `y0`. La luna cambia
// de sitio con la semilla: en cada pantalla está en uno.
// El claro del bosque, sin fuego; con el fuego grande de `alto` puntos, que se apoya en `y`; y los dos
// en pequeño.
void n0_cielo_claro(n0_lienzo_t *l, int16_t y0, int16_t y1, uint32_t semilla, uint8_t luz);
void n0_cielo_hoguera(n0_lienzo_t *l, int32_t x, int32_t y, int32_t alto, uint8_t luz);
void n0_cielo_campamento(n0_lienzo_t *l, int16_t y0, int16_t y1, uint32_t semilla, uint8_t luz);
// Un trazo que se enrolla, para abrir los rótulos.
void n0_cielo_espiral(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t luz);
#endif

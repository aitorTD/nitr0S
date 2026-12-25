// ventana — qué franja de la pantalla ha cambiado desde lo último que se pintó.
//
// EN ESTE PANEL EL COSTE DE UN REFRESCO VA CON EL ANCHO DE LA VENTANA, no con su alto: el
// cristal va montado girado, el barrido recorre PUERTAS y una puerta es una COLUMNA del lienzo.
// Una franja horizontal fina cuesta casi lo mismo que la pantalla entera; una vertical, casi
// nada. De ahí esto: antes de mandar el lienzo se mira qué columnas han cambiado, y si caben en
// una franja estrecha se manda solo esa. Se compara el resultado y no se pregunta a nadie, así
// que cualquier pantalla que cambie poco a lo ancho se abarata sola.
//
// No se guarda el lienzo anterior, que son 48 KB: una firma por columna de bytes, 240 en total.
// Caben en la memoria RTC, y por eso al despertar se sabe si lo que se va a enseñar ya está en
// el cristal, que no se borra: entonces no se toca.
#ifndef NITR0S_VENTANA_H
#define NITR0S_VENTANA_H

#include <stdbool.h>
#include <stdint.h>

#include "panel.h"

#define N0_VENTANA_COLS (N0_PANEL_ANCHO / 8)

// Hasta dónde se estira una ventana antes de barrer entero. Una ventana nunca es más cara que
// el barrido; el tope es el ancho a partir del cual lo que se ahorra no merece el fantasma de
// más que deja la forma de onda rápida. 256 es lo que cambia al moverse de lado una casilla en
// el inicio: dos de sus cuatro columnas.
#define N0_VENTANA_MAX 256

// A cero no vale: no se sabe qué hay en el cristal.
typedef struct {
    uint32_t vale;
    uint32_t col[N0_VENTANA_COLS];
} n0_firmas_t;

typedef enum { N0_CAMBIO_NADA, N0_CAMBIO_ESTRECHO, N0_CAMBIO_ANCHO } n0_cambio_t;

// Compara `bits` con lo último y se queda con lo nuevo. `x` y `w`, en píxeles, son la franja
// que envuelve lo que ha cambiado; sin nada con qué comparar, la pantalla entera.
n0_cambio_t n0_ventana(n0_firmas_t *f, const uint8_t *bits, int16_t *x, int16_t *w);

// Lo que hay en el cristal es `bits`. ¿Es `bits` lo que hay? No se sabe lo que hay.
void n0_firmas_poner(n0_firmas_t *f, const uint8_t *bits);
bool n0_firmas_iguales(const n0_firmas_t *f, const uint8_t *bits);
void n0_firmas_olvidar(n0_firmas_t *f);

#endif

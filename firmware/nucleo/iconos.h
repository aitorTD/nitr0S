// iconos — los dibujos de la rejilla de aplicaciones.
//
// La maqueta los define como trazos de línea sobre una caja de 24x24, y eso
// es lo que hay aquí, al doble de resolución: una tabla de segmentos y arcos
// en coordenadas de 0 a 48 que se escalan a la caja que pida quien pinta. No
// son mapas de bits porque a 1 bit y a un solo tamaño un mapa de bits se ve
// bien y a cualquier otro tamaño se ve mal, y la rejilla cambia de tamaño con
// la maqueta.
//
// Todos los trazos miden 2 píxeles, en cualquier dirección. Eso es una
// propiedad, no un detalle: mientras el grosor dependió de la dirección del
// trazo los dibujos se veían de peor calidad que los de la maqueta, y hay una
// prueba que lo fija.
//
// El icono se elige por el ID DE LA APP, no por su posición: así, al cambiar
// el orden de la rejilla, cada una conserva su dibujo sin tocar nada.
#ifndef NITR0S_ICONOS_H
#define NITR0S_ICONOS_H
#include "gfx.h"

// Pinta el icono de `id` centrado en `caja`. Si el id no tiene dibujo propio
// se pinta el genérico, que es un cuadrado con una esquina doblada: dice
// «aplicación» sin mentir sobre cuál.
void n0_icono(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta);
void n0_icono_gordo(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta);

#endif

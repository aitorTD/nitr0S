// panel — las dimensiones del panel, en un solo sitio.
//
// 480 × 800, VERTICAL. Deducido de las especificaciones del fabricante el
// 28-11-2026: 4,3 pulgadas de diagonal, 219 PPI y un cuerpo de 114 × 69 mm.
//
//   · 4,3" a 219 PPI son 942 píxeles de diagonal.
//   · 480 × 800 da 933 de diagonal y 217 PPI: el error es del 1%, redondeo.
//   · Ocupa 56 × 94 mm, que en un cuerpo de 69 × 114 deja unos 6 mm de marco a
//     cada lado y 20 mm abajo, que es donde van los botones.
//   · Ninguna otra combinación plausible cuadra: 800 × 480 no cabe a lo ancho,
//     600 × 800 daría 233 PPI y 540 × 960 daría 256.
//
// CONFIRMACIÓN INDEPENDIENTE: el driver del firmware de fábrica que se
// analizó en su día (brief §14) trae escrito en su propia cabecera que las
// secuencias de registro vienen de la «Xteink X4 Pro 480x800 display hardware
// reference». Es la misma familia de panel y dice 480x800, que es justo lo que
// sale del cálculo de arriba por un camino distinto.
//
// CONFIANZA: alta, pero sigue siendo un CÁLCULO, no una medición. El aparato
// todavía no ha llegado. Se confirma con el firmware de caracterización (paso
// 14 de la cola de arranque), y si saliera otra cosa, cambiar estas dos líneas
// es todo lo que hay que tocar: nada más en el proyecto lleva las dimensiones
// escritas.
#ifndef NITR0S_PANEL_H
#define NITR0S_PANEL_H

#define N0_PANEL_ANCHO 480
#define N0_PANEL_ALTO 800

// Densidad declarada, para poder razonar tamaños en milímetros en vez de en
// píxeles, que es como se lee un texto de verdad.
#define N0_PANEL_PPI 217

#endif

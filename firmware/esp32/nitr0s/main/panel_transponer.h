// panel_transponer — el lienzo del núcleo, puesto como lo quiere el cristal.
//
// Aparte de panel.c porque no sabe nada del bus: así se prueba en el ordenador.
#ifndef NITR0S_PANEL_TRANSPONER_H
#define NITR0S_PANEL_TRANSPONER_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/panel.h"

// LA GEOMETRÍA DEL PANEL, que no es la del lienzo (F-35). El cristal va montado girado: 800 FUENTES,
// a lo largo del lado largo, por 600 PUERTAS, de las que se ven 480 desde la 120. Una fila del
// lienzo es una fuente; una columna, una puerta, y en espejo.
#define PANEL_FUENTES 800
#define PANEL_PUERTAS_DIR 600
#define PANEL_PUERTAS_VIS 480
#define PANEL_PUERTA_PRIMERA 120
#define PANEL_FILA_BYTES (PANEL_FUENTES / 8)

#define PANEL_BYTES_POR_FILA ((N0_PANEL_ANCHO + 7) / 8)
#define PANEL_BYTES (PANEL_BYTES_POR_FILA * N0_PANEL_ALTO)

// Un plano traspuesto, solo con las puertas que se ven: una fila por puerta.
#define PANEL_PLANO_BYTES (PANEL_PUERTAS_VIS * PANEL_FILA_BYTES)

// Un trozo del plano. Las puertas, contando desde la primera que se ve; las fuentes, de ocho en
// ocho. `p1` y `f1`, sin incluir.
typedef struct { int16_t p0, p1, f0, f1; } panel_caja_t;

// Pasa al plano las columnas de byte [c0, c1) del lienzo. En `cambio` deja la caja de lo que no era
// igual; si lo era todo, devuelve false y la caja no vale.
bool panel_transponer(const uint8_t *bits, uint8_t *plano, int c0, int c1, panel_caja_t *cambio);

// La misma conversión, entera y píxel a píxel. Es la DEFINICIÓN: la de arriba vale mientras dé lo
// mismo, y eso lo mira pruebas/test_transponer.c.
void panel_transponer_lento(const uint8_t *bits, uint8_t *plano);

#endif

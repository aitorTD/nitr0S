// almacen_falso — datos inventados para las pantallas del simulador.
#ifndef N0_ALMACEN_FALSO_H
#define N0_ALMACEN_FALSO_H

#include "../nucleo/app.h"

extern const n0_servicios_t ALMACEN_FALSO;

// Lo que en el aparato pone la plataforma y no el almacén: la tarjeta con sus libros y sus
// bancos de preguntas, la radio y lo que se guarda en los ajustes.
void n0_falso_plataforma(n0_servicios_t *sv);

#endif

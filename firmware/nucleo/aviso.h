// aviso — la alarma de un recordatorio: la animación con la que llega y el cartel que se queda.
//
// UNA HISTORIA POR TEMA, y acaba en su cartel. En la tinta electrónica un refresco rápido tarda
// seis décimas, así que no son fotogramas de cine sino siete u ocho estampas, y cada una se tiene
// que distinguir de la anterior desde el otro lado de la habitación: por eso casi todas dan la
// vuelta a la pantalla entera.
//
// EL CARTEL SE LEE POR EL RECORDATORIO, que es lo que hay que hacer, y no por la hora.
#ifndef NITR0S_AVISO_H
#define NITR0S_AVISO_H

#include "app.h"
#include "render.h"

// Van todos los que suenan a la vez, por su hora. `total` son los que hay, por si no caben. La
// hora es `ahora`, que avanza, y cada uno lleva la suya encima si es otra. Con `ahora` a NULL es el
// que se queda con el aparato apagado: la hora es la del último y abajo pone «Apagado».
void n0_alarma_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_alarma_t *q, int n, int total, const char *ahora);

// La animación: cuántas estampas tiene en este tema, y una de ellas.
int n0_alarma_cuadros(const n0_maqueta_t *m);
void n0_alarma_cuadro(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const n0_alarma_t *q, int n, int total, const char *ahora);

#endif

// final — la animación con la que acaba un tramo del Pomodoro, sea de enfoque o de descanso.
//
// CADA TEMA REVIENTA A SU MANERA, y parte de lo que se tenía delante: la esfera, el aro, el reloj de
// bolsillo. No se parece a la de su recordatorio (aviso.c) a propósito: desde lejos hay que saber
// cuál de las dos cosas ha pasado sin leer nada.
//
// En la tinta electrónica un refresco rápido tarda seis décimas, así que no son fotogramas de cine:
// son carteles, y casi todos dan la vuelta a la pantalla entera. El último lleva las palabras. Se
// repite las veces que digan los ajustes, y ese último se queda puesto hasta que se pulse un botón.
#ifndef NITR0S_FINAL_H
#define NITR0S_FINAL_H

#include "render.h"

#define N0_FINAL_CUADROS 7
// `titulo` es «Fin del enfoque» o «Fin del descanso»: la última palabra va lo más grande que cabe.
void n0_final_cuadro(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *titulo);

#endif

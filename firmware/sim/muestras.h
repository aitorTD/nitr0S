// Pantallas de muestra: el MISMO árbol de vista que construirían las apps.
//
// Viven aparte del simulador porque las usan dos cosas: el simulador, para
// volcarlas a PBM y poder juzgar una maqueta, y las pruebas, para comprobar
// cosas de acabado —que ninguna etiqueta de botón salga recortada, por
// ejemplo— contra pantallas de verdad y no contra una lista inventada.
#ifndef N0_MUESTRAS_H
#define N0_MUESTRAS_H

#include "../nucleo/vista.h"

typedef struct {
    const char *nombre;
    void (*construir)(n0_vista_t *);
} n0_muestra_t;

extern const n0_muestra_t n0_muestras[];
extern const int n0_n_muestras;

#endif

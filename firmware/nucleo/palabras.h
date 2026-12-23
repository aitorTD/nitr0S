// palabras — qué palabra es lo que se ha pulsado en el teclado rápido.
//
// Cuatro teclas para todo el abecedario, una pulsación por letra: lo que se pulsa es una tira de
// cifras de '0' a '3', y casi siempre solo hay una palabra corriente que se escriba así. Las que
// comparten tira salen por lo que se usan. Ver diseno/teclado-en-el-aparato.md.
#ifndef NITR0S_PALABRAS_H
#define NITR0S_PALABRAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define N0_PAL_LETRAS 24  // la más larga que se puede componer
#define N0_PAL_MAX 48     // y lo que ocupa, con tildes y con el cero
#define N0_PAL_OPCIONES 6

// Lo que pone en cada tecla.
extern const char *const n0_pal_grupos[4];

// La tecla de la letra con que empieza `s`, o -1 si no es una letra. `n`, lo que ocupa.
int n0_pal_tecla(const char *s, int *n);
// Las cifras de una palabra. Falso si lleva algo que no es una letra, o no cabe.
bool n0_pal_cifras(const char *palabra, char out[N0_PAL_LETRAS + 1]);

// Las palabras que se escriben así, la más corriente primero, y detrás las que empiezan así. En
// `enteras`, cuántas son de las primeras.
int n0_pal_buscar(const char *cifras, char out[N0_PAL_OPCIONES][N0_PAL_MAX], int *enteras);

// LAS APRENDIDAS: las que se han escrito letra a letra y no estaban. Una por renglón, la última
// al final; cuando no caben se van las primeras. La plataforma pone al arrancar las guardadas y
// pregunta después de cada evento si hay que volver a guardarlas: dice que sí una vez por cambio.
#define N0_PAL_PROPIAS 1024
void n0_pal_propias_poner(const char *texto);
const char *n0_pal_propias(void);
int n0_pal_propias_n(void);
bool n0_pal_propias_guardar(void);
bool n0_pal_aprender(const char *palabra);  // falso si no hay nada que aprender

// El diccionario, en bloques: palabras_datos.c
extern const int n0_palabras_n;
extern const char *const n0_palabras[];

#endif

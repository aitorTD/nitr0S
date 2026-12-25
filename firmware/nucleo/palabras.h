// palabras — las que se proponen mientras se escribe.
//
// Lo que hay empezado, contra un diccionario ordenado: salen las que siguen así, de más a menos
// corriente. Ver diseno/teclado-en-el-aparato.md.
#ifndef NITR0S_PALABRAS_H
#define NITR0S_PALABRAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define N0_PAL_MAX 48  // lo que ocupa la más larga, con tildes y con el cero
#define N0_PAL_OPCIONES 6

// Dónde empieza la palabra con que acaba `texto`, que mide `n`: `n` si no acaba en letra.
int n0_pal_inicio(const char *texto, int n);

// Las que empiezan como `empezada`, que no hace falta que lleve ni sus tildes ni sus eñes. La que
// es ella misma con las suyas va la primera. Vacía, las que más se usan.
int n0_pal_buscar(const char *empezada, char out[N0_PAL_OPCIONES][N0_PAL_MAX]);

// LAS APRENDIDAS: las que se han escrito enteras y no estaban. Una por renglón, la última al
// final; cuando no caben se van las primeras. La plataforma pone al arrancar las guardadas y
// pregunta después de cada evento si hay que volver a guardarlas: dice que sí una vez por cambio.
#define N0_PAL_PROPIAS 1024
void n0_pal_propias_poner(const char *texto);
const char *n0_pal_propias(void);
int n0_pal_propias_n(void);
bool n0_pal_propias_guardar(void);
bool n0_pal_aprender(const char *palabra);  // falso si no hay nada que aprender

// EL DICCIONARIO va comprimido y en tiras, que se abren cuando se busca en ellas: palabras_datos.c,
// que escribe herramientas/prensa.py. Dentro de una tira, primero lo que se usa cada palabra, de 0 a
// 29, un octeto cada una. Luego, de cada una, cuántos octetos son los mismos que en la de antes,
// desde '0', y los que cambian. Cada N0_PAL_BLOQUE se empieza de cero.
enum { N0_PAL_BLOQUE = 64, N0_PAL_TIRA = 64 };  // palabras de un bloque, y bloques de una tira
typedef struct {
    const char *primera;
    uint16_t n, mide;  // sin abrir y abierta
    const uint8_t *datos;
} n0_pal_tira_t;
extern const int n0_palabras_n;
extern const n0_pal_tira_t n0_palabras[];

// Por dónde se va leyendo. `palabra` tiene que ser siempre la misma: trae la de antes.
typedef struct {
    const char *p;
    const uint8_t *usos;
    int quedan;
    char palabra[N0_PAL_MAX];
    int uso;
} n0_pal_lector_t;
int n0_pal_bloques(void);
void n0_pal_abrir(n0_pal_lector_t *l, int bloque);  // sin memoria, un bloque vacío
bool n0_pal_leer(n0_pal_lector_t *l);               // falso si se ha acabado

#endif

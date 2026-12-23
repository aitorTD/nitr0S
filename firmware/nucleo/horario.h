// horario — lo que toca a cada hora: la semana que se repite y los días con lo suyo.
//
// Lo mezcla la Pi (servidor/internal/horario) y llega en dos campos de una entidad: la
// semana tipo y los próximos días que se salen de ella, ya resueltos. Aquí solo se busca:
// un día que venga con su fecha es ese; los demás, el de la semana.
#ifndef NITR0S_HORARIO_H
#define NITR0S_HORARIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Los topes son los del servidor, con un byte más para el cero final.
#define N0_HORARIO_MAX 24
typedef struct {
    uint16_t ini, fin;  // minutos desde medianoche; fin hasta 1440
    char titulo[61];
    char lugar[41];     // vacío si no tiene
} n0_bloque_t;

typedef struct {
    int16_t n;
    bool propio;  // viene con su fecha, y no de la semana tipo
    n0_bloque_t b[N0_HORARIO_MAX];  // en orden y sin pisarse
} n0_horario_dia_t;

// El día `clave` de un campo: 0 (lunes) a 6 en la semana, días desde 1970 en el otro.
// Falso si no está o si el campo no se entiende entero.
bool n0_horario_leer(const uint8_t *b, size_t n, uint16_t clave, n0_horario_dia_t *out);
// Hasta qué día dice algo el campo de los días, o 0.
int32_t n0_horario_hasta(const uint8_t *b, size_t n);

// Qué toca a ese minuto, y qué es lo siguiente que empieza después. -1 si nada.
int n0_horario_ahora(const n0_horario_dia_t *d, int minuto);
int n0_horario_luego(const n0_horario_dia_t *d, int minuto);

#endif

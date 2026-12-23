// estudio — lo que comparten Test y Tarjetas: un mazo, que es un banco de preguntas con lo
// que toca de él hoy, y elegir cuáles salen según el plan (nucleo/planificador.h).
#ifndef NITR0S_ESTUDIO_H
#define NITR0S_ESTUDIO_H

#include "../nucleo/app.h"

#define N0_MAZO_NOMBRE 40
// Preguntas por sesión, como mucho.
#define N0_ESTUDIO_MAX 200

typedef struct {
    char nombre[N0_MAZO_NOMBRE];
    char hash[65];
    bool bajado;
    bool hay_plan;        // se sabe cuándo toca cada una
    int16_t preguntas;    // -1 si aún no se sabe
    // Del plan. Las que no traen solución no se programan.
    int16_t hoy, manana;  // las que tocan ya, y las que tocarán mañana si hoy no se hace nada
    int16_t falladas;     // la última vez
    int16_t vistas;       // alguna vez
} n0_mazo_t;

uint32_t n0_estudio_mezclar(uint32_t x);
// La hora en segundos Unix, o 0 si no hay ninguna de fiar.
int64_t n0_estudio_hora(n0_ctx_t *c);

// Los mazos de un conjunto de datos, contados. Devuelve cuántos.
int16_t n0_estudio_mazos(n0_ctx_t *c, uint32_t ds, n0_mazo_t *out, int16_t max);
// Vuelve a contar uno.
void n0_estudio_contar(n0_ctx_t *c, n0_mazo_t *m);

// Elige `quiere` preguntas y deja sus números en `cuales`. Devuelve cuántas han salido.
int16_t n0_estudio_elegir(n0_ctx_t *c, const char *hash, bool fallos, int16_t quiere, int16_t *cuales);

#endif

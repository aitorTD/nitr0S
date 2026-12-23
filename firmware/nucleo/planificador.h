// planificador — cuándo toca volver a ver cada pregunta de los tests.
//
// Se deriva ENTERO del registro de repasos (repasos.h), en el orden en que se contestó: aquí
// no hay ningún dato que guardar, y cambiar el algoritmo es volver a leer el registro. No lee
// el reloj ni toca ficheros. Reglas en diseno/registro-de-repasos-y-planificador.md §6.
//
// EL ALGORITMO ES PROVISIONAL (T0 del brief): SM-2 con enteros. La primera vez que se acierta,
// a un día; la segunda, a seis; luego el intervalo por la facilidad. Un fallo, a mañana.
#ifndef NITR0S_PLANIFICADOR_H
#define NITR0S_PLANIFICADOR_H

#include <stdbool.h>
#include <stdint.h>

#define N0_PLAN_VERSION 1  // sube con cualquier cambio de comportamiento, constantes incluidas

typedef struct {
    uint64_t question_id;
    uint16_t vence;      // día en que toca (n0_plan_dia). 0: ya, no se sabe desde cuándo
    uint16_t intervalo;  // días
    uint16_t facilidad;  // en milésimas. 0: hueco libre de la tabla
    uint8_t seguidas;    // repasos acertados desde el último fallo
    uint8_t fallos : 7;  // en total
    uint8_t mal : 1;     // la última vez se falló
} n0_plan_t;

// Tabla de dispersión. La memoria la pone quien la usa, a cero; `cap`, potencia de dos.
typedef struct {
    n0_plan_t *t;
    uint32_t cap, n;
} n0_plan_tabla_t;

// El día al que pertenece un instante, o 0 sin hora. Se cambia de día a las 02:00 UTC, que
// aquí son las tres o las cuatro de la madrugada: quien estudia de noche sigue en su día, y
// la cuenta no depende de husos.
uint16_t n0_plan_dia(int64_t hora_s);

// NULL si nunca se ha contestado.
const n0_plan_t *n0_plan_de(const n0_plan_tabla_t *p, uint64_t question_id);

// `hora_s` a cero es un reloj que no es de fiar: el fallo cuenta, pero no se inventan fechas.
// Falso si no cabe.
bool n0_plan_apunta(n0_plan_tabla_t *p, uint64_t question_id, bool acierto, int64_t hora_s);

#endif

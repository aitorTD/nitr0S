// calendario — los eventos con fecha, y las cuentas de meses que hacen falta para verlos.
//
// Los escribe la Pi (servidor/internal/calendario) en unos cuantos campos de una entidad,
// cada uno con los suyos y por orden. Aquí solo se mira: cuántos hay cada día del mes, para
// los puntos, y cuáles son los del día elegido.
#ifndef NITR0S_CALENDARIO_H
#define NITR0S_CALENDARIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define N0_CAL_CAMPOS 3  // del 1 al 3
#define N0_CAL_CITAS 6   // las que se guardan de un día; de las demás, cuántas son
#define N0_CAL_SIN_HORA 0xFFFF

typedef struct {
    int32_t dia, hasta;  // primer y último día, desde 1970
    uint16_t ini, fin;   // minutos. ini sin hora: dura el día entero; fin sin hora: no se sabe
    char titulo[61];
    char lugar[41];      // vacío si no tiene
    bool aviso;          // es un recordatorio y no un evento
    uint8_t repite;      // N0_REPITE_*, si es un aviso
} n0_cita_t;

typedef struct {
    int32_t desde, ultimo;   // de qué día a qué día se sabe todo; ultimo 0, nada
    uint8_t cuantas[31];     // eventos de cada día del mes que se mira
    uint8_t avisos[31];      // y recordatorios
    int32_t siguiente;       // el primer día con algo que empiece después del elegido, o 0
    int16_t n, total;        // del día elegido: los de abajo, y los que hay
    n0_cita_t citas[N0_CAL_CITAS];  // los de todo el día, delante; luego por su hora
} n0_calendario_t;

// Suma a `out` lo que diga un campo, con el mes que empieza en `primero` y el día elegido.
// Un campo que no se entienda entero no suma nada.
bool n0_calendario_leer(const uint8_t *b, size_t n, int32_t primero, int32_t dia, n0_calendario_t *out);
// Suma una sola cita, de donde venga.
void n0_calendario_poner(n0_calendario_t *out, int32_t primero, int32_t dia, const n0_cita_t *q);

// Un mes, contado desde el año 0: el año es mes / 12.
int32_t n0_mes_de(int32_t dia, int *dia_del_mes);
int32_t n0_mes_dia(int32_t mes, int dia_del_mes);  // y al revés, en días desde 1970
int n0_mes_largo(int32_t mes);
extern const char *const N0_MESES[12];

#endif

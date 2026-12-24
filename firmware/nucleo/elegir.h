// elegir — un reloj y un calendario para elegir una hora o un día.
//
// Dos pantallas que se abren encima de la app que las necesita, como el teclado (teclado.h):
// hoy, la hora de sincronizar en Ajustes y la fecha de un recordatorio en Recordatorios.
//
// Se manejan como todo: las laterales, de uno en uno; el pulgar, a saltos, que dice la barra. OK
// da por buena la hora, luego los minutos, y con eso acaba. Atrás deshace un paso.
#ifndef NITR0S_ELEGIR_H
#define NITR0S_ELEGIR_H

#include "app.h"
#include "vista.h"

typedef enum {
    N0_ELIGE_SIGUE = 0,
    N0_ELIGE_HECHO,      // en `min` o en `dia`
    N0_ELIGE_QUITADO,    // se ha elegido que no haya
    N0_ELIGE_CANCELADO,  // atrás: que siga lo que hubiera
} n0_elige_que_t;

typedef struct {
    bool abierto, fecha;  // fecha: el calendario; si no, el reloj
    uint8_t parte;        // en el reloj, 0 la hora y 1 los minutos
    int min;              // desde las 0:00
    int32_t dia, hoy;     // días desde 1970
    const char *titulo, *pie, *quitar;
    // Los textos. El árbol solo guarda punteros.
    char a[12], b[12], dice[40], puntos[32];
} n0_elige_t;

// `pie` va bajo el reloj. `quitar` es lo que hace mantener OK, o NULL si tiene que haber una.
// Los tres se guardan tal cual: tienen que ser literales.
void n0_elige_hora(n0_elige_t *e, const char *titulo, const char *pie, const char *quitar, int min);
void n0_elige_dia(n0_elige_t *e, const char *titulo, const char *quitar, int32_t dia, int32_t hoy);

// Con cualquier respuesta que no sea SIGUE se ha cerrado.
n0_elige_que_t n0_elige_evento(n0_elige_t *e, const n0_evento_t *ev);
void n0_elige_pintar(n0_vista_t *v, n0_elige_t *e);

#endif

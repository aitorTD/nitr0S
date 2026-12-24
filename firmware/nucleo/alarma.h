// alarma — cuándo suena un recordatorio, y qué hay sonando.
//
// Sin altavoz, sonar es llenar la pantalla y no quitarse hasta que alguien pulse algo. Aquí solo
// están las cuentas: qué recordatorios hay los sabe el almacén, y el cartel es de render.c.
//
// El estado se guarda en memoria RTC, porque el cartel sigue puesto en el cristal con el aparato
// dormido y al despertar hay que saber que lo que se pulsa es para quitarlo.
#ifndef NITR0S_ALARMA_H
#define NITR0S_ALARMA_H

#include <stdbool.h>
#include <stdint.h>

// Lo que se pasó de hora hace más de esto ya no suena: ni un recordatorio de ayer al encender,
// ni el que baja de la Pi a media tarde. Y sin saber qué se había visto —sin corriente—, menos.
#define N0_ALARMA_TARDE_S (15 * 60)
#define N0_ALARMA_FRIO_S 120
// Cuántas veces se anima: al sonar, y cada minuto si nadie viene.
#define N0_ALARMA_TOQUES 5

typedef struct {
    int64_t vista_s;  // todo lo de hasta aquí ya se ha quitado
    int64_t hasta_s;  // puesto en pantalla: lo que tocaba entre `vista_s` y esto. 0, nada
    int64_t toque_s;  // el último toque
    uint8_t toques;
    bool apagar;      // sonó apagado: al quitarla se vuelve a apagar
} n0_alarma_estado_t;

typedef enum {
    N0_ALARMA_NADA = 0,
    N0_ALARMA_SUENA,   // hay que animar y poner el cartel
    N0_ALARMA_SE_FUE,  // lo que sonaba lo han hecho o borrado en otro sitio
} n0_alarma_que_t;

// Lo que toca ahora. Con una vez por segundo basta.
n0_alarma_que_t n0_alarma_mirar(n0_alarma_estado_t *e, int64_t ahora);
void n0_alarma_quitar(n0_alarma_estado_t *e);
// Segundos hasta la siguiente, 0 si ya tocaba, o -1 si no hay ninguna (o no se sabe la hora).
int64_t n0_alarma_faltan_s(const n0_alarma_estado_t *e, int64_t ahora);

#endif

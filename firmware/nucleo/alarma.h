// alarma — cuándo suena un recordatorio, y qué hay sonando.
//
// Sin altavoz, sonar es llenar la pantalla, con una animación, y no quitarse hasta que alguien
// pulse algo. La animación sale UNA vez por recordatorio: el cartel se queda quieto y solo le
// avanza el reloj. Aquí solo están las cuentas: qué recordatorios hay los sabe el almacén, y el
// cartel es de render.c.
//
// APAGADO suena igual, y se vuelve a apagar en el acto con el cartel puesto: hace de pantalla de
// apagado, y lo dice. Se quita al encender. Si antes suena otro, se suma.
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
// Lo que sigue puesto desde hace más de esto no se junta con lo que suena ahora.
#define N0_ALARMA_JUNTAS_S (12 * 3600)

typedef struct {
    int64_t vista_s;  // todo lo de hasta aquí ya se ha quitado
    int64_t hasta_s;  // puesto en pantalla: lo que tocaba entre `vista_s` y esto. 0, nada
    bool apagado;     // sonó apagado, y es lo que hay en la pantalla de apagado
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

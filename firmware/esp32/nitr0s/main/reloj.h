// reloj — las dos nociones de tiempo del aparato, que no son la misma.
//
//   MONÓTONO  — microsegundos desde el arranque. Nunca salta, nunca retrocede,
//               y es lo que usan el árbitro, los presupuestos del lanzador y el
//               antirrebote de los botones. Siempre es fiable.
//   DE PARED  — la hora que lee una persona. Puede no existir, puede estar
//               corrida y hay que decirlo.
//
// Confundirlas es un clásico: medir un plazo con la hora de pared hace que un
// ajuste de reloj a mitad de un refresco lo deje negativo.
//
// LO QUE NO DEPENDE DE LA HORA DE PARED: la fusión. El orden de las
// operaciones lo decide (versión, dueño, autor, lamport), nunca la hora. Un
// reloj mal puesto enseña una hora mal en un recordatorio; NO puede corromper
// los datos ni reordenar nada. Por eso aquí vale una fuente barata.
#ifndef NITR0S_RELOJ_H
#define NITR0S_RELOJ_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/app.h"

// Huso de España peninsular, con el cambio de hora europeo. Si el aparato
// viajara, esto es lo único que hay que tocar.
#define RELOJ_HUSO "CET-1CEST,M3.5.0,M10.5.0/3"

// Antes de este instante, una hora de pared es basura: es el 1-1-2025, muy por
// detrás de cualquier fecha posible y muy por delante del 1970 que da un RTC
// sin poner en hora.
#define RELOJ_SUELO 1735689600LL

void reloj_init(void);

// Microsegundos monótonos. Es la función que se le pasa al árbitro y al
// lanzador.
uint64_t reloj_ahora_us(void);

// Pone la hora de pared desde la cabecera `Date:` de una respuesta HTTP.
//
// Sale GRATIS: el servidor del proyecto la manda en cada sincronización, así
// que no hace falta ni SNTP ni otro agujero en el cortafuegos. No va firmada
// —va fuera del sobre con HMAC—, y se asume a sabiendas: lo peor que puede
// hacer quien la falsifique es enseñar una hora equivocada en un recordatorio.
//
// Devuelve false si no la entendió, y entonces la hora anterior se queda.
bool reloj_fijar_desde_http(const char *cabecera_date);

// Segundos Unix, o 0 si no hay hora fiable.
int64_t reloj_ahora_s(void);
bool reloj_fiable(void);

// El servicio que ven las apps.
n0_err_t reloj_servicio_estado(n0_ctx_t *c, n0_reloj_estado_t *out);

// El formateador que el almacén necesita para pintar un recordatorio. Se
// instala con n0_almacen_formato_instante().
void reloj_formato_instante(int64_t s, char *buf, int cap);

// La hora y la fecha del tablero de inicio, ya escritas: "20:32" y
// "Sábado, 20 dic 2026". Sin hora fiable las deja VACÍAS, que es lo que el
// tablero lee como «no lo sé».
//
// Está aquí y no en el núcleo porque una fecha en español necesita un
// calendario y un huso, y el núcleo no incluye <time.h> en ninguna parte. Los
// nombres de los días y de los meses van a mano y no con strftime porque
// strftime depende de la localización, y en un firmware la localización es C:
// saldría «Saturday».
void reloj_texto_tablero(char *hora, int n_hora, char *fecha, int n_fecha);

#endif

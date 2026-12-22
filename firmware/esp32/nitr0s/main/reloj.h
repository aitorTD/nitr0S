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

// Al volver de un sueño ligero. Mientras duerme, la hora del sistema la cuenta
// el oscilador RC; esto la repone del chip de reloj de la placa.
void reloj_tras_dormir(void);

// Microsegundos monótonos. Es la función que se le pasa al árbitro y al
// lanzador.
uint64_t reloj_ahora_us(void);

// Pone la hora de pared desde la cabecera `Date:` de una respuesta HTTP.
//
// Sale GRATIS: el servidor del proyecto la manda en cada sincronización, así
// que esta hora no cuesta ni una petición. Durante un tiempo eso se tomó por
// razón suficiente para no tener SNTP; ver más abajo por qué no lo era. No va firmada
// —va fuera del sobre con HMAC—, y se asume a sabiendas: lo peor que puede
// hacer quien la falsifique es enseñar una hora equivocada en un recordatorio.
//
// Devuelve false si no la entendió, y entonces la hora anterior se queda.
bool reloj_fijar_desde_http(const char *cabecera_date);

// Pone la hora desde un servidor SNTP público. Hace falta radio Y una red con
// internet; se llama una vez por despertar, en cuanto hay IP.
//
// AQUÍ ARRIBA PONÍA QUE ESTO NO HACÍA FALTA, y el argumento era bueno: el
// servidor del proyecto manda la hora en cada sincronización, así que sale
// gratis. La premisa era falsa. El aparato no sincroniza solo, y con la Pi en
// casa puede pasar días sin ver una cabecera Date; el 20-12-2026 el reloj iba
// dieciséis minutos adelantado y no había forma de corregirlo desde otra red,
// porque la Pi vive en una dirección local y su certificado solo cubre los
// nombres de casa.
//
// Devuelve true solo si la hora cambió. No falla nada si no contesta: cuatro
// segundos de tope y la hora de antes se queda. Una hora es una comodidad, no
// un requisito.
bool reloj_poner_en_hora_por_red(void);

// Guarda la hora de pared junto al contador del RTC, para que el arranque
// siguiente la reponga sin pasar por la reconstrucción de ESP-IDF, que vuelve a
// contar con el oscilador RC todo lo que el cristal ya había contado mejor. Ver
// el comentario largo del ancla en reloj.c.
//
// Se puede llamar en cada vuelta del bucle: por dentro se limita a una vez cada
// cinco segundos. Conviene llamarla también justo antes de dormir.
void reloj_anclar(void);

// Segundos Unix, o 0 si no hay hora fiable.
int64_t reloj_ahora_s(void);
// Lo que hay que sumarle a ese instante para tener la hora de aquí, verano incluido.
int32_t reloj_desfase_s(int64_t s);
bool reloj_fiable(void);

// LA DERIVA SE MIDE Y SE ESCRIBE EN EL REGISTRO, no se expone aquí.
//
// Quien la necesita para arreglar algo la lee por la consola serie, y se puede:
// la medida se toma al recibir la hora del servidor, o sea al sincronizar, y
// sincronizar sí se puede hacer con el cable puesto. Lo que no se puede con el
// cable puesto es dormir, y por eso la medida NO se toma alrededor del sueño
// aunque sea ahí donde el reloj se desvía.
//
// Un reloj no puede medir su propio error: la única hora de verdad que entra en
// el aparato es la cabecera Date, así que esa es la referencia y no hay otra.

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

// sueno — la única puerta entre el árbitro y esp_sleep.
//
// El árbitro DECIDE y este fichero OBEDECE. No hay ninguna otra llamada a
// esp_deep_sleep_start() ni a esp_light_sleep_start() en todo el firmware, y
// eso es lo que hace cierto el invariante del proyecto: siempre se vuelve a
// dormir, con los raíles apagados y los reintentos acotados.
//
// La contabilidad vive en MEMORIA RTC, que sobrevive al sueño profundo. Es lo
// que permite exigir que el 100% de los reinicios tenga causa: al despertar se
// lee de dónde se venía en vez de empezar la cuenta de cero.
#ifndef NITR0S_SUENO_H
#define NITR0S_SUENO_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/arbitro.h"

// La contabilidad que sobrevive al sueño. Se le pasa a n0_arbitro_init().
n0_contabilidad_t *sueno_contabilidad(void);

// ¿Es un arranque de verdad —corriente, o botón de reinicio— o volvemos de
// dormir? El árbitro lo necesita para no contar un despertar como un arranque.
n0_causa_t sueno_causa(void);

// Tras un despertar por carga: ¿la había?
void sueno_carga_resultado(bool de_verdad);

// ¿Venimos de un reinicio que NO fue ni corriente ni sueño? Un cuelgue, un
// pánico o un perro guardián. El brief lo quiere registrado, no escondido.
bool sueno_fue_fallo(void);

// Ejecuta la decisión del árbitro. En sueño profundo NO VUELVE: el aparato
// reinicia al despertar, y lo que había en RAM se perdió a propósito.
//
// `despertar_s`: dentro de cuánto hay que despertar solo, o -1 si no hay para qué. También
// despierta si se enchufa el cargador.
void sueno_ejecutar(n0_arbitro_t *a, n0_decision_t d, int64_t despertar_s);

// Una cabezada: sueño LIGERO de como mucho `ms`. Vuelve con la RAM intacta en
// cuanto se pulsa algo o se cumple el plazo. No cierra la contabilidad ni pinta:
// eso es de quien llama. Ver el comentario largo en sueno.c.
typedef enum {
    SUENO_CABEZADA_NO,     // no se pudo dormir
    SUENO_CABEZADA_BOTON,  // alguien pulsó
    SUENO_CABEZADA_PLAZO,  // se cumplió el plazo
} sueno_cabezada_t;
sueno_cabezada_t sueno_cabezada(uint32_t ms);

// Cuántas ha habido desde el arranque. Con el cable puesto no se duerme, así que
// la única forma de saber si esto funciona es contarlo y decirlo al enchufar.
void sueno_cabezadas(uint32_t *n, uint32_t *por_boton, uint32_t *fallos);

// --- Apagar ------------------------------------------------------------------
//
// APAGAR ES DORMIR, Y NO ES UNA TRAMPA. En un aparato de tinta electrónica no
// hay otra cosa que apagar pueda ser: el cristal no gasta nada por tener una
// imagen puesta, y el ESP32 en sueño profundo se queda en decenas de
// microamperios. Un interruptor de verdad que cortara la corriente ni siquiera
// está a nuestro alcance —el botón de encendido va a GPIO3, que es una pata de
// arranque y NO se puede poner como salida (patas.h)—. Así que apagado es:
// la pantalla de apagado puesta, la radio apagada, y el chip dormido.
//
// La diferencia con dormir, que es la que se nota: de dormir se vuelve con
// CUALQUIER tecla, y de apagado solo manteniendo el botón de encendido.
//
// NO VUELVE.
void sueno_apagar(void);

// ¿Venimos de un apagado, y no de un sueño normal? Lo pregunta el arranque
// para exigir que el botón de encendido siga pulsado: despertar es barato de
// provocar en un bolsillo, y encender el aparato no debería serlo.
bool sueno_vengo_de_apagado(void);

// Las patas que se encontraron YA BAJAS la última vez que se fue a dormir, y
// que por eso se quedaron fuera de la máscara de despertar. Cero si no pasó.
//
// Esto existe para que se pueda diagnosticar un fallo que solo ocurre SIN
// CABLE: una pata atascada abajo despierta al aparato en el mismo instante en
// que se duerme, y el aparato se pasa la vida arrancando. Con el cable puesto
// no duerme nunca, así que el síntoma desaparece justo cuando uno se sienta a
// mirarlo. Guardarlo en memoria RTC es la única forma de que el próximo
// arranque con cable pueda contar lo que pasó sin cable.
uint64_t sueno_patas_caidas(void);

// Las patas que CAUSARON este despertar, o 0 si no venimos de un despertar por
// botón.
//
// POR QUÉ HACE FALTA SABERLO. Del sueño profundo se vuelve reiniciando, y
// arrancar —panel incluido— lleva más de un segundo. Para cuando el muestreo
// de botones empieza a mirar, la tecla que despertó al aparato ya se ha
// soltado, así que esa pulsación NO LLEGA A NINGUNA APP: se gasta entera en
// encender. Desde fuera eso es «le doy a un botón y no reacciona, tengo que
// darle otra vez», que es como llegó el informe.
//
// Con la máscara se puede entregar esa pulsación igual, que es lo que la
// persona pulsó y lo que espera que pase.
uint64_t sueno_patas_que_despertaron(void);

// Volver al apagado sin pintar nada, porque el despertar no estaba pedido de
// verdad. La pantalla de apagado ya está puesta desde antes: la tinta no se
// ha movido. NO VUELVE.
void sueno_seguir_apagado(void);

// --- El localizador ------------------------------------------------------------
//
// Con `cada_s` mayor que 0, dormido del todo o apagado, el aparato despierta cada tanto
// solo para emitir (faro.h) y se vuelve a dormir sin encender nada más. Lo que estuviera
// citado —las 7:00— sigue a su hora, y las teclas y el cargador, igual.
void sueno_faro(uint32_t cada_s);

// Cuántas veces puede emitir sin que nadie vuelva a encenderlo. Un aparato apagado no mira
// su batería, y apurarla hasta el final acaba en arranques en bucle por falta de tensión.
// Hasta que se le dice, ninguna.
void sueno_faro_cupo(uint32_t veces);

// ¿Este arranque es solo para eso? SE PREGUNTA LO PRIMERO, antes de sueno_causa(), que
// suelta las patas que aquí hacen falta como estaban. Si no se acaba en seis segundos,
// se duerme igual.
bool sueno_faro_toca(void);

// ¿Hay una tecla pulsada? Al volver a dormir con ella puesta, despierta como siempre.
bool sueno_faro_tecla(void);

// A dormir otra vez, como estaba. NO VUELVE.
void sueno_faro_seguir(bool emitido);

// Lo que ha costado, para medirlo: cuántas veces, cuántas no salieron, cuántas cortó una
// tecla, y los milisegundos de media en arrancar y despierto después.
typedef struct {
    uint32_t n, fallos, cortados, arranque_ms, despierto_ms;
} sueno_faro_t;
sueno_faro_t sueno_faro_cuenta(void);

#endif

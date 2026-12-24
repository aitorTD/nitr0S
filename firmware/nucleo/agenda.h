// agenda — cuándo busca red el aparato y sincroniza sin que nadie se lo pida.
//
// Al ponerlo a cargar, a la hora que se elija, y cada poco mientras no encuentre una red conocida:
// así, al llegar a casa se pone al día solo (pedido por el autor el 23-12-2026). Buscar y no
// encontrar son unos tres segundos de radio; lo caro es lo otro, y por eso con todo al día
// se espera más. Cuánto se elige en Ajustes o en el panel, y en casa puede ser más a menudo
// que fuera (24-12-2026). «En casa» es que la última vez encontró a la Pi en la propia red.
//
// Aquí solo se decide; no hay radio, ni reloj, ni sueño: entran como números, y por eso se
// prueba en el ordenador con días enteros.
#ifndef NITR0S_AGENDA_H
#define NITR0S_AGENDA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// --- Lo que se elige ----------------------------------------------------------
//
// Cinco valores de menos de un octeto. En el aparato van juntos en un número; al panel viajan de uno
// en uno (almacen.h), y por eso estos valores no se cambian: los lee también
// servidor/internal/ajustes.
typedef enum {
    N0_SINC_SOLA = 0,  // 1, se sincroniza solo; 0, nunca
    N0_SINC_CASA,      // cada cuánto en casa: un puesto de la lista de agenda.c
    N0_SINC_FUERA,     // y con cualquier otra red
    N0_SINC_HORA,      // a qué hora cada día, de 1 a 24, que son las 0:00; 0, no
    N0_SINC_MINUTO,    // y qué minuto
    N0_SINC__N,
} n0_sinc_campo_t;
#define N0_SINC_FILAS N0_SINC_MINUTO  // en pantalla, la hora y el minuto son una cosa

// Solo, cada media hora en casa, cada tres horas fuera, y a las siete.
#define N0_SINC_DE_FABRICA 0x07020101u

uint8_t n0_sinc_valor(uint32_t plan, n0_sinc_campo_t cual);  // uno que no valga es el de fábrica
bool n0_sinc_vale(n0_sinc_campo_t cual, uint8_t v);
uint32_t n0_sinc_con(uint32_t plan, n0_sinc_campo_t cual, uint8_t v);
uint8_t n0_sinc_otro(n0_sinc_campo_t cual, uint8_t v);  // el siguiente, y al final el primero
void n0_sinc_dice(char *out, size_t cap, uint32_t plan, n0_sinc_campo_t cual);  // «Cada 30 min»
int n0_sinc_minuto(uint32_t plan);  // la hora pedida, en minutos desde las 0:00; -1, ninguna

#define N0_DESPIERTA_S (7 * 3600)  // de doce a siete no se despierta solo, salvo para la hora pedida
#define N0_MADRUGA_S (5 * 3600)    // y si es de aquí en adelante, desde esa hora ya sigue

#define N0_ESPERA_POR_SUBIR_S (15 * 60)   // se sincronizó, pero después se ha apuntado algo
#define N0_ESPERA_SIN_RED_S (30 * 60)     // no había ninguna red conocida: se sigue buscando
#define N0_ESPERA_EN_USO_S (10 * 60)      // lo mismo, con alguien usándolo
#define N0_ESPERA_FALLO_S (3600)          // había red, y la Pi no contestó
#define N0_ESPERA_CORTADA_S (2 * 60)      // una tecla la dejó a medias

// Recién sincronizado no se repite por enchufar. También es lo que aguanta a un cargador
// que entra y sale con la batería llena.
#define N0_CARGA_HUECO_S (15 * 60)

typedef enum {
    N0_INTENTO_BIEN = 0,
    N0_INTENTO_SIN_RED,
    N0_INTENTO_FALLO,
    N0_INTENTO_CORTADO,
} n0_intento_t;

typedef struct {
    bool cargaba;       // lo que se vio la última vez
    bool por_carga;     // se enchufó y aún no se ha atendido
    uint8_t intento;    // n0_intento_t: cómo salió el último
    int64_t ultimo_s;   // y cuándo fue; 0 si ninguno
    bool en_casa;       // la última Pi que contestó estaba en la misma red
} n0_agenda_t;

// Lo que hace falta saber para decidir.
typedef struct {
    int64_t ahora_s;    // 0 si no hay hora fiable, y entonces solo cuenta el cargador
    int32_t desfase_s;
    int64_t ultima_s;   // la última sincronización buena
    bool por_subir;     // hay algo escrito aquí que la Pi no tiene
    uint32_t plan;      // lo elegido: N0_SINC_*
} n0_agenda_ahora_t;

// Lo que dice ahora la pata del cargador. Enchufar lo apunta; desenchufar lo borra.
void n0_agenda_carga(n0_agenda_t *a, bool cargando);

// ¿Toca? Se pregunta con el aparato despierto y quieto.
bool n0_agenda_toca(const n0_agenda_t *a, const n0_agenda_ahora_t *h);

// Se ha intentado, por el motivo que sea, y ha salido así. `en_casa` solo cuenta si salió bien.
void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, n0_intento_t como, bool en_casa);

// Segundos hasta la próxima, para el despertador del sueño profundo. -1 sin hora fiable.
int64_t n0_agenda_faltan_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h);

// --- Apagado ------------------------------------------------------------------
//
// Apagado solo cuenta la de la hora pedida (pedido por el autor el 24-12-2026: a las siete estaba
// apagado y no se puso al día). Si no hay red se insiste un rato, y si no, hasta mañana.
#define N0_APAGADO_INSISTE_S (2 * 3600)

// Segundos hasta la próxima, o -1 si no hay que despertarse.
int64_t n0_agenda_apagado_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h);

// El oscilador del sueño no es exacto: lo que queda si se ha despertado antes de la hora, o 0.
int64_t n0_agenda_pronto_s(const n0_agenda_ahora_t *h);

#endif

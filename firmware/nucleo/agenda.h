// agenda — cuándo busca red el aparato y sincroniza sin que nadie se lo pida.
//
// Al ponerlo a cargar, a las siete, y cada poco mientras no encuentre una red conocida:
// así, al llegar a casa se pone al día solo (pedido por el autor el 23-12-2026). Buscar y no
// encontrar son unos tres segundos de radio; lo caro es lo otro, y por eso con todo al día
// se espera mucho más.
//
// Aquí solo se decide; no hay radio, ni reloj, ni sueño: entran como números, y por eso se
// prueba en el ordenador con días enteros.
#ifndef NITR0S_AGENDA_H
#define NITR0S_AGENDA_H

#include <stdbool.h>
#include <stdint.h>

#define N0_MANANA_S (7 * 3600)  // las siete, hora de pared. De doce a siete no se despierta solo.

#define N0_ESPERA_AL_DIA_S (3 * 3600)     // se sincronizó y no hay nada que subir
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
} n0_agenda_t;

// Lo que hace falta saber para decidir.
typedef struct {
    int64_t ahora_s;    // 0 si no hay hora fiable, y entonces solo cuenta el cargador
    int32_t desfase_s;
    int64_t ultima_s;   // la última sincronización buena
    bool por_subir;     // hay algo escrito aquí que la Pi no tiene
} n0_agenda_ahora_t;

// Lo que dice ahora la pata del cargador. Enchufar lo apunta; desenchufar lo borra.
void n0_agenda_carga(n0_agenda_t *a, bool cargando);

// ¿Toca? Se pregunta con el aparato despierto y quieto.
bool n0_agenda_toca(const n0_agenda_t *a, const n0_agenda_ahora_t *h);

// Se ha intentado, por el motivo que sea, y ha salido así.
void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, n0_intento_t como);

// Segundos hasta la próxima, para el despertador del sueño profundo. -1 sin hora fiable.
int64_t n0_agenda_faltan_s(const n0_agenda_t *a, const n0_agenda_ahora_t *h);

#endif

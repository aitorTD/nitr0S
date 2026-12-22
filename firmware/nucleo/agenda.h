// agenda — cuándo sincroniza el aparato sin que nadie se lo pida.
//
// Pedido por el autor el 22-12-2026: al ponerlo a cargar y una vez cada mañana. Aquí solo
// se decide; no hay radio, ni reloj, ni sueño: entran como números, y por eso se prueba
// en el ordenador con días enteros.
#ifndef NITR0S_AGENDA_H
#define NITR0S_AGENDA_H

#include <stdbool.h>
#include <stdint.h>

#define N0_MANANA_S (7 * 3600)          // las siete, hora de pared
#define N0_MANANA_INTENTOS 3            // sin red a las siete: dos más, y hasta mañana
#define N0_MANANA_REINTENTO_S (30 * 60)
// Recién sincronizado no se repite por enchufar. También es lo que aguanta a un cargador
// que entra y sale con la batería llena.
#define N0_CARGA_HUECO_S (15 * 60)

typedef struct {
    int32_t dia;        // de qué día son los intentos
    uint8_t intentos;
    bool cargaba;       // lo que se vio la última vez
    bool por_carga;     // se enchufó y aún no se ha atendido
    int64_t ultimo_s;   // el último intento, saliera como saliera
} n0_agenda_t;

// Lo que dice ahora la pata del cargador. Enchufar lo apunta; desenchufar lo borra.
void n0_agenda_carga(n0_agenda_t *a, bool cargando);

// ¿Toca? `ultima_s` es la última sincronización buena; `ahora_s` 0 si no hay hora fiable,
// y entonces solo cuenta el cargador.
bool n0_agenda_toca(const n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s, int64_t ultima_s);

// Se ha intentado, por el motivo que sea.
void n0_agenda_hecho(n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s);

// Segundos hasta la próxima de la mañana, para el despertador. -1 sin hora fiable.
int64_t n0_agenda_faltan_s(const n0_agenda_t *a, int64_t ahora_s, int32_t desfase_s, int64_t ultima_s);

#endif

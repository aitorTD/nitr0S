// repasos — el registro de lo que se contesta en los tests.
//
// Un hecho por respuesta, que solo se añade: ni se edita, ni se fusiona, ni se compacta.
// Campos y razones en diseno/registro-de-repasos-y-planificador.md §2. Va dentro de una
// operación corriente (opfmt), así que hereda su marco, su CRC y su sobre firmado, y el
// servidor lo recibe por /v1/sync/events. Lo lee servidor/internal/repasos.
//
// Los campos del planificador viajan como «no se sabe»: los deriva él del propio registro.
#ifndef NITR0S_REPASOS_H
#define NITR0S_REPASOS_H

#include "app.h"
#include "autonomia.h"
#include "opfmt.h"

#define N0_TIPO_REPASO 60
#define N0_TIPO_MUESTRA 61  // de batería: comparte fichero, numeración y subida
#define N0_REPASO_VALOR 58
// Todos ocupan lo mismo, y de eso vive quien los guarda: encontrar el último es una resta.
#define N0_REPASO_BYTES (4 + N0_OP_CARGA + N0_REPASO_VALOR + 4)

// `lamport` es la clave con la que el servidor descarta los repetidos: no se puede reusar
// NUNCA, ni cambiando de tarjeta. `hora_s` a cero es un reloj que no es de fiar.
// Devuelve los bytes escritos, o 0 si no cabe.
size_t n0_repaso_codificar(uint8_t *dst, size_t cap, const n0_respuesta_t *r, uint64_t aparato,
                           uint64_t lamport, uint64_t sesion, int64_t hora_s);

// Lo mismo para una muestra de batería. La lee servidor/internal/bateria.
size_t n0_nivel_codificar(uint8_t *dst, size_t cap, const n0_nivel_t *m, uint64_t aparato,
                            uint64_t lamport);

// Lo que la gráfica y la autonomía necesitan de una muestra guardada: los contadores no se leen.
// Falso si no lo es.
bool n0_nivel_leer(const uint8_t *reg, uint64_t aparato, n0_nivel_t *m);

// Lo que el planificador necesita de una respuesta guardada. Falso si no lo es. Con `aparato` a
// cero vale la de cualquiera: lo que se contestó en el dispositivo de antes también cuenta.
bool n0_repaso_leer(const uint8_t *reg, uint64_t aparato, uint64_t *question_id, bool *acierto,
                    int64_t *hora_s);

// El número (lamport) de un registro de N0_REPASO_BYTES, o 0 si está roto, no es
// nuestro o es de otro aparato. Con `aparato` a cero, el de cualquiera.
uint64_t n0_repaso_numero(const uint8_t *reg, uint64_t aparato);

// Le pone otro número. Una sesión se llama como su primera respuesta, así que si cambia el de esa
// hay que cambiarla en las demás: `s` lo recuerda de una a la siguiente.
typedef struct {
    uint64_t era, es;
} n0_sesion_t;
void n0_repaso_renumerar(uint8_t *reg, uint64_t numero, n0_sesion_t *s);

#endif

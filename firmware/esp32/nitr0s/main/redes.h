// redes — lo que Ajustes › Wifi puede pedir: buscar, entrar, olvidar y apagarlo.
#ifndef NITR0S_REDES_H
#define NITR0S_REDES_H

#include <stdbool.h>

#include "../../../nucleo/app.h"

void redes_servicios(n0_servicios_t *sv);

// Buscar y entrar tardan segundos, y se quedan apuntados para el bucle: ¿hay algo?, hacerlo, o
// dejarlo estar.
bool redes_pendiente(void);
void redes_atender(void);
void redes_desistir(void);

#endif

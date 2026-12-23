// actualiza — ponerse otra versión de nitr0S sin cable: bajarla, ponerla y quitarla si no
// arranca. Qué toca en cada momento lo decide nucleo/novedad.h; la flash la toca relevo.h.
#ifndef NITR0S_ACTUALIZA_H
#define NITR0S_ACTUALIZA_H

#include <stdbool.h>

#include "../../../nucleo/app.h"

// Al arrancar, en cuanto hay ajustes. Si la que está puesta es nueva y ya ha fallado
// demasiadas veces, pone la anterior y NO VUELVE.
void actualiza_arranca(void);
// Ha funcionado un rato, o se va a dormir por las buenas: se queda.
void actualiza_sana(void);
// Con la radio encendida y ya sincronizado. Se corta en cuanto `prisa` dice que sí, y la
// próxima vez sigue por donde iba.
void actualiza_bajar(bool (*prisa)(void));

n0_err_t actualiza_estado(n0_ctx_t *c, n0_fw_t *out);

// Lo que se puede hacer con las apps abiertas: comprobar la otra y guardar esta. Tarda
// unos diez segundos.
bool actualiza_preparar(bool anterior);
// Y lo demás, con todo ya guardado y apagado. No vuelve.
void actualiza_poner(bool anterior);

#endif

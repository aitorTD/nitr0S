// El registro de apps: UNA lista, y la misma para todos.
//
// Antes esta lista estaba escrita tres veces —en el wasm, en el simulador y
// en el guion de pruebas— y las tres tenían que acordarse de cambiar a la vez.
// Esa clase de duplicado no falla el día que se escribe: falla meses después,
// cuando una de las tres se queda atrás y el simulador enseña una pantalla de
// inicio que no es la del aparato.
#ifndef NITR0S_REGISTRO_H
#define NITR0S_REGISTRO_H

#include "../nucleo/lanzador.h"

// Cuántas apps trae el sistema. Es lo que la pantalla de inicio enseña.
int n0_apps_n(void);

// Carga todas en el lanzador, en el orden del diseño, con su arena.
// Devuelve cuántas quedaron cargadas: si alguna no cabe, las demás siguen,
// porque un fallo de una app nunca puede dejar el aparato sin pantalla.
int n0_registrar_apps(n0_lanzador_t *l);

#endif

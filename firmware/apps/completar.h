// completar — marcar algo como hecho, con margen para arrepentirse.
//
// Lo comparten Compra y Recordatorios porque son la misma pantalla con otros datos, y
// esto es lo que de verdad decide qué fila sale en cuál: dos listas, la de lo
// que queda y la de lo hecho, sacadas del MISMO conjunto de datos filtrando
// por la marca.
//
// NO HAY CONJUNTO NUEVO, y es a propósito. «Completados» no es un sitio donde
// se guarde nada: es la misma lista mirada por el otro lado. Así la consola,
// el agente y la sincronización siguen viendo exactamente lo que veían —una
// lista con sus marcas— y devolver algo a la lista es quitarle la marca, no
// moverlo. Un conjunto nuevo habría necesitado migración, fusión propia y una
// forma de que las dos mitades no se contradigan.
//
// EL MARGEN. El autor lo pidió el 20-12-2026: *«que cuando se complete haya un
// retardo de 5 segundos por si lo he marcado sin querer»*. Lo que NO se hace
// es retrasar la escritura: marcar escribe en el acto, porque un dato que
// espera cinco segundos en memoria es un dato que se pierde si el aparato se
// duerme, se apaga o se queda sin batería en medio. Lo que se retrasa es que
// la fila DESAPAREZCA de la lista: sigue ahí, marcada, y una pulsación la
// devuelve. Cumplido el plazo, deja de salir.
//
// Y si el plazo no llega nunca —no hay servicio `avisar_en`, o el aparato se
// durmió antes— la fila simplemente se va antes de tiempo. Se puede recuperar
// desde Completados, que es donde estaba yendo de todas formas. Ningún camino
// pierde el dato.
//
// LO QUE SE REPITE no va a Completados: marcarlo lo pasa a la vez siguiente (lo hace el
// almacén) y, cumplido el margen, sigue en la lista con su hora nueva y sin marcar.
#ifndef NITR0S_COMPLETAR_H
#define NITR0S_COMPLETAR_H

#include "../nucleo/app.h"

// Cinco segundos, que es lo que se pidió. No es un número que se pueda subir
// mucho: mientras corre, el aparato NO duerme, porque quien sirve el plazo
// tiene que pedir un cerrojo al árbitro para poder cumplirlo.
#define N0_MARGEN_HECHO_MS 5000u

typedef struct {
    bool mirando_hechos;  // la pantalla puesta es la de Completados
    bool hay_margen;      // hay una fila marcada y todavía dentro de su margen
    n0_id_t margen;       // cuál
} n0_completar_t;

bool n0_completar_misma(n0_id_t a, n0_id_t b);

// ¿Sale esta fila en la pantalla que se está mirando ahora mismo?
bool n0_completar_visible(const n0_completar_t *k, n0_id_t id, uint8_t marca);

// Lo que hace «elegir» sobre la fila que esté debajo del cursor. Escribe en el
// almacén y deja el margen puesto o quitado según toque.
n0_err_t n0_completar_elegir(n0_ctx_t *c, n0_completar_t *k, uint32_t ds, n0_id_t id);

// Qué poner en la barra para «elegir» en la pantalla que se está mirando.
const char *n0_completar_etiqueta(const n0_completar_t *k, n0_id_t id, uint8_t marca);

// Se cumplió el plazo: la fila que estaba en su margen deja de salir.
void n0_completar_plazo(n0_completar_t *k);

#endif

// El registro de apps: UNA lista, y la misma para todos.
//
// Antes esta lista estaba escrita tres veces —en el wasm, en el simulador y
// en el guion de pruebas— y las tres tenían que acordarse de cambiar a la vez.
// Esa clase de duplicado no falla el día que se escribe: falla meses después,
// cuando una de las tres se queda atrás y el simulador enseña una pantalla de
// inicio que no es la del aparato.
#ifndef NITR0S_REGISTRO_H
#define NITR0S_REGISTRO_H

#include "../nucleo/agenda.h"
#include "../nucleo/lanzador.h"
#include "../nucleo/render.h"

// Cuántas apps trae el sistema. Las que se ven en el inicio las dice n0_inicio_leer.
int n0_apps_n(void);
// La número `i`, en el orden del registro. Con un número que no hay, la última.
const n0_app_t *n0_apps_app(int i);

// Carga todas en el lanzador, en el orden del diseño, con su arena.
// Devuelve cuántas quedaron cargadas: si alguna no cabe, las demás siguen,
// porque un fallo de una app nunca puede dejar el aparato sin pantalla.
// Solo con N0_ARENAS_DE_FUERA: de dónde sale la memoria de las apps grandes. Antes
// de registrarlas.
void n0_apps_arenas(void *(*pedir)(size_t));

int n0_registrar_apps(n0_lanzador_t *l);

// Lo que ocupa el estado de las que lo comprueban al compilar.
#define N0_ARENA_TIENDA 512
#define N0_ARENA_TARJETAS 6144
#define N0_ARENA_NOTAS 12288
#define N0_ARENA_APP 4096  // Test, Compra y Recordatorios
#define N0_ARENA_AJUSTES 4608

// EL INICIO, para quien lo cambia: la App Store y Ajustes › Pantalla. Van por su número en el
// registro. Al leer, primero las que se ven, en su orden, y detrás las quitadas; devuelve
// cuántas se ven. Al poner una sale la última, y al quitarla solo deja de verse.
int n0_inicio_leer(n0_ctx_t *c, uint8_t orden[N0_MAX_APPS]);
void n0_inicio_escribir(n0_ctx_t *c, const uint8_t orden[N0_MAX_APPS]);
bool n0_inicio_tiene(n0_ctx_t *c, int i);
void n0_inicio_poner(n0_ctx_t *c, int i, bool puesta);

// El tema, y que lo sepa el panel.
void n0_tema_poner(n0_ctx_t *c, int tema);
// Y cuándo se sincroniza solo.
void n0_sinc_fijar(n0_ctx_t *c, n0_sinc_campo_t cual, uint8_t v);

// LO QUE TAMBIÉN SE CAMBIA EN EL PANEL: el tema, qué apps están puestas y cuándo se
// sincroniza solo (almacen.h). Al
// arrancar y después de cada sincronización: pone lo que haya llegado, y cuenta lo que se
// cambió aquí antes de que el panel supiera de esto. Devuelve si algo ha cambiado en pantalla.
bool n0_compartidos_al_dia(n0_lanzador_t *l);

// Pone delante el Pomodoro, en la pantalla del temporizador: se acabó el tiempo. Encima de
// lo que hubiera, que sigue ahí al salir. Devuelve false si no se puede.
bool n0_apps_pomodoro_delante(n0_lanzador_t *l);
bool n0_apps_pomodoro_activo(const n0_lanzador_t *l);

// Le dice a la app activa cuántas filas caben en la pantalla, si es de las que
// tienen lista. Si no lo es, no hace nada: quien llama no tiene por qué saber
// qué apps paginan.
void n0_apps_fijar_fpp(n0_lanzador_t *l, int16_t fpp);
void n0_apps_fijar_caja(n0_lanzador_t *l, const n0_maqueta_t *m, int16_t ancho, int16_t alto);

// Mover la selección de una lista con las CUATRO direcciones, y devolver la
// nueva. Arriba y abajo mueven una fila; izquierda y derecha mueven una
// página entera, que es lo que significan esas dos teclas en una lista.
//
// Vive aquí y no copiada en cada app por la misma razón que lo de arriba: lo
// que una página significa es `fpp` filas, y eso tiene que ser lo mismo en
// las tres listas o la misma tecla hace tres cosas distintas.
//
// DA LA VUELTA: tras el último va el primero, y antes del primero, el último. Con las páginas
// igual. Un texto que se lee no usa esto: al acabar no se vuelve a la primera página.
//
// `paso` es el repeat del evento: cinco pulsaciones rápidas son un salto de
// cinco, nunca cinco eventos descartados.
int16_t n0_mover_sel(int16_t sel, int16_t n, int16_t fpp, uint8_t accion, int16_t paso);

#endif

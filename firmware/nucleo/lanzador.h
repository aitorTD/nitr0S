// lanzador — el dueño de la pila de pantallas y de los invariantes.
//
// Trata UN ERROR DEVUELTO Y UN PLAZO AGOTADO EXACTAMENTE IGUAL: deja la app,
// pinta una pantalla legible con el código y la app culpable, escribe el
// registro y el sistema SIGUE.
//
// Y el invariante que manda sobre todo: un fallo de app NUNCA debe impedir
// dormir. Por eso los cerrojos de vigilia son del sistema, no de la app.
#ifndef NITR0S_LANZADOR_H
#define NITR0S_LANZADOR_H

#include "app.h"
#include "arbitro.h"
#include "render.h"
#include "trozos.h"

// Dieciséis ranuras, que son cuatro filas de la rejilla de inicio. Hay catorce apps: caben
// dos más sin volver a tocar esto.
#define N0_MAX_APPS 16
#define N0_MAX_PILA 8
#define N0_CUARENTENA 2  // dos fallos consecutivos: umbral único del proyecto

// Presupuestos de reloj por gancho, en microsegundos. Son CIFRAS DE DISEÑO, no
// medidas: se instrumentan desde el primer día y se ajustan con datos.
#define N0_PRESUP_ARRANCAR_US 50000
#define N0_PRESUP_EVENTO_US 50000
#define N0_PRESUP_VOLVER_US 20000
#define N0_PRESUP_DATOS_US 50000
#define N0_PRESUP_PARAR_US 20000
#define N0_PRESUP_PINTAR_US 10000

typedef struct {
    const n0_app_t *app;
    uint8_t fallos_seguidos;
    bool en_cuarentena;
    uint32_t us_peor[6];  // peor tiempo visto por gancho, para el diagnóstico
} n0_ranura_t;

typedef struct {
    n0_ranura_t apps[N0_MAX_APPS];
    int n_apps;

    int pila[N0_MAX_PILA];  // índices de app
    int n_pila;

    n0_ctx_t ctx[N0_MAX_APPS];

    // El contexto del shell, para lo que hace el lanzador por su cuenta y no
    // por cuenta de ninguna app. Sin arena: el shell no reserva nada.
    n0_ctx_t propio;

    // Último fallo, para la pantalla de error y para el diagnóstico.
    n0_err_t ultimo_err;
    const char *ultima_app;
    const char *ultimo_gancho;

    // Los cerrojos de vigilia los posee el SISTEMA, nunca la app: el árbitro
    // es su dueño y el lanzador se los quita al abandonarla. Sin árbitro
    // conectado el lanzador sigue funcionando, que es lo que permite probarlo
    // aislado.
    n0_arbitro_t *arbitro;
    const n0_servicios_t *sv;

    // La pantalla de inicio es del LANZADOR, no una app. Con la pila vacía es
    // lo que se pinta y lo que recibe los eventos, así que «atrás» desde una
    // app lleva a un sitio con sentido en vez de a una pantalla de error.
    int16_t sel_inicio;  // el SITIO en la rejilla, no el número de la app
    int16_t elegida;     // la que se abrió desde ahí, o -1: al volver, el cursor va con ella
    bool error_pendiente;  // se enseña una vez y se descarta al pulsar
    uint64_t (*ahora_us)(void);
    // Tiempo que se ha ido en esperar a la tarjeta. No es de la app, así que no
    // cuenta en su plazo: una tarjeta SD se para cien milisegundos cuando quiere,
    // y eso cerraba la app como si se hubiera colgado (APP-04, 22-12-2026).
    uint64_t us_ajenos;
} n0_lanzador_t;

typedef enum {
    N0_CARGA_OK = 0,
    N0_CARGA_SIN_SITIO,
    N0_CARGA_API_FUERA_DE_RANGO,
    N0_CARGA_CAP_DESCONOCIDA,
    N0_CARGA_SIN_PINTAR,
} n0_carga_t;

void n0_lanzador_init(n0_lanzador_t *l, const n0_servicios_t *sv, uint64_t (*ahora_us)(void));

// Conecta el árbitro. A partir de aquí, abandonar una app le quita sus
// cerrojos de vigilia, que es lo que hace cierto que un fallo de app NUNCA
// pueda impedir dormir.
void n0_lanzador_arbitro(n0_lanzador_t *l, n0_arbitro_t *a);

// Carga una app. Comprueba api_required contra el rango y que no pida
// capacidades que no existen: se RECHAZA al cargar, no al llamar.
n0_carga_t n0_cargar(n0_lanzador_t *l, const n0_app_t *app, void *arena, size_t arena_n);

n0_err_t n0_abrir(n0_lanzador_t *l, const char *app_id, bool frio);
n0_err_t n0_evento(n0_lanzador_t *l, const n0_evento_t *ev);
n0_err_t n0_cerrar(n0_lanzador_t *l);  // desenrolla una pantalla

// Desenrolla la pila ENTERA sin preguntar: batería baja, app que se porta mal,
// volver a dormir. No pregunta y no puede fallar.
void n0_desenrollar(n0_lanzador_t *l);

// Pinta la app de arriba de la pila, o la pantalla de error si no hay nada que
// pintar. Nunca devuelve un lienzo sin pintar.
void n0_pintar(n0_lanzador_t *l, n0_lienzo_t *lz, const n0_maqueta_t *m);

int n0_activa(const n0_lanzador_t *l);  // índice de app activa, -1 si ninguna

// EL ORDEN DE LAS APPS, en un número. De cada app, cuántas de las que ya estaban antes que
// ella en el registro van detrás; todo junto en base factorial. Así cero es el orden de
// fábrica, cualquier número es un orden válido, y una app que venga con una versión nueva
// sale la última sin tocar lo que se eligió. Los gustos son de 31 bits y ahí caben doce
// apps: las demás van en otro (N0_GUSTO_ORDEN2).
void n0_orden_leer(uint64_t v, int n, uint8_t out[N0_MAX_APPS]);
uint64_t n0_orden_escribir(const uint8_t *orden, int n);
uint64_t n0_orden_gusto(n0_ctx_t *c);
void n0_orden_gusto_poner(n0_ctx_t *c, uint64_t v);
// Las que no tienen ficha no están en la tienda y no se quitan: Ajustes, que sin ella no habría
// por dónde volver a poner las demás, y lo que se abre desde Ajustes.
bool n0_app_quitable(const n0_app_t *a);
// ¿Está puesta en el inicio la app número `i`? `cambiadas` es N0_GUSTO_APPS: un bit por cada
// una que no está como vino de fábrica. Los apartados de Ajustes, nunca.
bool n0_app_puesta(const n0_app_t *a, int i, uint32_t cambiadas);
// Moverse por una rejilla de `n` celdas con las cuatro direcciones.
int16_t n0_rejilla_mover(int16_t sel, int16_t n, uint8_t accion, int16_t paso);

// El último árbol que se pintó, sea de una app o de la pantalla de inicio.
// Lo usa el táctil para saber dónde están las acciones: las zonas las dice el
// FIRMWARE, no se inventan fuera. Así tocar una etiqueta hace lo que la
// etiqueta dice, también cuando la maqueta cambie.
const n0_vista_t *n0_ultima_vista(void);
// La pantalla de apagado con los trozos elegidos en Ajustes. Falso si no hay ninguno, y
// entonces va la portada. `filas` es sitio para N0_HOJA_FILAS_TOTAL, que no se queda.
#define N0_HOJA_FILAS 40
#define N0_HOJA_FILAS_TOTAL (N0_HOJA_FILAS * N0_TROZOS_APAGADO)
bool n0_pintar_apagado(n0_lanzador_t *l, n0_lienzo_t *lz, const n0_maqueta_t *m, const char *version,
                       n0_trozo_fila_t *filas);
#endif

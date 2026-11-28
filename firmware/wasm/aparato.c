// El aparato dentro del navegador.
//
// Expone a JavaScript lo mismo que el aparato de verdad expone al mundo: una
// pantalla que mirar y unos botones que pulsar. Nada más. El núcleo, el
// lanzador, el árbitro, las apps y el renderizador son LOS MISMOS FICHEROS que
// se compilan para el simulador y que irán en el Xteink.
//
// Lo que no viene de serie en un navegador, y por tanto entra por la costura:
// el reloj (lo pone JavaScript) y la red (fetch, desde el lado de JS).
#include <stdint.h>

#include "../nucleo/almacen.h"
#include "../nucleo/lanzador.h"

#define ANCHO 800
#define ALTO 480

extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_estado;
extern const n0_maqueta_t n0_maqueta_densa;
void n0_listas_fijar_fpp(n0_ctx_t *c, int16_t fpp);

// JavaScript da la hora: el navegador la tiene y el núcleo no debe pedirla por
// su cuenta a nadie.
extern uint64_t js_ahora_us(void);

static uint8_t g_bits[((ANCHO + 7) / 8) * ALTO];
static uint8_t g_log[32 * 1024];
static uint8_t g_valores[16 * 1024];
static char g_arena[3][4096];

static n0_almacen_t AL;
static n0_lanzador_t LA;
static n0_arbitro_t AR;
static n0_contabilidad_t CO;
static n0_lienzo_t LZ;
static n0_servicios_t SV;

static n0_dueno_t dueno(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

static n0_err_t sv_bateria(n0_ctx_t *c, int *pct, int *mv) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    // En el móvil no hay celda que medir, y decir un número inventado sería
    // peor que decir la verdad: se declara lo que es.
    *pct = 100;
    *mv = 0;
    return N0_OK;
}

static n0_err_t sv_diag(n0_ctx_t *c, const char **ultimo, uint32_t *reinicios) {
    if (!(c->capacidades & N0_CAP_DIAG)) return N0_ERR_SIN_CAP;
    *ultimo = "ninguno";
    *reinicios = 0;
    return N0_OK;
}

// --- Lo que ve JavaScript ----------------------------------------------------

__attribute__((export_name("ancho"))) int ancho(void) { return ANCHO; }
__attribute__((export_name("alto"))) int alto(void) { return ALTO; }
__attribute__((export_name("pantalla"))) uint8_t *pantalla(void) { return g_bits; }
__attribute__((export_name("pantalla_bytes"))) int pantalla_bytes(void) {
    return ((ANCHO + 7) / 8) * ALTO;
}

// El registro de salida, para que JS lo suba al servidor.
__attribute__((export_name("registro"))) uint8_t *registro(void) { return AL.log; }
__attribute__((export_name("registro_n"))) int registro_n(void) { return (int)AL.n; }
__attribute__((export_name("entidades"))) int entidades(void) { return AL.fus.n; }

// Zona donde JS deja lo que baja del servidor antes de fusionarlo.
static uint8_t g_entrada[64 * 1024];
__attribute__((export_name("entrada"))) uint8_t *entrada(void) { return g_entrada; }
__attribute__((export_name("entrada_cap"))) int entrada_cap(void) { return (int)sizeof(g_entrada); }

// Restaurar el registro propio al recargar la página. Sin esto, el móvil
// perdería lo que hubiera escrito sin sincronizar, que es justo lo que un
// aparato offline no puede permitirse.
__attribute__((export_name("cargar_registro"))) int cargar_registro(int n) {
    if (n <= 0 || (unsigned)n > sizeof(g_entrada)) return 0;
    size_t valido = n0_almacen_cargar(&AL, g_entrada, (size_t)n);
    n0_fusion_ordenar(&AL.fus);
    return (int)valido;
}

__attribute__((export_name("recibir"))) void recibir(int n) {
    if (n > 0 && (unsigned)n <= sizeof(g_entrada)) {
        n0_almacen_recibir(&AL, g_entrada, (size_t)n);
        n0_fusion_ordenar(&AL.fus);
    }
}

static void fijar_fpp(void) {
    int a = n0_activa(&LA);
    if (a >= 0 && LA.apps[LA.pila[LA.n_pila - 1]].app == &n0_app_listas)
        n0_listas_fijar_fpp(&LA.ctx[a], n0_filas_por_pagina(&n0_maqueta_densa, ALTO));
}

__attribute__((export_name("pintar"))) void pintar(void) {
    n0_lienzo_init(&LZ, g_bits, ANCHO, ALTO);
    n0_pintar(&LA, &LZ, &n0_maqueta_densa);
}

__attribute__((export_name("arrancar"))) void arrancar(uint32_t device_id) {
    n0_almacen_init(&AL, g_log, sizeof(g_log), device_id, dueno, g_valores, sizeof(g_valores));
    n0_almacen_activar(&AL);

    SV = N0_SERVICIOS_ALMACEN;
    SV.bateria = sv_bateria;
    SV.diag = sv_diag;

    n0_lanzador_init(&LA, &SV, js_ahora_us);
    n0_arbitro_init(&AR, &CO, js_ahora_us);
    n0_lanzador_arbitro(&LA, &AR);
    n0_arbitro_despertar(&AR, N0_DESPERTAR_BOTON);

    const n0_app_t *apps[3] = {&n0_app_listas, &n0_app_tests, &n0_app_estado};
    for (int i = 0; i < 3; i++) n0_cargar(&LA, apps[i], g_arena[i], sizeof(g_arena[i]));
    pintar();  // arranca en la pantalla de inicio del lanzador
}

// 0 listas, 1 tests, 2 estado
__attribute__((export_name("abrir"))) void abrir(int cual) {
    const char *ids[3] = {"listas", "tests", "estado"};
    if (cual < 0 || cual > 2) return;
    n0_abrir(&LA, ids[cual], true);
    fijar_fpp();
    pintar();
}

__attribute__((export_name("pulsar"))) void pulsar(int accion, int repeticiones) {
    n0_evento_t ev = {N0_EV_ACCION, (uint8_t)accion, (uint8_t)(repeticiones > 0 ? repeticiones : 1), 0};
    n0_evento(&LA, &ev);
    fijar_fpp();
    pintar();
}

__attribute__((export_name("hay_app"))) int hay_app(void) { return n0_activa(&LA) >= 0; }

// La barra de acciones de la pantalla ACTUAL, sea de una app o del inicio.
// El táctil la necesita para que tocar una etiqueta haga lo que la etiqueta
// dice: las zonas las dice el FIRMWARE, no se inventan en JavaScript, así que
// siguen cuadrando cuando la maqueta cambie.
__attribute__((export_name("barra_n"))) int barra_n(void) {
    const n0_vista_t *v = n0_ultima_vista();
    int n = 0;
    for (int16_t k = 0; k < v->n; k++)
        if (v->nodos[k].tipo == N0_NODO_ACCION) n++;
    return n;
}

__attribute__((export_name("barra_accion"))) int barra_accion(int hueco) {
    const n0_vista_t *v = n0_ultima_vista();
    int n = 0;
    for (int16_t k = 0; k < v->n; k++) {
        if (v->nodos[k].tipo != N0_NODO_ACCION) continue;
        if (n == hueco) return v->nodos[k].accion;
        n++;
    }
    return -1;
}

// Dónde empieza la barra en píxeles, para que el táctil sepa qué franja es.
__attribute__((export_name("barra_y"))) int barra_y(void) {
    return ALTO - n0_maqueta_densa.margen_y - n0_maqueta_densa.alto_barra;
}
__attribute__((export_name("margen_x"))) int margen_x(void) { return n0_maqueta_densa.margen_x; }

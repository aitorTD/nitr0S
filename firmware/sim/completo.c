// Recorrido completo: las apps, el lanzador, el árbitro y la sincronización
// EN UNA SOLA EJECUCIÓN, contra el servidor de verdad.
//
// Hasta ahora las apps se probaban en un sitio y la sincronización en otro.
// Las piezas estaban todas, pero «el simulador ejecuta las tres apps de v1 de
// extremo a extremo CONTRA EL SERVIDOR REAL», que es lo que pide la Puerta 1,
// exige que sea el mismo recorrido. Esto es esa costura.
#define _POSIX_C_SOURCE 200112L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../nucleo/diario.h"
#include "../nucleo/lanzador.h"
#include "../apps/registro.h"
#include "../nucleo/sinc.h"
#include "pbm.h"

#include "../nucleo/panel.h"

#define ANCHO N0_PANEL_ANCHO
#define ALTO N0_PANEL_ALTO

extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_estado;
extern const n0_servicios_t ALMACEN_FALSO;
extern const n0_maqueta_t n0_maqueta_densa;
const n0_transporte_t *transporte_http(const char *host, const char *puerto);
int provision_leer(const char *ruta, uint64_t *device_id, uint8_t *secreto, size_t cap, size_t *n);

static uint64_t ahora_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)(ts.tv_nsec / 1000);
}

static int64_t ahora_s_real(void) { return (int64_t)time(NULL); }

static n0_dueno_t dueno(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

// El sistema del simulador. En el aparato esto es el arranque del firmware.
static struct {
    n0_almacen_t al;
    n0_sinc_t sinc;
    const n0_transporte_t *tr;
    n0_arbitro_t arb;
    n0_contabilidad_t cont;
    int ciclos;
    int ciclos_ok;
} SIS;

static uint8_t g_log[64 * 1024];
static uint8_t g_valores[32 * 1024];
static uint8_t g_bits[((ANCHO + 7) / 8) * ALTO];

// sync_forzar de verdad: lo que la app de Estado llama al pulsar «Sincronizar».
// La app no sabe nada de sobres ni de HMAC; solo pide que se sincronice, y el
// árbitro puede decir que no.
static n0_err_t sv_sync_forzar(n0_ctx_t *c, ...) { (void)c; return N0_ERR_SIN_CAP; }

// Cuándo fue la última sincronización buena, para el pie del tablero.
static time_t g_ultima_sinc;

static n0_err_t sync_forzar_real(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_SYNC_FORCE)) return N0_ERR_SIN_CAP;
    if (!n0_arbitro_bateria_da(&SIS.arb)) {
        printf("    el árbitro deniega la radio (batería %d%%, fallos %u)\n",
               SIS.arb.bateria_pct, SIS.cont.fallos_sinc_seguidos);
        return N0_ERR_ESTADO;
    }
    // Un cerrojo con NOMBRE y con caducidad mientras dura la radio.
    int cer = n0_cerrojo_pedir(&SIS.arb, "sinc", 10000);
    SIS.ciclos++;
    n0_sinc_res_t r = n0_sinc_ciclo(&SIS.sinc, &SIS.al, SIS.tr);
    n0_cerrojo_soltar(&SIS.arb, cer);
    n0_arbitro_sinc_resultado(&SIS.arb, r == N0_SINC_OK);
    printf("    sincronización: %s (HTTP %d), %d entidades\n",
           n0_sinc_str(r), SIS.sinc.ultimo_http, SIS.al.fus.n);
    if (r != N0_SINC_OK) return N0_ERR_ESTADO;
    SIS.ciclos_ok++;
    g_ultima_sinc = time(NULL);
    return N0_OK;
}

// La hora del tablero, igual que en el aparato pero con el reloj del
// anfitrión. Está aquí y no en el núcleo por lo mismo que allí: una fecha en
// español necesita un calendario y un huso, y el núcleo no incluye <time.h>.
//
// Si esto no existiera, el simulador enseñaría "--:--" y «SIN SINCRONIZAR»
// mientras el aparato enseña la hora, y entonces mirar el simulador dejaría de
// servir para saber qué se ve en la pantalla, que es para lo que está.
static const char *DIAS[7] = {"Domingo", "Lunes",   "Martes", "Miércoles",
                              "Jueves",  "Viernes", "Sábado"};
static const char *MESES_ES[12] = {"ene", "feb", "mar", "abr", "may", "jun",
                                   "jul", "ago", "sep", "oct", "nov", "dic"};

static n0_err_t tablero_hora_real(n0_ctx_t *c, n0_tablero_hora_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    out->hora[0] = out->fecha[0] = 0;
    out->sinc_min = -1;
    time_t ahora = time(NULL);
    // El anfitrión siempre tiene hora de pared, así que aquí nunca es 0. En el
    // aparato sí puede serlo, y el tablero tiene que saber enseñarse sin ella.
    out->ahora_s = (int64_t)ahora;
    struct tm t;
    out->desfase_s = 0;
    if (localtime_r(&ahora, &t)) {
        struct tm g;
        gmtime_r(&ahora, &g);
        int dias = t.tm_yday == g.tm_yday ? 0 : t.tm_year > g.tm_year || (t.tm_year == g.tm_year && t.tm_yday > g.tm_yday) ? 1 : -1;
        out->desfase_s = ((dias * 24 + t.tm_hour - g.tm_hour) * 60 + t.tm_min - g.tm_min) * 60;
        snprintf(out->hora, sizeof(out->hora), "%02d:%02d", t.tm_hour, t.tm_min);
        snprintf(out->fecha, sizeof(out->fecha), "%s, %d %s %d", DIAS[t.tm_wday],
                 t.tm_mday, MESES_ES[t.tm_mon], t.tm_year + 1900);
    }
    if (g_ultima_sinc > 0 && ahora >= g_ultima_sinc)
        out->sinc_min = (int32_t)((ahora - g_ultima_sinc) / 60);
    return N0_OK;
}

static n0_err_t sync_estado_real(n0_ctx_t *c, n0_sync_estado_t *out) {
    if (!(c->capacidades & N0_CAP_SYNC_STATUS)) return N0_ERR_SIN_CAP;
    if (SIS.ciclos_ok == 0) {
        *out = N0_SYNC_NUNCA;
    } else if (SIS.sinc.enviado_bytes < SIS.al.n) {
        *out = N0_SYNC_PENDIENTE;
    } else {
        *out = N0_SYNC_AL_DIA;
    }
    return N0_OK;
}

int completo(const char *provision, const char *host, const char *puerto, const char *dir) {
    uint64_t device_id = 0;
    uint8_t secreto[64];
    size_t n_sec = 0;
    if (provision_leer(provision, &device_id, secreto, sizeof(secreto), &n_sec) != 0) return 2;
    printf("aparato %llu\n", (unsigned long long)device_id);

    n0_almacen_init(&SIS.al, g_log, sizeof(g_log), device_id, dueno, g_valores, sizeof(g_valores));
    n0_almacen_activar(&SIS.al);
    // Los números ya gastados en otra ejecución no se repiten: el servidor los daría por vistos.
    SIS.al.lamport = 1000;
    n0_sinc_init(&SIS.sinc, device_id, 2001, secreto, n_sec);
    SIS.tr = transporte_http(host, puerto);
    memset(&SIS.cont, 0, sizeof(SIS.cont));
    n0_arbitro_init(&SIS.arb, &SIS.cont, ahora_us);
    n0_arbitro_despertar(&SIS.arb, N0_DESPERTAR_BOTON);

    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.sync_forzar = sync_forzar_real;
    sv.sync_estado = sync_estado_real;
    sv.tablero_hora = tablero_hora_real;
    sv.bateria = ALMACEN_FALSO.bateria;
    sv.diag = ALMACEN_FALSO.diag;
    sv.libros_n = ALMACEN_FALSO.libros_n;
    sv.libros_info = ALMACEN_FALSO.libros_info;
    sv.libros_texto = ALMACEN_FALSO.libros_texto;
    sv.libros_marcar = ALMACEN_FALSO.libros_marcar;
    sv.libros_portada = ALMACEN_FALSO.libros_portada;
    // Y un banco de preguntas de mentira, para poder recorrer la app de Test
    // sin tarjeta ni servidor. Ver sim/almacen_falso.c.
    sv.banco_bytes = ALMACEN_FALSO.banco_bytes;
    sv.banco_por_que = ALMACEN_FALSO.banco_por_que;
    // El wifi de mentira, para que la pantalla que elige la red de casa se
    // pueda recorrer sin radio. Ver sim/almacen_falso.c.
    sv.wifi_estado = ALMACEN_FALSO.wifi_estado;
    sv.wifi_permitir = ALMACEN_FALSO.wifi_permitir;
    sv.wifi_buscar = ALMACEN_FALSO.wifi_buscar;
    sv.wifi_n = ALMACEN_FALSO.wifi_n;
    sv.wifi_info = ALMACEN_FALSO.wifi_info;
    sv.wifi_conectar = ALMACEN_FALSO.wifi_conectar;
    sv.wifi_ultimo = ALMACEN_FALSO.wifi_ultimo;
    sv.gusto = ALMACEN_FALSO.gusto;
    (void)sv_sync_forzar;

    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, ahora_us);
    n0_lanzador_arbitro(&l, &SIS.arb);
    if (n0_registrar_apps(&l) != n0_apps_n()) return 1;
    // Una app puesta aquí antes de que el panel supiera de esto: se lo cuenta el aparato.
    sv.gusto(&l.propio, N0_GUSTO_APPS, 1 << 12);
    n0_compartidos_al_dia(&l);

    n0_lienzo_t lz;
    char ruta[512];
    int f = 0;
#define PINTAR(nombre)                                                        \
    do {                                                                      \
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);                             \
        n0_pintar(&l, &lz, &n0_maqueta_densa);                                \
        snprintf(ruta, sizeof(ruta), "%s/c%02d-%s.pbm", dir, ++f, nombre);    \
        n0_pbm_escribir(&lz, ruta);                                           \
    } while (0)

    // 1. Primer arranque: el aparato no ha hablado nunca con el servidor.
    printf("\n[1] Listas antes de sincronizar\n");
    n0_abrir(&l, "listas", true);
    n0_apps_fijar_fpp(&l, n0_filas_por_pagina(&n0_maqueta_densa, ALTO));
            n0_apps_fijar_caja(&l, &n0_maqueta_densa, ANCHO, ALTO);
    PINTAR("listas-vacia");
    printf("    %d entidades, estado vacío diseñado\n", SIS.al.fus.n);
    n0_cerrar(&l);

    // 2. Estado: el autor pulsa «Sincronizar».
    printf("\n[2] Estado, y se pulsa Sincronizar\n");
    n0_abrir(&l, "estado", true);
    PINTAR("estado-antes");
    // «Sincronizar» va detrás de «Wifi».
    n0_evento_t baja = {N0_EV_ACCION, N0_ACT_DERECHA, 1, 0};
    n0_evento(&l, &baja);
    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    n0_evento(&l, &ev);  // y dentro, «Sincronizar ahora» es la primera
    if (n0_evento(&l, &ev) != N0_OK) {
        printf("    FALLO: la sincronización desde la app no funcionó\n");
        return 1;
    }
    PINTAR("estado-despues");
    n0_cerrar(&l);

    // 3. Listas otra vez: ahora tiene lo que escribió la consola.
    printf("\n[3] Listas después de sincronizar\n");
    n0_abrir(&l, "listas", true);
    n0_apps_fijar_fpp(&l, n0_filas_por_pagina(&n0_maqueta_densa, ALTO));
            n0_apps_fijar_caja(&l, &n0_maqueta_densa, ANCHO, ALTO);
    PINTAR("listas-con-datos");
    int tras_bajar = SIS.al.fus.n;
    printf("    %d entidades bajadas del servidor\n", tras_bajar);
    if (tras_bajar == 0) {
        printf("    FALLO: no bajó nada del servidor\n");
        return 1;
    }

    // Lo que se ha cambiado en el panel: el tema y las apps.
    n0_compartidos_al_dia(&l);
    printf("    tema: %s; apps:", n0_tema(sv.gusto(&l.propio, N0_GUSTO_TEMA, -1))->nombre);
    for (int i = 0; i < n0_apps_n(); i++)
        if (n0_inicio_tiene(&l.propio, i)) printf(" %s", n0_apps_app(i)->id);
    printf("\n");

    // 4. Se marca algo: eso escribe en el registro de salida.
    printf("\n[4] Se marca un ítem desde el aparato\n");
    size_t antes = SIS.al.n;
    n0_evento_t marcar = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    n0_evento(&l, &marcar);
    PINTAR("listas-marcado");
    printf("    el registro de salida pasa de %zu a %zu bytes\n", antes, SIS.al.n);
    if (SIS.al.n <= antes) {
        printf("    FALLO: marcar no escribió en el registro\n");
        return 1;
    }
    n0_cerrar(&l);

    // Y se lee un rato: el diario lo cuenta aquí en C y las estadísticas del panel lo leen en Go.
    n0_almacen_reloj(ahora_s_real, NULL);
    n0_diario_sumar(N0_DIARIO_LECTURA_S, 754);
    n0_diario_sumar(N0_DIARIO_PAGINAS, 312);
    n0_diario_sumar(N0_DIARIO_COMPRA, 3);
    n0_diario_terminado("Los pazos de Ulloa");
    n0_diario_publicar();

    // 5. Y se vuelve a sincronizar: eso sube la marca.
    printf("\n[5] Estado, se sincroniza otra vez y sube la marca\n");
    n0_abrir(&l, "estado", true);
    n0_evento(&l, &baja);
    n0_evento(&l, &ev);
    if (n0_evento(&l, &ev) != N0_OK) {
        printf("    FALLO: el segundo ciclo no funcionó\n");
        return 1;
    }
    PINTAR("estado-al-dia");
    n0_cerrar(&l);
    if (SIS.sinc.enviado_bytes < SIS.al.n) {
        printf("    FALLO: quedó algo sin subir\n");
        return 1;
    }
    printf("    todo subido: %zu de %zu bytes\n", SIS.sinc.enviado_bytes, SIS.al.n);

    // 6. Y el invariante: al terminar, el aparato puede dormir.
    n0_desenrollar(&l);
    n0_decision_t d = n0_arbitro_evaluar(&SIS.arb);
    printf("\n[6] Al terminar, el árbitro decide: %s\n", n0_decision_str(d));
    if (d == N0_SEGUIR) {
        printf("    FALLO: el aparato no puede dormir\n");
        return 1;
    }
    n0_arbitro_dormir(&SIS.arb, d);
    printf("    %u ms despierto, %u sueños forzados, %d ciclos de sincronización\n",
           SIS.cont.ms_despierto_total, SIS.cont.suenos_forzados, SIS.ciclos);

    printf("\n%d fotogramas en %s\n", f, dir);
    printf("recorrido completo correcto: apps, lanzador, árbitro y sincronización "
           "en una sola ejecución contra el servidor de verdad\n");
    return 0;
}

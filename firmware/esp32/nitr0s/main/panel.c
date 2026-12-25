// panel — UC8279 por SPI. El porqué de cada orden, en diseno/fantasmas-y-refresco.md y en
// diseno/dossier-hardware.md, F-35 a F-41.
#include "panel.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "panel";

static spi_device_handle_t g_spi;
static bool g_listo;

const char *panel_err_str(panel_err_t e) {
    switch (e) {
        case PANEL_OK: return "PAN-00";
        case PANEL_SIN_MAPA: return "PAN-01";
        case PANEL_SIN_BUS: return "PAN-02";
        case PANEL_COLGADO: return "PAN-03";
        default: return "PAN-??";
    }
}

bool panel_listo(void) { return g_listo; }

#if !PANEL_MAPEADO
// NO SE TOCA NADA: ni el bus, ni una pata, ni el reset.
panel_err_t panel_init(void) {
    ESP_LOGE(ETQ, "sin mapa de patas: el panel no se toca. Falta rellenar PATA_PANEL_* en patas.h.");
    return PANEL_SIN_MAPA;
}
panel_err_t panel_pintar(const uint8_t *b) { (void)b; return PANEL_SIN_MAPA; }
panel_err_t panel_pintar_limpiando(const uint8_t *b) { (void)b; return PANEL_SIN_MAPA; }
panel_err_t panel_pintar_rapido(const uint8_t *b, n0_rect_t v) { (void)b; (void)v; return PANEL_SIN_MAPA; }
panel_err_t panel_sembrar(const uint8_t *b) { (void)b; return PANEL_SIN_MAPA; }
panel_err_t panel_calibrar(int p) { (void)p; return PANEL_SIN_MAPA; }
panel_err_t panel_esperar(void) { return PANEL_SIN_MAPA; }
void panel_reposar(int ms) { (void)ms; }
void panel_dormir(void) {}
#else

// --- Órdenes del UC8279 ------------------------------------------------------
#define CMD_PSR 0x00        // ajustes del panel
#define CMD_POF 0x02        // apagar
#define CMD_PFS 0x03        // secuencia de apagado
#define CMD_PON 0x04        // encender
#define CMD_DSLP 0x07       // sueño profundo
#define CMD_DTM1 0x10       // datos, plano VIEJO
#define CMD_DRF 0x12        // refrescar
#define CMD_DTM2 0x13       // datos, plano NUEVO
#define CMD_CDI 0x50        // intervalo de borde
#define CMD_TRES 0x61       // resolución
#define CMD_GSST 0x65       // comienzo de puerta y fuente
#define CMD_PTL 0x90        // ventana parcial
#define CMD_PTIN 0x91       // entrar en la ventana
#define CMD_PTOUT 0x92      // salir de ella
#define CMD_CCSET 0xE0      // cascada / salida
#define CMD_GATE_SCAN 0xE1  // barrido de puertas
#define CMD_TSSET 0xE5      // temperatura forzada

// El bit 5 del PSR a cero: la forma de onda sale de la OTP del panel. A uno espera una tabla
// que nadie le manda, y BUSY no se suelta nunca (F-37).
static const uint8_t PSR[] = {0x17, 0x4D};
#define PFS_VAL 0x20
#define GATE_SCAN 0x02
#define CCSET_VAL 0x02

// Las dos formas de onda. La completa lleva cada píxel a negro y a blanco varias veces; la
// rápida va directa, y por eso deja restos.
typedef struct { uint8_t cdi, tsset; } onda_t;
static const onda_t COMPLETA = {0x97, 0x1E}, RAPIDA = {0xD7, 0x5A};

#define BLANCO 0xFF
#define TINTA 0x00

// --- El bus ------------------------------------------------------------------

// LA LÍNEA DE OCUPADO, baja mientras el panel trabaja. Se espera con una interrupción: mirándola
// cada tic se perdían hasta diez milisegundos en cada espera, y son tres por refresco.
static SemaphoreHandle_t g_libre;

static void IRAM_ATTR al_soltar(void *nada) {
    (void)nada;
    BaseType_t otra = pdFALSE;
    xSemaphoreGiveFromISR(g_libre, &otra);
    if (otra) portYIELD_FROM_ISR();
}

static bool ocupado_esperar(void) {
    const int64_t limite = esp_timer_get_time() + PANEL_ESPERA_MS * 1000LL;
    xSemaphoreTake(g_libre, 0);
    gpio_intr_enable(PATA_PANEL_OCUPADO);
    bool libre;
    // El plazo corto es la red: si la interrupción se perdiera, se mira igual.
    while (!(libre = gpio_get_level(PATA_PANEL_OCUPADO) != 0) && esp_timer_get_time() < limite)
        xSemaphoreTake(g_libre, pdMS_TO_TICKS(50));
    gpio_intr_disable(PATA_PANEL_OCUPADO);
    if (!libre) ESP_LOGE(ETQ, "el panel no soltó la línea de ocupado en %d ms", PANEL_ESPERA_MS);
    return libre;
}

// Que el panel COJA la línea, o sea que ha empezado. Sin esto se da por acabado lo que no había
// empezado, y apagarlo a medias congela la pantalla en negativo (F-39).
static bool ocupado_empezar(int tope_ms) {
    const int64_t t0 = esp_timer_get_time();
    while (gpio_get_level(PATA_PANEL_OCUPADO) != 0) {
        const int64_t us = esp_timer_get_time() - t0;
        if (us > tope_ms * 1000LL) return false;
        if (us > 2000) vTaskDelay(1);
    }
    return true;
}

static bool enviar(bool es_orden, const uint8_t *datos, size_t n) {
    gpio_set_level(PATA_PANEL_DC, es_orden ? 0 : 1);
    spi_transaction_t t = {0};
    t.length = n * 8;
    t.tx_buffer = datos;
    return spi_device_polling_transmit(g_spi, &t) == ESP_OK;
}

static bool orden(uint8_t c) { return enviar(true, &c, 1); }
static bool orden_con(uint8_t c, const uint8_t *datos, size_t n) { return orden(c) && enviar(false, datos, n); }
static bool orden_1(uint8_t c, uint8_t v) { return orden_con(c, &v, 1); }

// Las filas van en tandas: cada transacción cuesta lo suyo, y son seiscientas. En la interna,
// que es de donde sale el DMA.
static uint8_t g_lote[40 * PANEL_FILA_BYTES];
static size_t g_lote_n;

static bool lote_vaciar(void) {
    const size_t n = g_lote_n;
    g_lote_n = 0;
    return n == 0 || enviar(false, g_lote, n);
}
static uint8_t *lote_hueco(size_t n) {
    if (g_lote_n + n > sizeof(g_lote) && !lote_vaciar()) return NULL;
    g_lote_n += n;
    return g_lote + g_lote_n - n;
}

// --- Los planos --------------------------------------------------------------
//
// EL PANEL TRABAJA CON DOS: el nuevo, que es lo que se va a ver, y el viejo, contra el que
// compara. No pasa solo de uno a otro al acabar: hay que escribirlo (F-38b).
//
// Aquí se guarda, ya traspuesto, lo que hay en el cristal. De ahí salen las dos copias, y con él
// se puede volver a contar al controlador lo que enseña si ha perdido la memoria.
static uint8_t *g_plano;     // PANEL_PLANO_BYTES, solo las puertas que se ven
static bool g_plano_vale;    // es lo que hay en el cristal
static bool g_viejo_vale;    // y el controlador lo tiene en su plano viejo

// Un plano entero. Las puertas que no se ven, en blanco; las otras, `g_plano` con `mascara`, o
// `liso` si no se quiere imagen.
static bool plano_entero(uint8_t cual, bool imagen, uint8_t v) {
    if (!orden(cual)) return false;
    g_lote_n = 0;
    for (int g = 0; g < PANEL_PUERTAS_DIR; g++) {
        uint8_t *h = lote_hueco(PANEL_FILA_BYTES);
        if (!h) return false;
        const int vis = g - PANEL_PUERTA_PRIMERA;
        const bool se_ve = vis >= 0 && vis < PANEL_PUERTAS_VIS;
        if (!imagen || !se_ve) {
            memset(h, imagen ? BLANCO : v, PANEL_FILA_BYTES);
            continue;
        }
        memcpy(h, g_plano + (size_t)vis * PANEL_FILA_BYTES, PANEL_FILA_BYTES);
        if (v) for (int i = 0; i < PANEL_FILA_BYTES; i++) h[i] ^= v;
    }
    return lote_vaciar();
}
static bool plano_imagen(uint8_t cual) { return plano_entero(cual, true, 0); }
static bool plano_negativo(uint8_t cual) { return plano_entero(cual, true, 0xFF); }
static bool plano_liso(uint8_t cual, uint8_t v) { return plano_entero(cual, false, v); }

// LA VENTANA, en puertas y fuentes: ver panel_caja_t. PTIN no va nunca sin su PTL: sin ventana, el
// barrido rápido corre entero y no revela nada (F-38).
static bool ventana(const panel_caja_t *v) {
    const int f1 = v->f1 - 1, p0 = PANEL_PUERTA_PRIMERA + v->p0, p1 = PANEL_PUERTA_PRIMERA + v->p1 - 1;
    const uint8_t ptl[] = {(uint8_t)(v->f0 >> 8), (uint8_t)v->f0, (uint8_t)(f1 >> 8), (uint8_t)f1,
                           (uint8_t)(p0 >> 8), (uint8_t)p0, (uint8_t)(p1 >> 8), (uint8_t)p1, 0x01};
    return orden(CMD_PTIN) && orden_con(CMD_PTL, ptl, sizeof(ptl));
}

// Con la ventana puesta, el controlador espera solo sus datos: en una pulsación, dos kilobytes en
// vez de sesenta.
static bool plano_ventana(uint8_t cual, const panel_caja_t *v) {
    if (!ventana(v) || !orden(cual)) return false;
    const size_t ancho = (size_t)(v->f1 - v->f0) / 8;
    g_lote_n = 0;
    for (int g = v->p0; g < v->p1; g++) {
        uint8_t *h = lote_hueco(ancho);
        if (!h) return false;
        memcpy(h, g_plano + (size_t)g * PANEL_FILA_BYTES + v->f0 / 8, ancho);
    }
    return lote_vaciar();
}

// --- Encender y apagar -------------------------------------------------------
//
// ENCENDER SON 47 ms Y APAGAR 78, y navegando se pagaban en cada pulsación. Tras un rápido se
// queda encendido, y lo apaga panel_reposar() cuando se deja de pulsar.
static enum { APAGADO, APAGANDO, ENCENDIDO } g_corriente;
static int64_t g_ultimo_us;

static bool apagado_esperar(void) {
    if (g_corriente != APAGANDO) return true;
    g_corriente = APAGADO;
    return ocupado_esperar();
}

// Manda apagar y no espera: lo hace quien venga detrás.
static void apagar(void) {
    if (g_corriente != ENCENDIDO) return;
    g_corriente = APAGADO;
    if (orden(CMD_POF) && ocupado_empezar(5)) g_corriente = APAGANDO;
}

static panel_err_t fallo(panel_err_t e) {
    // De lo que quede en el cristal no se sabe nada: lo siguiente tiene que ser un completo.
    g_plano_vale = g_viejo_vale = false;
    apagar();
    return e;
}

static bool encender(const onda_t *o) {
    if (!orden_1(CMD_CDI, o->cdi) || !orden_1(CMD_CCSET, CCSET_VAL) || !orden_1(CMD_TSSET, o->tsset) ||
        !orden_1(CMD_PFS, PFS_VAL) || !orden_1(CMD_GATE_SCAN, GATE_SCAN) || !orden(CMD_PON))
        return false;
    g_corriente = ENCENDIDO;
    ocupado_empezar(5);
    return ocupado_esperar();
}

// El barrido. Si no llegara a empezar se sigue igual a esperar el final: más vale agotar la espera
// larga y decirlo que cortar pronto.
static int64_t g_onda_us;
static bool barrer(void) {
    g_onda_us = esp_timer_get_time();
    if (!orden(CMD_DRF)) return false;
    if (!ocupado_empezar(500)) ESP_LOGW(ETQ, "el panel no cogió la línea de ocupado tras refrescar");
    return true;
}
static bool barrido_esperar(int *ms) {
    const bool bien = ocupado_esperar();
    g_ultimo_us = esp_timer_get_time();
    *ms = (int)((g_ultimo_us - g_onda_us) / 1000);
    return bien;
}

// EL RÁPIDO NO SE ESPERA. Son 450 ms de cristal en los que el aparato puede ir leyendo la tecla
// siguiente y dibujando lo suyo. Quien vuelva a tocar el panel pasa antes por aquí.
static bool g_barriendo;
static panel_caja_t g_cambio;  // lo que falta por pasar al plano viejo
static int g_antes_ms;

static bool terminar(void) {
    if (!g_barriendo) return true;
    g_barriendo = false;
    int ms = 0;
    if (!barrido_esperar(&ms) || !plano_ventana(CMD_DTM1, &g_cambio) || !orden(CMD_PTOUT)) {
        fallo(PANEL_COLGADO);
        return false;
    }
    ESP_LOGI(ETQ, "refresco rápido: %d ms antes, %d de onda; cambian %dx%d", g_antes_ms, ms,
             g_cambio.p1 - g_cambio.p0, g_cambio.f1 - g_cambio.f0);
    return true;
}
panel_err_t panel_esperar(void) { return terminar() ? PANEL_OK : PANEL_COLGADO; }

// --- Abrir -------------------------------------------------------------------

static bool ajustar(void) {
    // 800 fuentes por 600 puertas, de las que se ven 480 desde la 120: ver panel_transponer.h.
    static const uint8_t tres[] = {PANEL_FUENTES >> 8, PANEL_FUENTES & 0xFF, PANEL_PUERTAS_DIR >> 8, PANEL_PUERTAS_DIR & 0xFF};
    static const uint8_t gsst[] = {0, 0, 0, 0};
    return orden_con(CMD_PSR, PSR, sizeof(PSR)) && orden_con(CMD_TRES, tres, sizeof(tres)) &&
           orden_con(CMD_GSST, gsst, sizeof(gsst)) && orden_1(CMD_PFS, PFS_VAL) &&
           orden_1(CMD_GATE_SCAN, GATE_SCAN) && orden_1(CMD_CDI, COMPLETA.cdi);
}

static panel_err_t abrir_bus(void) {
    // CS no va aquí: su dueño es el driver SPI.
    gpio_config_t salidas = {0};
    salidas.pin_bit_mask = (1ULL << PATA_PANEL_DC) | (1ULL << PATA_PANEL_RST);
    salidas.mode = GPIO_MODE_OUTPUT;
    gpio_config_t entradas = {0};
    entradas.pin_bit_mask = 1ULL << PATA_PANEL_OCUPADO;
    entradas.mode = GPIO_MODE_INPUT;
    entradas.intr_type = GPIO_INTR_POSEDGE;
    if (gpio_config(&salidas) != ESP_OK || gpio_config(&entradas) != ESP_OK) return PANEL_SIN_BUS;
    gpio_intr_disable(PATA_PANEL_OCUPADO);
    // El bus, una sola vez: reabrir el panel tras dormirlo no lo repite.
    if (g_spi) return PANEL_OK;

    const esp_err_t e = gpio_install_isr_service(0);
    g_libre = xSemaphoreCreateBinary();
    if ((e != ESP_OK && e != ESP_ERR_INVALID_STATE) || !g_libre ||
        gpio_isr_handler_add(PATA_PANEL_OCUPADO, al_soltar, NULL) != ESP_OK)
        return PANEL_SIN_BUS;
    gpio_intr_disable(PATA_PANEL_OCUPADO);

    // En la PSRAM, que sobra; aquí se lee y se escribe de corrido, que es como no duele.
    g_plano = heap_caps_malloc(PANEL_PLANO_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    if (!g_plano) g_plano = heap_caps_malloc(PANEL_PLANO_BYTES, MALLOC_CAP_8BIT);
    if (!g_plano) return PANEL_SIN_BUS;

    spi_bus_config_t bus = {0};
    bus.mosi_io_num = PATA_PANEL_MOSI;
    bus.miso_io_num = -1;  // el panel no contesta por SPI, solo por OCUPADO
    bus.sclk_io_num = PATA_PANEL_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = sizeof(g_lote);
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return PANEL_SIN_BUS;
    spi_device_interface_config_t dev = {0};
    dev.clock_speed_hz = PANEL_SPI_HZ;
    dev.spics_io_num = PATA_PANEL_CS;
    dev.queue_size = 1;
    return spi_bus_add_device(SPI2_HOST, &dev, &g_spi) == ESP_OK ? PANEL_OK : PANEL_SIN_BUS;
}

panel_err_t panel_init(void) {
    g_listo = false;
    g_viejo_vale = false;
    g_corriente = APAGADO;
    const panel_err_t e = abrir_bus();
    if (e != PANEL_OK) return e;

    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!ocupado_esperar()) return PANEL_COLGADO;
    if (!ajustar()) return PANEL_SIN_BUS;
    g_listo = true;
    ESP_LOGI(ETQ, "UC8279 abierto: lienzo %dx%d", N0_PANEL_ANCHO, N0_PANEL_ALTO);
    return PANEL_OK;
}

// --- Pintar ------------------------------------------------------------------

// EL ORDEN ES EL DEL FIRMWARE DE FÁBRICA (F-36): los planos, los ajustes, encender, PSR —que
// encender se lo lleva por delante— y refrescar.
static bool completo(int *ms) {
    return encender(&COMPLETA) && orden_con(CMD_PSR, PSR, sizeof(PSR)) && barrer() && barrido_esperar(ms);
}
// Con el panel libre y apagado, que es como empieza.
static bool preparar(void) {
    terminar();  // si falla da igual: esto no se fía de lo que hubiera
    apagar();
    return apagado_esperar();
}

// LA SEMILLA DEL PLANO VIEJO (F-38c). Blanca, para cuando no se sabe qué hay en el cristal. El
// negativo, para limpiar: así cada píxel pasa por una transición, el fondo también.
static panel_err_t pintar_completo(const uint8_t *bits, bool fregando) {
    if (!g_listo || !bits) return PANEL_SIN_BUS;
    if (!preparar()) return fallo(PANEL_COLGADO);
    panel_caja_t todo;
    panel_transponer(bits, g_plano, 0, PANEL_BYTES_POR_FILA, &todo);
    if (!plano_imagen(CMD_DTM2)) return fallo(PANEL_SIN_BUS);
    if (!(fregando ? plano_negativo(CMD_DTM1) : plano_liso(CMD_DTM1, BLANCO))) return fallo(PANEL_SIN_BUS);
    int ms = 0;
    if (!completo(&ms)) return fallo(PANEL_COLGADO);
    ESP_LOGI(ETQ, "refresco completo%s en %d ms", fregando ? " (fregando)" : "", ms);
    if (!plano_imagen(CMD_DTM1)) return fallo(PANEL_SIN_BUS);
    g_plano_vale = g_viejo_vale = true;
    apagar();
    return PANEL_OK;
}

panel_err_t panel_pintar(const uint8_t *bits) { return pintar_completo(bits, false); }
panel_err_t panel_pintar_limpiando(const uint8_t *bits) { return pintar_completo(bits, true); }

panel_err_t panel_pintar_rapido(const uint8_t *bits, n0_rect_t donde) {
    if (!g_listo || !bits) return PANEL_SIN_BUS;
    terminar();
    if (!g_plano_vale) return panel_pintar(bits);
    const int64_t t0 = esp_timer_get_time();
    if (!apagado_esperar()) return fallo(PANEL_COLGADO);

    int c0 = donde.x / 8, c1 = (donde.x + donde.w + 7) / 8;
    if (c0 < 0) c0 = 0;
    if (c1 > PANEL_BYTES_POR_FILA) c1 = PANEL_BYTES_POR_FILA;
    if (c0 >= c1) return PANEL_OK;
    // Recién abierto, el controlador no sabe qué hay en el cristal. Aquí sí.
    const bool sabe = g_viejo_vale;
    if (!sabe && !plano_imagen(CMD_DTM1)) return fallo(PANEL_SIN_BUS);
    if (!panel_transponer(bits, g_plano, c0, c1, &g_cambio)) return PANEL_OK;  // es lo que ya hay
    if (!(sabe ? plano_ventana(CMD_DTM2, &g_cambio) : plano_imagen(CMD_DTM2))) return fallo(PANEL_SIN_BUS);

    if (g_corriente != ENCENDIDO && (!orden(CMD_PTOUT) || !encender(&RAPIDA))) return fallo(PANEL_COLGADO);
    // Se barren las columnas que han pedido, de arriba abajo; el PSR, después de encender (F-36).
    const panel_caja_t v = {PANEL_PUERTAS_VIS - c1 * 8, PANEL_PUERTAS_VIS - c0 * 8, 0, PANEL_FUENTES};
    if (!ventana(&v) || !orden_con(CMD_PSR, PSR, sizeof(PSR))) return fallo(PANEL_SIN_BUS);
    g_antes_ms = (int)((esp_timer_get_time() - t0) / 1000);
    if (!barrer()) return fallo(PANEL_SIN_BUS);
    g_viejo_vale = g_barriendo = true;
    return PANEL_OK;
}

panel_err_t panel_sembrar(const uint8_t *bits) {
    if (!g_listo || !bits) return PANEL_SIN_BUS;
    terminar();
    panel_caja_t todo;
    panel_transponer(bits, g_plano, 0, PANEL_BYTES_POR_FILA, &todo);
    g_plano_vale = true;
    g_viejo_vale = false;  // se le cuenta antes del primer rápido
    return PANEL_OK;
}

// Llevar cada píxel a negro y a blanco varias veces, para descargar la tinta que se quedó a medio
// girar: una forma de onda normal solo mueve lo que cambia.
static bool barrido_liso(uint8_t nuevo, uint8_t viejo) {
    int ms;
    if (!plano_liso(CMD_DTM2, nuevo) || !plano_liso(CMD_DTM1, viejo) || !completo(&ms)) return false;
    apagar();
    return apagado_esperar();
}

panel_err_t panel_calibrar(int pasadas) {
    if (!g_listo) return PANEL_SIN_BUS;
    pasadas = pasadas < 1 ? 1 : pasadas > 8 ? 8 : pasadas;
    const int64_t t0 = esp_timer_get_time();
    if (!preparar()) return fallo(PANEL_COLGADO);
    for (int i = 0; i < pasadas; i++)  // acaba SIEMPRE en blanco
        if (!barrido_liso(TINTA, BLANCO) || !barrido_liso(BLANCO, TINTA)) return fallo(PANEL_COLGADO);
    g_plano_vale = g_viejo_vale = false;
    ESP_LOGI(ETQ, "calibrada en %d ms: %d pasadas", (int)((esp_timer_get_time() - t0) / 1000), pasadas);
    return PANEL_OK;
}

void panel_reposar(int ms) {
    if (!g_listo) return;
    if (g_barriendo && ms > 0 && gpio_get_level(PATA_PANEL_OCUPADO) == 0) return;
    terminar();
    if (esp_timer_get_time() - g_ultimo_us >= ms * 1000LL) apagar();
}

void panel_dormir(void) {
    if (!g_listo) return;
    preparar();
    orden_1(CMD_DSLP, 0xA5);  // la hoja exige este byte
    g_listo = false;
    ESP_LOGI(ETQ, "panel dormido");
}

#ifdef NITR0S_MEDIR
#include "panel_sonda.h"
#endif
#endif

// panel — UC8279 por SPI, refresco completo con la tabla del propio panel.
#include "panel.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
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

// --- Órdenes del UC8279 ------------------------------------------------------
//
// SIN CONFIRMAR CONTRA ESTE APARATO. Salen de la hoja de la familia UC82xx, y
// el firmware de fábrica dice en su propia cabecera que sus secuencias vienen
// de la «Xteink X4 Pro 480x800 display hardware reference» (dossier §14), que
// es la misma familia. Cuadran entre sí, pero cuadrar no es haberlo visto
// funcionar: lo primero que hay que comprobar en cuanto haya mapa de patas es
// que PSR y TRES dejan el panel en 480×800 y no girado.
#define CMD_PSR 0x00   // panel setting
#define CMD_POF 0x02   // power off
#define CMD_PON 0x04   // power on
#define CMD_DSLP 0x07  // deep sleep
#define CMD_DRF 0x12   // refrescar
#define CMD_DTM2 0x13  // datos, plano nuevo
#define CMD_TRES 0x61  // resolución
#define CMD_CDI 0x50   // intervalo de borde

static bool ocupado_esperar(void) {
    // El UC8279 deja OCUPADO en bajo mientras trabaja.
    int64_t limite = esp_timer_get_time() + (int64_t)PANEL_ESPERA_MS * 1000;
    while (gpio_get_level(PATA_PANEL_OCUPADO) == 0) {
        if (esp_timer_get_time() > limite) {
            ESP_LOGE(ETQ, "el panel no soltó la línea de ocupado en %d ms", PANEL_ESPERA_MS);
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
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

static bool orden_con(uint8_t c, const uint8_t *datos, size_t n) {
    return orden(c) && enviar(false, datos, n);
}

panel_err_t panel_init(void) {
    g_listo = false;

#if !PANEL_MAPEADO
    // NO SE TOCA NADA. Ni el bus, ni una pata, ni el reset.
    ESP_LOGE(ETQ, "sin mapa de patas: el panel no se toca. "
                  "Falta rellenar PATA_PANEL_* en patas.h.");
    return PANEL_SIN_MAPA;
#else
    // CS NO va aquí, y eso costó un aviso en el primer arranque con el panel
    // vivo: «GPIO 13 is conflict with others and be overwritten». Se le estaba
    // dando la pata al driver SPI por spics_io_num Y configurándola a mano
    // además, así que el driver la reclamaba y pisaba lo nuestro.
    //
    // El dueño es el driver. CS tiene que bajar y subir por transacción, con el
    // tiempo de preparación y de cierre que pide el chip, y eso lo sabe hacer
    // él. Nosotros no la tocamos en ningún sitio —gpio_set_level solo aparece
    // para DC y RST— así que no se pierde nada quitándola.
    gpio_config_t salidas = {0};
    salidas.pin_bit_mask = (1ULL << PATA_PANEL_DC) | (1ULL << PATA_PANEL_RST);
    salidas.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&salidas) != ESP_OK) return PANEL_SIN_BUS;

    gpio_config_t entradas = {0};
    entradas.pin_bit_mask = (1ULL << PATA_PANEL_OCUPADO);
    entradas.mode = GPIO_MODE_INPUT;
    if (gpio_config(&entradas) != ESP_OK) return PANEL_SIN_BUS;

    spi_bus_config_t bus = {0};
    bus.mosi_io_num = PATA_PANEL_MOSI;
    bus.miso_io_num = -1;  // el panel no contesta por SPI, solo por OCUPADO
    bus.sclk_io_num = PATA_PANEL_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = PANEL_BYTES + 16;
    if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return PANEL_SIN_BUS;

    spi_device_interface_config_t dev = {0};
    // 10 MHz. La hoja admite más, pero el reloj rápido en un cable plano largo
    // es ruido, y aquí lo que manda es el refresco de la tinta —segundos—, no
    // los milisegundos del volcado.
    dev.clock_speed_hz = PANEL_SPI_HZ;
    dev.mode = 0;
    dev.spics_io_num = PATA_PANEL_CS;
    dev.queue_size = 1;
    if (spi_bus_add_device(SPI2_HOST, &dev, &g_spi) != ESP_OK) return PANEL_SIN_BUS;

    // Reset por hardware: bajo 10 ms, alto, y a esperar.
    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!ocupado_esperar()) return PANEL_COLGADO;

    // PSR: LUT DESDE OTP (bit 5 a cero), no desde registro. Es lo que deja
    // este driver sin ninguna tabla de forma de onda de terceros dentro.
    const uint8_t psr[] = {0x1F, 0x0D};
    if (!orden_con(CMD_PSR, psr, sizeof(psr))) return PANEL_SIN_BUS;

    const uint8_t tres[] = {
        (uint8_t)(N0_PANEL_ANCHO >> 8), (uint8_t)(N0_PANEL_ANCHO & 0xFF),
        (uint8_t)(N0_PANEL_ALTO >> 8), (uint8_t)(N0_PANEL_ALTO & 0xFF)};
    if (!orden_con(CMD_TRES, tres, sizeof(tres))) return PANEL_SIN_BUS;

    const uint8_t cdi[] = {0x97};
    orden_con(CMD_CDI, cdi, sizeof(cdi));

    g_listo = true;
    ESP_LOGI(ETQ, "UC8279 abierto: %dx%d, %d bytes por fotograma",
             N0_PANEL_ANCHO, N0_PANEL_ALTO, PANEL_BYTES);
    return PANEL_OK;
#endif
}

panel_err_t panel_pintar(const uint8_t *bits) {
    if (!g_listo) return PANEL_MAPEADO ? PANEL_SIN_BUS : PANEL_SIN_MAPA;
    if (!bits) return PANEL_SIN_BUS;
#if PANEL_MAPEADO
    // No se manda PWR: con la LUT desde OTP, el panel trae su propia
    // configuración de voltajes y mandarle otra es pedirle que use unos que
    // nadie ha medido en esta unidad.
    if (!orden(CMD_PON)) return PANEL_SIN_BUS;
    if (!ocupado_esperar()) return PANEL_COLGADO;

    // El lienzo del núcleo es 1 = tinta. El UC8279 espera 1 = blanco en DTM2,
    // así que se invierte al volcar. Invertirlo AQUÍ y no en el lienzo deja
    // que el renderizador, el simulador y el navegador sigan usando el mismo
    // formato: el que se gira es el panel, no el proyecto.
    if (!orden(CMD_DTM2)) return PANEL_SIN_BUS;
    uint8_t fila[PANEL_BYTES_POR_FILA];
    for (int y = 0; y < N0_PANEL_ALTO; y++) {
        const uint8_t *src = bits + (size_t)y * PANEL_BYTES_POR_FILA;
        for (int i = 0; i < PANEL_BYTES_POR_FILA; i++) fila[i] = (uint8_t)~src[i];
        if (!enviar(false, fila, sizeof(fila))) return PANEL_SIN_BUS;
    }

    if (!orden(CMD_DRF)) return PANEL_SIN_BUS;
    vTaskDelay(pdMS_TO_TICKS(100));
    if (!ocupado_esperar()) return PANEL_COLGADO;

    if (!orden(CMD_POF)) return PANEL_SIN_BUS;
    ocupado_esperar();
    return PANEL_OK;
#else
    return PANEL_SIN_MAPA;
#endif
}

void panel_dormir(void) {
    if (!g_listo) return;
#if PANEL_MAPEADO
    const uint8_t a5[] = {0xA5};  // la hoja exige este byte tras DSLP
    orden_con(CMD_DSLP, a5, sizeof(a5));
    g_listo = false;
    ESP_LOGI(ETQ, "panel dormido; la tinta retiene lo último que se pintó");
#endif
}

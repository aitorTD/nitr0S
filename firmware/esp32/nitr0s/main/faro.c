#include "faro.h"

#include <string.h>

#include "esp_bt.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *ETQ = "faro";

// SIN PILA DE BLUETOOTH. Para emitir un anuncio bastan cinco órdenes al controlador, y
// levantar una pila entera cada cinco minutos sería la mayor parte del gasto.
static SemaphoreHandle_t g_hecho;
static volatile uint8_t g_estado;

static void puede_enviar(void) {}

static int llega(uint8_t *d, uint16_t n) {
    // Evento «orden completada»: 04 0E largo cuantas op op estado
    if (n >= 7 && d[0] == 0x04 && d[1] == 0x0E) {
        g_estado = d[6];
        xSemaphoreGive(g_hecho);
    }
    return 0;
}

static bool orden(uint16_t op, const uint8_t *p, uint8_t n) {
    uint8_t b[4 + 32] = {0x01, (uint8_t)op, (uint8_t)(op >> 8), n};
    if (n) memcpy(b + 4, p, n);
    for (int i = 0; !esp_vhci_host_check_send_available(); i++) {
        if (i > 50) return false;
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    esp_vhci_host_send_packet(b, (uint16_t)(4 + n));
    if (xSemaphoreTake(g_hecho, pdMS_TO_TICKS(300)) == pdTRUE && g_estado == 0) return true;
    ESP_LOGW(ETQ, "la orden 0x%04x no salió (%u)", op, g_estado);
    return false;
}

bool faro_emitir(const uint8_t clave[FARO_CLAVE], uint32_t ms, bool (*parar)(void)) {
    g_hecho = xSemaphoreCreateBinary();
    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    static const esp_vhci_host_callback_t OIR = {puede_enviar, llega};
    if (!g_hecho || esp_bt_controller_init(&cfg) != ESP_OK ||
        esp_bt_controller_enable(ESP_BT_MODE_BLE) != ESP_OK ||
        esp_vhci_host_register_callback(&OIR) != ESP_OK) {
        ESP_LOGW(ETQ, "la radio no arrancó");
        return false;
    }

    // La clave no cabe en un anuncio: sus seis primeros bytes van de dirección, que se
    // manda al revés y con los dos bits altos a uno, y esos dos bits van aparte.
    uint8_t dir[6];
    for (int i = 0; i < 6; i++) dir[i] = clave[5 - i];
    dir[5] |= 0xC0;

    uint8_t datos[32] = {31, 0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x00};
    memcpy(datos + 8, clave + 6, 22);
    datos[30] = clave[0] >> 6;

    // Cada 100-120 ms, sin conexión, dirección aleatoria, por los tres canales.
    static const uint8_t COMO[15] = {0xA0, 0, 0xC0, 0, 3, 1, 0, 0, 0, 0, 0, 0, 0, 7, 0};
    static const uint8_t SI = 1, NO = 0;
    bool ok = orden(0x0C03, NULL, 0) && orden(0x2005, dir, 6) && orden(0x2006, COMO, 15) &&
              orden(0x2008, datos, 32) && orden(0x200A, &SI, 1);
    if (ok) {
        for (uint32_t t = 0; t < ms && !parar(); t += 20) vTaskDelay(pdMS_TO_TICKS(20));
        orden(0x200A, &NO, 1);
    }
    esp_bt_controller_disable();
    return ok;
}

void faro_soltar_memoria(void) { esp_bt_mem_release(ESP_BT_MODE_BTDM); }

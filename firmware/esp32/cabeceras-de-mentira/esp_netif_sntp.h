#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"

// La de verdad trae una estructura con una docena de campos y una macro que la
// rellena. Aquí solo hace falta lo que el firmware usa, y que la macro deje un
// inicializador válido: lo que esta comprobación busca es que las LLAMADAS
// cuadren, no reproducir ESP-IDF.
typedef struct {
    const char *servers[1];
    int num_of_servers;
} esp_sntp_config_t;

#define ESP_NETIF_SNTP_DEFAULT_CONFIG(server) {{(server)}, 1}

esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *config);
esp_err_t esp_netif_sntp_sync_wait(TickType_t tout);
void esp_netif_sntp_deinit(void);

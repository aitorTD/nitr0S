#pragma once
#include <stdint.h>
typedef enum { ESP_RST_UNKNOWN=0, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW,
               ESP_RST_PANIC, ESP_RST_INT_WDT, ESP_RST_TASK_WDT, ESP_RST_WDT,
               ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT, ESP_RST_SDIO } esp_reset_reason_t;
const char *esp_get_idf_version(void);
esp_reset_reason_t esp_reset_reason(void);
void esp_restart(void);
// Firmas copiadas de components/esp_system/include/esp_system.h de ESP-IDF
// v6.1: devuelven uint32_t, no size_t. Ya ha pasado tres veces que un stub de
// esta carpeta mintiera y tapara un fallo de verdad, así que se copian, no se
// recuerdan.
uint32_t esp_get_free_heap_size(void);
uint32_t esp_get_minimum_free_heap_size(void);

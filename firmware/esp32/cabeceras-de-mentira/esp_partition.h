#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#define ESP_PARTITION_TYPE_DATA 1
// Valores copiados de components/esp_partition/include/esp_partition.h de
// ESP-IDF v6.1: TYPE_APP = 0x00 y OTA_0 = OTA_MIN + 0 = 0x10. Los usa
// selector.c para encontrar la partición de fábrica por subtipo en vez de por
// desplazamiento a pelo.
#define ESP_PARTITION_TYPE_APP 0x00
#define ESP_PARTITION_SUBTYPE_APP_OTA_MIN 0x10
#define ESP_PARTITION_SUBTYPE_APP_OTA_0 (ESP_PARTITION_SUBTYPE_APP_OTA_MIN + 0)
#define ESP_PARTITION_SUBTYPE_APP_OTA_1 (ESP_PARTITION_SUBTYPE_APP_OTA_MIN + 1)
// Los dos subtipos de datos que usa guardado.c. COREDUMP es 0x03 en la misma
// cabecera de ESP-IDF; aquí vale el número porque lo único que se comprueba es
// que el fichero compile y que no se confundan las dos regiones.
#define ESP_PARTITION_SUBTYPE_DATA_SPIFFS 0x82
#define ESP_PARTITION_SUBTYPE_DATA_COREDUMP 0x03
// En ESP-IDF los subtipos son un enum de verdad y guardado.c guarda uno en una
// estructura, así que aquí hace falta el nombre del tipo y no solo el valor.
typedef int esp_partition_subtype_t;
typedef struct { uint32_t address, size, erase_size; char label[17]; } esp_partition_t;
const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *label);
esp_err_t esp_partition_read(const esp_partition_t*, size_t, void*, size_t);
esp_err_t esp_partition_write(const esp_partition_t*, size_t, const void*, size_t);
esp_err_t esp_partition_erase_range(const esp_partition_t*, size_t, size_t);

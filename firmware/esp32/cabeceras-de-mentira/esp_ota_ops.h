#pragma once
// Firma copiada de components/app_update/include/esp_ota_ops.h de ESP-IDF
// v6.1. Comprueba que la imagen de destino es arrancable ANTES de escribir
// otadata, que es justo la propiedad de la que depende selector.c: si el
// firmware de fábrica estuviera dañado, no se reinicia hacia un ladrillo.
#include "esp_err.h"
#include "esp_partition.h"
esp_err_t esp_ota_set_boot_partition(const esp_partition_t *partition);

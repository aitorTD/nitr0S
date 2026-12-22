#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#define NVS_READWRITE 1
#define NVS_READONLY 0
typedef uint32_t nvs_handle_t;
esp_err_t nvs_open(const char*, int, nvs_handle_t*);
void nvs_close(nvs_handle_t);
esp_err_t nvs_commit(nvs_handle_t);
esp_err_t nvs_get_u64(nvs_handle_t, const char*, uint64_t*);
esp_err_t nvs_set_u64(nvs_handle_t, const char*, uint64_t);
esp_err_t nvs_get_u8(nvs_handle_t, const char*, uint8_t*);
esp_err_t nvs_get_u32(nvs_handle_t, const char*, uint32_t*);
esp_err_t nvs_set_u8(nvs_handle_t, const char*, uint8_t);
esp_err_t nvs_set_u32(nvs_handle_t, const char*, uint32_t);
esp_err_t nvs_get_blob(nvs_handle_t, const char*, void*, size_t*);
esp_err_t nvs_set_blob(nvs_handle_t, const char*, const void*, size_t);
esp_err_t nvs_get_str(nvs_handle_t, const char*, char*, size_t*);
esp_err_t nvs_set_str(nvs_handle_t, const char*, const char*);
// Copiada de components/nvs_flash/include/nvs.h de ESP-IDF v6.1. Devuelve
// ESP_ERR_NVS_NOT_FOUND cuando la clave no estaba, que para ajustes_olvidar_red
// es un resultado normal y no un fallo.
esp_err_t nvs_erase_key(nvs_handle_t handle, const char* key);

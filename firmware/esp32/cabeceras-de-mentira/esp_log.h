#pragma once
#define ESP_LOG_NONE 0
#define ESP_LOG_INFO 3
void esp_log_level_set(const char*, int);
#include <stdio.h>

// EL FORMATO SE PEGA CON OTRO LITERAL, Y NO ES UN CAPRICHO DE ESTA MENTIRA.
//
// Los ESP_LOGx de verdad son macros que concatenan el formato con la etiqueta y
// el color, así que el primer argumento TIENE que ser un literal de cadena. Con
// un `cond ? "a" : "b"` ahí compila aquí y falla en el aparato con un «expected
// ')' before» que no dice de qué se queja.
//
// Pasó el 20-12-2026. Antes esto era printf(__VA_ARGS__) y lo dejaba colar. El
// "" de delante reproduce la concatenación y hace que la comprobación lo cace
// donde se escribe y no en la compilación de verdad.
#define ESP_LOGE(etq, fmt, ...) \
    do { (void)(etq); printf("" fmt "\n" __VA_OPT__(,) __VA_ARGS__); } while (0)
#define ESP_LOGW(etq, ...) ESP_LOGE(etq, __VA_ARGS__)
#define ESP_LOGI(etq, ...) ESP_LOGE(etq, __VA_ARGS__)
#define ESP_LOGD(etq, ...) ESP_LOGE(etq, __VA_ARGS__)

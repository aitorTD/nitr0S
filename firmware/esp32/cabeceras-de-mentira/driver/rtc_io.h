// Cabecera de mentira: lo justo para que comprobar-sintaxis.sh compile el
// firmware sin ESP-IDF. Lo de verdad lo trae idf.py.
#ifndef FALSO_DRIVER_RTC_IO_H
#define FALSO_DRIVER_RTC_IO_H
#include "driver/gpio.h"
#include "esp_err.h"
static inline esp_err_t rtc_gpio_deinit(gpio_num_t g) { (void)g; return ESP_OK; }
static inline esp_err_t rtc_gpio_pullup_en(gpio_num_t g) { (void)g; return ESP_OK; }
static inline esp_err_t rtc_gpio_pulldown_dis(gpio_num_t g) { (void)g; return ESP_OK; }
#endif
uint32_t rtc_gpio_get_level(gpio_num_t);

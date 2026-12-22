#pragma once
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"
typedef enum { ESP_SLEEP_WAKEUP_UNDEFINED=0, ESP_SLEEP_WAKEUP_ALL=1, ESP_SLEEP_WAKEUP_TIMER=4,
               ESP_SLEEP_WAKEUP_EXT0=2,
               ESP_SLEEP_WAKEUP_EXT1=6, ESP_SLEEP_WAKEUP_GPIO=7 } esp_sleep_source_t;
typedef enum { ESP_EXT1_WAKEUP_ANY_LOW = 0, ESP_EXT1_WAKEUP_ANY_HIGH = 1 } esp_sleep_ext1_wakeup_mode_t;
esp_err_t esp_sleep_enable_ext0_wakeup(gpio_num_t, int nivel);
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t);
esp_err_t esp_sleep_enable_ext1_wakeup_io(uint64_t, esp_sleep_ext1_wakeup_mode_t);
esp_sleep_source_t esp_sleep_get_wakeup_cause(void);
// Las patas que causaron el despertar, una por bit. En ESP-IDF v6.1 vale para
// EXT1 y para el despertar por GPIO del sueño ligero.
uint64_t esp_sleep_get_ext1_wakeup_status(void);
esp_err_t esp_sleep_disable_wakeup_source(esp_sleep_source_t);
void esp_deep_sleep_start(void);
esp_err_t esp_light_sleep_start(void);
esp_err_t esp_sleep_enable_gpio_wakeup(void);

typedef enum { ESP_PD_DOMAIN_RTC_PERIPH } esp_sleep_pd_domain_t;
typedef enum { ESP_PD_OPTION_OFF, ESP_PD_OPTION_ON, ESP_PD_OPTION_AUTO } esp_sleep_pd_option_t;
static inline esp_err_t esp_sleep_pd_config(esp_sleep_pd_domain_t d, esp_sleep_pd_option_t o) {
    (void)d; (void)o; return ESP_OK;
}

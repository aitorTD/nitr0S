#pragma once
#include <stdint.h>
#include "esp_err.h"
#define WIFI_INIT_CONFIG_DEFAULT() (wifi_init_config_t){0}
#define WIFI_IF_STA 0
#define WIFI_MODE_STA 1
#define WIFI_AUTH_WPA2_PSK 3
typedef struct { int nada; } wifi_init_config_t;
typedef struct { int rssi, authmode, rssi_5g_adjustment; } wifi_scan_threshold_t;
typedef struct { uint8_t ssid[32], password[64]; wifi_scan_threshold_t threshold; } wifi_sta_config_t;
typedef union { wifi_sta_config_t sta; } wifi_config_t;
esp_err_t esp_wifi_init(const wifi_init_config_t*);
esp_err_t esp_wifi_set_mode(int);
esp_err_t esp_wifi_set_config(int, wifi_config_t*);
esp_err_t esp_wifi_start(void);
esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_deinit(void);
esp_err_t esp_wifi_connect(void);
esp_err_t esp_wifi_disconnect(void);

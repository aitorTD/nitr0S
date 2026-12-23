#pragma once
#include <stdint.h>
#include "esp_err.h"
#define WIFI_INIT_CONFIG_DEFAULT() (wifi_init_config_t){0}
#define WIFI_IF_STA 0
#define WIFI_MODE_STA 1
#define WIFI_AUTH_WPA2_PSK 3
typedef struct { int nada; } wifi_init_config_t;
typedef struct { int rssi, authmode, rssi_5g_adjustment; } wifi_scan_threshold_t;
typedef struct { uint8_t ssid[32], password[64]; wifi_scan_threshold_t threshold; uint8_t channel; _Bool bssid_set; uint8_t bssid[6]; int sae_pwe_h2e; } wifi_sta_config_t;
typedef union { wifi_sta_config_t sta; } wifi_config_t;
esp_err_t esp_wifi_init(const wifi_init_config_t*);
esp_err_t esp_wifi_set_mode(int);
esp_err_t esp_wifi_set_config(int, wifi_config_t*);
esp_err_t esp_wifi_start(void);
esp_err_t esp_wifi_stop(void);
esp_err_t esp_wifi_deinit(void);
esp_err_t esp_wifi_connect(void);
esp_err_t esp_wifi_disconnect(void);

// Buscar redes. Lo justo para que comprobar-sintaxis.sh compile red.c; los
// nombres y los tipos son los de ESP-IDF, que es lo único que importa aquí:
// una cabecera de mentira que miente sobre un tipo esconde justo el fallo que
// tenía que enseñar.
typedef enum { WIFI_PS_NONE, WIFI_PS_MIN_MODEM, WIFI_PS_MAX_MODEM } wifi_ps_type_t;
esp_err_t esp_wifi_set_ps(wifi_ps_type_t);
#define WIFI_AUTH_OPEN 0
#define WPA3_SAE_PWE_BOTH 3
typedef struct { uint8_t *ssid; int show_hidden; } wifi_scan_config_t;
typedef struct { uint8_t bssid[6]; uint8_t ssid[33]; int8_t rssi; int authmode; uint8_t primary; } wifi_ap_record_t;
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t*, int bloqueante);
esp_err_t esp_wifi_sta_get_ap_info(wifi_ap_record_t*);
esp_err_t esp_wifi_scan_get_ap_num(uint16_t*);
esp_err_t esp_wifi_scan_get_ap_records(uint16_t*, wifi_ap_record_t*);
esp_err_t esp_wifi_clear_ap_list(void);
typedef struct { uint8_t reason; int8_t rssi; } wifi_event_sta_disconnected_t;

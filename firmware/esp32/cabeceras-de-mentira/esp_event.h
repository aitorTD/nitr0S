#pragma once
#include "esp_err.h"
#define ESP_EVENT_ANY_ID (-1)
typedef void *esp_event_base_t;
typedef void (*esp_event_handler_t)(void*, esp_event_base_t, int32_t, void*);
esp_err_t esp_event_loop_create_default(void);
esp_err_t esp_event_handler_instance_register(esp_event_base_t, int32_t, esp_event_handler_t, void*, void*);
extern esp_event_base_t WIFI_EVENT;
extern esp_event_base_t IP_EVENT;
#define WIFI_EVENT_STA_START 0
#define WIFI_EVENT_STA_CONNECTED 4
#define WIFI_EVENT_STA_DISCONNECTED 5
#define IP_EVENT_STA_GOT_IP 0

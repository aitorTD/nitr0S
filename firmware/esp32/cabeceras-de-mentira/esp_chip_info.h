#pragma once
#include <stdint.h>
typedef struct { int model; uint32_t features; uint8_t revision, cores; } esp_chip_info_t;
void esp_chip_info(esp_chip_info_t*);
#define CHIP_FEATURE_WIFI_BGN 1
#define CHIP_FEATURE_BLE 2
#define CHIP_FEATURE_BT 4

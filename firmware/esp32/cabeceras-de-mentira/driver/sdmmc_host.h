#pragma once
#include <stdint.h>
#include <stddef.h>
#include "esp_err.h"
#define SDMMC_HOST_FLAG_1BIT 1
#define SDMMC_SLOT_FLAG_INTERNAL_PULLUP 1
#define SDMMC_FREQ_DEFAULT 20000
#define SDMMC_HOST_DEFAULT() (sdmmc_host_t){0}
#define SDMMC_SLOT_CONFIG_DEFAULT() (sdmmc_slot_config_t){0}
typedef struct { int flags; int max_freq_khz; int slot; } sdmmc_host_t;
typedef struct { int clk, cmd, d0, width, flags; } sdmmc_slot_config_t;
typedef struct { char name[16]; } sdmmc_cid_t;
typedef struct { uint32_t capacity; size_t sector_size; } sdmmc_csd_t;
typedef struct { sdmmc_cid_t cid; sdmmc_csd_t csd; } sdmmc_card_t;

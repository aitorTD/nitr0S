// tarjeta — la microSD, montada como FAT en /sd.
#include "tarjeta.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "patas.h"
#include "sdmmc_cmd.h"

static const char *ETQ = "tarjeta";

static sdmmc_card_t *g_tarjeta;
static bool g_montada;

bool tarjeta_montada(void) { return g_montada; }

bool tarjeta_init(void) {
    if (g_montada) return true;

    // La alimentación de la ranura, que es activa a nivel BAJO. Sin esto la
    // tarjeta no responde y el fallo parece de patas o de velocidad, que es
    // donde se va el rato buscándolo.
    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << PATA_SD_ENCENDIDO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    if (gpio_config(&gc) != ESP_OK) {
        ESP_LOGE(ETQ, "no pude abrir la pata de alimentación de la ranura");
        return false;
    }
    gpio_set_level(PATA_SD_ENCENDIDO, 0);

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.flags = SDMMC_HOST_FLAG_1BIT;
    // 20 MHz y no los 40 de por defecto. El perfil de la placa dice que la
    // tarjeta va por SDMMC nativo de UN bit, y un bus de un bit con las pistas
    // que tenga este aparato no es sitio para apurar el reloj: una lectura
    // corrupta de un libro se ve como un libro raro, no como un error.
    host.max_freq_khz = 20000;

    sdmmc_slot_config_t ranura = SDMMC_SLOT_CONFIG_DEFAULT();
    ranura.clk = PATA_SD_CLK;
    ranura.cmd = PATA_SD_CMD;
    ranura.d0 = PATA_SD_D0;
    ranura.width = 1;
    ranura.flags = SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    // NUNCA formatear. Es la tarjeta de quien usa el aparato y lleva sus
    // libros: si no se puede montar, lo que hay que hacer es decirlo, no
    // dejarla en blanco. `format_if_mount_failed` existe y está en false a
    // propósito, no por descuido.
    esp_vfs_fat_sdmmc_mount_config_t cfg = {
        .format_if_mount_failed = false,
        .max_files = 4,
        .allocation_unit_size = 16 * 1024,
    };

    esp_err_t e = esp_vfs_fat_sdmmc_mount(TARJETA_RAIZ, &host, &ranura, &cfg, &g_tarjeta);
    if (e != ESP_OK) {
        ESP_LOGW(ETQ, "sin tarjeta (%s)", esp_err_to_name(e));
        g_tarjeta = NULL;
        return false;
    }
    g_montada = true;
    unsigned long long mb =
        ((unsigned long long)g_tarjeta->csd.capacity * g_tarjeta->csd.sector_size) / (1024 * 1024);
    ESP_LOGI(ETQ, "tarjeta montada en %s: %s, %llu MB", TARJETA_RAIZ, g_tarjeta->cid.name, mb);
    return true;
}

void tarjeta_desmontar(void) {
    if (!g_montada) return;
    esp_vfs_fat_sdcard_unmount(TARJETA_RAIZ, g_tarjeta);
    g_tarjeta = NULL;
    g_montada = false;
    // La alimentación se deja puesta. Quitarla ahorraría unos microamperios y
    // costaría volver a negociar la tarjeta entera en el siguiente arranque,
    // que son cientos de milisegundos con la pantalla en blanco.
}

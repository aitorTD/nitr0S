// selector — ver selector.h para el porqué.
#include "selector.h"

#include <inttypes.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "selector";

// La tecla es ATRÁS. Es la que menos se pulsa sin querer al enchufar —las
// laterales son las que caen bajo el pulgar al sujetar el aparato— y es la que
// un humano asocia con «sácame de aquí».
#define PATA_SELECTOR PATA_BOTON_ATRAS

bool selector_piden_fabrica(void) {
    // Entrada con resistencia de subida: los botones de esta placa son activos
    // a nivel bajo, así que en reposo se lee 1 y pulsado 0.
    gpio_config_t c = {0};
    c.pin_bit_mask = 1ULL << PATA_SELECTOR;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&c) != ESP_OK) return false;

    // Se mira tres veces con 20 ms entre medias. Un rebote al enchufar no debe
    // mandar el aparato a fábrica, y un dedo puesto a propósito aguanta de
    // sobra 40 ms.
    for (int i = 0; i < 3; i++) {
        if (gpio_get_level(PATA_SELECTOR) != 0) return false;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

bool selector_ir_a_fabrica(void) {
    // app0 es donde vive el firmware de fábrica, sin tocar, desde el primer
    // día. Se busca por subtipo y no por desplazamiento: si algún día la tabla
    // cambiara, un desplazamiento a pelo apuntaría a cualquier sitio.
    const esp_partition_t *fab = esp_partition_find_first(
        ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, NULL);
    if (!fab) {
        ESP_LOGE(ETQ, "no encuentro la partición de fábrica (app0): no cambio nada");
        return false;
    }

    // esp_ota_set_boot_partition comprueba que lo que hay ahí es una imagen
    // arrancable ANTES de escribir otadata. Eso es exactamente lo que se
    // quiere: si el firmware de fábrica estuviera dañado, mejor quedarse en
    // nitr0S y decirlo que reiniciar hacia un ladrillo.
    esp_err_t e = esp_ota_set_boot_partition(fab);
    if (e != ESP_OK) {
        ESP_LOGE(ETQ, "no pude apuntar el arranque a fábrica: %s. No cambio nada.",
                 esp_err_to_name(e));
        return false;
    }

    ESP_LOGW(ETQ, "arranque apuntado a fábrica (app0, 0x%" PRIx32 "). "
                  "Para volver a nitr0S: herramientas/aparato.sh nitr0s",
             fab->address);
    return true;
}

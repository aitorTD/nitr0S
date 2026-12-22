// De mentira: lo justo de esp_bt.h para comprobar la sintaxis.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
typedef enum { ESP_BT_MODE_BLE = 1, ESP_BT_MODE_BTDM = 3 } esp_bt_mode_t;
typedef struct { int nada; } esp_bt_controller_config_t;
#define BT_CONTROLLER_INIT_CONFIG_DEFAULT() {0}
typedef struct {
    void (*notify_host_send_available)(void);
    int (*notify_host_recv)(uint8_t *, uint16_t);
} esp_vhci_host_callback_t;
esp_err_t esp_bt_controller_init(esp_bt_controller_config_t *);
esp_err_t esp_bt_controller_enable(esp_bt_mode_t);
esp_err_t esp_bt_controller_disable(void);
esp_err_t esp_bt_mem_release(esp_bt_mode_t);
esp_err_t esp_vhci_host_register_callback(const esp_vhci_host_callback_t *);
bool esp_vhci_host_check_send_available(void);
void esp_vhci_host_send_packet(uint8_t *, uint16_t);

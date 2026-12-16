#pragma once
#include <stdbool.h>
#include "esp_err.h"
#define USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT() (usb_serial_jtag_driver_config_t){0}
typedef struct { int tx_buffer_size, rx_buffer_size; } usb_serial_jtag_driver_config_t;
esp_err_t usb_serial_jtag_driver_install(usb_serial_jtag_driver_config_t*);
// Copiada de components/esp_driver_usb_serial_jtag/include/driver/usb_serial_jtag.h
// de ESP-IDF v6.1. Ojo al tipo de vuelta: es int, no esp_err_t ni size_t.
// Devuelve cuántos bytes leyó, y 0 si se agotó la espera —que es el caso que
// la ventana de reconfiguración necesita distinguir.
int usb_serial_jtag_read_bytes(void* buf, uint32_t length, uint32_t ticks_to_wait);
// Copiada de la misma cabecera de ESP-IDF v6.1. Solo da true si llegan
// paquetes SOF, o sea con un ORDENADOR de verdad: un cargador o una batería
// externa nunca cuentan como conectado. Ese matiz es justo el que hace que
// «no dormir con el cable puesto» no deje el aparato despierto en un bolsillo.
bool usb_serial_jtag_is_connected(void);

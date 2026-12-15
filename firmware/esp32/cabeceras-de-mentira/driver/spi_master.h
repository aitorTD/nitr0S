#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#define SPI2_HOST 1
#define SPI_DMA_CH_AUTO 3
#define SPI_TRANS_USE_TXDATA (1<<3)
typedef void *spi_device_handle_t;
typedef struct { int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num,
                 quadhd_io_num, max_transfer_sz; } spi_bus_config_t;
typedef struct { int clock_speed_hz, mode, spics_io_num, queue_size, flags; } spi_device_interface_config_t;
typedef struct { uint32_t flags; size_t length; const void *tx_buffer;
                 void *rx_buffer; uint8_t tx_data[4]; } spi_transaction_t;
esp_err_t spi_bus_initialize(int, const spi_bus_config_t*, int);
esp_err_t spi_bus_add_device(int, const spi_device_interface_config_t*, spi_device_handle_t*);
esp_err_t spi_device_polling_transmit(spi_device_handle_t, spi_transaction_t*);

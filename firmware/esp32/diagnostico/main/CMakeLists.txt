# Los componentes, uno a uno. En ESP-IDF v6 los drivers están separados —ya no
# vale pedir «driver» a secas— y pedir de menos falla al compilar, que es
# donde tiene que fallar.
idf_component_register(SRCS "diagnostico.c"
                       REQUIRES esp_driver_gpio
                                esp_driver_i2c
                                esp_adc
                                esp_psram
                                esp_timer
                                spi_flash
                                esp_hw_support
                                esp_system)

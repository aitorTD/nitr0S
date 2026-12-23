idf_component_register(SRCS ensayo.c ../../nitr0s/main/relevo.c
                       INCLUDE_DIRS . ../../nitr0s/main
                       LDFRAGMENTS ../../nitr0s/main/relevo.lf
                       REQUIRES app_update bootloader_support esp_app_format esp_hw_support
                                esp_partition esp_system esp_hal_wdt nvs_flash spi_flash freertos)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LETRA='$ENV{LETRA}' LETRA_TXT="'$ENV{LETRA}" NITR0S_FECHA=1700000000)

# El núcleo se compila DENTRO de este componente, con rutas relativas al
# proyecto. No es un componente aparte a propósito: el núcleo no es una
# biblioteca de ESP-IDF, es el mismo código que compilan el simulador y el
# navegador con un Makefile de cuatro líneas, y envolverlo en el sistema de
# componentes le añadiría un CMakeLists que las otras dos plataformas no tienen
# y que podría quedarse atrás.
set(NUCLEO ../../../nucleo)
set(APPS ../../../apps)

# LA CA DE CASA, Y POR QUÉ NO ESTÁ EN EL REPOSITORIO.
#
# ca-de-casa.pem es el certificado —público— de la CA que firma el servidor de
# la Pi en la red local. La clave privada no sale de la Pi nunca; esto solo es
# el certificado, y un certificado de CA es público por definición.
#
# Aun así no se versiona, porque lleva dentro las direcciones de la red de
# quien lo generó, y la red de casa de alguien no tiene por qué vivir en el
# historial de un repositorio. Se trae de la Pi, que lo deja legible:
#
#   scp usuario@pi:/etc/nitr0s/ca.crt firmware/esp32/nitr0s/main/ca-de-casa.pem
#
# Si no está, se compila con el ejemplo —que es texto, no un certificado— y el
# firmware se da cuenta: usa el paquete de CA públicas y lo dice en el arranque
# en vez de fallar con un error de TLS que no se parece a su causa.
if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/ca-de-casa.pem")
    configure_file("${CMAKE_CURRENT_LIST_DIR}/ca-de-casa.pem.ejemplo"
                   "${CMAKE_CURRENT_LIST_DIR}/ca-de-casa.pem" COPYONLY)
    message(STATUS "sin ca-de-casa.pem: se usa el ejemplo, no habrá CA de casa")
endif()

idf_component_register(
    # Todos los .c de las tres carpetas, como en firmware/Makefile.
    SRC_DIRS "." ${NUCLEO} ${APPS}
    LDFRAGMENTS relevo.lf
    INCLUDE_DIRS "."
    # La CA de casa, dentro del binario. Ver el bloque de arriba del fichero.
    EMBED_TXTFILES "ca-de-casa.pem"
    # Uno a uno, como en el diagnóstico: en ESP-IDF v6 los drivers están
    # separados y pedir de menos falla al compilar, que es donde tiene que
    # fallar.
    REQUIRES esp_driver_gpio
             esp_driver_i2c
             esp_driver_sdmmc
             sdmmc
             fatfs
             esp_driver_usb_serial_jtag
             # vfs lo arrastra usb_serial_jtag_vfs.h, que incluye esp_vfs.h sin
             # que su propio componente declare la dependencia. Sin esta línea
             # la compilación falla con «however, vfs component(s) is not in the
             # requirements list», y el mensaje propone arreglar ESP-IDF: no.
             # Quien usa la cabecera es este componente, así que la declara este
             # componente, y así el arreglo viaja con el proyecto.
             vfs
             esp_driver_spi
             # esp-tls lo pide red.c para nombrar los errores del saludo TLS.
             # Sin eso el fallo salía como «sin red (HTTP 0)» y el único rastro
             # era un -0x7280 de ESP-IDF, que no dice ni contra qué host.
             esp-tls
             esp_adc
             esp_timer
             esp_hw_support
             esp_system
             esp_partition
             # app_update trae esp_ota_ops.h, que es quien sabe apuntar el
             # arranque a otra partición. Lo usa selector.c para volver al
             # firmware de fábrica sin ordenador. Es la única pieza de OTA que
             # usa el proyecto: actualizarse va por relevo.c, dentro de app1,
             # porque la otra ranura es de la fábrica.
             app_update
             # Los que usa relevo.c para comprobar una imagen y copiarla.
             bootloader_support
             esp_app_format
             esp_hal_wdt
             esp_wifi
             esp_netif
             esp_event
             esp_http_client
             mbedtls
             nvs_flash
             spi_flash
             freertos)

# El núcleo se compila con las mismas advertencias que en el simulador: ahí va
# con -Werror desde el primer día y no se le van a bajar aquí.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)

# Lo que recorre puntos o bytes en cada pulsación, deprisa; lo demás va a -Os
# (sdkconfig.defaults). render.c no está: con -O2 son 27 KB más, con aviso.c, final.c y tapa.c,
# por tres décimas de milisegundo. Medido el 25-12-2026.
set_source_files_properties(${NUCLEO}/gfx.c ${NUCLEO}/fuente.c ${NUCLEO}/cuentas.c ${NUCLEO}/prensado.c
                            ${NUCLEO}/cielo.c ${NUCLEO}/mar.c ${NUCLEO}/surcos.c ${NUCLEO}/patio.c
                            ${NUCLEO}/fusion.c ${NUCLEO}/sha256.c ${NUCLEO}/ventana.c panel_transponer.c
                            PROPERTIES COMPILE_OPTIONS -O2)

# Lo que cuenta nitr0S por la consola es de nivel INFO, y ESP-IDF se queda en los avisos.
target_compile_definitions(${COMPONENT_LIB} PRIVATE LOG_LOCAL_LEVEL=ESP_LOG_INFO)

# Los dos buffers del ciclo de sincronización, en la PSRAM. En la interna no
# caben: estuvieron en 4 KB, y con eso lo atrasado venía en trozos de dos, a un
# viaje a la Pi por trozo.
#
# El tamaño nunca es un tope de lo que se puede sincronizar: n0_sinc_preparar
# trocea, y un registro más grande que el buffer se sube en varios ciclos.
target_compile_definitions(${COMPONENT_LIB} PRIVATE N0_SINC_DE_FUERA N0_SINC_BUF=32768)

# Las arenas de Libros y Noticias, en la PSRAM. Ver apps/registro.c.
target_compile_definitions(${COMPONENT_LIB} PRIVATE N0_ARENAS_DE_FUERA)

# Salen del CMakeLists.txt de arriba. Aquí y no para todo el proyecto: si no, cada commit
# recompilaría ESP-IDF entero.
target_compile_definitions(${COMPONENT_LIB} PRIVATE
                           NITR0S_VERSION="${PROJECT_VER}" NITR0S_FECHA=${NITR0S_FECHA}u)

# epub.c recorta a propósito títulos y rutas larguísimas, y snprintf lo hace sin
# desbordar. Con -O2 el compilador lo ve a través de las funciones y lo daba por
# error. Sigue avisando; solo aquí deja de impedir compilar.
set_source_files_properties(epub.c PROPERTIES COMPILE_OPTIONS -Wno-error=format-truncation)

# El banco de medidas, solo si se pide: idf.py -DNITR0S_MEDIR=1 build. Ver medir.h.
if(NITR0S_MEDIR)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE NITR0S_MEDIR)
endif()

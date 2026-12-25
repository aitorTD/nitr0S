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
    SRCS "nitr0s.c"
         "botones.c"
         "panel.c"
         "panel_transponer.c"
         "reloj.c"
         "bm8563.c"
         "energia.c"
         "tarjeta.c"
         "libroteca.c"
         "librospi.c"
         "tapa.c"
         "epub.c"
         "red.c"
         "repasos_sd.c"
         "contenido.c"
         "sueno.c"
         "guardado.c"
         "relevo.c"
         "actualiza.c"
         "ajustes.c"
         "consolapantalla.c"
         "selector.c"
         "${NUCLEO}/agenda.c"
         "${NUCLEO}/elegir.c"
         "${NUCLEO}/cuentas.c"
         "${NUCLEO}/gfx.c"
         "${NUCLEO}/vista.c"
         "${NUCLEO}/fuente.c"
         "${NUCLEO}/fuente_cuerpo.c"
         "${NUCLEO}/fuente_titulo.c"
         "${NUCLEO}/fuente_pequena.c"
         "${NUCLEO}/fuente_reloj.c"
         "${NUCLEO}/fuente_pila.c"
         "${NUCLEO}/fuente_mes.c"
         "${NUCLEO}/fuente_mes_titulo.c"
         "${NUCLEO}/cielo.c"
         "${NUCLEO}/fuente_temas.c"
         "${NUCLEO}/fuente_propuesta.c"
         "${NUCLEO}/logo.c"
         "${NUCLEO}/fuente_mar.c"
         "${NUCLEO}/mar.c"
         "${NUCLEO}/surcos.c"
         "${NUCLEO}/fuente_alhambra.c"
         "${NUCLEO}/aviso.c"
         "${NUCLEO}/final.c"
         "${NUCLEO}/fuente_aviso.c"
         "${NUCLEO}/patio.c"
         "${NUCLEO}/fuente_fuerte.c"
         "${NUCLEO}/fuente_lectura.c"
         "${NUCLEO}/lectura.c"
         "${NUCLEO}/iconos.c"
         "${NUCLEO}/teclas.c"
         "${NUCLEO}/portada.c"
         "${NUCLEO}/teclado.c"
         "${NUCLEO}/palabras.c"
         "${NUCLEO}/palabras_datos.c"
         "${NUCLEO}/render.c"
         "${NUCLEO}/maquetas.c"
         "${NUCLEO}/lanzador.c"
         "${NUCLEO}/opfmt.c"
         "${NUCLEO}/fusion.c"
         "${NUCLEO}/almacen.c"
         "${NUCLEO}/sha256.c"
         "${NUCLEO}/sinc.c"
         "${NUCLEO}/repasos.c"
         "${NUCLEO}/planificador.c"
         "${NUCLEO}/autonomia.c"
         "${NUCLEO}/novedad.c"
         "${NUCLEO}/arbitro.c"
         "${NUCLEO}/banco.c"
         "${NUCLEO}/edicion.c"
         "${NUCLEO}/clima.c"
         "${NUCLEO}/horario.c"
         "${NUCLEO}/repetir.c"
         "${NUCLEO}/calendario.c"
         "${NUCLEO}/alarma.c"
         "${NUCLEO}/trozos.c"
         "${NUCLEO}/pomodoro.c"
         "${NUCLEO}/diario.c"
         "${NUCLEO}/fuente_contador.c"
         "${APPS}/listas.c"
         "${APPS}/tareas.c"
         "${APPS}/tests.c"
         "${APPS}/noticias.c"
         "${APPS}/clima.c"
         "${APPS}/pomodoro.c"
         "${APPS}/estadisticas.c"
         "${APPS}/cambios.c"
         "${APPS}/estado.c"
         "${APPS}/horario.c"
         "${APPS}/calendario.c"
         "${APPS}/libros.c"
         "${APPS}/estudio.c"
         "${APPS}/tarjetas.c"
         "${APPS}/notas.c"
         "${APPS}/tienda.c"
         "${APPS}/capturas.c"
         "${APPS}/registro.c"
         "${APPS}/completar.c"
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

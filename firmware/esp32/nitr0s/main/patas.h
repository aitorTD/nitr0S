// patas — EL mapa de patas del Xteink X4 Classic, en un solo sitio.
//
// Es el fichero que decide si el firmware arranca o se lleva el aparato por
// delante, así que lleva escrito de dónde sale cada número y cuánto se fía uno
// de él. Un número sin procedencia en este fichero es un número que alguien
// copió de otro aparato parecido, y eso es exactamente como se rompe una
// unidad única.
//
// TRES NIVELES DE CONFIANZA, y están marcados uno a uno:
//
//   MEDIDO   — se leyó del aparato con el firmware de diagnóstico.
//   DEDUCIDO — sale del volcado de fábrica o de la hoja del chip.
//   SIN SABER — no se sabe. Vale -1 y nada que lo use debe compilar.
//
// REGLA QUE NO SE SALTA: ninguna pata se pone en modo SALIDA mientras su
// entrada en esta tabla no sea MEDIDO. Escribir en una pata que otro chip está
// metiendo a la fuerza es la forma realista de destruir la única unidad que
// hay, y no avisa: funciona hasta que el driver se calienta.
#ifndef NITR0S_PATAS_H
#define NITR0S_PATAS_H

// --- Lo que se sabe ----------------------------------------------------------

// MEDIDO (dossier F-11). Los cuatro botones cuelgan de UNA pata por una
// escalera de resistencias, leída por ADC1 canal 4. No son cuatro GPIO.
#define PATA_BOTONES 5
#define BOTONES_CANAL_ADC 4  // ADC1_CH4 == GPIO5 en el S3, no es casualidad

// MEDIDO (dossier F-11), con atenuación de 12 dB y 12 bits. Son los valores
// crudos en reposo de cada botón; los umbrales se calculan en botones.c a
// mitad de camino entre vecinos, no se escriben a mano.
#define ADC_ATRAS 3580
#define ADC_OK 2728
#define ADC_ARRIBA 1514
#define ADC_ABAJO 0
#define ADC_SUELTO 4095  // nada pulsado: la escalera sube a VDD

// --- Lo que NO se sabe -------------------------------------------------------
//
// El panel y la SD. Es el único bloqueo real que le queda al firmware: todo lo
// demás de esta carpeta está escrito y no los necesita.
//
// Se averigua por dos caminos, y los dos están preparados:
//   · herramientas/mapa-de-patas.py sobre el volcado de fábrica — no necesita
//     el aparato, solo el volcado, y ya está validado contra una imagen
//     conocida.
//   · prueba_de_tirones() en el diagnóstico — 73 µA, no escribe en ninguna
//     pata, y distingue «resistencia» de «transistor», o sea libre de ocupada.
#define PATA_SIN_SABER (-1)

// Cada una va con su guarda. Rellenar la tabla de verdad es cambiar el valor
// aquí; las guardas están para que comprobar-sintaxis.sh pueda inyectar unas
// patas de mentira y LEER EL DRIVER DE VERDAD, que si no se queda dentro de un
// #if que no compila nadie: justo el código que toca el hardware sería el único
// sin comprobar.
#ifndef PATA_PANEL_SCK
#define PATA_PANEL_SCK PATA_SIN_SABER
#endif
#ifndef PATA_PANEL_MOSI
#define PATA_PANEL_MOSI PATA_SIN_SABER
#endif
#ifndef PATA_PANEL_CS
#define PATA_PANEL_CS PATA_SIN_SABER
#endif
#ifndef PATA_PANEL_DC
#define PATA_PANEL_DC PATA_SIN_SABER
#endif
#ifndef PATA_PANEL_RST
#define PATA_PANEL_RST PATA_SIN_SABER
#endif
#ifndef PATA_PANEL_OCUPADO
#define PATA_PANEL_OCUPADO PATA_SIN_SABER  // BUSY: el panel dice cuándo acabó
#endif
#ifndef PATA_PANEL_ENCENDIDO
#define PATA_PANEL_ENCENDIDO PATA_SIN_SABER  // el raíl del panel, si lo hay
#endif

#ifndef PATA_SD_CLK
#define PATA_SD_CLK PATA_SIN_SABER
#endif
#ifndef PATA_SD_CMD
#define PATA_SD_CMD PATA_SIN_SABER
#endif
#ifndef PATA_SD_D0
#define PATA_SD_D0 PATA_SIN_SABER
#endif

#ifndef PATA_I2C_SDA
#define PATA_I2C_SDA PATA_SIN_SABER  // el medidor de batería vive aquí
#endif
#ifndef PATA_I2C_SCL
#define PATA_I2C_SCL PATA_SIN_SABER
#endif

// ¿Está el mapa del panel completo? Lo pregunta panel.c para negarse a
// escribir, y lo pregunta nitr0s.c para pintar la pantalla que lo explica en
// vez de quedarse en blanco sin decir por qué.
#define PANEL_MAPEADO                                            \
    (PATA_PANEL_SCK >= 0 && PATA_PANEL_MOSI >= 0 &&              \
     PATA_PANEL_CS >= 0 && PATA_PANEL_DC >= 0 &&                 \
     PATA_PANEL_RST >= 0 && PATA_PANEL_OCUPADO >= 0)

// --- Lo que no se toca -------------------------------------------------------
//
// DEDUCIDO de la hoja del ESP32-S3 y del eFuse del aparato (dossier F-21).
// No es una lista de consejos: tocar cualquiera de estas cuelga el aparato o
// lo deja sin consola.
//
//   GPIO 0        arranque (botón BOOT): a masa al arrancar entra en descarga
//   GPIO 19, 20   USB D-/D+ — ES la consola, por los pines pogo
//   GPIO 26..32   el flash SPI de 16 MB
//   GPIO 33..37   la PSRAM de 8 MB cuando va en OCTAL, que es lo probable
//   GPIO 3, 45    arranque (JTAG y voltaje del flash)
//   GPIO 46       arranque, y solo entrada
//
// GPIO 1..10 son ADC1 y GPIO5 son los botones: medir ahí estorba a los
// botones, por eso prueba_de_tirones() los salta.
#define PATA_PROHIBIDA(p)                                        \
    ((p) == 0 || (p) == 3 || (p) == 19 || (p) == 20 ||           \
     ((p) >= 26 && (p) <= 37) || (p) == 45 || (p) == 46)

#endif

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
//   DE FUERA — sale de ingeniería inversa ajena sobre ESTA MISMA placa,
//              confirmada en hardware por terceros, pero NO en esta unidad.
//   SIN SABER — no se sabe. Vale -1 y nada que lo use debe compilar.
//
// El nivel «DE FUERA» se añadió al encontrar el SDK FreeInk (MIT,
// github.com/Free-Ink/freeink-sdk), que trae el perfil XTEINK_X4_CLASSIC
// sacado del firmware de fábrica de esta placa. Que aplique a esta unidad no
// es una suposición: el volcado de este aparato lleva la etiqueta de placa
// ESP32S3_X4_CLA, que es exactamente la que el perfil dice describir.
//
// Aun así es un nivel por debajo de MEDIDO, y la diferencia importa: lo de
// fuera puede estar confirmado en veinte unidades y no en esta. Ver más abajo
// el caso de los botones, donde nuestra medición y la suya NO coinciden.
//
// REGLA QUE NO SE SALTA: ninguna pata se pone en modo SALIDA mientras su
// entrada en esta tabla no sea MEDIDO. Escribir en una pata que otro chip está
// metiendo a la fuerza es la forma realista de destruir la única unidad que
// hay, y no avisa: funciona hasta que el driver se calienta.
#ifndef NITR0S_PATAS_H
#define NITR0S_PATAS_H

// --- Lo que se sabe ----------------------------------------------------------

// LOS BOTONES, MEDIDOS CON EL APARATO DELANTE el 16-12-2026.
//
// Siete entradas digitales sueltas, todas activas a nivel bajo con resistencia
// de subida. Se abrieron las siete, se pulsó una por una y se leyó cuál bajaba.
// LAS SIETE RESPONDEN, el botón de encendido incluido.
//
// Con esto se cierra el conflicto que estuvo escrito aquí semanas. NO hay
// escalera de resistencias ni ADC: eso era el dossier F-11, y estaba mal. Los
// tres valores intermedios que se midieron (1514, 2728, 3580) no eran
// escalones, eran rebotes o lecturas a medio camino que el diagnóstico
// promedió creyendo que medía niveles. Lo único que encajaba —4095 en reposo y
// 0 pulsado— era GPIO5 solo, que es una de las siete. El perfil de FreeInk
// tenía razón en que son patas sueltas, y se equivocaba en el orden.
//
// Y EL ORDEN ES LO QUE MÁS IMPORTABA, porque la barra de acciones coloca cada
// etiqueta encima de su botón por él. Lo que se creía y lo que hay:
//
//     fila de abajo, de izquierda a derecha
//     se creía:  GPIO5  GPIO2  GPIO8  GPIO9
//     ES:        GPIO9  GPIO8  GPIO5  GPIO2
//
// O sea que las cuatro etiquetas llevaban desde el principio señalando al
// botón equivocado. Eso explica el «no me entero de cuál es cuál».
//
// LAS PATAS SE NOMBRAN POR SU POSICIÓN, no por lo que hacen. Lo que hace cada
// una se decide en el mapa de teclas y se puede cambiar desde Ajustes; dónde
// está en el plástico, no. Nombrarlas por la acción es lo que dejó una pata
// llamada IZQUIERDA que resultó ser la tecla de bajar.
//
// Las dos laterales están en el MISMO canto, una encima de otra, no una a cada
// lado como se suponía.
//
// CUÁL DE LAS DOS ES LA DE ARRIBA: GPIO0. Lo dijo el teclado.
//
// Costó dos intentos porque hasta el teclado no había forma de verlo. En la
// sesión de medida solo se apuntó que las dos respondían, no cuál estaba
// encima. Luego se probó con izquierda y derecha colgando de ellas, y «va al
// revés» no vale como prueba: nadie sabe de memoria si la de arriba tiene que
// ir a la izquierda o a la derecha, así que la respuesta se confundió con la
// pregunta y se cambió hacia el lado equivocado.
//
// En el teclado no hay esa duda. La rejilla se ve, las filas están una encima
// de otra, y «sube» o «baja» se comprueba de un vistazo. Por eso esto queda
// cerrado aquí y no se vuelve a tocar: si algún día parece invertido otra
// vez, lo que hay que mirar es el mapa de teclas, no estas dos líneas.

#define PATA_LAT_SUP 0  // lateral, la de arriba
#define PATA_LAT_INF 7  // lateral, la de abajo
#define PATA_INF_1 9    // fila de abajo, la primera por la izquierda
#define PATA_INF_2 8
#define PATA_INF_3 5
#define PATA_INF_4 2    // fila de abajo, la última por la derecha
#define PATA_BOTON_ENCENDIDO 3

// GPIO4 figura en el perfil de FreeInk como entrada sin uso y rol
// desconocido. No se ha mirado.

// Lo que había aquí: los valores de ADC de la escalera de resistencias
// (ADC_ATRAS 3580, ADC_OK 2728, ADC_ARRIBA 1514, ADC_ABAJO 0, ADC_SUELTO
// 4095). Se han quitado porque no describían nada: la escalera no existe. Se
// deja escrito que existieron, y que lo que parecían cuatro escalones limpios
// durante semanas eran rebotes de UNA pata digital.

// --- El panel, la SD y el I2C ------------------------------------------------
//
// DE FUERA, confianza alta. Salen del perfil XTEINK_X4_CLASSIC del SDK FreeInk
// (MIT), sacado por ingeniería inversa del firmware de fábrica de esta placa:
// la función de inicio FUN_4214c798 monta el bus SPI del panel con
// FUN_4214d260(bus, 11, 12, 13, 14) —MOSI 11, SCLK 12, CS 13, DC 14— y el
// camino de arranque ata el resto de la tupla como RESET 10 y BUSY 18, con
// FUN_42148418 pulsando RESET alto-bajo-alto. Su documento lo marca como
// confirmado en hardware.
//
// Aplica a ESTE aparato: su volcado lleva la etiqueta ESP32S3_X4_CLA, la misma
// que el perfil dice describir.
//
// Esto NO es MEDIDO en esta unidad, y por eso el primer arranque con el panel
// vivo es un acto deliberado, no un efecto secundario de recompilar.
#ifndef PATA_PANEL_SCK
#define PATA_PANEL_SCK 12
#endif
#ifndef PATA_PANEL_MOSI
#define PATA_PANEL_MOSI 11  // solo escritura: este bus no tiene MISO
#endif
#ifndef PATA_PANEL_CS
#define PATA_PANEL_CS 13
#endif
#ifndef PATA_PANEL_DC
#define PATA_PANEL_DC 14  // comando = bajo, dato = alto
#endif
#ifndef PATA_PANEL_RST
#define PATA_PANEL_RST 10  // reset activo a nivel bajo
#endif
#ifndef PATA_PANEL_OCUPADO
#define PATA_PANEL_OCUPADO 18  // BUSY: entrada, activa a nivel alto
#endif
#ifndef PATA_PANEL_ENCENDIDO
// GPIO1 es el raíl maestro de periféricos y panel, que el firmware de fábrica
// pone alto al arrancar. OJO: en el perfil de FreeInk el campo powerEnable del
// panel va sin asignar y el raíl se declara aparte, porque no es del panel: lo
// alimenta todo. Aquí se pone como raíl del panel porque es quien lo necesita,
// pero si algún día se añade otro periférico, el raíl es compartido.
#define PATA_PANEL_ENCENDIDO 1
#endif

// La velocidad del bus. 10 MHz es lo que usan todos los perfiles Xteink, no un
// número elegido: el panel aguanta más pero las pistas de esta placa no están
// medidas para ello.
#ifndef PANEL_SPI_HZ
#define PANEL_SPI_HZ 10000000
#endif

// El controlador del panel VARÍA DE UNIDAD A UNIDAD en esta misma placa:
// SSD1677, UC8179 o UC8279, los tres sobre el mismo cristal de 800x480 y el
// mismo mapa de patas. Un firmware clavado a uno enseña una pantalla en blanco
// en otro, sin error.
//
// Se distingue preguntándoselo: reset, comando 0x70, y se leen tres bytes por
// MOSI —medio dúplex, que este bus no tiene MISO—. El byte 2 es el panel:
//
//     0x01 QY 4.28      -> UC8179        0x02 QY 4.28       -> UC8279
//     0x40 BOE 4.28     -> UC8179        0x68/0x69 ZHX      -> UC8279
//                                        0x41/0x42 BOE D/E  -> UC8279
//
// Si no lo reconoce, el recurso es la NVS de fábrica: espacio «hw_calib»,
// clave «screenType» (u8: 1 = UC8179, 2 = UC8279, otro = SSD1677). Y si no
// está la clave, UC8279.
//
// En la NVS de este aparato aparece «hw_calib», así que el recurso existe.
#ifndef PANEL_CMD_VERSION
#define PANEL_CMD_VERSION 0x70
#endif

// DE FUERA. La tarjeta va por SDMMC nativo de 1 bit, ranura 1, no por SPI.
// GPIO6 es su habilitación ACTIVA A NIVEL BAJO: el montaje de fábrica la pulsa
// 80 ms alto, 120 ms bajo, y la deja baja mientras usa la tarjeta.
#ifndef PATA_SD_CLK
#define PATA_SD_CLK 41
#endif
#ifndef PATA_SD_CMD
#define PATA_SD_CMD 42
#endif
#ifndef PATA_SD_D0
#define PATA_SD_D0 40
#endif
#ifndef PATA_SD_ENCENDIDO
#define PATA_SD_ENCENDIDO 6  // activa a nivel BAJO
#endif

// DE FUERA. Un solo bus I2C a 400 kHz con tres inquilinos:
//   0x63  CW2017, medidor de batería  (no hay ADC de batería en esta placa)
//   0x51  BM8563, reloj, compatible con PCF8563
//   0x6B  QMI8658, acelerómetro de 6 ejes, sin pata de interrupción
#ifndef PATA_I2C_SDA
#define PATA_I2C_SDA 39
#endif
#ifndef PATA_I2C_SCL
#define PATA_I2C_SCL 38
#endif
#define I2C_HZ 400000
#define I2C_BATERIA 0x63
#define I2C_RELOJ 0x51
#define I2C_IMU 0x6B

// DE FUERA. GPIO21 es la línea STAT del cargador, ALTA mientras carga.
#ifndef PATA_CARGA
#define PATA_CARGA 21
#endif

// LA GEOMETRÍA NO CUADRA CON LA NUESTRA, y hay que resolverlo antes de creerse
// la primera pantalla que salga.
//
// nitr0S pinta 480 de ancho por 800 de alto, en vertical. El perfil de FreeInk
// declara 800x480 y dice que el barrido nativo del panel es apaisado, con la
// transformación de montaje «pendiente de hardware» incluso para ellos.
//
// O sea: el cristal se mira en vertical pero se escribe en apaisado, y en
// medio hace falta un giro que todavía no está escrito. Si la primera imagen
// sale girada o cortada, es esto y no el mapa de patas.
#define PANEL_NATIVO_ANCHO 800
#define PANEL_NATIVO_ALTO 480

#define PATA_SIN_SABER (-1)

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

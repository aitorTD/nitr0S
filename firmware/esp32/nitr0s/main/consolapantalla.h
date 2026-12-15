// consolapantalla — el lienzo del aparato, visto por la consola USB.
//
// MIENTRAS NO SE SEPA EL MAPA DE PATAS DEL PANEL, ESTA ES LA PANTALLA. El
// lienzo se pinta igual —mismo renderizador, misma tipografía, mismas
// maquetas— y en vez de ir a la tinta se vuelca en bloques por el puerto serie.
//
// No es un apaño para salir del paso: es lo que permite ver las pantallas de
// nitr0S EN EL APARATO, con sus datos de verdad, sin haber tocado una sola
// pata. Y el día que haya panel sigue valiendo, porque ver en el portátil lo
// que hay en la tinta es exactamente lo que hace falta para depurar.
//
// Va en su propio fichero y sin una sola llamada a ESP-IDF a propósito: así
// se compila también en el ordenador, y `make consola` enseña su salida con
// pantallas de verdad antes de grabar nada en el aparato.
#ifndef NITR0S_CONSOLAPANTALLA_H
#define NITR0S_CONSOLAPANTALLA_H

#include <stdint.h>

// El bloque. 8×16 sobre 480×800 da 60 columnas por 50 filas, que entra en
// cualquier terminal sin doblarse. Doblarse lo haría ilegible: una pantalla
// partida en dos no se puede juzgar.
#define CONSOLA_BLOQUE_X 8
#define CONSOLA_BLOQUE_Y 16

// Vuelca el lienzo. `bits` es un bit por píxel, 1 = tinta, el mismo formato
// que n0_lienzo_t: no hay conversión por medio.
void consola_pantalla(const uint8_t *bits, int ancho, int alto);

// Y la pantalla EXACTA, en base64, entre marcas que una herramienta puede
// buscar. Los bloques de arriba sirven para juzgar una maqueta de un vistazo,
// pero con un bloque por glifo el texto no se puede leer, y a veces lo que hay
// que comprobar es justo el texto. Esto saca el PBM entero —el mismo formato
// que el simulador— para que herramientas/pantalla.py lo convierta en imagen.
//
// Son unos 64 KB de texto por pantalla. Por el USB-Serial/JTAG eso es un
// instante; por un UART de 115200 serían seis segundos, así que no se llama en
// cada refresco, solo cuando se pide.
#define CONSOLA_MARCA_INICIO "---8<--- nitr0S pantalla pbm base64"
#define CONSOLA_MARCA_FIN "--->8--- fin"

void consola_pantalla_base64(const uint8_t *bits, int ancho, int alto);

#endif

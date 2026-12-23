// guardado — los registros de operaciones, en flash, sobreviviendo al apagón.
//
// SON DOS REGIONES Y NO UNA, y la segunda llegó tarde:
//
//   SALIDA   lo que escribe el aparato. Vive en la partición `spiffs`.
//   ENTRADA  lo que baja del servidor. Vive en la partición `coredump`.
//
// La de entrada no existía, y eso era un agujero de verdad: lo que mandaba el
// servidor se fusionaba en RAM y no se guardaba en ningún sitio, así que al
// cortar la corriente desaparecía. La lista de la compra salía vacía en cada
// arranque hasta que alguien se acordaba de sincronizar, y el aparato se
// bajaba el conjunto ENTERO cada vez porque tampoco recordaba por dónde iba.
// Para algo que se define como «sin conexión primero», perder lo ajeno en cada
// arranque es exactamente lo contrario de lo que promete.
//
// Las dos comparten TODO el código. Están parametrizadas y no copiadas a
// propósito: dos ficheros con la misma lógica de borrado y añadido se separan,
// y el que se arregla nunca es el que falla.
//
// El almacén promete que «una escritura que devuelve N0_OK está EN EL
// REGISTRO, con marco y CRC, y sobrevive a un corte de corriente». En el
// simulador y en el navegador esa promesa la cumplía otro; aquí la cumple
// este fichero, y es la única parte del firmware donde la promesa es literal.
//
// DÓNDE: dos particiones de la tabla DE FÁBRICA, `spiffs` en 0xfd0000 (80 KB)
// y `coredump` en 0xfe4000 (112 KB). Ninguna se usa como sistema de ficheros:
// las dos se usan EN CRUDO, porque lo que hay que guardar ya es un registro
// con marcos y CRC, y meterlo dentro de otro sistema de ficheros solo añade
// otra cosa que puede corromperse.
//
// Se usan esas y no particiones nuevas porque la tabla NO SE TOCA: la imagen
// va en app1 de la tabla de fábrica, y cambiar la tabla perdería la ranura de
// fábrica, que es el único camino de vuelta.
//
// POR QUÉ NO HACE FALTA BORRAR PARA AÑADIR: en flash NOR, escribir solo pasa
// bits de 1 a 0. Una región borrada es todo unos, así que añadir por delante
// nunca necesita borrar. Solo se borra al empezar de cero.
#ifndef NITR0S_GUARDADO_H
#define NITR0S_GUARDADO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 0x14000 = 81920. Es el tamaño de la partición en la tabla de fábrica, y es
// también el tope del registro en RAM: igualarlos hace que el registro nunca
// pueda crecer más que su sitio en flash, y entonces la cuota la corta el
// almacén con su propia bandera `lleno` en vez de cortarla este fichero con
// una pérdida de datos.
//
// Esto estuvo un rato en 0xC000 = 49152 por una lectura mal hecha. Lo que el
// enlazador llama «Remain» en DIRAM NO es el montón: ESP-IDF junta varias
// regiones y reparte, y con 90 KB de «Remain» el aparato arrancó con 185 920
// bytes de montón libre. Medido en el aparato, con la radio y el TLS
// levantados a la vez —el momento más caro de todo el firmware—, el suelo
// quedó en 134 916 bytes libres. Sobra sitio, así que el registro vuelve a su
// tamaño entero.
//
// La regla que queda de aquello: este número se cambia con una lectura del
// mínimo histórico del montón delante, no con una cuenta de servilleta sobre
// la salida del enlazador.
#define GUARDADO_TAM 0x14000

// 0x1c000 = 114688. La partición `coredump` de la tabla de fábrica, entera.
//
// SE USA ESA Y NO UNA NUEVA porque la tabla de particiones NO SE TOCA: la
// imagen va en app1 de la tabla de fábrica y cambiarla perdería la ranura de
// fábrica, que es el único camino de vuelta. `coredump` es la única región que
// quedaba libre, y está libre de verdad: el firmware compila con
// CONFIG_ESP_COREDUMP_ENABLE_TO_NONE, así que nadie vuelca nada ahí.
//
// LO QUE SE PIERDE A CAMBIO: el día que se quiera un volcado de memoria tras un
// pánico, ya no hay sitio donde ponerlo. Se acepta porque hoy no se usa y
// porque la alternativa —que los datos del dueño no sobrevivan a un apagón—
// es peor que no poder depurar un cuelgue.
#define RECIBIDO_TAM 0x1c000

// Una región. Opaca a propósito: quien la usa no tiene por qué saber en qué
// partición cae ni cuánto lleva escrito, y dejarlo abierto invitaría a
// escribir en la de al lado.
typedef struct guardado_region guardado_region_t;

extern guardado_region_t *const GUARDADO_SALIDA;
extern guardado_region_t *const GUARDADO_ENTRADA;

// Cuánto mide la región, para saber qué buffer hace falta.
size_t guardado_tam(const guardado_region_t *r);

// Abre la partición y vuelca lo guardado en `log`. Devuelve los bytes leídos,
// que son TODOS los de la región: quien llama se los pasa a
// n0_almacen_cargar(), que ya sabe parar donde el último marco deje de cuadrar.
//
// `cap` tiene que ser al menos GUARDADO_TAM. Devuelve 0 si no hay partición,
// y entonces el aparato funciona pero NO RECUERDA, que hay que decirlo y no
// esconderlo.
size_t guardado_abrir(guardado_region_t *r, uint8_t *log, size_t cap);

// Deja la región en condiciones de que se pueda AÑADIR. Se llama UNA vez,
// justo después de n0_almacen_cargar() y con lo que ésta devolvió.
//
// Es el paso que de verdad importa, y no es contabilidad: añadir en flash sin
// borrar solo funciona si lo que hay por delante está borrado, y hay dos casos
// en los que NO lo está:
//
//   · PRIMER ARRANQUE. La partición trae lo que dejara el firmware de fábrica.
//     Escribir ahí encima no pondría los bits a uno y el registro saldría
//     corrupto en el arranque siguiente, no en éste.
//   · CORTE DE CORRIENTE A MITAD DE UN MARCO. La pasada de recuperación
//     descarta la cola rota —para eso está— pero esos bytes siguen en la
//     flash, y el siguiente añadido caería justo encima.
//
// En los dos casos se borra la región entera y se vuelve a escribir el prefijo
// bueno, que como mucho son 80 KB. Devuelve false si la flash falló, y
// entonces el aparato funciona pero NO GUARDA, que hay que decirlo.
bool guardado_recuperar(guardado_region_t *r, const uint8_t *log, size_t validos);

// Añade a flash lo que haya crecido el registro. Idempotente: llamarlo sin
// cambios no escribe nada. Devuelve false si la escritura falló, y entonces
// lo que el almacén cree guardado NO lo está.
bool guardado_anadir(guardado_region_t *r, const uint8_t *log, size_t n);

// ¿Es lo que hay en la flash lo mismo que en RAM? Antes de borrar el original de algo.
bool guardado_igual(const guardado_region_t *r, const uint8_t *log, size_t n);

// Borra la región y la escribe entera otra vez, mirando que haya quedado bien.
bool guardado_rehacer(guardado_region_t *r, const uint8_t *log, size_t n);

// Borra la región entera. Solo para empezar de cero a propósito.
bool guardado_borrar(guardado_region_t *r);

size_t guardado_escrito(const guardado_region_t *r);
bool guardado_hay(const guardado_region_t *r);

#endif

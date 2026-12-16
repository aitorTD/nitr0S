// guardado — el registro de operaciones, en flash, sobreviviendo al apagón.
//
// El almacén promete que «una escritura que devuelve N0_OK está EN EL
// REGISTRO, con marco y CRC, y sobrevive a un corte de corriente». En el
// simulador y en el navegador esa promesa la cumplía otro; aquí la cumple
// este fichero, y es la única parte del firmware donde la promesa es literal.
//
// DÓNDE: la partición `spiffs` de la tabla DE FÁBRICA, en 0xfd0000, 80 KB.
// No se usa como sistema de ficheros SPIFFS: se usa EN CRUDO, porque lo que
// hay que guardar ya es un registro con marcos y CRC y meterlo dentro de otro
// sistema de ficheros solo añade otra cosa que puede corromperse.
//
// Se usa esa partición y no una nueva porque la tabla de particiones NO SE
// TOCA: la imagen va en app1 de la tabla de fábrica, y cambiar la tabla
// perdería la ranura de fábrica, que es el único camino de vuelta.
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

// Abre la partición y vuelca lo guardado en `log`. Devuelve los bytes leídos,
// que son TODOS los de la región: quien llama se los pasa a
// n0_almacen_cargar(), que ya sabe parar donde el último marco deje de cuadrar.
//
// `cap` tiene que ser al menos GUARDADO_TAM. Devuelve 0 si no hay partición,
// y entonces el aparato funciona pero NO RECUERDA, que hay que decirlo y no
// esconderlo.
size_t guardado_abrir(uint8_t *log, size_t cap);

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
bool guardado_recuperar(const uint8_t *log, size_t validos);

// Añade a flash lo que haya crecido el registro. Idempotente: llamarlo sin
// cambios no escribe nada. Devuelve false si la escritura falló, y entonces
// lo que el almacén cree guardado NO lo está.
bool guardado_sincronizar(const uint8_t *log, size_t n);

// Borra la región entera. Solo para empezar de cero a propósito.
bool guardado_borrar(void);

size_t guardado_escrito(void);
bool guardado_hay(void);

#endif

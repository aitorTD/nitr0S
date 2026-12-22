// tapa — de la imagen que trae un libro a una portada de 1 bit.
//
// No sabe de ficheros, ni de tarjetas, ni de ESP-IDF: recibe los bytes de un JPEG
// o un PNG y deja un mapa de bits. Por eso se puede probar en el ordenador, y se
// prueba (pruebas/test_tapa.c).
#ifndef NITR0S_TAPA_H
#define NITR0S_TAPA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// `bits` son ((ancho+7)/8)*alto bytes, 1 = tinta. Devuelve false si la imagen no
// se entiende o no cabe en memoria; entonces `bits` no se ha tocado.
bool tapa_de_imagen(const uint8_t *datos, size_t n, uint8_t *bits, int ancho, int alto);

// Solo para las pruebas: la imagen en grises a un octavo, leyendo únicamente el
// primer coeficiente de cada bloque. La devuelve en memoria pedida con malloc.
uint8_t *tapa_jpeg_octavo(const uint8_t *datos, size_t n, int *w, int *h);

#endif

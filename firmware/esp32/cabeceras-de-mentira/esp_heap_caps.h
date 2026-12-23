// CABECERA DE MENTIRA. Copiada de la de verdad de ESP-IDF v6.1, recortada a lo
// que usa este firmware. Solo sirve para comprobar sintaxis en el ordenador;
// quien compila de verdad es ESP-IDF.
#pragma once
#include <stdint.h>
#include <stdlib.h>

#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)

size_t heap_caps_get_free_size(uint32_t caps);
size_t heap_caps_get_largest_free_block(uint32_t caps);
void *heap_caps_malloc(size_t size, uint32_t caps);
void *heap_caps_calloc(size_t n, size_t size, uint32_t caps);

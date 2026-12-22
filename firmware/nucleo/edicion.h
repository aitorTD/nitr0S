// edicion — leer el documento de noticias que compone el servidor.
//
// Lo escribe servidor/internal/noticias (Componer) y es una cabecera y, por cada
// noticia, una línea «id largo_titular largo_detalle largo_texto» con los tres
// textos detrás. No es JSON porque no lo escribe una persona: con los largos por
// delante no hay escapes que deshacer ni nada dentro de un texto que descuadre.
#ifndef NITR0S_EDICION_H
#define NITR0S_EDICION_H

#include <stddef.h>
#include <stdint.h>

// El mismo tope que MaxNoticias en el servidor.
#define N0_NOTICIAS_MAX 40

// Dónde cae cada texto dentro del documento, en bytes. Son posiciones y no
// punteros porque el documento vive en un buffer de la plataforma que se vuelve a
// pedir cada vez.
typedef struct {
    uint32_t id;
    uint32_t titular, detalle, texto;
    uint16_t n_titular, n_detalle;
    uint32_t n_texto;
} n0_noticia_t;

// Devuelve cuántas hay, o -1 si el documento no se entiende. Un documento cortado
// da -1 entero: media edición con pinta de edición es peor que un aviso.
int n0_edicion_leer(const char *doc, size_t n, n0_noticia_t *out, int max);

#endif

// epub — un .epub es un ZIP con HTML dentro, y aquí se convierte en texto.
//
// POR QUÉ SE CONVIERTE Y NO SE LEE DIRECTAMENTE.
//
// La app de libros pide «dame 3 KB de este libro a partir del byte N». Sobre
// un .txt eso es un fseek y ya está. Sobre un .epub no existe: el texto está
// repartido en capítulos comprimidos con deflate, y deflate no se puede
// rebobinar —para llegar al byte N hay que descomprimir desde el principio—.
// Pasar una página costaría descomprimir el libro entero otra vez, y hacia el
// final costaría segundos por página.
//
// Así que se convierte UNA VEZ a /sd/nitr0s/cache/<id>.lec y a partir de ahí
// todo lo de abajo es el camino rápido de siempre. La conversión tarda lo que
// tarde —es leer y descomprimir un fichero de megabytes con una tarjeta SD a
// 20 MHz— pero se paga una sola vez por libro, no una por página.
//
// La tarjeta es de quien usa el aparato y sus libros no se tocan: esto solo
// LEE los .epub y escribe en su propia carpeta de caché.
#ifndef NITR0S_EPUB_H
#define NITR0S_EPUB_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ¿El nombre acaba en .epub? Sin mirar el fichero, solo el nombre.
bool epub_es(const char *nombre);

// Lo que dice el libro de sí mismo, sin convertirlo. Los campos que no traiga
// salen vacíos, y no es un fallo.
typedef struct {
    char titulo[128];
    char autor[128];
    uint8_t *imagen;  // la portada tal como viene, JPEG o PNG. La suelta quien llama
    size_t n_imagen;
} epub_ficha_t;

// `tmp` es una ruta escribible de la que colgar ficheros de trabajo, que se borran
// al acabar. Devuelve false si el fichero no es un EPUB legible.
bool epub_ficha(const char *ruta, const char *tmp, epub_ficha_t *out);

// Convierte `ruta` (un .epub) en texto en `destino`: un párrafo por línea, con las
// marcas de título y de capítulo de nucleo/lectura.h.
//
// `progreso` se llama con el porcentaje hecho, para que quien llame pueda
// enseñar que el aparato está a algo. Puede ser NULL.
//
// Devuelve false si el fichero no es un ZIP legible, si le falta lo que un
// EPUB tiene que tener, o si no hay memoria. En ese caso `destino` queda
// borrado: medio libro convertido es peor que ninguno, porque se lee como si
// estuviera entero y se corta sin avisar.
bool epub_a_texto(const char *ruta, const char *destino, void (*progreso)(int pct));

#endif

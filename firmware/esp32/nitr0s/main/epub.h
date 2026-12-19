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
// Así que se convierte UNA VEZ a /sd/nitr0s/cache/<id>.txt y a partir de ahí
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

// ¿El nombre acaba en .epub? Sin mirar el fichero, solo el nombre.
bool epub_es(const char *nombre);

// Convierte `ruta` (un .epub) en texto plano en `destino`.
//
// `titulo` recibe, si se puede, el <dc:title> que declara el propio libro, que
// es mejor que el nombre del fichero. Sale vacío si el libro no lo dice; no es
// un fallo. Se devuelve aquí y no en una función aparte porque leerlo cuesta
// descomprimir el OPF, o sea los mismos 43 KB de RAM y el mismo rato: ya que
// se abre el libro, se saca todo de una pasada.
//
// `progreso` se llama con el porcentaje hecho, para que quien llame pueda
// enseñar que el aparato está a algo. Puede ser NULL.
//
// Devuelve false si el fichero no es un ZIP legible, si le falta lo que un
// EPUB tiene que tener, o si no hay memoria. En ese caso `destino` queda
// borrado: medio libro convertido es peor que ninguno, porque se lee como si
// estuviera entero y se corta sin avisar.
bool epub_a_texto(const char *ruta, const char *destino, char *titulo,
                  size_t cap_titulo, void (*progreso)(int pct));

#endif

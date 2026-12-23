// Lector del JSON de un banco de preguntas.
//
// El banco lo publica la consola y viaja por el canal de contenido —clase C1,
// direccionado por hash—, así que lo que le llega al aparato son los MISMOS
// BYTES que se pegaron en el formulario. Esto es lo que los entiende.
//
// POR QUÉ ESTÁ EN EL NÚCLEO Y NO EN LA CAPA DEL ESP32: porque es puro. Entra
// un buffer, sale una pregunta, no toca red ni tarjeta ni pantalla. Puesto
// aquí se prueba en el ordenador con `make todo`, que es donde se encuentran
// los fallos de un lector; puesto en la capa de abajo sólo se podría probar
// enchufando el aparato.
//
// NO ES UN LECTOR DE JSON GENERAL, y es importante no confundirlo con uno. Lee
// exactamente la forma que el validador del servidor garantiza y nada más. Un
// lector general tendría que decidir qué hacer con un número en notación
// científica, con un objeto anidado o con una clave repetida; este dice que no
// y se acabó. Ante la duda, falla: una pregunta mal leída es peor que una
// pregunta que no sale.
#ifndef N0_BANCO_H
#define N0_BANCO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// TOPES DEL APARATO, MÁS BAJOS QUE LOS DEL SERVIDOR, A PROPÓSITO.
//
// El validador admite enunciados de 1024 bytes y diez opciones de 256. Aquí no
// caben, y no por tacañería de memoria: no caben EN LA PANTALLA. Son 480×800
// con una letra que se lee a un palmo, y un enunciado de mil caracteres no es
// una pregunta difícil de pintar, es una pregunta que no se puede responder
// mirándola.
//
// Lo que no se hace es recortar en silencio: `recortado` lo dice, y quien
// pinta puede avisar. Un dato recortado sin avisar es una respuesta cambiada.
#define N0_BANCO_MAX_ENUNCIADO 320
#define N0_BANCO_MAX_OPCION 128
#define N0_BANCO_MAX_OPCIONES 6
#define N0_BANCO_MAX_NOMBRE 64
// Un banco de TARJETAS es el mismo documento con una sola opción por pregunta: el enunciado
// es el anverso y la opción, el reverso. Como no hay más, ocupa el sitio de las seis.
#define N0_BANCO_MAX_REVERSO (N0_BANCO_MAX_OPCIONES * N0_BANCO_MAX_OPCION)

typedef struct {
    uint64_t question_id;
    // Cuál es la buena, de 0 a n_opciones-1. -1 si el banco no la trae: el
    // esquema la declara opcional (`"correcta": null`) y una pregunta sin
    // respuesta correcta se puede enseñar, pero no corregir.
    int8_t correcta;
    uint8_t n_opciones;
    bool recortado;
    char enunciado[N0_BANCO_MAX_ENUNCIADO];
    char opciones[N0_BANCO_MAX_OPCIONES][N0_BANCO_MAX_OPCION];
} n0_banco_pregunta_t;

// Cuántas preguntas tiene el banco. 0 si el JSON no se entiende, que es lo
// mismo que un banco vacío desde el punto de vista de quien lo va a usar.
int n0_banco_cuantas(const char *json, size_t n);

// La pregunta `i`, contando desde 0. Devuelve false si no está o si no se
// entiende, y entonces `out` queda sin tocar.
//
// Recorre el JSON desde el principio en cada llamada. Es O(n) por pregunta y
// está bien que lo sea: el banco más gordo son unas decenas de kilobytes y
// pintar la pantalla cuesta 600 ms, o sea cuatro órdenes de magnitud más.
// Guardar un índice sería estado que mantener de acuerdo con el buffer, y ese
// es el estado que se queda viejo cuando alguien cambia de banco.
bool n0_banco_pregunta(const char *json, size_t n, int i, n0_banco_pregunta_t *out);

// Todas, de una pasada, y devuelve cuántas. Lo que recibe `ver` vale mientras dura la llamada.
int n0_banco_recorrer(const char *json, size_t n,
                      void (*ver)(void *ctx, int i, const n0_banco_pregunta_t *p), void *ctx);

// El nombre del banco, por si hace falta sin mirar la entidad que lo apunta.
bool n0_banco_nombre(const char *json, size_t n, char *out, size_t cap);

// Su bank_id, o 0 si no lo trae.
uint32_t n0_banco_id(const char *json, size_t n);

#endif

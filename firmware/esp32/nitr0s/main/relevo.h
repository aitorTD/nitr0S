// relevo — cambiar nitr0S por otra versión sin cable y SIN TOCAR LA FÁBRICA.
//
// El aparato tiene dos ranuras y app0 es del firmware de fábrica, que se conserva por
// decisión de quien usa el aparato. Así que todo pasa dentro de app1, que mide 7,9 MB:
//
//   app1 + 0         la que arranca (el gestor de arranque no sabe de otra)
//   app1 + 2,5 MB    la que espera: se baja aquí, y se comprueba aquí
//   app1 + 5 MB      la anterior, para poder volver
//
// LO DELICADO es relevo_copiar(): pisa el código que se está ejecutando. Corre entera
// desde la RAM, unos segundos, sin interrupciones y con el otro núcleo parado. Lo primero
// que borra es la cabecera y lo último que escribe es la cabecera, así que en cualquier
// punto intermedio la imagen NO ES VÁLIDA y, si se va la corriente, el gestor arranca
// app0: el aparato queda con la fábrica y nitr0S vuelve con el cable. Nunca queda a medias
// algo que parezca bueno. Se ensaya en firmware/esp32/ensayo-relevo.
#ifndef NITR0S_RELEVO_H
#define NITR0S_RELEVO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RELEVO_HUECO 0x280000u  // lo que cabe en cada sitio

typedef enum { RELEVO_ESPERA = 1, RELEVO_ANTERIOR = 2 } relevo_sitio_t;

// Va en la imagen justo detrás de esp_app_desc_t. El servidor lee los mismos bytes
// (servidor/internal/firmware).
#define RELEVO_FIRMA 0x3053726Eu  // «nrS0»
typedef struct {
    uint32_t firma;
    uint32_t fecha;  // del commit, unix
} relevo_marca_t;

typedef struct {
    uint32_t n;  // bytes de la imagen
    uint32_t fecha;
    char version[32];
} relevo_imagen_t;

uint32_t relevo_fecha(void);  // la de la que corre

// Escribe un trozo. Hay que ir en orden: al empezar cada bloque de 64 KB lo borra.
bool relevo_escribir(relevo_sitio_t s, uint32_t off, const void *datos, size_t n);
bool relevo_leer(relevo_sitio_t s, uint32_t off, void *datos, size_t n);

// Qué dice que es lo que hay ahí, sin comprobar que esté entero.
bool relevo_leer_version(relevo_sitio_t s, relevo_imagen_t *out);

// ¿Hay ahí un nitr0S entero, con todas sus sumas bien? Tarda del orden de un segundo.
bool relevo_mirar(relevo_sitio_t s, relevo_imagen_t *out);

// Guarda la que corre en RELEVO_ANTERIOR.
bool relevo_guardar_esta(void);

// Pone la de `s` a arrancar y reinicia. Si algo no cuadra vuelve, sin haber tocado nada.
// Antes de llamarla: todo guardado, la tarjeta desmontada y la radio apagada.
void relevo_copiar(relevo_sitio_t s);

#endif

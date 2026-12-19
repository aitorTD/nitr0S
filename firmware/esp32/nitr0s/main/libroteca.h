// libroteca — los libros de la tarjeta. La otra mitad del servicio `libros`.
//
// Aquí vive TODO lo que sabe de ficheros y de formatos; la app solo pide
// libros por número y texto por byte. Ver la cabecera de libroteca.c para qué
// se espera encontrar en la tarjeta.
#ifndef NITR0S_LIBROTECA_H
#define NITR0S_LIBROTECA_H

#include "../../../nucleo/app.h"

// Tope de libros que se listan. No es el tope de la tarjeta: es el de la
// estantería, y pasarse de aquí significa que los de más no se ven. Dieciséis
// son cuatro páginas de estantería, que ya es más de lo que nadie recorre con
// cuatro botones.
#define LIBROTECA_MAX 16

n0_err_t libroteca_n(n0_ctx_t *c, int *n);
n0_err_t libroteca_info(n0_ctx_t *c, int i, n0_libro_t *out);
n0_err_t libroteca_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope,
                         uint32_t *puestos);
n0_err_t libroteca_marcar(n0_ctx_t *c, const char *id, uint32_t leido);
n0_err_t libroteca_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                           int16_t alto);

// Olvidar lo explorado. La tarjeta no se puede cambiar en caliente en este
// aparato —no hay detección de inserción—, así que esto es para cuando el
// propio firmware escribe algo, no para refrescar.
void libroteca_releer(void);

// A quién avisar mientras se convierte un .epub, con el porcentaje hecho.
//
// Convertir un libro tarda —hay que descomprimirlo entero— y pasa dentro de
// una llamada que la app cree instantánea. Sin esto el aparato se queda
// quieto y mudo medio minuto, que es indistinguible de haberse colgado.
void libroteca_al_trabajar(void (*cb)(int pct));

// Convierte el libro si hace falta. TARDA SEGUNDOS: no se llama desde un
// manejador de evento, sino desde el bucle, cuando la app lo ha pedido.
bool libroteca_preparar(const char *id);

#endif

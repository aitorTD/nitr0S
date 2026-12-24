// libroteca — los libros de la tarjeta. La otra mitad del servicio `libros`.
//
// Aquí vive TODO lo que sabe de ficheros y de formatos; la app solo pide
// libros por número y texto por byte. Ver la cabecera de libroteca.c para qué
// se espera encontrar en la tarjeta.
#ifndef NITR0S_LIBROTECA_H
#define NITR0S_LIBROTECA_H

#include "../../../nucleo/app.h"

// Tope de libros que se listan: el de la estantería, no el de la tarjeta. Los de más no se
// ven. Caben los que se pueden subir al panel (internal/libros) y cien de los que ya hubiera.
// Son 180 KB de PSRAM.
#define LIBROTECA_MAX 400

n0_err_t libroteca_n(n0_ctx_t *c, int *n);
n0_err_t libroteca_info(n0_ctx_t *c, int i, n0_libro_t *out);
n0_err_t libroteca_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope,
                         uint32_t *puestos);
n0_err_t libroteca_marcar(n0_ctx_t *c, const char *id, uint32_t leido);
n0_err_t libroteca_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                           int16_t alto);

n0_err_t libroteca_letra(n0_ctx_t *c, int *letra, bool poner);

// Lleva a la tarjeta lo que haya cambiado: por dónde vas y el tamaño de letra.
// Cuando no hay nada, no cuesta nada. Se llama después de pintar y antes de dormir.
void libroteca_guardar(void);

// Los libros que manda la Pi (librospi.c). Poner uno lo mueve desde `de` a la estantería con
// ese nombre; quitarlo se lleva también su conversión, su portada y por dónde ibas. Al acabar
// se llama a libroteca_releer(), que vuelve a mirar qué hay.
bool libroteca_poner(const char *de, const char *nombre, const char *titulo, const char *autor);
bool libroteca_quitar(const char *nombre);
void libroteca_releer(void);
// El fichero del que sale el libro `i`, con su ruta entera, o NULL.
const char *libroteca_origen(int i);

// Explora la tarjeta y trae a memoria las primeras portadas. Tarda; una vez, al arrancar.
void libroteca_calentar(void);

// LAS PORTADAS QUE FALTAN, de una en una: cada una tarda uno o dos segundos. Las
// pide la estantería al enseñarse y las saca el bucle cuando nadie pulsa nada.
bool libroteca_tapa_pendiente(void);
void libroteca_tapa_sacar(void);
// Trae a memoria una portada ya hecha de las que rodean a la que se mira, para que pasar de
// página no la espere. Falso cuando ya están todas.
bool libroteca_adelantar(void);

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

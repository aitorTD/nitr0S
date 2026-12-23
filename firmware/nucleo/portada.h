// portada — la pantalla que se queda puesta cuando el aparato no está
// haciendo nada: el logotipo en grande sobre fondo negro, y abajo a la
// izquierda la versión y en qué estado quedó. Cada tema tiene la suya, con esas mismas
// tres cosas.
//
// Es la ÚNICA pantalla del proyecto que no pasa por el árbol de vista, y
// tiene su razón: un árbol describe algo con lo que se puede interactuar
// —tiene acciones, tiene vuelta atrás, y el validador exige las dos—. Esto no
// es una pantalla con la que se interactúe; es lo que queda en la tinta
// cuando ya no hay nadie escuchando. Meterla en el árbol habría obligado a
// inventarle acciones falsas para que el validador la dejara pasar.
//
// LA DE FÁBRICA VA EN NEGATIVO, y eso no es decoración. Es la única pantalla del aparato
// con el fondo en tinta, así que no se puede confundir con ninguna otra ni
// con el panel a medio refrescar. Cuesta un refresco completo y un barrido,
// que es justo lo que uno está dispuesto a pagar una vez al apagar.
#ifndef NITR0S_PORTADA_H
#define NITR0S_PORTADA_H

#include "fuente.h"
#include "gfx.h"
#include "render.h"

// Pinta la portada entera en `l`, que se limpia antes.
//
//   marca   fuente del logotipo. Cobertura reducida: solo pinta «nitr0S».
//   pie     fuente de la línea de abajo.
//   version lo que va después del cuadradito, p. ej. «0.1.0+bac9be8».
//   estado  lo que va después del punto medio, p. ej. «APAGADO».
//
//   tema    el que esté puesto. Los que traen `f_marca` ponen la suya y sus letras. Nulo es
//           el de fábrica.
//
// Cualquiera de las dos cadenas puede ser nula y entonces esa parte no se
// pinta; las dos fuentes hacen falta.
void n0_portada(n0_lienzo_t *l, const n0_fuente_t *marca, const n0_fuente_t *pie,
                const char *version, const char *estado, const n0_maqueta_t *tema);

#endif

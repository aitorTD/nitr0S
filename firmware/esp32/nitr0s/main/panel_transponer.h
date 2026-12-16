// panel_transponer — el lienzo del núcleo, puesto como lo quiere el cristal.
//
// Vive aparte de panel.c por dos razones. La primera es que no sabe nada del
// bus: recibe el lienzo y va entregando filas, y quien las manda es cosa de
// quien llama. La segunda es que así SE PUEDE PROBAR en el ordenador, que es
// lo único que convierte «he reescrito esto para que corra el doble» en algo
// comprobable en vez de en una esperanza.
#ifndef NITR0S_PANEL_TRANSPONER_H
#define NITR0S_PANEL_TRANSPONER_H

#include <stdbool.h>
#include <stdint.h>

#include "../../../nucleo/panel.h"

// LA GEOMETRÍA DEL PANEL, que NO es la del lienzo.
//
// El lienzo son 480x800 porque es como se mira el aparato. El panel se
// direcciona al revés: 800 FUENTES (que caen a lo largo del lado largo del
// cristal) por 600 PUERTAS direccionadas, de las que solo 480 existen de
// verdad, y empiezan en la 120.
//
// De ahí salen las dos cosas que había que arreglar: la resolución que se le
// declara, y que el lienzo hay que TRASPONERLO al volcarlo. Antes se le
// mandaban las filas del lienzo tal cual y por eso la imagen salía girada.
//
// Valores del perfil XTEINK_X4_CLASSIC del SDK FreeInk, sacados por ingeniería
// inversa del firmware de fábrica de esta placa.
#define PANEL_FUENTES 800
#define PANEL_PUERTAS_DIR 600
#define PANEL_PUERTAS_VIS 480
#define PANEL_PUERTA_PRIMERA 120
#define PANEL_FILA_BYTES (PANEL_FUENTES / 8)  // 100

#define PANEL_BYTES_POR_FILA ((N0_PANEL_ANCHO + 7) / 8)
#define PANEL_BYTES (PANEL_BYTES_POR_FILA * N0_PANEL_ALTO)

// Si la imagen sale al revés o en espejo, se corrige AQUÍ y en ningún otro
// sitio. El lienzo, el renderizador, el simulador y el navegador no se tocan:
// el que está montado girado es el cristal, no el proyecto.
//
// La transposición base manda la columna x del lienzo a la puerta x, y la fila
// y del lienzo a la fuente y. Los dos espejos cubren las cuatro orientaciones
// posibles sin tener que volver a pensarlo.
#ifndef PANEL_ESPEJO_FUENTE
#define PANEL_ESPEJO_FUENTE 0  // invierte el eje largo (las 800 fuentes)
#endif
#ifndef PANEL_ESPEJO_PUERTA
#define PANEL_ESPEJO_PUERTA 1  // invierte el eje corto (las 480 puertas)
#endif

// Se llama una vez por cada una de las PANEL_PUERTAS_DIR filas, en orden de
// puerta creciente, con PANEL_FILA_BYTES bytes. Si devuelve false se corta.
typedef bool (*panel_emitir_fn)(void *ctx, const uint8_t *fila);

// `invertir` manda el COMPLEMENTO de la imagen en las filas VISIBLES. Es para
// el barrido de limpieza. Las puertas que no se ven se quedan en blanco en los
// dos casos: invertirlas sería intentar llevar a negro un trozo de cristal que
// no mira nadie.
bool panel_transponer(const uint8_t *bits, bool invertir,
                      panel_emitir_fn emitir, void *ctx);

// Las dos de abajo son para la prueba, no para el aparato.
//
// La LENTA es la misma conversión escrita del modo obvio, un píxel por vuelta.
// No es código muerto ni una versión vieja que se quedó: es la DEFINICIÓN de
// lo que hay que hacer, y la rápida vale exactamente mientras dé lo mismo que
// ella. La prueba compara las dos.
bool panel_transponer_lento(const uint8_t *bits, bool invertir,
                            panel_emitir_fn emitir, void *ctx);
// Con los espejos como argumento, para poder probar las cuatro orientaciones
// sin recompilar.
bool panel_transponer_con(const uint8_t *bits, bool invertir, int espejo_fuente,
                          int espejo_puerta, panel_emitir_fn emitir, void *ctx);
bool panel_transponer_lento_con(const uint8_t *bits, bool invertir, int espejo_fuente,
                                int espejo_puerta, panel_emitir_fn emitir, void *ctx);

#endif

// muro — la pintura del tema Mylo Xyloto: una pared blanca con brochazos cruzados, plantillas,
// espray y chorretones. A un bit, cada color es una manera de llevar la pintura. Todo es dibujo
// propio: ver herramientas/genmylo.py.
#ifndef NITR0S_MURO_H
#define NITR0S_MURO_H
#include "gfx.h"
#define N0_MURO_ALTO 150   // lo que ocupa el pie de la pared por encima del suelo
#define N0_MURO_CERCA 136  // lo menos que se pinta en el inicio
#define N0_MURO_ENTERO 330 // y lo más, si hay sitio
// Una pasada de brocha que llena `r`: los cantos rotos y, con `seca`, sin pintura al final.
// La misma semilla da siempre la misma pasada, que es lo que deja darle la vuelta y volver.
void n0_muro_brochazo(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla, bool seca, uint8_t v);
void n0_muro_invertir(n0_lienzo_t *l, n0_rect_t r, uint32_t semilla);
// Una raya de tiza, y cuatro que hacen una caja y se cruzan en las esquinas.
void n0_muro_tiza(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t grueso, uint8_t v);
void n0_muro_marco(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
// Un círculo de una sola pasada, desde arriba y a derechas, hasta `mil`. Con `a_medias`, solo
// la mitad de las cerdas.
void n0_muro_aro(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t mil, bool a_medias, uint8_t v);
// La cabecera del inicio, del revés: una pasada negra a todo lo ancho hasta `alto`. Y lo que
// chorrea de ella.
void n0_muro_cabecera(n0_lienzo_t *l, int16_t alto);
void n0_muro_chorros(n0_lienzo_t *l, int16_t y);
// Lo pintado, desde `y0`, tan alto como quepa hasta `y1`; y la pantalla entera.
void n0_muro_mural(n0_lienzo_t *l, int16_t y0, int16_t y1, uint8_t v);
void n0_muro_entero(n0_lienzo_t *l, uint8_t v);
// El pie de la pared, apoyado en `suelo`.
void n0_muro_pie(n0_lienzo_t *l, int16_t suelo, uint32_t semilla, uint8_t v);
void n0_muro_corazon(n0_lienzo_t *l, int16_t cx, int16_t suelo, uint8_t v);
// `n` pasadas de las siete que tapan la pantalla.
void n0_muro_pasadas(n0_lienzo_t *l, int n, uint32_t semilla, uint8_t v);
#endif

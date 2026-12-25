// mar — el paisaje del tema Abisal. Arriba, el cielo: estrellas, o lluvia si llueve de
// verdad. Debajo de la línea del agua, casi nada: un animal grande y un buceador pequeño.
#ifndef NITR0S_MAR_H
#define NITR0S_MAR_H
#include "gfx.h"
enum { N0_MAR_BALLENA = 0, N0_MAR_MANTA, N0_MAR_TORTUGA, N0_MAR_MEDUSA, N0_MAR__N };
#define N0_MAR_ALTO 236   // lo que necesita un animal por encima del fondo
#define N0_MAR_CERCA 130  // la ballena que pasa por el inicio
#define N0_MAR_ENTERA 330 // y la del apagado, si hay sitio para ella
void n0_mar_ola(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, int16_t grueso, uint8_t v);
void n0_mar_lluvia(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_mar_animal(n0_lienzo_t *l, int cual, int16_t suelo, uint32_t semilla, uint8_t v);
void n0_mar_buceador(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v);
void n0_mar_burbujas(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v);
// Un círculo con agua hasta `mil`: lo que queda debajo se da la vuelta, así que el texto se
// pinta antes. En calma (`pausa`) el agua es a rayas y deja libre el centro. De `t0` a
// `t1` hay un renglón pequeño, que la superficie no parte.
void n0_mar_vaso(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, bool pausa, bool buzo, int32_t t0, int32_t t1);
// El cielo de noche, de arriba a `alto`: estrellas sueltas y la Vía Láctea, que entra por la
// izquierda a la altura de `eje`.
void n0_mar_via_lactea(n0_lienzo_t *l, int16_t alto, int32_t eje, uint8_t v);
// La ballena, a oscuras, en el hueco que haya entre `y0` e `y1`. No cabe: de eso se trata.
void n0_mar_pasa(n0_lienzo_t *l, int16_t y0, int16_t y1, uint8_t v);
// La ballena, saltando: girada `giro` décimas de grado, con el centro en (cx, cy) y solo lo que
// queda por encima de `agua`. Es maciza: tapa lo que tenga detrás.
void n0_mar_salta(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t giro, int32_t agua, uint8_t v);
// La pantalla apagada: la Vía Láctea, el agua y la ballena.
void n0_mar_noche(n0_lienzo_t *l);
#endif

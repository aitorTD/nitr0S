// gfx — framebuffer monocromo de 1 bit por píxel.
//
// Es el mismo código que acabará en el aparato: el simulador no lo sustituye,
// solo le pone otra salida. Eso es lo que hace que una propuesta visual
// revisada aquí se parezca a lo que se verá en el panel (brief §12.3).
#ifndef NITR0S_GFX_H
#define NITR0S_GFX_H

#include <stdbool.h>
#include <stdint.h>

// 1 = tinta (negro), 0 = papel (blanco). El panel es reflectante: el blanco es
// el que da contraste, así que el papel es el estado de reposo.
#define N0_PAPEL 0
#define N0_TINTA 1

typedef struct {
    int16_t x, y, w, h;
} n0_rect_t;

typedef struct {
    uint8_t *bits;   // una fila cada (ancho+7)/8 bytes, bit más significativo a la izquierda
    int16_t ancho;
    int16_t alto;
    int16_t paso;    // bytes por fila
    n0_rect_t recorte;  // todo dibujo se recorta aquí. Siempre vale, y nunca se sale del lienzo
} n0_lienzo_t;

void n0_lienzo_init(n0_lienzo_t *l, uint8_t *bits, int16_t ancho, int16_t alto);
void n0_limpiar(n0_lienzo_t *l);
void n0_punto(n0_lienzo_t *l, int32_t x, int32_t y, uint8_t v);
uint8_t n0_leer(const n0_lienzo_t *l, int32_t x, int32_t y);
// Un mapa de bits de w x h con la esquina en (x, y): donde tenga un uno, `v`; lo demás, como estaba.
// Una fila cada (w+7)/8 bytes, como el lienzo. Con NULL no pinta nada.
void n0_sello(n0_lienzo_t *l, const uint8_t *bits, int32_t w, int32_t h, int32_t x, int32_t y, uint8_t v);
void n0_rect_lleno(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_rect_borde(n0_lienzo_t *l, n0_rect_t r, uint8_t v);
void n0_hlinea(n0_lienzo_t *l, int16_t x, int16_t y, int16_t w, uint8_t v);
void n0_vlinea(n0_lienzo_t *l, int16_t x, int16_t y, int16_t h, uint8_t v);
// Línea entre dos puntos cualesquiera, Bresenham entero. Existe por los
// iconos de la pantalla de inicio: son trazos de línea y la mitad son
// diagonales, que con hlinea y vlinea no se pueden hacer.
void n0_linea(n0_lienzo_t *l, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t v);

// Invertir es el acuse de recibo más barato que existe en e-ink: una barra de
// selección invertida es todo el truco (brief, técnicas de respuesta).
void n0_invertir(n0_lienzo_t *l, n0_rect_t r);

// Una caja maciza de esquinas redondas. El radio se queda en lo que quepa.
void n0_rect_redondo(n0_lienzo_t *l, n0_rect_t r, int16_t radio, uint8_t v);
// Lo que la esquina se come del renglón `y` de esa caja, por cada lado.
int16_t n0_quita_esquina(n0_rect_t r, int16_t radio, int16_t y);

// Recorte: sirve para que una fila no pueda pintar fuera de su sitio.
void n0_recorte(n0_lienzo_t *l, n0_rect_t r);
void n0_sin_recorte(n0_lienzo_t *l);

#endif

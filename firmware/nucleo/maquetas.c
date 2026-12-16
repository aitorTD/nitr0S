// maquetas — propuestas de disposición para la fase visual.
//
// NINGUNA ESTÁ APROBADA. Son material para que el autor compare, que es
// exactamente lo que pide §12.3 del brief.
//
// Reajustadas el 28-11-2026 al panel REAL: 480 x 800 VERTICAL a 217 PPI, no
// 800 x 480 apaisado como se había supuesto. Un panel vertical cabe menos
// texto por línea y muchas más filas, así que los números cambian enteros.
//
// Todas respetan las restricciones FUNCIONALES de §12.1, que no son
// negociables: 1 bit, sin grises, sin trazos finos para nada importante, se
// pagina y no se hace scroll, y el acuse de una pulsación cabe en la región
// más pequeña posible.
#include "render.h"

extern const n0_fuente_t n0_fuente_cuerpo;
extern const n0_fuente_t n0_fuente_titulo;
extern const n0_fuente_t n0_fuente_pequena;
extern const n0_fuente_t n0_fuente_reloj;
extern const n0_fuente_t n0_fuente_logo;

// A — densa. Más filas por pantalla, reglas finas entre ellas, selección por
// barra invertida. Pensada para la lista de la compra en el supermercado,
// donde lo que se quiere es ver mucho de un vistazo.
const n0_maqueta_t n0_maqueta_densa = {
    .nombre = "densa",
    .descripcion = "más filas por página, reglas entre filas, selección invertida",
    .margen_x = 14,
    .margen_y = 10,
    .alto_cabecera = 54,
    .alto_fila = 52,
    .alto_barra = 56,
    .sangria_marca = 32,
    .regla_cabecera = 1,
    .regla_filas = 1,
    .sel_invertida = 1,
    .barra_arriba = 0,
    .f_titulo = &n0_fuente_titulo,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_logo = &n0_fuente_logo,
};

// B — holgada. Menos filas, más aire, sin reglas. Pensada para leerse de un
// vistazo con el aparato en la mano y con poca luz, que es la restricción real
// de este panel: sin luz frontal, el contraste y el tamaño son todo.
const n0_maqueta_t n0_maqueta_holgada = {
    .nombre = "holgada",
    .descripcion = "menos filas, más aire, sin reglas, selección invertida",
    .margen_x = 22,
    .margen_y = 18,
    .alto_cabecera = 66,
    .alto_fila = 72,
    .alto_barra = 64,
    .sangria_marca = 40,
    .regla_cabecera = 1,
    .regla_filas = 0,
    .sel_invertida = 1,
    .barra_arriba = 0,
    .f_titulo = &n0_fuente_titulo,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_logo = &n0_fuente_logo,
};

// C — cuña arriba. Barra de etiquetas ARRIBA y selección marcada con una cuña
// lateral en vez de invirtiendo la fila. Existe para poner a prueba una
// pregunta concreta: invertir una fila entera deja más fantasma que pintar una
// cuña de 5 píxeles, y eso solo se puede juzgar en el panel real.
const n0_maqueta_t n0_maqueta_cuna = {
    .nombre = "cuna",
    .descripcion = "barra de etiquetas arriba, selección por cuña lateral",
    .margen_x = 18,
    .margen_y = 12,
    .alto_cabecera = 58,
    .alto_fila = 60,
    .alto_barra = 58,
    .sangria_marca = 38,
    .regla_cabecera = 1,
    .regla_filas = 0,
    .sel_invertida = 0,
    .barra_arriba = 1,
    .f_titulo = &n0_fuente_titulo,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_logo = &n0_fuente_logo,
};

const n0_maqueta_t *const n0_maquetas[] = {
    &n0_maqueta_densa,
    &n0_maqueta_holgada,
    &n0_maqueta_cuna,
};
const int n0_n_maquetas = 3;

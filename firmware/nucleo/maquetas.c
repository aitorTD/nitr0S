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
// cuña lateral. Pensada para la lista de la compra en el supermercado, donde
// lo que se quiere es ver mucho de un vistazo.
//
// LA SELECCIÓN DEJÓ DE SER UNA BARRA INVERTIDA el 20-12-2026, y no por gusto.
// Es la maqueta que usa el aparato, y en este cristal el coste de un refresco
// escala con el ANCHO de lo que cambia, porque va montado girado y el barrido
// recorre columnas del lienzo. Una fila invertida cambia las 480 columnas, así
// que bajar una fila costaba un refresco entero —607 ms medidos— en cada
// pulsación: eso era «la lentitud al navegar». La cuña cambia 16 px de ancho.
//
// Lo que se pierde es contraste: una fila en negativo se ve desde más lejos
// que una cuña. Lo que se gana es que el aparato conteste. Y el brief §12.1 ya
// pedía que «el acuse de una pulsación quepa en la región más pequeña
// posible», que es exactamente esto.
const n0_maqueta_t n0_maqueta_densa = {
    .nombre = "densa",
    .descripcion = "más filas por página, reglas entre filas, selección por cuña",
    .margen_x = 14,
    .margen_y = 10,
    .alto_cabecera = 54,
    .alto_fila = 52,
    .alto_barra = 56,
    .sangria_marca = 32,
    .regla_cabecera = 1,
    .regla_filas = 1,
    .sel_invertida = 0,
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

// C — cuña arriba. Como la densa en lo de la cuña, y se diferencia ya solo en
// que pone la barra de etiquetas ARRIBA y da más aire a cada fila.
//
// Nació para poner a prueba una pregunta concreta —si invertir una fila entera
// deja más fantasma que pintar una cuña— y la pregunta se contestó por otro
// lado: la fila invertida no solo ensucia más, cuesta un refresco de pantalla
// entera por pulsación. La densa se quedó con la cuña, así que esta ya no es
// la alternativa a nada: es otra disposición.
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

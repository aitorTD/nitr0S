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
extern const n0_fuente_t n0_fuente_fuerte;
extern const n0_fuente_t n0_fuente_pequena;
extern const n0_fuente_t n0_fuente_reloj;
extern const n0_fuente_t n0_fuente_contador;
extern const n0_fuente_t n0_fuente_logo;

// A — densa. LA DEL APARATO, y desde el 22-12-2026 la que lleva la línea de
// diseño que eligió el autor (diseno/linea-de-diseno.md): tarjetas de borde de
// 2 px con sombra dura, cabecera y pie a sangre, lo hecho en negativo. Las
// medidas salen de su maqueta: tarjeta de 54 px, una cada 64, a 14 del borde.
// `margen_y` es 0 porque las dos franjas tocan el borde del cristal.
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
    .descripcion = "tarjetas de la línea de diseño, selección por cuña",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = 1,
    .sel_invertida = 0,
    .barra_arriba = 0,
    .f_titulo = &n0_fuente_titulo,
    .f_fuerte = &n0_fuente_fuerte,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_contador = &n0_fuente_contador,
    .f_logo = &n0_fuente_logo,
};

// B — holgada. Menos filas, más aire, sin reglas. Pensada para leerse de un
// vistazo con el aparato en la mano y con poca luz, que es la restricción real
// de este panel: sin luz frontal, el contraste y el tamaño son todo.
const n0_maqueta_t n0_maqueta_holgada = {
    .nombre = "holgada",
    .descripcion = "menos tarjetas, más aire, selección invertida",
    .margen_x = 22,
    .margen_y = 0,
    .alto_cabecera = 70,
    .alto_fila = 76,
    .alto_barra = 70,
    .alto_rotulo = 38,
    .sangria_marca = 48,
    .fondo = 1,
    .sel_invertida = 1,
    .barra_arriba = 0,
    .f_titulo = &n0_fuente_titulo,
    .f_fuerte = &n0_fuente_fuerte,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_contador = &n0_fuente_contador,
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
    .margen_y = 0,
    .alto_cabecera = 62,
    .alto_fila = 68,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 46,
    .fondo = 1,
    .sel_invertida = 0,
    .barra_arriba = 1,
    .f_titulo = &n0_fuente_titulo,
    .f_fuerte = &n0_fuente_fuerte,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_contador = &n0_fuente_contador,
    .f_logo = &n0_fuente_logo,
};

const n0_maqueta_t *const n0_maquetas[] = {
    &n0_maqueta_densa,
    &n0_maqueta_holgada,
    &n0_maqueta_cuna,
};
const int n0_n_maquetas = 3;

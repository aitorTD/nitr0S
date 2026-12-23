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
extern const n0_fuente_t n0_fuente_papel_reloj, n0_fuente_limpia_reloj, n0_fuente_clasica_reloj;
extern const n0_fuente_t n0_fuente_papel, n0_fuente_papel_dato;
extern const n0_fuente_t n0_fuente_limpia, n0_fuente_limpia_dato, n0_fuente_limpia_texto;
extern const n0_fuente_t n0_fuente_clasica, n0_fuente_clasica_dato;
extern const n0_fuente_t n0_fuente_cupertino_reloj;
extern const n0_fuente_t n0_fuente_ventanas, n0_fuente_ventanas_titulo, n0_fuente_ventanas_dato, n0_fuente_ventanas_reloj;
extern const n0_fuente_t n0_fuente_hoguera, n0_fuente_hoguera_titulo, n0_fuente_hoguera_dato, n0_fuente_hoguera_texto,
    n0_fuente_hoguera_reloj;
extern const n0_fuente_t n0_fuente_limpia_titular, n0_fuente_limpia_leida, n0_fuente_limpia_contador, n0_fuente_limpia_marca;
extern const n0_fuente_t n0_fuente_papel_contador, n0_fuente_papel_marca, n0_fuente_clasica_contador, n0_fuente_clasica_marca;
extern const n0_fuente_t n0_fuente_cupertino_contador, n0_fuente_ventanas_contador, n0_fuente_ventanas_marca;
extern const n0_fuente_t n0_fuente_hoguera_titular, n0_fuente_hoguera_contador, n0_fuente_hoguera_marca;
extern const n0_fuente_t n0_fuente_cabeza, n0_fuente_papel_texto, n0_fuente_limpia_titulo, n0_fuente_clasica_titulo;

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
    .nombre = "Nitro",
    .descripcion = "tarjetas de la línea de diseño, selección por cuña",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_RELIEVE,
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
    .fondo = N0_FONDO_RELIEVE,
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
    .fondo = N0_FONDO_RELIEVE,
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

// --- LOS TEMAS ------------------------------------------------------------------
//
// Los pidió el autor el 23-12-2026: «añadir diferentes estilos visuales del firmware».
// Cambian la letra, las cajas y el fondo; las medidas NO, que son las de la densa.
// Están explicados en diseno/linea-de-diseno.md.

// Aire: sin fondo, un hilo y esquinas redondas. Letra Inter.
static const n0_maqueta_t limpio = {
    .nombre = "Limpio",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .cajas = N0_CAJA_REDONDA,
    .cabeza = N0_CABEZA_LISA,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_limpia_titulo,
    .f_fuerte = &n0_fuente_limpia,
    .f_cuerpo = &n0_fuente_limpia_texto,
    .f_barra = &n0_fuente_limpia_dato,
    .f_valor = &n0_fuente_limpia_dato,
    .f_reloj = &n0_fuente_limpia_reloj,
    .f_contador = &n0_fuente_limpia_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_limpia_marca,
    .f_titular = &n0_fuente_limpia_titular,
    .f_leida = &n0_fuente_limpia_leida,
    .f_resumen = &n0_fuente_limpia_texto,
};

// Una página impresa: letra de libro y rayas en vez de cajas.
static const n0_maqueta_t papel = {
    .nombre = "Papel",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .cajas = N0_CAJA_RAYA,
    .cabeza = N0_CABEZA_CENTRADA,
    .etiqueta = N0_ETIQUETA_LISA,
    .minusculas = true,
    .f_titulo = &n0_fuente_cabeza,
    .f_fuerte = &n0_fuente_papel,
    .f_cuerpo = &n0_fuente_papel_texto,
    .f_barra = &n0_fuente_papel_dato,
    .f_valor = &n0_fuente_papel_dato,
    .f_reloj = &n0_fuente_papel_reloj,
    .f_contador = &n0_fuente_papel_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_papel_marca,
};

// Los ordenadores de 1984, que también eran de un bit: rayas en el título, ventanas y letra
// de píxel. SIN LA TRAMA GRIS de detrás, que la tuvo: medio lienzo de puntos alternos es lo
// que peor borra un refresco rápido, y dejaba fantasma en todas las pantallas.
static const n0_maqueta_t clasico = {
    .nombre = "Clásico",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .cajas = N0_CAJA_VENTANA,
    .cabeza = N0_CABEZA_RAYAS,
    .etiqueta = N0_ETIQUETA_RECUADRO,
    .minusculas = true,
    .f_titulo = &n0_fuente_clasica_titulo,
    .f_fuerte = &n0_fuente_clasica,
    .f_cuerpo = &n0_fuente_clasica,
    .f_barra = &n0_fuente_clasica_dato,
    .f_valor = &n0_fuente_clasica_dato,
    .f_reloj = &n0_fuente_clasica_reloj,
    .f_contador = &n0_fuente_clasica_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_clasica_marca,
    .f_titular = &n0_fuente_clasica_titulo,
    .f_leida = &n0_fuente_clasica,
    .f_resumen = &n0_fuente_clasica_dato,
};

// Los tres que pidió el autor el 23-12-2026. Son «a la manera de»: aquí no hay ni un
// dibujo ni una letra de Apple, de Microsoft ni de Mobius Digital.
//
// El teléfono: listas en una sola caja redonda y mucho blanco.
static const n0_maqueta_t cupertino = {
    .nombre = "Cupertino",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .cajas = N0_CAJA_GRUPO,
    .cabeza = N0_CABEZA_GRANDE,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_limpia_titulo,
    .f_fuerte = &n0_fuente_limpia,
    .f_cuerpo = &n0_fuente_limpia_texto,
    .f_barra = &n0_fuente_limpia_dato,
    .f_valor = &n0_fuente_limpia_dato,
    .f_reloj = &n0_fuente_cupertino_reloj,
    .f_contador = &n0_fuente_cupertino_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_limpia_marca,
    .f_titular = &n0_fuente_limpia_titular,
    .f_leida = &n0_fuente_limpia_leida,
    .f_resumen = &n0_fuente_limpia_texto,
};

// El ordenador de 1995: escritorio, ventanas con bisel y barra de tareas.
static const n0_maqueta_t ventanas = {
    .nombre = "Windows 95",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_ESCRITORIO,
    .cajas = N0_CAJA_BISEL,
    .cabeza = N0_CABEZA_BARRA,
    .etiqueta = N0_ETIQUETA_BARRA,
    .minusculas = true,
    .f_titulo = &n0_fuente_ventanas_titulo,
    .f_fuerte = &n0_fuente_ventanas,
    .f_cuerpo = &n0_fuente_ventanas,
    .f_barra = &n0_fuente_ventanas_dato,
    .f_valor = &n0_fuente_ventanas_dato,
    .f_reloj = &n0_fuente_ventanas_reloj,
    .f_contador = &n0_fuente_ventanas_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_ventanas_marca,
    .f_titular = &n0_fuente_ventanas_titulo,
    .f_leida = &n0_fuente_ventanas,
    .f_resumen = &n0_fuente_ventanas,
};

// Una acampada en el espacio. Los planetas del inicio cambian de sitio cada 22 minutos y
// la luna de las listas no está dos veces en el mismo sitio: ver cielo.h.
static const n0_maqueta_t outer_wilds = {
    .nombre = "Outer Wilds",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_CIELO,
    .cajas = N0_CAJA_CHAPA,
    .cabeza = N0_CABEZA_PLANETA,
    .etiqueta = N0_ETIQUETA_ORBITA,
    .minusculas = true,
    .f_titulo = &n0_fuente_hoguera_titulo,
    .f_fuerte = &n0_fuente_hoguera,
    .f_cuerpo = &n0_fuente_hoguera_texto,
    .f_barra = &n0_fuente_hoguera_dato,
    .f_valor = &n0_fuente_hoguera_dato,
    .f_reloj = &n0_fuente_hoguera_reloj,
    .f_contador = &n0_fuente_hoguera_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_hoguera_marca,
    .f_titular = &n0_fuente_hoguera_titular,
    .f_leida = &n0_fuente_hoguera,
    .f_resumen = &n0_fuente_hoguera_texto,
};

// La pantalla es una columna de agua: arriba el cielo —con estrellas, o con lluvia si
// llueve— y debajo el mar, casi vacío. Un animal grande y un buceador pequeño.
extern const n0_fuente_t n0_fuente_mar, n0_fuente_mar_texto, n0_fuente_mar_dato, n0_fuente_mar_titulo, n0_fuente_mar_reloj,
    n0_fuente_mar_contador, n0_fuente_mar_titular, n0_fuente_mar_leida;
static const n0_maqueta_t inmersion = {
    .nombre = "Inmersión",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_MAR,
    .cajas = N0_CAJA_MAR,
    .cabeza = N0_CABEZA_MAR,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_mar_titulo,
    .f_fuerte = &n0_fuente_mar,
    .f_cuerpo = &n0_fuente_mar_texto,
    .f_barra = &n0_fuente_mar_dato,
    .f_valor = &n0_fuente_mar_dato,
    .f_reloj = &n0_fuente_mar_reloj,
    .f_contador = &n0_fuente_mar_contador,
    .f_logo = &n0_fuente_logo,
    .f_marca = &n0_fuente_limpia_marca,
    .f_titular = &n0_fuente_mar_titular,
    .f_leida = &n0_fuente_mar_leida,
    .f_resumen = &n0_fuente_mar_texto,
};

const n0_maqueta_t *const n0_temas[N0_TEMAS] = {&n0_maqueta_densa, &limpio, &papel, &clasico,
                                                &cupertino, &ventanas, &outer_wilds, &inmersion};

const n0_maqueta_t *n0_tema(int i) { return n0_temas[i >= 0 && i < N0_TEMAS ? i : 0]; }

// maquetas — los once temas, cada uno en su tabla.
//
// Todos respetan lo que no es negociable (brief §12.1): 1 bit, sin grises, se pagina y no se
// hace scroll, y el acuse de una pulsación cabe en la región más pequeña posible. Las medidas
// son las del panel real, 480 x 800 vertical a 217 PPI, y las MISMAS en todos.
#include "render.h"

extern const n0_fuente_t n0_fuente_cuerpo;
extern const n0_fuente_t n0_fuente_titulo;
extern const n0_fuente_t n0_fuente_aviso_fuerte, n0_fuente_aviso_limpia, n0_fuente_aviso_papel, n0_fuente_aviso_clasica,
    n0_fuente_aviso_ventanas, n0_fuente_aviso_hoguera, n0_fuente_aviso_calamo, n0_fuente_aviso_cantera;
extern const n0_fuente_t n0_fuente_fuerte;
extern const n0_fuente_t n0_fuente_pequena;
extern const n0_fuente_t n0_fuente_reloj;
extern const n0_fuente_t n0_fuente_contador;
extern const n0_fuente_t n0_fuente_papel_reloj, n0_fuente_limpia_reloj, n0_fuente_clasica_reloj;
extern const n0_fuente_t n0_fuente_papel, n0_fuente_papel_dato;
extern const n0_fuente_t n0_fuente_limpia, n0_fuente_limpia_dato, n0_fuente_limpia_texto;
extern const n0_fuente_t n0_fuente_clasica, n0_fuente_clasica_dato;
extern const n0_fuente_t n0_fuente_cupertino_reloj;
extern const n0_fuente_t n0_fuente_ventanas, n0_fuente_ventanas_titulo, n0_fuente_ventanas_dato, n0_fuente_ventanas_reloj;
extern const n0_fuente_t n0_fuente_hoguera, n0_fuente_hoguera_titulo, n0_fuente_hoguera_dato, n0_fuente_hoguera_texto,
    n0_fuente_hoguera_reloj;
extern const n0_fuente_t n0_fuente_limpia_titular, n0_fuente_limpia_leida, n0_fuente_limpia_contador;
extern const n0_fuente_t n0_fuente_papel_contador, n0_fuente_clasica_contador;
extern const n0_fuente_t n0_fuente_cupertino_contador, n0_fuente_ventanas_contador;
extern const n0_fuente_t n0_fuente_hoguera_titular, n0_fuente_hoguera_contador;
extern const n0_fuente_t n0_fuente_cabeza, n0_fuente_papel_texto, n0_fuente_limpia_titulo, n0_fuente_clasica_titulo;

// nitr0S, el de fábrica, con la línea de diseño que eligió el autor el 22-12-2026
// (diseno/linea-de-diseno.md): tarjetas de borde de 2 px con sombra dura, cabecera y pie a
// sangre, lo hecho en negativo. Las medidas salen de su maqueta: tarjeta de 54 px, una cada
// 64, a 14 del borde. `margen_y` es 0 porque las dos franjas tocan el borde del cristal.
//
// LA SELECCIÓN DEJÓ DE SER UNA BARRA INVERTIDA el 20-12-2026, y no por gusto.
// En este cristal el coste de un refresco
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
    .nombre = "nitr0S",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_RELIEVE,
    .f_titulo = &n0_fuente_titulo,
    .f_aviso = &n0_fuente_aviso_fuerte,
    .f_fuerte = &n0_fuente_fuerte,
    .f_cuerpo = &n0_fuente_cuerpo,
    .f_barra = &n0_fuente_pequena,
    .f_valor = &n0_fuente_pequena,
    .f_reloj = &n0_fuente_reloj,
    .f_contador = &n0_fuente_contador,
};

// --- LOS TEMAS ------------------------------------------------------------------
//
// Los pidió el autor el 23-12-2026: «añadir diferentes estilos visuales del firmware».
// Cambian la letra, las cajas y el fondo; las medidas NO, que son las de nitr0S.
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
    .f_aviso = &n0_fuente_aviso_limpia,
    .f_fuerte = &n0_fuente_limpia,
    .f_cuerpo = &n0_fuente_limpia_texto,
    .f_barra = &n0_fuente_limpia_dato,
    .f_valor = &n0_fuente_limpia_dato,
    .f_reloj = &n0_fuente_limpia_reloj,
    .f_contador = &n0_fuente_limpia_contador,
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
    .f_aviso = &n0_fuente_aviso_papel,
    .f_fuerte = &n0_fuente_papel,
    .f_cuerpo = &n0_fuente_papel_texto,
    .f_barra = &n0_fuente_papel_dato,
    .f_valor = &n0_fuente_papel_dato,
    .f_reloj = &n0_fuente_papel_reloj,
    .f_contador = &n0_fuente_papel_contador,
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
    .f_aviso = &n0_fuente_aviso_clasica,
    .f_fuerte = &n0_fuente_clasica,
    .f_cuerpo = &n0_fuente_clasica,
    .f_barra = &n0_fuente_clasica_dato,
    .f_valor = &n0_fuente_clasica_dato,
    .f_reloj = &n0_fuente_clasica_reloj,
    .f_contador = &n0_fuente_clasica_contador,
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
    .f_aviso = &n0_fuente_aviso_limpia,
    .f_fuerte = &n0_fuente_limpia,
    .f_cuerpo = &n0_fuente_limpia_texto,
    .f_barra = &n0_fuente_limpia_dato,
    .f_valor = &n0_fuente_limpia_dato,
    .f_reloj = &n0_fuente_cupertino_reloj,
    .f_contador = &n0_fuente_cupertino_contador,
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
    .f_aviso = &n0_fuente_aviso_ventanas,
    .f_fuerte = &n0_fuente_ventanas,
    .f_cuerpo = &n0_fuente_ventanas,
    .f_barra = &n0_fuente_ventanas_dato,
    .f_valor = &n0_fuente_ventanas_dato,
    .f_reloj = &n0_fuente_ventanas_reloj,
    .f_contador = &n0_fuente_ventanas_contador,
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
    .f_aviso = &n0_fuente_aviso_hoguera,
    .f_fuerte = &n0_fuente_hoguera,
    .f_cuerpo = &n0_fuente_hoguera_texto,
    .f_barra = &n0_fuente_hoguera_dato,
    .f_valor = &n0_fuente_hoguera_dato,
    .f_reloj = &n0_fuente_hoguera_reloj,
    .f_contador = &n0_fuente_hoguera_contador,
    .f_titular = &n0_fuente_hoguera_titular,
    .f_leida = &n0_fuente_hoguera,
    .f_resumen = &n0_fuente_hoguera_texto,
};

// La pantalla es una columna de agua: arriba el cielo —con estrellas, o con lluvia si
// llueve— y debajo el mar, casi vacío. Un animal grande y un buceador pequeño.
extern const n0_fuente_t n0_fuente_mar, n0_fuente_mar_texto, n0_fuente_mar_dato, n0_fuente_mar_titulo, n0_fuente_mar_reloj,
    n0_fuente_mar_contador, n0_fuente_mar_titular, n0_fuente_mar_leida;
static const n0_maqueta_t inmersion = {
    .nombre = "Abisal",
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
    .f_aviso = &n0_fuente_aviso_limpia,
    .f_fuerte = &n0_fuente_mar,
    .f_cuerpo = &n0_fuente_mar_texto,
    .f_barra = &n0_fuente_mar_dato,
    .f_valor = &n0_fuente_mar_dato,
    .f_reloj = &n0_fuente_mar_reloj,
    .f_contador = &n0_fuente_mar_contador,
    .f_titular = &n0_fuente_mar_titular,
    .f_leida = &n0_fuente_mar_leida,
    .f_resumen = &n0_fuente_mar_texto,
};

// Música: el disco como objeto, negro y con sus surcos. La letra es Inter, la de Limpio.
static const n0_maqueta_t vinilo = {
    .nombre = "Vinilo",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_DISCO,
    .cajas = N0_CAJA_SURCO,
    .cabeza = N0_CABEZA_SURCO,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_limpia_titulo,
    .f_aviso = &n0_fuente_aviso_limpia,
    .f_fuerte = &n0_fuente_limpia,
    .f_cuerpo = &n0_fuente_limpia_texto,
    .f_barra = &n0_fuente_limpia_dato,
    .f_valor = &n0_fuente_limpia_dato,
    .f_reloj = &n0_fuente_cupertino_reloj,
    .f_contador = &n0_fuente_limpia_contador,
    .f_titular = &n0_fuente_limpia_titular,
    .f_leida = &n0_fuente_limpia_leida,
    .f_resumen = &n0_fuente_limpia_texto,
};

// La Alhambra de Granada: el patio con su estanque, cartelas, cenefas y estrellas de ocho. Los
// títulos van con la letra de caña del tema y lo que se lee, con la de Papel.
extern const n0_fuente_t n0_fuente_alhambra_titulo, n0_fuente_alhambra_reloj, n0_fuente_alhambra_contador;
static const n0_maqueta_t alhambra = {
    .nombre = "Alhambra",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_PATIO,
    .cajas = N0_CAJA_CARTELA,
    .cabeza = N0_CABEZA_CENEFA,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_alhambra_titulo,
    .f_aviso = &n0_fuente_aviso_calamo,
    .f_fuerte = &n0_fuente_papel,
    .f_cuerpo = &n0_fuente_papel_texto,
    .f_barra = &n0_fuente_papel_dato,
    .f_valor = &n0_fuente_papel_dato,
    .f_reloj = &n0_fuente_alhambra_reloj,
    .f_contador = &n0_fuente_alhambra_contador,
};

// Un corro de piedras hincadas en un prado, y la luna detrás. Los títulos van con la letra tallada
// del tema y lo que se lee, con la de Abisal.
extern const n0_fuente_t n0_fuente_menhir_titulo, n0_fuente_menhir_reloj, n0_fuente_menhir_contador;
static const n0_maqueta_t menhir = {
    .nombre = "Menhir",
    .margen_x = 14,
    .margen_y = 0,
    .alto_cabecera = 60,
    .alto_fila = 64,
    .alto_barra = 64,
    .alto_rotulo = 34,
    .sangria_marca = 44,
    .fondo = N0_FONDO_PRADO,
    .cajas = N0_CAJA_LOSA,
    .cabeza = N0_CABEZA_SURCO_ROTO,
    .etiqueta = N0_ETIQUETA_FRASE,
    .minusculas = true,
    .f_titulo = &n0_fuente_menhir_titulo,
    .f_aviso = &n0_fuente_aviso_cantera,
    .f_fuerte = &n0_fuente_mar,
    .f_cuerpo = &n0_fuente_mar_texto,
    .f_barra = &n0_fuente_mar_dato,
    .f_valor = &n0_fuente_mar_dato,
    .f_reloj = &n0_fuente_menhir_reloj,
    .f_contador = &n0_fuente_menhir_contador,
    .f_titular = &n0_fuente_mar_titular,
    .f_leida = &n0_fuente_mar_leida,
    .f_resumen = &n0_fuente_mar_texto,
};

const n0_maqueta_t *const n0_temas[N0_TEMAS] = {&n0_maqueta_densa, &limpio, &papel, &clasico,
                                                &cupertino, &ventanas, &outer_wilds, &inmersion, &vinilo, &alhambra, &menhir};

const n0_maqueta_t *n0_tema(int i) { return n0_temas[i >= 0 && i < N0_TEMAS ? i : 0]; }

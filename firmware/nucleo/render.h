// render — pinta un árbol de vista en un lienzo.
//
// La maqueta va APARTE, como datos. Una propuesta visual es entonces una tabla
// de constantes, no una reescritura del renderizador, y se pueden comparar dos
// o tres alternativas de la misma pantalla lado a lado con el mismo código que
// acabará en el aparato (brief §12.3).
//
// NINGUNA de las maquetas de maquetas.c está aprobada. Son material para la
// fase visual, que es del autor (§12.2).
#ifndef NITR0S_RENDER_H
#define NITR0S_RENDER_H

#include "app.h"
#include "fuente.h"
#include "gfx.h"
#include "vista.h"

// Ancho de la cuña de selección, que es el acuse del aparato (ver
// n0_maqueta_densa). Era 5. Siendo lo único que dice dónde está el cursor, 5 px a
// 217 PPI son medio milímetro: se ve, pero hay que buscarlo. A 10 px se lee
// de reojo, que es como se lee esto.
//
// Diez y no más: lo que cuesta un refresco en este cristal escala con el
// ANCHO de lo que cambia, y la cuña empieza en margen_x = 14, así que con 10
// ocupa las columnas de byte 1 y 2 —una ventana de 16 px— y con 18 ya serían
// tres. La frontera está en los múltiplos de 8, no en el gusto.
#define N0_ANCHO_CUNA 10

// LA BARRA TIENE CUATRO HUECOS, SIEMPRE, Y CADA UNO ES UNA TECLA DE ABAJO.
//
// Antes se repartía el ancho entre las acciones que hubiera declaradas: con
// cuatro salía bien por casualidad y con dos salía una etiqueta en mitad de
// la pantalla, encima de ningún botón. Peor todavía, las dos primeras solían
// ser «Arriba» y «Abajo», que las producen las teclas LATERALES y no las de
// abajo, así que la barra decía que el primer botón de abajo subía.
//
// Ahora el hueco k es la tecla inferior k, y una etiqueta solo aparece si el
// mapa dice que esa tecla produce esa acción. Lo que producen las laterales
// no sale en la barra, y no hace falta: hay una a cada lado, y cada una mueve
// hacia el suyo.
#define N0_BARRA_HUECOS (N0_TECLA__MAX - N0_TECLA_INF_1)

typedef struct {
    const char *nombre;

    int16_t margen_x;       // margen lateral
    int16_t margen_y;       // margen superior e inferior
    int16_t alto_cabecera;  // alto reservado al título
    int16_t alto_fila;      // alto de una fila de lista, hueco entre tarjetas incluido
    int16_t alto_barra;     // alto de la barra de acciones
    // Lo que se reserva SIEMPRE bajo la cabecera para la etiqueta de sección
    // de una lista («■ ARTÍCULOS», «[PENDIENTES: 6/7]») y su regla. Entra en
    // n0_filas_por_pagina(): si solo lo supiera quien pinta, la última fila de
    // cada página desaparecería sin que la app se enterase.
    int16_t alto_rotulo;
    int16_t sangria_marca;  // hueco a la izquierda para la marca de estado

    // --- EL ESTILO: lo que cambia de un tema a otro ---
    //
    // Los temas (N0_TEMAS) tienen TODOS las mismas medidas, y hay una prueba que lo
    // mira: así cambiar de tema no cambia cuántas filas caben, y ninguna app se entera.
    int fondo;           // detrás de las tarjetas: N0_FONDO_*
    uint8_t cajas;       // cómo se pinta una caja: N0_CAJA_*
    uint8_t cabeza;      // cómo se pinta la cabecera: N0_CABEZA_*
    uint8_t etiqueta;    // el nombre de una sección: N0_ETIQUETA_*
    bool minusculas;     // nombres y títulos tal cual, en vez de en versales
    bool noche;          // todo del revés

    const n0_fuente_t *f_titulo;
    // Título de la cabecera y nombre de cada tarjeta. Negrita y de palo seco:
    // es la única que tiene que aguantar en blanco sobre negro, tachada, sin
    // perderse. Si es nula se usa la del cuerpo.
    const n0_fuente_t *f_fuerte;
    const n0_fuente_t *f_cuerpo;
    // La barra de acciones lleva su propia fuente: cuatro etiquetas en 480 px
    // no caben al tamaño del cuerpo, y encogerlas es mejor que recortarlas,
    // porque una etiqueta a medias no dice qué hace el botón.
    const n0_fuente_t *f_barra;
    // Fuente del valor de una fila ("Batería" -> "100% (0 mV)"). Es más
    // pequeña que la de la etiqueta por dos razones que apuntan al mismo
    // sitio: en 480 px de ancho con la misma fuente no caben los dos y el
    // valor se recortaba, y la etiqueta es lo que identifica la fila, así que
    // es la que manda. Si es nula se usa la del cuerpo.
    const n0_fuente_t *f_valor;
    // Fuente del reloj del tablero de inicio, y solo de él. Es la pieza más
    // grande de la pantalla principal y no cabe en ninguno de los tamaños de
    // arriba: el título son 34 px y aquí hacen falta más de 60. Tiene
    // COBERTURA REDUCIDA (dígitos, dos puntos y guion), así que no sirve para
    // ningún otro texto. Si es nula se usa la del título.
    const n0_fuente_t *f_reloj;
    // Los minutos del Pomodoro, y nada más: solo tiene cifras y el «+».
    const n0_fuente_t *f_contador;
    // Lo que sigue puede ser nulo, y entonces se queda lo de fábrica.
    const n0_fuente_t *f_titular;  // Noticias: un titular sin leer,
    const n0_fuente_t *f_leida;    // uno leído
    const n0_fuente_t *f_resumen;  // y cómo empieza
    // El mapa de teclas, para saber qué etiqueta va encima de qué botón. Si
    // es nulo se usa el de fábrica: el simulador y el navegador no tienen
    // mapa guardado, y enseñar la barra del mapa de fábrica es más útil que
    // no enseñarla.
    const n0_teclas_t *teclas;
} n0_maqueta_t;

// Lo que ocupa un libro en la estantería, hueco incluido. Está aquí y no en el
// renderizador porque la app de libros pagina con el mismo número: mientras
// cada uno tuvo el suyo —cinco por página uno y cuatro la otra— la segunda
// página se saltaba libros.
#define N0_LIBRO_ALTO (N0_PORTADA_ALTO + 28)
#define N0_LIBROS_POR_PAGINA 3

enum {
    N0_CAJA_SOMBRA = 0,  // borde de 2 px y sombra dura
    N0_CAJA_REDONDA,     // un hilo y las esquinas redondas
    N0_CAJA_RAYA,        // sin caja: las filas se separan con una raya
    N0_CAJA_VENTANA,     // un hilo y sombra, con los botones redondos
    N0_CAJA_GRUPO,       // las filas seguidas, en una sola caja muy redonda
    N0_CAJA_BISEL,       // un hilo y, por dentro, la sombra a cuadros
    N0_CAJA_CHAPA,       // esquinas romas y cuatro remaches
    N0_CAJA_MAR,         // sin caja: la separan el sitio y una línea que se apaga al bajar
    N0_CAJA_SURCO,       // sin caja: lo que se elige es una pastilla, y las marcas, discos
    N0_CAJA_CARTELA,     // las esquinas mordidas hacia dentro, y las marcas, estrellas de ocho
    N0_CAJA_LOSA,        // las esquinas saltadas, cada una a su manera, y las marcas, cantos
};
enum {
    N0_CABEZA_MARCA = 0, N0_CABEZA_LISA, N0_CABEZA_CENTRADA, N0_CABEZA_RAYAS,
    N0_CABEZA_GRANDE,    // el título en grande y sin raya
    N0_CABEZA_BARRA,     // en negativo, con los botones de una ventana
    N0_CABEZA_PLANETA,
    N0_CABEZA_MAR,       // el título en grande, y debajo la línea del agua
    N0_CABEZA_SURCO,     // el título en grande, y debajo tres hilos
    N0_CABEZA_CENEFA,    // el título en grande, y debajo una cenefa de rombos
    N0_CABEZA_SURCO_ROTO, // el título en grande, y debajo un surco abierto a golpes
};
enum {
    N0_ETIQUETA_NEGATIVO = 0, N0_ETIQUETA_LISA, N0_ETIQUETA_RECUADRO,
    N0_ETIQUETA_FRASE,   // sin versales ni raya
    N0_ETIQUETA_BARRA,   // la barra de título de una ventana
    N0_ETIQUETA_ORBITA,  // una espiral y una raya de puntos
};
enum {
    N0_FONDO_NADA = 0, N0_FONDO_RELIEVE,
    N0_FONDO_ESCRITORIO, // uno de cada ocho
    N0_FONDO_CIELO,      // ver cielo.h
    N0_FONDO_MAR,        // ver mar.h
    N0_FONDO_DISCO,      // ver surcos.h
    N0_FONDO_PATIO,      // ver patio.h
    N0_FONDO_PRADO,      // ver menhir.h
};

// Los temas que se eligen en Ajustes. El 0 es el de fábrica. EL ORDEN SE GUARDA en el
// aparato: los nuevos van al final, y si se quita uno hay que traducir lo guardado, que es
// lo que hace ajustes_gusto().
#define N0_TEMAS 11
extern const n0_maqueta_t *const n0_temas[N0_TEMAS];
// El que toca, o el de fábrica si el número no existe.
const n0_maqueta_t *n0_tema(int i);

// El rectángulo donde va el cuerpo de una pantalla con esta maqueta. Lo mismo
// que calcula n0_render por dentro, expuesto porque la app de libros necesita
// saber cuántos caben en la estantería.
void n0_caja_cuerpo(const n0_maqueta_t *m, int16_t ancho_lienzo, int16_t alto_lienzo,
                    int16_t *ancho, int16_t *alto);

// Ancho de un hueco de la barra de acciones. Las etiquetas se alinean con los
// botones físicos, que están a distancias iguales, así que el reparto es a
// partes iguales y NO proporcional al texto: proporcional desalinearía la
// etiqueta de su botón. `n_acciones` se ignora desde que los huecos son
// cuatro fijos; se deja en la firma porque quien la llama no tiene por qué
// enterarse, y cambiarla no cambiaría ninguna respuesta.
int16_t n0_hueco_barra(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones);

// ¿Cabe esta etiqueta en su hueco? Una etiqueta recortada no dice qué hace el
// botón, así que esto es un defecto de acabado y hay una prueba que lo caza.
int n0_etiqueta_cabe(const n0_maqueta_t *m, int16_t ancho_lienzo, int n_acciones,
                     const char *etiqueta);

// Dónde empieza el cuerpo, debajo de la cabecera. Lo necesita quien traduzca
// una posición a un número de fila.
int16_t n0_cuerpo_y(const n0_maqueta_t *m);

// Pasa a mayúsculas un texto UTF-8, con las letras del español (á, ñ, ü…). Lo
// que no quepa entero se queda fuera: nunca parte un carácter.
void n0_mayusculas(char *dst, int cap, const char *src);
// Al revés: un rótulo en versales, dicho como una frase. Lo que ya trae minúsculas se respeta.
void n0_frase(char *dst, int cap, const char *src);

// Cuántas filas caben con esta maqueta. Es lo que necesita una app para
// paginar, porque aquí NO se hace scroll: se pagina.
// Lo mismo en una lista N0_LISTA_TITULARES, que lleva tarjetas más altas.
#define N0_TITULAR_ALTO 160
int16_t n0_titulares_por_pagina(const n0_maqueta_t *m, int16_t alto_lienzo);

// Hasta qué byte de `txt` llega la página de un nodo TEXTO. Con `titulo` es la primera.
uint32_t n0_texto_pagina(const n0_maqueta_t *m, int16_t ancho_lienzo, int16_t alto_lienzo, const char *titulo,
                         const char *txt);

int16_t n0_filas_por_pagina(const n0_maqueta_t *m, int16_t alto_lienzo);

// LA ANIMACIÓN DEL FINAL DEL POMODORO, cuadro a cuadro. Aquí un refresco tarda seis
// décimas, así que no son fotogramas de cine: son seis carteles, cada uno lo contrario
// del anterior, para que se vea desde el otro lado de la habitación. Se dibujan directos
// en el lienzo porque entre uno y otro no hay ninguna app a la que preguntar.
#define N0_POMO_CUADROS 6
void n0_pomo_destello(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *titulo);

// LA ALARMA DE UN RECORDATORIO: los mismos seis carteles, con su hora, y el que se queda puesto
// hasta que alguien pulse algo. Van todos los que suenan a la vez, por su hora. `total` son los
// que hay, por si no caben. La hora grande es `ahora`, que avanza, y cada uno lleva la suya encima
// si es otra. Con `ahora` a NULL es el que se queda con el aparato apagado: la grande es la del
// último y abajo pone «Apagado».
void n0_alarma_destello(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *hora);
void n0_alarma_cartel(n0_lienzo_t *l, const n0_maqueta_t *m, const n0_alarma_t *q, int n, int total, const char *ahora);

// Pinta. Devuelve 0 si todo fue bien, o el error de validación del árbol: el
// núcleo no pinta un árbol inválido, lo rechaza.
n0_vista_err_t n0_render(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m);
// Un tablero en su forma de pantalla de apagado: la marca y el estado en una franja, la
// fecha y sus paneles a lo alto. Ver n0_pintar_apagado().
n0_vista_err_t n0_render_hoja(n0_lienzo_t *l, const n0_vista_t *v, const n0_maqueta_t *m);

// EL ICONO DEL WIFI, al lado de la batería. No va en el árbol: la radio se enciende y se
// apaga con la pantalla ya puesta, y así se cambia solo ese trozo del cristal. `sitio` es
// el del último render; falso si esa pantalla no lleva batería.
#define N0_RADIO_ANCHO 32
bool n0_radio_sitio(n0_rect_t *r);
void n0_radio_pintar(n0_lienzo_t *l, n0_rect_t r, bool encendida);

#endif

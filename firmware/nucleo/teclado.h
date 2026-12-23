// teclado — la rejilla de escritura del aparato y la máquina de escribir.
//
// El diseño entero, con las razones, en diseno/teclado-en-el-aparato.md. Lo
// que importa para leer este fichero son tres cosas:
//
//  1. NO HAY NINGUNA ACCIÓN NUEVA. El teclado se maneja con las ocho que ya
//     existen: las cuatro direcciones, elegir, elegir largo, atrás y atrás
//     largo. Por eso respeta el mapa de teclas que tenga puesto cada uno.
//
//  2. NO HAY MODOS. Ni mayúsculas, ni símbolos, ni acentos: la cara larga de
//     cada celda —lo que escribe al MANTENER elegir— va dibujada pequeña en
//     su esquina, así que no hay nada que recordar ni nada que conmutar.
//
//  3. LA REJILLA ES DATO, no dibujo. Esta tabla la leen el renderizador —para
//     pintarla— y la máquina de escribir —para saber qué escribe cada celda—.
//     Tenerla dos veces sería tener dos teclados distintos el día que se
//     cambie una tecla de sitio.
#ifndef NITR0S_TECLADO_H
#define NITR0S_TECLADO_H

#include "app.h"
#include "palabras.h"
#include "vista.h"

#define N0_TECLADO_COLS 10
#define N0_TECLADO_FILAS 5
#define N0_TECLADO_CELDAS (N0_TECLADO_COLS * N0_TECLADO_FILAS)

// La barra espaciadora ocupa las ocho primeras columnas de la última fila. El
// espacio es, de largo, el carácter más frecuente, y así se llega a él
// bajando desde cualquier columna de la fila de los números sin apuntar.
#define N0_TECLADO_ESPACIO_COLS 8

typedef enum {
    N0_CELDA_CAR = 0,  // escribe `car`, o `alt` si se mantiene
    N0_CELDA_ESPACIO,
    N0_CELDA_BORRAR,
    N0_CELDA_HECHO,
} n0_celda_tipo_t;

typedef struct {
    const char *car;  // lo que escribe al elegirla, en UTF-8
    const char *alt;  // su cara larga; NULL si no tiene
    uint8_t tipo;     // n0_celda_tipo_t
} n0_celda_t;

// La celda i, leyendo de izquierda a derecha y de arriba abajo. Fuera de
// rango devuelve la celda 0: una rejilla no puede no tener cursor.
const n0_celda_t *n0_teclado_celda(int16_t i);

// Mover el cursor. `accion` es una de las cuatro direcciones; cualquier otra
// cosa lo deja donde está. `paso` es el repeat del evento, que aquí importa
// más que en ningún otro sitio: mantener «derecha» tiene que recorrer la fila
// y repintar UNA vez, no pelear por repintar en cada paso.
//
// Las columnas y las filas dan la vuelta. En la última fila la barra
// espaciadora cuenta como UNA parada, porque si no, moverse por ella en
// horizontal da la sensación de que el cursor se ha quedado pillado.
int16_t n0_teclado_mover(int16_t celda, uint8_t accion, int16_t paso);

// --- La máquina de escribir --------------------------------------------------
//
// Vive en el estado de la app, no en el núcleo: el texto es de quien lo
// escribe. Lo que el núcleo pone es la máquina, para que añadir escritura a
// una app sean diez líneas y no un teclado nuevo cada vez.

// Tope duro, en bytes y con el cero. El tope VISIBLE de cada campo es otro y
// lo pone quien abre la entrada; este solo acota la memoria.
#define N0_ENTRADA_MAX 256

typedef enum {
    N0_ENTRADA_ESCRIBIENDO = 0,
    N0_ENTRADA_HECHA,      // atrás largo, o la celda del visto
    N0_ENTRADA_CANCELADA,  // atrás con el campo vacío
} n0_entrada_estado_t;

typedef struct {
    char texto[N0_ENTRADA_MAX];
    int16_t n;     // bytes usados, sin contar el cero
    int16_t celda;
    int16_t tope;  // tope en CARACTERES, no en bytes: lo que se ve
    uint8_t estado;
    // ¿La primera letra va en mayúscula sola? En una lista de la compra sí
    // —«Lentejas»— y así se ahorra un modo entero. En una contraseña de wifi
    // NO, porque ahí una mayúscula de más es una contraseña mala.
    uint8_t mayus_inicial;
    const char *etiqueta;

    // --- El teclado rápido ---
    bool rapido;          // cuatro teclas y diccionario en vez de la rejilla
    bool signos;          // las cuatro teclas son signos, por una vez
    bool letras;          // la rejilla, prestada: al acabar se vuelve
    int16_t ini;          // dónde empieza la palabra de ahora, o lo prestado
    char cifras[N0_PAL_LETRAS + 1];
    int16_t nc;           // letras pulsadas de la que se compone; 0, ninguna
    char op[N0_PAL_OPCIONES][N0_PAL_MAX];
    int8_t nop, enteras;
    int8_t elegida;       // la opción puesta, o -1 si se está componiendo
} n0_entrada_t;

// EL TECLADO RÁPIDO: cuatro teclas, una pulsación por letra, y la palabra la pone el
// diccionario (palabras.h). En qué se convierte cada acción:
//
//   atrás, elegir, anterior, siguiente   los cuatro grupos de letras
//   derecha                              pone la palabra; otra vez, la siguiente opción
//   izquierda                            borra: una letra, o la palabra si ya está puesta
//   elegir largo                         punto, coma, interrogación, o la rejilla
//   atrás largo                          guarda; con el campo vacío, cierra
//
// Lo que se compone ya está en `texto`, desde `ini`, para que quien lo pinte no sepa nada.
//
// Es una opción de Ajustes, y necesita que las seis teclas tengan esas acciones. Falso si no.
bool n0_teclado_rapido_vale(n0_ctx_t *c);

// Abrir un campo con el teclado que haya elegido quien lo usa. Una contraseña va siempre con
// n0_entrada_init, que es la rejilla.
void n0_entrada_abrir(n0_ctx_t *c, n0_entrada_t *e, const char *etiqueta, const char *inicial, int16_t tope);

void n0_entrada_init(n0_entrada_t *e, const char *etiqueta, const char *inicial,
                     int16_t tope, bool mayus_inicial);

// Atiende un evento. Devuelve true si era suyo, y entonces la app no tiene
// que mirarlo. Cuando el estado deja de ser ESCRIBIENDO, la app recoge el
// texto —o lo tira— y cierra la entrada.
bool n0_entrada_evento(n0_entrada_t *e, const n0_evento_t *ev);

// Cuántos CARACTERES lleva escritos, que no son los bytes en cuanto hay una
// tilde de por medio.
int16_t n0_entrada_caracteres(const n0_entrada_t *e);

// El nodo de vista. La app lo cuelga de su pantalla.
int16_t n0_entrada_vista(n0_vista_t *v, int16_t padre, const n0_entrada_t *e);
// Y su barra. `hecho` es lo que hace mantener atrás: «Guardar», «Conectar».
void n0_entrada_barra(n0_vista_t *v, int16_t padre, const n0_entrada_t *e, const char *hecho);

#endif

#include "iconos.h"

// La rejilla es de 48, no de 24.
//
// La maqueta define los iconos sobre 24x24, pero la celda de la rejilla mide
// unos 45 px y el icono poco más de 20: a escala 24 cada unidad caía casi
// justo en un píxel, así que el redondeo se comía la mitad de los detalles y
// dos trazos que en la maqueta están a una unidad acababan encima. Con 48 las
// coordenadas de la maqueta son el doble y hay medio paso de margen, que es
// justo lo que hacía falta.
#define REJILLA 48

// Una pieza: o un segmento, o un arco de circunferencia.
//
// Los arcos existen porque las ruedas del carro y la esfera del cronómetro
// SON círculos, y aproximarlos con un octógono de segmentos es exactamente lo
// que hacía que estos dibujos parecieran de peor calidad que los de la
// maqueta. Un arco también resuelve el sol y la nube, que son tres lóbulos.
enum { TRAZO, ARCO };

// Octantes de un arco, en el sentido de las agujas del reloj y empezando a
// las 12. ARC_TODO es la circunferencia entera.
#define O0 0x01  // 12 -> 1:30
#define O1 0x02  // 1:30 -> 3
#define O2 0x04  // 3 -> 4:30
#define O3 0x08  // 4:30 -> 6
#define O4 0x10  // 6 -> 7:30
#define O5 0x20  // 7:30 -> 9
#define O6 0x40  // 9 -> 10:30
#define O7 0x80  // 10:30 -> 12
#define ARC_TODO 0xFF

// Todas las coordenadas de la rejilla son positivas y ninguna pasa de 48, y
// la máscara de octantes llega a 255, así que los cuatro campos son sin signo.
typedef struct {
    uint8_t tipo;
    uint8_t a, b, c, d;  // TRAZO: x0,y0,x1,y1. ARCO: cx,cy,radio,octantes
} pieza_t;

#define FIN {0xFF, 0, 0, 0, 0}
#define L(x0, y0, x1, y1) {TRAZO, (x0), (y0), (x1), (y1)}
#define A(cx, cy, r, oct) {ARCO, (cx), (cy), (r), (oct)}

// Un rectángulo son cuatro trazos. El macro existe para que la tabla se lea
// como lo que dibuja y no como dieciséis números seguidos.
#define CAJA(x, y, w, h)                                                     \
    L((x), (y), (uint8_t)((x) + (w)), (y)),                                  \
    L((uint8_t)((x) + (w)), (y), (uint8_t)((x) + (w)), (uint8_t)((y) + (h))), \
    L((uint8_t)((x) + (w)), (uint8_t)((y) + (h)), (x), (uint8_t)((y) + (h))), \
    L((x), (uint8_t)((y) + (h)), (x), (y))

// Birrete. La maqueta: el rombo, el cuenco de debajo y la borla a la derecha.
static const pieza_t ico_tests[] = {
    L(4, 16, 24, 6), L(24, 6, 44, 16), L(44, 16, 24, 26), L(24, 26, 4, 16),
    L(12, 21, 12, 33), L(12, 33, 24, 38), L(24, 38, 36, 33), L(36, 33, 36, 21),
    L(44, 16, 44, 30),
    FIN,
};

// Carro de la compra. Las ruedas son círculos, no cuadraditos.
static const pieza_t ico_listas[] = {
    L(4, 6, 11, 6), L(11, 6, 15, 28), L(15, 28, 38, 28), L(38, 28, 42, 12), L(42, 12, 12, 12),
    A(16, 41, 4, ARC_TODO), A(36, 41, 4, ARC_TODO),
    FIN,
};

// Casilla marcada.
// Un libro abierto visto de frente: las dos tapas, el lomo en medio y tres
// renglones a cada lado. Con menos renglones parecía una carpeta.
static const pieza_t ico_libros[] = {
    CAJA(5, 10, 38, 30),
    L(24, 10, 24, 40),
    L(10, 18, 20, 18), L(10, 25, 20, 25), L(10, 32, 20, 32),
    L(28, 18, 38, 18), L(28, 25, 38, 25), L(28, 32, 38, 32),
    FIN,
};

static const pieza_t ico_tareas[] = {
    CAJA(8, 8, 32, 32),
    L(16, 24, 21, 29), L(21, 29, 32, 18),
    FIN,
};

// Periódico doblado: la hoja de delante y el canto de la de detrás.
static const pieza_t ico_noticias[] = {
    L(8, 12, 36, 12), L(36, 12, 40, 16), L(40, 16, 40, 36), L(40, 36, 36, 40), L(36, 40, 8, 40),
    L(8, 40, 4, 36), L(4, 36, 4, 12), L(4, 12, 8, 8), L(8, 8, 36, 8),
    L(14, 18, 22, 18), L(14, 26, 34, 26), L(14, 32, 26, 32),
    FIN,
};

// El día por horas: la línea del tiempo y dos ratos ocupados.
static const pieza_t ico_horario[] = {
    L(8, 6, 8, 42),
    L(8, 8, 14, 8), L(8, 19, 14, 19), L(8, 30, 14, 30), L(8, 41, 14, 41),
    CAJA(20, 8, 22, 11), CAJA(20, 30, 22, 11),
    FIN,
};

// Tres barras sobre su suelo: las estadísticas.
static const pieza_t ico_estadisticas[] = {
    L(5, 42, 43, 42),
    CAJA(8, 26, 8, 16), CAJA(20, 6, 8, 36), CAJA(32, 16, 8, 26),
    FIN,
};

// Un libro cerrado con su marca: leído.
static const pieza_t ico_leido[] = {
    CAJA(9, 5, 30, 38),
    L(15, 5, 15, 43),
    L(21, 23, 25, 27), L(25, 27, 33, 19),
    FIN,
};

// Calendario.
static const pieza_t ico_calendario[] = {
    CAJA(6, 8, 36, 34),
    L(6, 18, 42, 18),
    L(16, 4, 16, 12), L(32, 4, 32, 12),
    L(16, 26, 16, 30), L(24, 26, 24, 30), L(32, 26, 32, 30),
    L(16, 34, 16, 38), L(24, 34, 24, 38),
    FIN,
};

// Sol tras nube. Es el único que había que rehacer entero: la nube de antes
// era una polilínea de ocho tramos que a este tamaño salía abollada, y los
// rayos del sol estaban donde no toca. Ahora son los tres lóbulos y el arco
// de la maqueta, cada uno con los octantes que se ven.
static const pieza_t ico_clima[] = {
    // El sol: solo la parte que asoma por encima de la nube, y cuatro rayos.
    A(26, 26, 10, O6 | O7 | O0),
    L(24, 4, 24, 8), L(10, 10, 13, 13), L(38, 10, 35, 13), L(40, 24, 44, 24),
    // La nube: lóbulo izquierdo, lóbulo de arriba, lóbulo derecho y la base.
    A(14, 30, 8, O4 | O5 | O6 | O7),
    A(23, 21, 9, O6 | O7 | O0 | O1),
    A(33, 29, 9, O0 | O1 | O2 | O3),
    L(14, 38, 34, 38),
    FIN,
};

// Deslizadores: los ajustes.
static const pieza_t ico_estado[] = {
    L(8, 40, 8, 28), L(8, 20, 8, 8),
    L(24, 40, 24, 24), L(24, 16, 24, 8),
    L(40, 40, 40, 32), L(40, 24, 40, 8),
    CAJA(4, 20, 8, 8), CAJA(20, 16, 8, 8), CAJA(36, 24, 8, 8),
    FIN,
};

// Cronómetro: la esfera es una circunferencia de verdad.
static const pieza_t ico_pomodoro[] = {
    A(24, 27, 16, ARC_TODO),
    L(24, 18, 24, 27), L(24, 27, 30, 31),
    L(20, 4, 28, 4), L(24, 4, 24, 11),
    L(38, 12, 42, 16),
    FIN,
};

// El genérico: cuadrado con la esquina doblada.
static const pieza_t ico_generico[] = {
    L(8, 6, 30, 6), L(30, 6, 40, 16), L(40, 16, 40, 42), L(40, 42, 8, 42), L(8, 42, 8, 6),
    L(30, 6, 30, 16), L(30, 16, 40, 16),
    FIN,
};

// --- El parte del tiempo ------------------------------------------------------
//
// Distintos del de la app «clima» a propósito: aquel es un rótulo y estos son un DATO.
// Empezaron siendo tres; los demás son de la previsión de la semana, donde lluvia y
// nieve no pueden ser el mismo dibujo.
//
// Llenan más caja que los de la rejilla —el sol toca los bordes— porque van
// solos junto a la temperatura y no en una cuadrícula de nueve: aquí no hay
// vecinos con los que alinearse, hay un número grande al lado con el que
// competir en peso.

// Sol: el disco entero y ocho rayos. Los rayos son lo que lo hace legible de
// lejos; sin ellos, un círculo a 44 px es un círculo.
static const pieza_t ico_tiempo_sol[] = {
    A(24, 24, 10, ARC_TODO),
    L(24, 2, 24, 8), L(24, 40, 24, 46),
    L(2, 24, 8, 24), L(40, 24, 46, 24),
    L(8, 8, 13, 13), L(35, 35, 40, 40),
    L(40, 8, 35, 13), L(13, 35, 8, 40),
    FIN,
};

// Nube: tres lóbulos y la base. Los lóbulos se cierran JUSTO en la línea de
// abajo —de ahí que los radios no sean iguales— porque un lóbulo que acaba un
// píxel antes deja la nube con una muesca que a este tamaño se ve.
static const pieza_t ico_tiempo_nube[] = {
    A(14, 30, 8, O4 | O5 | O6 | O7),
    A(23, 21, 9, O6 | O7 | O0 | O1),
    A(33, 29, 9, O0 | O1 | O2 | O3),
    L(14, 38, 34, 38),
    FIN,
};

// Lluvia: la misma nube subida, y tres trazos inclinados debajo. Inclinados y
// no verticales porque verticales se leen como los flecos de un toldo; con la
// inclinación se leen como lo que caen.
static const pieza_t ico_tiempo_lluvia[] = {
    A(14, 24, 8, O4 | O5 | O6 | O7),
    A(23, 15, 9, O6 | O7 | O0 | O1),
    A(33, 23, 9, O0 | O1 | O2 | O3),
    L(14, 32, 34, 32),
    L(17, 36, 13, 45), L(26, 36, 22, 45), L(35, 36, 31, 45),
    FIN,
};

// La luna: tres cuartos de círculo y el mordisco, que es otro del mismo radio.
static const pieza_t ico_cielo_luna[] = {
    A(24, 24, 18, O2 | O3 | O4 | O5 | O6 | O7), A(42, 6, 18, O4 | O5),
    FIN,
};

// La nube de los que llevan algo detrás y la de los que llevan algo debajo.
#define NUBE_BAJA                                                          \
    A(14, 34, 8, O4 | O5 | O6 | O7), A(23, 25, 9, O6 | O7 | O0 | O1),      \
        A(33, 33, 9, O0 | O1 | O2 | O3), L(14, 42, 34, 42)
#define NUBE_ALTA                                                          \
    A(14, 24, 8, O4 | O5 | O6 | O7), A(23, 15, 9, O6 | O7 | O0 | O1),      \
        A(33, 23, 9, O0 | O1 | O2 | O3), L(14, 32, 34, 32)

static const pieza_t ico_cielo_sol_nube[] = {
    NUBE_BAJA,
    A(34, 16, 8, O6 | O7 | O0 | O1 | O2 | O3),
    L(34, 1, 34, 4), L(45, 16, 47, 16), L(43, 7, 45, 5), L(25, 7, 23, 5), L(43, 25, 45, 27),
    FIN,
};

static const pieza_t ico_cielo_luna_nube[] = {
    NUBE_BAJA,
    A(35, 13, 11, O2 | O3 | O6 | O7), A(46, 2, 11, O4 | O5),
    FIN,
};

static const pieza_t ico_cielo_niebla[] = {
    NUBE_ALTA,
    L(6, 38, 34, 38), L(14, 44, 42, 44),
    FIN,
};

// Medio sol, y debajo el polvo. De noche, la luna.
#define POLVO L(3, 34, 45, 34), L(9, 41, 39, 41)
static const pieza_t ico_cielo_calima[] = {
    POLVO,
    A(24, 27, 9, O6 | O7 | O0 | O1),
    L(24, 6, 24, 12), L(9, 12, 13, 16), L(39, 12, 35, 16), L(3, 27, 9, 27), L(39, 27, 45, 27),
    FIN,
};

static const pieza_t ico_cielo_luna_calima[] = {
    POLVO,
    A(24, 15, 13, O2 | O3 | O4 | O5 | O6 | O7), A(37, 2, 13, O4 | O5),
    FIN,
};

static const pieza_t ico_cielo_llovizna[] = {
    NUBE_ALTA,
    L(16, 37, 15, 40), L(25, 42, 24, 45), L(34, 37, 33, 40),
    FIN,
};

// Agua entre claros: cae a ratos, y se ve el sol o la luna.
#define NUBE_CON_CLAROS                                                                 \
    A(14, 29, 8, O4 | O5 | O6 | O7), A(23, 20, 9, O6 | O7 | O0 | O1),                   \
        A(33, 28, 9, O0 | O1 | O2 | O3), L(14, 37, 34, 37), L(17, 41, 14, 47),          \
        L(26, 41, 23, 47), L(35, 41, 32, 47)
static const pieza_t ico_cielo_chubascos[] = {
    NUBE_CON_CLAROS,
    A(34, 11, 7, O6 | O7 | O0 | O1 | O2 | O3),
    L(34, 0, 34, 1), L(44, 11, 47, 11), L(41, 4, 43, 2), L(27, 4, 25, 2),
    FIN,
};

static const pieza_t ico_cielo_luna_chubascos[] = {
    NUBE_CON_CLAROS,
    A(35, 10, 10, O2 | O3 | O6 | O7), A(45, 0, 10, O4 | O5),
    FIN,
};

#define COPO(x, y)                                                                      \
    L((x), (y) - 4, (x), (y) + 4), L((x) - 4, (y) - 2, (x) + 4, (y) + 2),               \
        L((x) - 4, (y) + 2, (x) + 4, (y) - 2)
static const pieza_t ico_cielo_nieve[] = {
    NUBE_ALTA,
    COPO(15, 41), COPO(32, 41),
    FIN,
};

static const pieza_t ico_cielo_tormenta[] = {
    NUBE_ALTA,
    L(27, 32, 20, 39), L(20, 39, 28, 39), L(28, 39, 21, 47),
    FIN,
};

// Los datos del día.
static const pieza_t ico_dato_paraguas[] = {
    A(24, 25, 19, O6 | O7 | O0 | O1), L(5, 25, 43, 25),
    L(24, 25, 24, 40), A(20, 40, 4, O2 | O3 | O4 | O5),
    FIN,
};

static const pieza_t ico_dato_gota[] = {
    A(24, 31, 13, O2 | O3 | O4 | O5), L(24, 4, 11, 31), L(24, 4, 37, 31),
    FIN,
};

static const pieza_t ico_dato_humedad[] = {
    A(17, 34, 10, O2 | O3 | O4 | O5), L(17, 13, 7, 34), L(17, 13, 27, 34),
    A(37, 17, 7, O2 | O3 | O4 | O5), L(37, 3, 30, 17), L(37, 3, 44, 17),
    FIN,
};

static const pieza_t ico_dato_viento[] = {
    L(4, 18, 28, 18), A(28, 12, 6, O7 | O0 | O1 | O2 | O3),
    L(4, 27, 38, 27), A(38, 33, 6, O0 | O1 | O2 | O3 | O4),
    L(4, 36, 22, 36),
    FIN,
};

#define HORIZONTE L(3, 42, 45, 42), A(24, 42, 12, O6 | O7 | O0 | O1), L(5, 30, 8, 32), L(43, 30, 40, 32)
static const pieza_t ico_dato_amanece[] = {
    HORIZONTE, L(24, 6, 24, 22), L(24, 6, 17, 13), L(24, 6, 31, 13),
    FIN,
};
static const pieza_t ico_dato_anochece[] = {
    HORIZONTE, L(24, 6, 24, 22), L(24, 22, 17, 15), L(24, 22, 31, 15),
    FIN,
};

// Los de Ajustes.
static const pieza_t ico_aj_wifi[] = {
    A(24, 38, 30, O7 | O0), A(24, 38, 19, O7 | O0), A(24, 38, 2, ARC_TODO), A(24, 38, 1, ARC_TODO), FIN,
};
static const pieza_t ico_aj_sinc[] = {
    A(24, 24, 17, O7 | O0 | O1 | O6), A(24, 24, 17, O3 | O4 | O2 | O5),
    L(41, 24, 47, 17), L(41, 24, 34, 18), L(7, 24, 1, 31), L(7, 24, 14, 30), FIN,
};
static const pieza_t ico_aj_bateria[] = {
    CAJA(4, 15, 36, 19), L(44, 21, 44, 28), L(11, 21, 11, 28), L(18, 21, 18, 28), L(25, 21, 25, 28), FIN,
};
static const pieza_t ico_aj_tema[] = {
    A(24, 24, 19, ARC_TODO), L(24, 5, 24, 43), L(29, 8, 29, 40), L(34, 10, 34, 38), L(39, 15, 39, 33), FIN,
};
static const pieza_t ico_aj_pantalla[] = {
    CAJA(10, 4, 28, 40), L(16, 12, 32, 12), L(16, 20, 32, 20), L(16, 28, 26, 28), FIN,
};
static const pieza_t ico_aj_reloj[] = {A(24, 24, 19, ARC_TODO), L(24, 12, 24, 24), L(24, 24, 33, 29), FIN};
static const pieza_t ico_aj_teclas[] = {
    CAJA(4, 14, 17, 20), CAJA(27, 14, 17, 20), L(15, 19, 10, 24), L(10, 24, 15, 29),
    L(33, 19, 38, 24), L(38, 24, 33, 29), FIN,
};
// Un teclado, con su barra de espacio.
static const pieza_t ico_aj_teclado[] = {
    CAJA(3, 11, 42, 26), L(10, 18, 12, 18), L(19, 18, 21, 18), L(28, 18, 30, 18), L(37, 18, 39, 18),
    L(10, 24, 12, 24), L(19, 24, 21, 24), L(28, 24, 30, 24), L(37, 24, 39, 24), L(14, 31, 34, 31), FIN,
};
static const pieza_t ico_aj_version[] = {
    L(24, 5, 24, 31), L(24, 31, 14, 21), L(24, 31, 34, 21), L(6, 34, 6, 43), L(6, 43, 42, 43), L(42, 43, 42, 34), FIN,
};
static const pieza_t ico_aj_fallo[] = {
    L(24, 5, 45, 42), L(45, 42, 3, 42), L(3, 42, 24, 5), L(24, 18, 24, 30), L(24, 35, 24, 36), FIN,
};

// Una bolsa con su asa y una A dentro.
static const pieza_t ico_tienda[] = {
    L(7, 14, 41, 14), L(41, 14, 44, 43), L(44, 43, 4, 43), L(4, 43, 7, 14),
    A(24, 14, 9, O6 | O7 | O0 | O1),
    L(24, 20, 16, 37), L(24, 20, 32, 37), L(19, 32, 29, 32),
    FIN,
};
// Dos tarjetas, una detrás de otra.
static const pieza_t ico_tarjetas[] = {
    CAJA(4, 16, 32, 26), L(12, 16, 12, 7), L(12, 7, 44, 7), L(44, 7, 44, 33), L(44, 33, 36, 33),
    L(11, 25, 29, 25), L(11, 33, 23, 33),
    FIN,
};
// Una hoja con la esquina doblada y un lápiz encima.
static const pieza_t ico_notas[] = {
    L(32, 43, 7, 43), L(7, 43, 7, 5), L(7, 5, 26, 5), L(26, 5, 34, 13), L(34, 13, 34, 18),
    L(26, 5, 26, 13), L(26, 13, 34, 13), L(14, 20, 25, 20), L(14, 28, 20, 28),
    L(41, 17, 46, 22), L(46, 22, 30, 38), L(30, 38, 23, 40), L(23, 40, 25, 33), L(25, 33, 41, 17),
    FIN,
};

static int mismo(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == 0 && *b == 0;
}

static const pieza_t *dibujo(const char *id) {
    if (!id) return ico_generico;
    if (mismo(id, "tests")) return ico_tests;
    if (mismo(id, "listas")) return ico_listas;
    if (mismo(id, "tareas")) return ico_tareas;
    if (mismo(id, "noticias")) return ico_noticias;
    if (mismo(id, "horario")) return ico_horario;
    if (mismo(id, "calendario")) return ico_calendario;
    if (mismo(id, "clima")) return ico_clima;
    if (mismo(id, "estado")) return ico_estado;
    if (mismo(id, "pomodoro")) return ico_pomodoro;
    if (mismo(id, "libros")) return ico_libros;
    if (mismo(id, "tienda")) return ico_tienda;
    if (mismo(id, "tarjetas")) return ico_tarjetas;
    if (mismo(id, "notas")) return ico_notas;
    if (mismo(id, "estadisticas")) return ico_estadisticas;
    if (mismo(id, "leido")) return ico_leido;
    // Los del parte del tiempo. Llevan prefijo para que nunca se crucen con el
    // identificador de una app: una app que se llamara «sol» se quedaría con
    // el dibujo del parte y nadie entendería por qué.
    if (mismo(id, "tiempo-sol")) return ico_tiempo_sol;
    if (mismo(id, "tiempo-nube")) return ico_tiempo_nube;
    if (mismo(id, "tiempo-lluvia")) return ico_tiempo_lluvia;
    static const struct { const char *id; const pieza_t *p; } DE_CLIMA[] = {
        {"cielo-luna", ico_cielo_luna},           {"cielo-sol-nube", ico_cielo_sol_nube},
        {"cielo-luna-nube", ico_cielo_luna_nube}, {"cielo-niebla", ico_cielo_niebla},
        {"cielo-llovizna", ico_cielo_llovizna},   {"cielo-chubascos", ico_cielo_chubascos},
        {"cielo-nieve", ico_cielo_nieve},         {"cielo-tormenta", ico_cielo_tormenta},
        {"cielo-calima", ico_cielo_calima},       {"cielo-luna-calima", ico_cielo_luna_calima},
        {"cielo-luna-chubascos", ico_cielo_luna_chubascos},
        {"dato-paraguas", ico_dato_paraguas},     {"dato-gota", ico_dato_gota},
        {"dato-humedad", ico_dato_humedad},       {"dato-viento", ico_dato_viento},
        {"dato-amanece", ico_dato_amanece},       {"dato-anochece", ico_dato_anochece},
        {"aj-wifi", ico_aj_wifi},                 {"aj-sinc", ico_aj_sinc},
        {"aj-bateria", ico_aj_bateria},           {"aj-tema", ico_aj_tema},
        {"aj-pantalla", ico_aj_pantalla},         {"aj-reloj", ico_aj_reloj},
        {"aj-teclas", ico_aj_teclas},             {"aj-version", ico_aj_version},
        {"aj-fallo", ico_aj_fallo},                 {"aj-teclado", ico_aj_teclado},
    };
    for (unsigned i = 0; i < sizeof(DE_CLIMA) / sizeof(DE_CLIMA[0]); i++)
        if (mismo(id, DE_CLIMA[i].id)) return DE_CLIMA[i].p;
    return ico_generico;
}

// Dónde cae una coordenada de la rejilla dentro de la caja.
static int16_t en(int16_t origen, uint8_t u, int16_t lado) {
    return (int16_t)(origen + (u * lado + REJILLA / 2) / REJILLA);
}

// El trazo de 2 px, que es el arreglo de fondo de todo esto.
//
// Antes se pintaba la línea dos veces, la segunda desplazada SOLO en x. Para
// una línea vertical eso da dos píxeles de ancho, pero para una horizontal da
// la misma línea de un píxel un poco más larga: el grosor dependía de la
// dirección del trazo, y por eso los dibujos salían con unos lados gordos y
// otros finos. El pincel de 2x2 pinta igual en todas las direcciones.
//
// En los dibujos grandes engorda con ellos: el del día elegido mide cien píxeles y con
// un trazo de dos se quedaba en alambre.
static int16_t g_grosor = 2;

static void brocha(n0_lienzo_t *l, int16_t x, int16_t y, uint8_t tinta) {
    n0_rect_lleno(l, (n0_rect_t){x, y, g_grosor, g_grosor}, tinta);
}

static void trazo(n0_lienzo_t *l, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t tinta) {
    for (int16_t dy = 0; dy < g_grosor; dy++)
        for (int16_t dx = 0; dx < g_grosor; dx++)
            n0_linea(l, (int16_t)(x0 + dx), (int16_t)(y0 + dy), (int16_t)(x1 + dx),
                     (int16_t)(y1 + dy), tinta);
}

// Arco por el método del punto medio, entero y sin raíces. Cada paso da los
// ocho puntos simétricos; el octante de cada uno está fijado por el signo y
// por si manda x o y, así que filtrar por máscara es gratis.
static void arco(n0_lienzo_t *l, int16_t cx, int16_t cy, int16_t r, uint8_t oct, uint8_t tinta) {
    if (r <= 0) return;
    int16_t x = 0, y = r;
    int16_t d = (int16_t)(1 - r);
    while (x <= y) {
        if (oct & O0) brocha(l, (int16_t)(cx + x), (int16_t)(cy - y), tinta);
        if (oct & O1) brocha(l, (int16_t)(cx + y), (int16_t)(cy - x), tinta);
        if (oct & O2) brocha(l, (int16_t)(cx + y), (int16_t)(cy + x), tinta);
        if (oct & O3) brocha(l, (int16_t)(cx + x), (int16_t)(cy + y), tinta);
        if (oct & O4) brocha(l, (int16_t)(cx - x), (int16_t)(cy + y), tinta);
        if (oct & O5) brocha(l, (int16_t)(cx - y), (int16_t)(cy + x), tinta);
        if (oct & O6) brocha(l, (int16_t)(cx - y), (int16_t)(cy - x), tinta);
        if (oct & O7) brocha(l, (int16_t)(cx - x), (int16_t)(cy - y), tinta);
        if (d < 0) {
            d = (int16_t)(d + 2 * x + 3);
        } else {
            d = (int16_t)(d + 2 * (x - y) + 5);
            y--;
        }
        x++;
    }
}

static void icono_de(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta, int16_t grueso) {
    if (caja.w <= 0 || caja.h <= 0) return;
    // El pincel es de 2 px y pinta hacia abajo y a la derecha, así que el
    // dibujo ocupa un píxel más de lo que dice la rejilla. Restarlo aquí es
    // lo que mantiene el icono centrado en su celda.
    int16_t lado = (int16_t)(caja.w < caja.h ? caja.w : caja.h);
    g_grosor = grueso ? grueso : (int16_t)(lado >= 90 ? 4 : lado >= 64 ? 3 : 2);
    lado = (int16_t)(lado - g_grosor + 1);
    if (lado <= 0) return;
    int16_t ox = (int16_t)(caja.x + (caja.w - lado) / 2);
    int16_t oy = (int16_t)(caja.y + (caja.h - lado) / 2);
    for (const pieza_t *p = dibujo(id); p->tipo != 0xFF; p++) {
        if (p->tipo == TRAZO) {
            trazo(l, en(ox, p->a, lado), en(oy, p->b, lado),
                  en(ox, p->c, lado), en(oy, p->d, lado), tinta);
        } else {
            // El radio se escala igual que una coordenada, pero sin origen.
            int16_t r = (int16_t)((p->c * lado + REJILLA / 2) / REJILLA);
            arco(l, en(ox, p->a, lado), en(oy, p->b, lado), r, p->d, tinta);
        }
    }
}

void n0_icono(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta) { icono_de(l, id, caja, tinta, 0); }

// A PÍXELES GORDOS: dibujado a la mitad y cada punto doble, como en un ordenador antiguo.
void n0_icono_gordo(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta) {
    static uint8_t bits[8 * 64];
    n0_lienzo_t m;
    const int16_t lado = (int16_t)((caja.w < caja.h ? caja.w : caja.h) / 2);
    if (lado <= 0 || lado > 64) return;
    n0_lienzo_init(&m, bits, 64, 64);
    icono_de(&m, id, (n0_rect_t){0, 0, lado, lado}, N0_TINTA, lado >= 40 ? 2 : 1);
    const int16_t x0 = (int16_t)(caja.x + (caja.w - 2 * lado) / 2), y0 = (int16_t)(caja.y + (caja.h - 2 * lado) / 2);
    for (int16_t y = 0; y < lado; y++)
        for (int16_t x = 0; x < lado; x++)
            if (n0_leer(&m, x, y)) n0_rect_lleno(l, (n0_rect_t){(int16_t)(x0 + 2 * x), (int16_t)(y0 + 2 * y), 2, 2}, tinta);
}

#include "iconos.h"

// Un trazo. x0,y0 -> x1,y1 en la rejilla de 0..24. Un trazo con los cuatro
// valores a -1 cierra la lista.
typedef struct {
    int8_t x0, y0, x1, y1;
} trazo_t;

#define FIN {-1, -1, -1, -1}

// Un rectángulo son cuatro trazos. El macro existe para que la tabla se lea
// como lo que dibuja y no como dieciséis números seguidos.
#define CAJA(x, y, w, h)                              \
    {(x), (y), (int8_t)((x) + (w)), (y)},             \
    {(int8_t)((x) + (w)), (y), (int8_t)((x) + (w)), (int8_t)((y) + (h))}, \
    {(int8_t)((x) + (w)), (int8_t)((y) + (h)), (x), (int8_t)((y) + (h))}, \
    {(x), (int8_t)((y) + (h)), (x), (y)}

// Birrete: lo que la maqueta pone en Tests UNED.
static const trazo_t ico_tests[] = {
    {2, 8, 12, 3}, {12, 3, 22, 8}, {22, 8, 12, 13}, {12, 13, 2, 8},
    {6, 10, 6, 17}, {6, 17, 12, 19}, {12, 19, 18, 17}, {18, 17, 18, 10},
    {22, 8, 22, 15},
    FIN,
};

// Carro de la compra.
static const trazo_t ico_listas[] = {
    {2, 3, 5, 3}, {5, 3, 8, 14}, {8, 14, 19, 14}, {19, 14, 21, 6}, {21, 6, 6, 6},
    CAJA(6, 17, 3, 3), CAJA(16, 17, 3, 3),
    FIN,
};

// Casilla marcada.
static const trazo_t ico_tareas[] = {
    CAJA(4, 4, 16, 16),
    {8, 12, 11, 15}, {11, 15, 16, 9},
    FIN,
};

// Periódico doblado.
static const trazo_t ico_noticias[] = {
    {4, 6, 20, 6}, {20, 6, 20, 20}, {20, 20, 4, 20}, {4, 20, 2, 18},
    {2, 18, 2, 4}, {2, 4, 18, 4}, {18, 4, 18, 6},
    {7, 9, 11, 9}, {7, 13, 17, 13}, {7, 16, 13, 16},
    FIN,
};

// Calendario.
static const trazo_t ico_horario[] = {
    CAJA(3, 4, 18, 17),
    {3, 9, 21, 9},
    {8, 2, 8, 6}, {16, 2, 16, 6},
    {8, 13, 8, 15}, {12, 13, 12, 15}, {16, 13, 16, 15},
    {8, 17, 8, 19}, {12, 17, 12, 19},
    FIN,
};

// Sol tras nube.
static const trazo_t ico_clima[] = {
    {12, 2, 12, 5}, {5, 5, 7, 7}, {20, 12, 22, 12}, {19, 5, 17, 7},
    {15, 8, 11, 10},
    {7, 19, 17, 19}, {17, 19, 20, 16}, {20, 16, 18, 12}, {18, 12, 14, 11},
    {14, 11, 10, 12}, {10, 12, 8, 15}, {8, 15, 5, 16}, {5, 16, 4, 18}, {4, 18, 7, 19},
    FIN,
};

// Deslizadores: los ajustes.
static const trazo_t ico_estado[] = {
    {4, 20, 4, 14}, {4, 10, 4, 4},
    {12, 20, 12, 12}, {12, 8, 12, 4},
    {20, 20, 20, 16}, {20, 12, 20, 4},
    CAJA(2, 10, 4, 4), CAJA(10, 8, 4, 4), CAJA(18, 12, 4, 4),
    FIN,
};

// Cronómetro.
static const trazo_t ico_pomodoro[] = {
    {12, 5, 18, 8}, {18, 8, 20, 14}, {20, 14, 17, 19}, {17, 19, 11, 21},
    {11, 21, 6, 18}, {6, 18, 4, 12}, {4, 12, 7, 7}, {7, 7, 12, 5},
    {12, 9, 12, 13}, {12, 13, 15, 15},
    {10, 2, 14, 2}, {12, 2, 12, 5},
    {19, 6, 21, 8},
    FIN,
};

// El genérico: cuadrado con la esquina doblada.
static const trazo_t ico_generico[] = {
    {4, 3, 15, 3}, {15, 3, 20, 8}, {20, 8, 20, 21}, {20, 21, 4, 21}, {4, 21, 4, 3},
    {15, 3, 15, 8}, {15, 8, 20, 8},
    FIN,
};

static int mismo(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == 0 && *b == 0;
}

static const trazo_t *dibujo(const char *id) {
    if (!id) return ico_generico;
    if (mismo(id, "tests")) return ico_tests;
    if (mismo(id, "listas")) return ico_listas;
    if (mismo(id, "tareas")) return ico_tareas;
    if (mismo(id, "noticias")) return ico_noticias;
    if (mismo(id, "horario")) return ico_horario;
    if (mismo(id, "clima")) return ico_clima;
    if (mismo(id, "estado")) return ico_estado;
    if (mismo(id, "pomodoro")) return ico_pomodoro;
    return ico_generico;
}

void n0_icono(n0_lienzo_t *l, const char *id, n0_rect_t caja, uint8_t tinta) {
    if (caja.w <= 0 || caja.h <= 0) return;
    int16_t lado = caja.w < caja.h ? caja.w : caja.h;
    int16_t ox = (int16_t)(caja.x + (caja.w - lado) / 2);
    int16_t oy = (int16_t)(caja.y + (caja.h - lado) / 2);
    const trazo_t *t = dibujo(id);
    for (; t->x0 >= 0; t++) {
        // Redondeo al centro del píxel: sin el +12 los trazos de la mitad
        // derecha se van medio píxel a la izquierda y el dibujo pierde simetría.
        int16_t x0 = (int16_t)(ox + (t->x0 * lado + 12) / 24);
        int16_t y0 = (int16_t)(oy + (t->y0 * lado + 12) / 24);
        int16_t x1 = (int16_t)(ox + (t->x1 * lado + 12) / 24);
        int16_t y1 = (int16_t)(oy + (t->y1 * lado + 12) / 24);
        n0_linea(l, x0, y0, x1, y1, tinta);
        // Segundo pase desplazado: el panel no tiene grises y un trazo de un
        // píxel a 217 PPI casi no se ve (brief §12.1, nada fino importante).
        n0_linea(l, (int16_t)(x0 + 1), y0, (int16_t)(x1 + 1), y1, tinta);
    }
}

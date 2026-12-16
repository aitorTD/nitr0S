// teclas — el mapa entre las teclas físicas y las acciones del núcleo.
//
// Vive en el núcleo y no en el aparato porque quien lo edita es una app, y las
// apps son código del núcleo. Lo que el aparato guarda es el resultado.
#include "app.h"

void n0_teclas_defecto(n0_teclas_t *t) {
    for (int i = 0; i < N0_TECLA__MAX; i++) {
        t->corta[i] = N0_ACT__MAX;
        t->larga[i] = N0_ACT__MAX;
    }
    // EL MAPA SALE DE DÓNDE ESTÁ CADA TECLA, no de qué hacía falta colocar.
    //
    // Las dos laterales están en el canto VERTICAL, una encima de la otra y
    // bajo el pulgar: mueven por el eje vertical, que es por donde va una
    // lista. No llevan etiqueta en pantalla y no la necesitan, porque son las
    // dos únicas teclas de ese canto y lo que hay en pantalla se mueve en la
    // misma dirección en la que están ellas.
    //
    // Las cuatro de abajo están en FILA, y la barra de acciones tiene cuatro
    // huecos encima de ellas: cada hueco dice lo que hace la tecla que tiene
    // debajo. De izquierda a derecha son izquierda, derecha, elegir y atrás,
    // que es el orden en el que están en el plástico.
    t->corta[N0_TECLA_LAT_IZQ] = N0_ACT_ANTERIOR;
    t->larga[N0_TECLA_LAT_IZQ] = N0_ACT_ANTERIOR;  // mantener repite
    t->corta[N0_TECLA_LAT_DER] = N0_ACT_SIGUIENTE;
    t->larga[N0_TECLA_LAT_DER] = N0_ACT_SIGUIENTE;
    t->corta[N0_TECLA_INF_1] = N0_ACT_IZQUIERDA;
    t->larga[N0_TECLA_INF_1] = N0_ACT_IZQUIERDA;  // mantener repite
    t->corta[N0_TECLA_INF_2] = N0_ACT_DERECHA;
    t->larga[N0_TECLA_INF_2] = N0_ACT_DERECHA;
    t->corta[N0_TECLA_INF_3] = N0_ACT_ELEGIR;
    t->larga[N0_TECLA_INF_3] = N0_ACT_ELEGIR_LARGO;
    t->corta[N0_TECLA_INF_4] = N0_ACT_ATRAS;
    t->larga[N0_TECLA_INF_4] = N0_ACT_ATRAS_LARGO;

    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        t->combo[i].a = 0;
        t->combo[i].b = 0;  // a == b: hueco vacío
        t->combo[i].accion = N0_ACT__MAX;
    }

    // Las dos laterales a la vez SINCRONIZAN. Pedido por el autor el
    // 16-12-2026, y de fábrica porque es la única acción que uno quiere poder
    // hacer sin haber entrado antes en ningún sitio a configurarla.
    //
    // Son justo las dos teclas que más se usan, así que esto obliga a esperar
    // un poco antes de responder a cada una por separado. Cuánto, y por qué no
    // cuesta los 200 ms de esperar a soltar, está en botones.c.
    t->combo[0].a = N0_TECLA_LAT_IZQ;
    t->combo[0].b = N0_TECLA_LAT_DER;
    t->combo[0].accion = N0_ACT_SINCRONIZAR;

    // Las dos de fuera de la fila de abajo APAGAN. Es el camino de repuesto
    // del botón de encendido, que en esta placa no está comprobado que el
    // firmware pueda leer; si resulta que no, esta combinación es la única
    // forma de apagar, y si resulta que sí, sigue sin estorbar. Son las dos
    // más separadas de la fila, que es justo lo que no se pulsa sin querer.
    t->combo[1].a = N0_TECLA_INF_1;
    t->combo[1].b = N0_TECLA_INF_4;
    t->combo[1].accion = N0_ACT_APAGAR;
}

// ¿Está esta acción en alguna parte del mapa?
static bool hay(const n0_teclas_t *t, n0_accion_t a) {
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (t->corta[i] == (uint8_t)a || t->larga[i] == (uint8_t)a) return true;
    for (int i = 0; i < N0_COMBOS_MAX; i++)
        if (t->combo[i].a != t->combo[i].b && t->combo[i].accion == (uint8_t)a) return true;
    return false;
}

bool n0_teclas_utilizable(const n0_teclas_t *t, n0_accion_t *falta) {
    // El orden importa poco, pero este es el de «qué echarías de menos
    // primero»: sin elegir no se entra a ningún sitio y sin atrás no se sale.
    static const n0_accion_t IMPRESCINDIBLES[] = {
        N0_ACT_ELEGIR, N0_ACT_ATRAS, N0_ACT_SIGUIENTE, N0_ACT_ANTERIOR,
    };
    for (unsigned i = 0; i < sizeof(IMPRESCINDIBLES) / sizeof(IMPRESCINDIBLES[0]); i++) {
        if (!hay(t, IMPRESCINDIBLES[i])) {
            if (falta) *falta = IMPRESCINDIBLES[i];
            return false;
        }
    }
    return true;
}

int n0_tecla_de_accion(const n0_teclas_t *t, n0_accion_t a) {
    if (!t || a >= N0_ACT__MAX) return -1;
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (t->corta[i] == (uint8_t)a) return i;
    // La larga solo cuenta si NO es la misma que la corta: una tecla que
    // repite ya quedó encontrada arriba, y una que tiene larga propia
    // —«elegir» y «atrás»— debe salir en el hueco de su tecla igualmente.
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (t->larga[i] == (uint8_t)a && t->larga[i] != t->corta[i]) return i;
    return -1;
}

const char *n0_tecla_str(n0_tecla_t t) {
    switch (t) {
        case N0_TECLA_LAT_IZQ: return "Lateral izq.";
        case N0_TECLA_LAT_DER: return "Lateral der.";
        case N0_TECLA_INF_1: return "Inferior 1";
        case N0_TECLA_INF_2: return "Inferior 2";
        case N0_TECLA_INF_3: return "Inferior 3";
        case N0_TECLA_INF_4: return "Inferior 4";
        default: return "?";
    }
}

// El nombre corto, para donde no cabe el largo: la columna de la derecha de
// una combinación lleva DOS teclas y una acción en la misma línea.
const char *n0_tecla_corta(n0_tecla_t t) {
    switch (t) {
        case N0_TECLA_LAT_IZQ: return "Izq";
        case N0_TECLA_LAT_DER: return "Der";
        case N0_TECLA_INF_1: return "Inf 1";
        case N0_TECLA_INF_2: return "Inf 2";
        case N0_TECLA_INF_3: return "Inf 3";
        case N0_TECLA_INF_4: return "Inf 4";
        default: return "?";
    }
}

const char *n0_accion_str(n0_accion_t a) {
    switch (a) {
        case N0_ACT_SIGUIENTE: return "Abajo";
        case N0_ACT_ANTERIOR: return "Arriba";
        case N0_ACT_ELEGIR: return "Elegir";
        case N0_ACT_ATRAS: return "Atrás";
        case N0_ACT_MENU: return "Menú";
        case N0_ACT_1: return "Atajo 1";
        case N0_ACT_2: return "Atajo 2";
        case N0_ACT_3: return "Atajo 3";
        case N0_ACT_4: return "Atajo 4";
        case N0_ACT_ELEGIR_LARGO: return "Elegir (largo)";
        case N0_ACT_ATRAS_LARGO: return "Atrás (largo)";
        case N0_ACT_SINCRONIZAR: return "Sincronizar";
        case N0_ACT_IZQUIERDA: return "Izquierda";
        case N0_ACT_DERECHA: return "Derecha";
        case N0_ACT_APAGAR: return "Apagar";
        default: return "sin uso";
    }
}

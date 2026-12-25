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
    // EL MAPA LO ELIGIÓ EL AUTOR CON EL APARATO EN LA MANO. Es su mapa, no
    // una deducción: dónde cae cómodo un dedo no se razona desde aquí.
    //
    //   lateral izquierda (GPIO0)  izquierda  — una cosa atrás
    //   lateral derecha   (GPIO7)  derecha    — una cosa adelante
    //   abajo 1ª          (GPIO9)  atrás        — la más a la izquierda
    //   abajo 2ª          (GPIO8)  elegir
    //   abajo 3ª          (GPIO5)  página atrás
    //   abajo 4ª          (GPIO2)  página adelante — la más a la derecha
    //
    // NO HAY TECLAS DE ARRIBA Y ABAJO, y eso es el modelo entero. Hay cuatro
    // teclas de movimiento y dos ejes, y lo que significa cada eje lo pone la
    // pantalla: en una lista vertical, derecha baja e izquierda sube; en el
    // teclado, derecha es la celda de al lado; en el editor de teclas,
    // derecha es el valor siguiente. Quien lo usa no tiene que aprenderse
    // seis significados, tiene que aprenderse uno: adelante y atrás.
    //
    // EL EJE FINO VA EN LAS LATERALES y el salto grande en la fila de abajo. Se
    // probó al revés —el pulgar cosa por cosa, las laterales el salto— y se
    // descartó con el aparato en la mano: la mano sostiene el aparato por los
    // lados, así que esos dos dedos ya están puestos y recorrer una lista con
    // ellos no obliga a mover la mano. La fila de abajo pide bajar el pulgar,
    // y eso se hace de vez en cuando, que es justo la frecuencia de un salto
    // de página.
    //
    // Hay una lateral a cada lado: la izquierda retrocede y la derecha avanza,
    // que en una lista vertical es subir y bajar, y en el teclado es la
    // columna de al lado.
    //
    // Y por eso el teclado no necesita ningún modo: las cuatro direcciones
    // salen de las cuatro teclas sin repetir ninguna.
    t->corta[N0_TECLA_LAT_IZQ] = N0_ACT_IZQUIERDA;
    t->larga[N0_TECLA_LAT_IZQ] = N0_ACT_IZQUIERDA;  // mantener repite
    t->corta[N0_TECLA_LAT_DER] = N0_ACT_DERECHA;
    t->larga[N0_TECLA_LAT_DER] = N0_ACT_DERECHA;
    t->corta[N0_TECLA_INF_1] = N0_ACT_ATRAS;
    t->larga[N0_TECLA_INF_1] = N0_ACT_ATRAS_LARGO;
    t->corta[N0_TECLA_INF_2] = N0_ACT_ELEGIR;
    t->larga[N0_TECLA_INF_2] = N0_ACT_ELEGIR_LARGO;
    t->corta[N0_TECLA_INF_3] = N0_ACT_ANTERIOR;
    t->larga[N0_TECLA_INF_3] = N0_ACT_ANTERIOR;
    t->corta[N0_TECLA_INF_4] = N0_ACT_SIGUIENTE;
    t->larga[N0_TECLA_INF_4] = N0_ACT_SIGUIENTE;

    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        t->combo[i].a = 0;
        t->combo[i].b = 0;  // a == b: hueco vacío
        t->combo[i].accion = N0_ACT__MAX;
    }

    // LAS DOS LATERALES a la vez ponen el aparato a punto: sincroniza con la Pi
    // Y calibra la pantalla, las dos cosas en el mismo viaje. Lo de las dos
    // cosas a la vez es lo que hace N0_ACT_PONER_A_PUNTO desde que existe, y es
    // también lo que el autor volvió a pedir el 20-12-2026: la calibración es
    // un barrido que de todas formas hay que pagar, y pagarlo mientras la radio
    // está encendida es pagarlo gratis.
    //
    // DÓNDE VIVE ESTA COMBINACIÓN: ha ido y venido, y conviene dejar escrito el
    // porqué de cada mudanza para no deshacerla sin querer.
    //
    //   · empezó en las dos laterales;
    //   · el 17-12-2026 se movió a las dos del PULGAR, con dos argumentos: son
    //     las del salto grande, las que menos se pulsan seguidas, y las
    //     laterales son izquierda y derecha, o sea las dos que más se usan;
    //   · el 20-12-2026 vuelve a las laterales, pedido por el autor: «la
    //     sincronización con la Pi quiero que sea con los botones del lateral».
    //
    // LO QUE CUESTA VOLVER, dicho para que esté medido y no se descubra otra
    // vez: una tecla que participa en una combinación no puede responder a los
    // 30 ms del antirrebote, porque a los 30 ms todavía no se sabe si viene la
    // otra detrás; espera 80 (BOTONES_COMBO_MS). O sea que izquierda y derecha
    // tardan 50 ms más en responder. Sobre los 560-610 ms que cuesta un
    // refresco del panel eso es menos de un diez por ciento, así que no es lo
    // que hace que navegar se sienta lento; pero está ahí y es el precio.
    t->combo[0].a = N0_TECLA_LAT_IZQ;
    t->combo[0].b = N0_TECLA_LAT_DER;
    t->combo[0].accion = N0_ACT_PONER_A_PUNTO;

    // AQUÍ HUBO UNA COMBINACIÓN PARA APAGAR, y se ha quitado. Existía como
    // camino de repuesto por si el firmware no llegaba a leer el botón de
    // encendido, que era lo único que faltaba por comprobar de las siete
    // patas. Se comprobó el 16-12-2026 y GPIO3 responde, así que el repuesto
    // sobra: una combinación que nadie necesita es una combinación que algún
    // día se pulsa sin querer, y lo que apaga el aparato no puede ser eso.
    //
    // La acción N0_ACT_APAGAR se queda, para quien quiera ponérsela.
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
        case N0_TECLA_LAT_IZQ: return "Lateral izquierda";
        case N0_TECLA_LAT_DER: return "Lateral derecha";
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
        case N0_TECLA_LAT_IZQ: return "Lat.izq";
        case N0_TECLA_LAT_DER: return "Lat.der";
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
        case N0_ACT_ELEGIR_LARGO: return "Elegir (mantener)";
        case N0_ACT_ATRAS_LARGO: return "Atrás (mantener)";
        case N0_ACT_SINCRONIZAR: return "Sincronizar";
        case N0_ACT_PONER_A_PUNTO: return "Calibrar pantalla";
        case N0_ACT_IZQUIERDA: return "Izquierda";
        case N0_ACT_DERECHA: return "Derecha";
        case N0_ACT_APAGAR: return "Apagar";
        default: return "Sin asignar";
    }
}

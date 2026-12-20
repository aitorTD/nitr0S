#include "teclado.h"

#include <string.h>

// LA REJILLA.
//
//   a b c d e f g h i j
//   k l m n o p q r s t
//   u v w x y z . , - ?
//   0 1 2 3 4 5 6 7 8 9
//   [        espacio      ] ⌫ ✓
//
// ALFABÉTICA, no QWERTY, y es una decisión. QWERTY sirve cuando hay diez
// dedos y memoria muscular; con un cursor lo único que importa es poder
// contestar «¿dónde está la eme?» sin buscarla, y eso lo contesta el
// abecedario. Quien escriba tres palabras a la semana no va a construir
// memoria muscular de ninguna distribución.
//
// LA CARA LARGA de cada celda es SU MAYÚSCULA, sin excepciones. Cada celda la
// lleva dibujada en la esquina, así que no hay modo que conmutar ni nada que
// recordar: se mantiene y sale la mayúscula.
//
// NO HAY TILDES, y es una decisión del autor del 20-12-2026: «no pasa nada por
// escribir palabras sin tildes». Las había —la cara larga de a, e, i, o, u
// era á, é, í, ó, ú—, y eso dejaba sin forma de escribir A, E, I, O y U
// mayúsculas. No se notaba apuntando lentejas y se notó a la primera
// contraseña de wifi, que en casi cualquier router de fábrica son mayúsculas
// y dígitos. Entre una lista de la compra con tildes y una contraseña que se
// puede teclear, gana la contraseña: una lista sin tildes se entiende igual y
// una clave a la que le falta una letra no entra.
//
// LA EÑE SOBREVIVE, en la cara larga del «?». No es una tilde: es una letra, y
// «mañana» o «cumpleaños» son de las cosas que de verdad se escriben aquí. Se
// le quita el sitio al «¿», que es el signo que menos falta hace en un aparato
// donde escribir cuesta una pulsación por letra.
//
// Lo que NO está y conviene saberlo: la diéresis, las mayúsculas acentuadas y
// la Ñ mayúscula. Para eso está la consola.
static const n0_celda_t REJILLA[N0_TECLADO_CELDAS] = {
    // fila 0
    {"a", "A", N0_CELDA_CAR}, {"b", "B", N0_CELDA_CAR}, {"c", "C", N0_CELDA_CAR},
    {"d", "D", N0_CELDA_CAR}, {"e", "E", N0_CELDA_CAR}, {"f", "F", N0_CELDA_CAR},
    {"g", "G", N0_CELDA_CAR}, {"h", "H", N0_CELDA_CAR}, {"i", "I", N0_CELDA_CAR},
    {"j", "J", N0_CELDA_CAR},
    // fila 1
    {"k", "K", N0_CELDA_CAR}, {"l", "L", N0_CELDA_CAR}, {"m", "M", N0_CELDA_CAR},
    {"n", "N", N0_CELDA_CAR}, {"o", "O", N0_CELDA_CAR}, {"p", "P", N0_CELDA_CAR},
    {"q", "Q", N0_CELDA_CAR}, {"r", "R", N0_CELDA_CAR}, {"s", "S", N0_CELDA_CAR},
    {"t", "T", N0_CELDA_CAR},
    // fila 2. La eñe va en la cara larga del «?»: ver arriba.
    {"u", "U", N0_CELDA_CAR}, {"v", "V", N0_CELDA_CAR}, {"w", "W", N0_CELDA_CAR},
    {"x", "X", N0_CELDA_CAR}, {"y", "Y", N0_CELDA_CAR}, {"z", "Z", N0_CELDA_CAR},
    {".", ":", N0_CELDA_CAR}, {",", ";", N0_CELDA_CAR}, {"-", "/", N0_CELDA_CAR},
    {"?", "ñ", N0_CELDA_CAR},
    // fila 3: los dígitos, y en su cara larga los símbolos que hacen falta
    // para una contraseña de wifi, que es para lo que se piden dígitos.
    {"0", "%", N0_CELDA_CAR}, {"1", "+", N0_CELDA_CAR}, {"2", "=", N0_CELDA_CAR},
    {"3", "#", N0_CELDA_CAR}, {"4", "*", N0_CELDA_CAR}, {"5", "&", N0_CELDA_CAR},
    {"6", "@", N0_CELDA_CAR}, {"7", "_", N0_CELDA_CAR}, {"8", "(", N0_CELDA_CAR},
    {"9", ")", N0_CELDA_CAR},
    // fila 4: la barra espaciadora ocupa las ocho primeras. Las ocho celdas
    // dicen lo mismo a propósito: así da igual por cuál se entre.
    {" ", NULL, N0_CELDA_ESPACIO}, {" ", NULL, N0_CELDA_ESPACIO},
    {" ", NULL, N0_CELDA_ESPACIO}, {" ", NULL, N0_CELDA_ESPACIO},
    {" ", NULL, N0_CELDA_ESPACIO}, {" ", NULL, N0_CELDA_ESPACIO},
    {" ", NULL, N0_CELDA_ESPACIO}, {" ", NULL, N0_CELDA_ESPACIO},
    {"", NULL, N0_CELDA_BORRAR}, {"", NULL, N0_CELDA_HECHO},
};

const n0_celda_t *n0_teclado_celda(int16_t i) {
    if (i < 0 || i >= N0_TECLADO_CELDAS) i = 0;
    return &REJILLA[i];
}

int16_t n0_teclado_mover(int16_t celda, uint8_t accion, int16_t paso) {
    if (celda < 0 || celda >= N0_TECLADO_CELDAS) celda = 0;
    if (paso < 1) paso = 1;
    const int16_t C = N0_TECLADO_COLS, F = N0_TECLADO_FILAS;
    const int16_t E = N0_TECLADO_ESPACIO_COLS;
    int16_t fila = (int16_t)(celda / C), col = (int16_t)(celda % C);

    for (int16_t k = 0; k < paso; k++) {
        switch (accion) {
            case N0_ACT_ANTERIOR:
                fila = (int16_t)((fila + F - 1) % F);
                break;
            case N0_ACT_SIGUIENTE:
                fila = (int16_t)((fila + 1) % F);
                break;
            case N0_ACT_IZQUIERDA:
                // En la última fila la barra espaciadora es UNA parada: desde
                // borrar se entra en ella por su primera columna, y desde
                // dentro de ella se sale al otro extremo.
                if (fila == F - 1)
                    col = (col >= E) ? (int16_t)((col == E) ? 0 : col - 1) : (int16_t)(C - 1);
                else
                    col = (int16_t)((col + C - 1) % C);
                break;
            case N0_ACT_DERECHA:
                if (fila == F - 1)
                    col = (col < E) ? E : (int16_t)((col >= C - 1) ? 0 : col + 1);
                else
                    col = (int16_t)((col + 1) % C);
                break;
            default:
                return celda;
        }
    }
    return (int16_t)(fila * C + col);
}

// --- La máquina de escribir --------------------------------------------------

void n0_entrada_init(n0_entrada_t *e, const char *etiqueta, const char *inicial,
                     int16_t tope, bool mayus_inicial) {
    memset(e, 0, sizeof(*e));
    e->etiqueta = etiqueta;
    e->tope = tope > 0 ? tope : 24;
    e->estado = N0_ENTRADA_ESCRIBIENDO;
    e->mayus_inicial = mayus_inicial ? 1 : 0;
    // El cursor arranca en la «a» y no en el último sitio donde estuvo: una
    // entrada nueva empieza donde se espera, no donde la dejó la anterior.
    e->celda = 0;
    if (inicial) {
        size_t n = strlen(inicial);
        if (n > N0_ENTRADA_MAX - 1) n = N0_ENTRADA_MAX - 1;
        memcpy(e->texto, inicial, n);
        e->texto[n] = '\0';
        e->n = (int16_t)n;
    }
}

int16_t n0_entrada_caracteres(const n0_entrada_t *e) {
    int16_t c = 0;
    for (int16_t i = 0; i < e->n; i++)
        if (((unsigned char)e->texto[i] & 0xC0u) != 0x80u) c++;  // no es continuación
    return c;
}

// ¿Toca mayúscula aquí? Al principio del campo, y después de un punto y un
// espacio. Es lo que se quiere el 95 % de las veces y ahorra un modo entero.
static bool toca_mayuscula(const n0_entrada_t *e) {
    if (!e->mayus_inicial) return false;
    if (e->n == 0) return true;
    return e->n >= 2 && e->texto[e->n - 1] == ' ' && e->texto[e->n - 2] == '.';
}

// La mayúscula de un carácter que ya viene en UTF-8. Solo hace falta para lo
// que la rejilla puede escribir en minúscula, que desde que no hay tildes son
// las letras del abecedario y la eñe.
static const char *mayuscula(const char *s) {
    static char uno[2];
    if (!s || !s[0]) return s;
    if (s[0] >= 'a' && s[0] <= 'z' && s[1] == '\0') {
        uno[0] = (char)(s[0] - 'a' + 'A');
        uno[1] = '\0';
        return uno;
    }
    if (strcmp(s, "ñ") == 0) return "Ñ";
    return s;
}

static void escribe(n0_entrada_t *e, const char *s) {
    if (!s || !s[0]) return;
    if (n0_entrada_caracteres(e) >= e->tope) return;
    if (toca_mayuscula(e)) s = mayuscula(s);
    size_t n = strlen(s);
    if (e->n + (int16_t)n >= N0_ENTRADA_MAX) return;
    memcpy(e->texto + e->n, s, n);
    e->n = (int16_t)(e->n + n);
    e->texto[e->n] = '\0';
}

// Borra un CARÁCTER, no un byte: con una tilde de por medio no es lo mismo, y
// borrar medio carácter deja el texto roto para el resto de su vida.
static void borra(n0_entrada_t *e) {
    if (e->n <= 0) return;
    int16_t i = (int16_t)(e->n - 1);
    while (i > 0 && ((unsigned char)e->texto[i] & 0xC0u) == 0x80u) i--;
    e->n = i;
    e->texto[e->n] = '\0';
}

bool n0_entrada_evento(n0_entrada_t *e, const n0_evento_t *ev) {
    if (!e || !ev || ev->tipo != N0_EV_ACCION) return false;
    if (e->estado != N0_ENTRADA_ESCRIBIENDO) return false;
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    const n0_celda_t *c = n0_teclado_celda(e->celda);

    switch (ev->accion) {
        case N0_ACT_ANTERIOR:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            e->celda = n0_teclado_mover(e->celda, ev->accion, paso);
            return true;

        case N0_ACT_ELEGIR:
        case N0_ACT_ELEGIR_LARGO:
            switch (c->tipo) {
                case N0_CELDA_BORRAR: borra(e); break;
                case N0_CELDA_HECHO: e->estado = N0_ENTRADA_HECHA; break;
                default:
                    // Mantener sobre una celda sin cara larga escribe la
                    // corta. La alternativa era no hacer nada, y «no pasa
                    // nada» con el dedo puesto se lee como aparato colgado.
                    escribe(e, (ev->accion == N0_ACT_ELEGIR_LARGO && c->alt) ? c->alt : c->car);
                    break;
            }
            return true;

        case N0_ACT_ATRAS:
            // Atrás borra, y con el campo vacío cierra. Es lo que hace
            // cualquier teléfono y ahorra gastar otra tecla en «cancelar».
            if (e->n == 0)
                e->estado = N0_ENTRADA_CANCELADA;
            else
                borra(e);
            return true;

        case N0_ACT_ATRAS_LARGO:
            e->estado = e->n > 0 ? N0_ENTRADA_HECHA : N0_ENTRADA_CANCELADA;
            return true;

        default:
            // Lo que no es del teclado —sincronizar, apagar— no lo toca: lo
            // atiende el lanzador antes de llegar hasta aquí, y si algún día
            // llegara, devolver false es lo correcto.
            return false;
    }
}

int16_t n0_entrada_vista(n0_vista_t *v, int16_t padre, const n0_entrada_t *e) {
    return n0_entrada_nodo(v, padre, e->etiqueta, e->texto, e->celda,
                           n0_entrada_caracteres(e), e->tope);
}

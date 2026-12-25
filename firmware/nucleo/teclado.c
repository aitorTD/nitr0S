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
        if (n > N0_ENTRADA_MAX - 1)
            for (n = N0_ENTRADA_MAX - 1; n > 0 && ((unsigned char)inicial[n] & 0xC0u) == 0x80u;) n--;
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

// ¿Toca mayúscula aquí? Al principio del campo, y después de un punto o una
// pregunta y un espacio. Es lo que se quiere el 95 % de las veces y ahorra un modo entero.
static bool toca_mayuscula(const n0_entrada_t *e) {
    if (!e->mayus_inicial) return false;
    if (e->n == 0) return true;
    return e->n >= 2 && e->texto[e->n - 1] == ' ' && (e->texto[e->n - 2] == '.' || e->texto[e->n - 2] == '?');
}

// La mayúscula de un carácter que ya viene en UTF-8.
static const char *mayuscula(const char *s) {
    static char uno[3];
    if (!s || !s[0]) return s;
    // De la á a la þ, la mayúscula va 0x20 antes.
    if ((unsigned char)s[0] == 0xC3 && (unsigned char)s[1] >= 0xA0 && s[2] == 0) {
        uno[0] = s[0];
        uno[1] = (char)((unsigned char)s[1] - 0x20);
        uno[2] = 0;
        return uno;
    }
    if (s[0] >= 'a' && s[0] <= 'z' && s[1] == '\0') {
        uno[0] = (char)(s[0] - 'a' + 'A');
        uno[1] = '\0';
        return uno;
    }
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

// --- Las sugerencias ----------------------------------------------------------

static void cortar(n0_entrada_t *e, int16_t n) {
    e->n = n;
    e->texto[n] = 0;
}

// Las de lo que hay escrito ahora. Con la palabra sin empezar, las más corrientes, que son casi
// la mitad de una frase; detrás de un punto no.
static void sugerir(n0_entrada_t *e) {
    e->nop = 0;
    if (!e->sugiere) return;
    const int i = n0_pal_inicio(e->texto, e->n);
    if (e->n - i >= N0_PAL_MAX) return;
    if (i == e->n && (e->n < 2 || e->texto[e->n - 1] != ' ' || n0_pal_inicio(e->texto, e->n - 1) == e->n - 1)) return;
    e->nop = (int8_t)n0_pal_buscar(e->texto + i, e->op);
    // Con la mayúscula con que se ha empezado.
    if (i == e->n) return;
    const char *p = e->texto + i;
    const bool alta = (p[0] >= 'A' && p[0] <= 'Z') || ((unsigned char)p[0] == 0xC3 && (unsigned char)p[1] < 0xA0);
    for (int k = 0; alta && k < e->nop; k++) {
        const int va = (unsigned char)e->op[k][0] == 0xC3 ? 2 : 1;
        char primera[3] = {e->op[k][0], va == 2 ? e->op[k][1] : 0, 0};
        memcpy(e->op[k], mayuscula(primera), (size_t)va);
    }
}

// La que se acaba de terminar, si se ha escrito aquí.
static void aprender(const n0_entrada_t *e) {
    if (!e->sugiere) return;
    const int i = n0_pal_inicio(e->texto, e->n), k = e->n - i;
    char w[N0_PAL_MAX];
    if (i < e->desde || k == 0 || k >= N0_PAL_MAX) return;
    memcpy(w, e->texto + i, (size_t)k + 1);
    // La mayúscula de principio de frase no es suya.
    const bool sola = w[0] >= 'A' && w[0] <= 'Z' && !(w[1] >= 'A' && w[1] <= 'Z');
    if (sola && (i == 0 || (i >= 2 && strchr(".?", e->texto[i - 2])))) w[0] = (char)(w[0] | 0x20);
    n0_pal_aprender(w);
}

static void poner_sugerida(n0_entrada_t *e, int k) {
    const int16_t n = e->n, i = (int16_t)n0_pal_inicio(e->texto, n);
    const int largo = (int)strlen(e->op[k]);
    char antes[N0_PAL_MAX];
    memcpy(antes, e->texto + i, (size_t)(n - i) + 1);
    if (i + largo >= N0_ENTRADA_MAX) return;
    memcpy(e->texto + i, e->op[k], (size_t)largo + 1);
    e->n = (int16_t)(i + largo);
    if (n0_entrada_caracteres(e) > e->tope) {  // no cabe: como si nada
        memcpy(e->texto + i, antes, (size_t)(n - i) + 1);
        e->n = n;
        return;
    }
    const int16_t sin = e->n;
    escribe(e, " ");
    e->suelto = e->n > sin;
    e->ini = i;
    memcpy(e->antes, antes, sizeof(antes));
    e->deshace = true;
}

static void teclear(n0_entrada_t *e, const char *s) {
    const bool suelto = e->suelto;
    e->suelto = e->deshace = false;
    if (suelto && s[0] == ' ') return;  // ya está puesto
    if (suelto && s[1] == 0 && strchr(".,:;?)", s[0])) {
        cortar(e, (int16_t)(e->n - 1));
        escribe(e, s);
        escribe(e, " ");
        e->suelto = e->texto[e->n - 1] == ' ';
        return;
    }
    const int k = (int)strlen(s);
    if (n0_pal_inicio(s, k) == k) aprender(e);  // no es una letra: la palabra se ha acabado
    escribe(e, s);
}

static void borrar(n0_entrada_t *e) {
    if (e->deshace) {
        cortar(e, e->ini);
        const size_t k = strlen(e->antes);
        memcpy(e->texto + e->n, e->antes, k + 1);
        e->n = (int16_t)(e->n + (int)k);
    } else borra(e);
    e->suelto = e->deshace = false;
}

static void acabar(n0_entrada_t *e) {
    aprender(e);
    while (e->sugiere && e->n > 0 && e->texto[e->n - 1] == ' ') cortar(e, (int16_t)(e->n - 1));
    e->estado = N0_ENTRADA_HECHA;
}

void n0_entrada_abrir(n0_ctx_t *c, n0_entrada_t *e, const char *etiqueta, const char *inicial, int16_t tope) {
    n0_entrada_init(e, etiqueta, inicial, tope, true);
    e->desde = e->n;
    e->sugiere = !c->sv->gusto || c->sv->gusto(c, N0_GUSTO_TECLADO, -1) != N0_SIN_SUGERENCIAS;
    sugerir(e);
}

// El cursor por la rejilla y por las sugerencias, que son dos filas más por arriba.
static void mover(n0_entrada_t *e, uint8_t accion, int16_t paso) {
    enum { S = N0_TECLADO_SUGIERE_COLS, C = N0_TECLADO_COLS, ULTIMA = N0_TECLADO_CELDAS - N0_TECLADO_COLS };
    static const int8_t BAJA[S] = {1, 4, 7};  // la columna de debajo del medio de cada una
    if (e->nop == 0) {
        e->celda = n0_teclado_mover(e->celda, accion, paso);
        return;
    }
    const int filas = (e->nop + S - 1) / S;
    for (; paso > 0; paso--) {
        int k = e->celda - N0_TECLADO_CELDAS;
        const bool sube = accion == N0_ACT_ANTERIOR, baja = accion == N0_ACT_SIGUIENTE;
        if (k < 0) {
            if ((sube && e->celda < C) || (baja && e->celda >= ULTIMA)) {
                k = (sube ? filas - 1 : 0) * S + e->celda % C * S / C;
                if (k >= e->nop) k = e->nop - 1;
                e->celda = (int16_t)(N0_TECLADO_CELDAS + k);
            } else e->celda = n0_teclado_mover(e->celda, accion, 1);
            continue;
        }
        const int f = k / S, de = f * S, hay = e->nop - de < S ? e->nop - de : S;
        if (sube && f == 0) e->celda = (int16_t)(ULTIMA + BAJA[k % S]);
        else if (baja && f == filas - 1) e->celda = BAJA[k % S];
        else {
            if (sube) k -= S;
            else if (baja) k = k + S < e->nop ? k + S : e->nop - 1;
            else k = de + (k - de + (accion == N0_ACT_DERECHA ? 1 : hay - 1)) % hay;
            e->celda = (int16_t)(N0_TECLADO_CELDAS + k);
        }
    }
}

bool n0_entrada_evento(n0_entrada_t *e, const n0_evento_t *ev) {
    if (!e || !ev || ev->tipo != N0_EV_ACCION) return false;
    if (e->estado != N0_ENTRADA_ESCRIBIENDO) return false;
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);

    switch (ev->accion) {
        case N0_ACT_ANTERIOR:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            mover(e, ev->accion, paso);
            return true;

        case N0_ACT_ELEGIR:
        case N0_ACT_ELEGIR_LARGO: {
            const n0_celda_t *c = n0_teclado_celda(e->celda);
            if (e->celda >= N0_TECLADO_CELDAS) poner_sugerida(e, e->celda - N0_TECLADO_CELDAS);
            else if (c->tipo == N0_CELDA_BORRAR) borrar(e);
            else if (c->tipo == N0_CELDA_HECHO) acabar(e);
            // Mantener sobre una celda sin cara larga escribe la corta. La alternativa era no
            // hacer nada, y «no pasa nada» con el dedo puesto se lee como aparato colgado.
            else teclear(e, ev->accion == N0_ACT_ELEGIR_LARGO && c->alt ? c->alt : c->car);
            break;
        }

        case N0_ACT_ATRAS:
            // Atrás borra, y con el campo vacío cierra. Es lo que hace
            // cualquier teléfono y ahorra gastar otra tecla en «cancelar».
            if (e->n == 0) e->estado = N0_ENTRADA_CANCELADA;
            else borrar(e);
            break;

        case N0_ACT_ATRAS_LARGO:
            acabar(e);
            if (e->n == 0) e->estado = N0_ENTRADA_CANCELADA;
            break;

        default:
            // Lo que no es del teclado —sincronizar, apagar— no lo toca: lo
            // atiende el lanzador antes de llegar hasta aquí, y si algún día
            // llegara, devolver false es lo correcto.
            return false;
    }
    sugerir(e);
    // Con menos que antes, el cursor se queda en la última; sin ninguna, baja a las letras.
    if (e->celda >= N0_TECLADO_CELDAS + e->nop)
        e->celda = (int16_t)(e->nop ? N0_TECLADO_CELDAS + e->nop - 1 : 0);
    return true;
}

int16_t n0_entrada_vista(n0_vista_t *v, int16_t padre, const n0_entrada_t *e) {
    const int16_t n = n0_entrada_nodo(v, padre, e->etiqueta, e->texto, e->celda, n0_entrada_caracteres(e), e->tope);
    if (!e->sugiere) return n;
    n0_entrada_sugiere(v, n);
    for (int i = 0; i < e->nop; i++) n0_fila(v, n, e->op[i], NULL, N0_MARCA_NINGUNA);
    return n;
}

void n0_entrada_barra(n0_vista_t *v, int16_t padre, const n0_entrada_t *e, const char *hecho) {
    (void)e;
    const int16_t b = n0_barra(v, padre);
    // Las dos laterales no se pintan —la barra son las cuatro de abajo—, pero se declaran: son
    // acciones que la pantalla acepta.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Escribir");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Mayúscula");
    n0_accion(v, b, N0_ACT_ATRAS, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, hecho);
}

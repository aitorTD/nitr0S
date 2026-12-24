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

// --- El teclado rápido --------------------------------------------------------

static const uint8_t DE_GRUPO[4] = {N0_ACT_ATRAS, N0_ACT_ELEGIR, N0_ACT_ANTERIOR, N0_ACT_SIGUIENTE};

bool n0_teclado_rapido_vale(n0_ctx_t *c) {
    static const uint8_t HACEN_FALTA[] = {N0_ACT_ATRAS, N0_ACT_ELEGIR, N0_ACT_ANTERIOR, N0_ACT_SIGUIENTE, N0_ACT_IZQUIERDA, N0_ACT_DERECHA};
    n0_teclas_t t;
    n0_teclas_defecto(&t);
    if (c->sv->teclas_leer) c->sv->teclas_leer(c, &t);
    for (unsigned i = 0; i < sizeof(HACEN_FALTA); i++) {
        bool esta = false;
        for (int k = 0; k < N0_TECLA__MAX; k++) esta = esta || t.corta[k] == HACEN_FALTA[i];
        if (!esta) return false;
    }
    return true;
}

void n0_entrada_abrir(n0_ctx_t *c, n0_entrada_t *e, const char *etiqueta, const char *inicial, int16_t tope) {
    n0_entrada_init(e, etiqueta, inicial, tope, true);
    e->elegida = -1;
    e->rapido = c->sv->gusto && c->sv->gusto(c, N0_GUSTO_TECLADO, -1) == 1 && n0_teclado_rapido_vale(c);
}

static void cortar(n0_entrada_t *e, int16_t n) {
    e->n = n;
    e->texto[n] = 0;
}

// Un espacio si lo que hay lo pide. Falso si no cabe.
static bool separar(n0_entrada_t *e) {
    if (e->n == 0 || strchr(" (/-@_", e->texto[e->n - 1])) return true;
    if (n0_entrada_caracteres(e) >= e->tope || e->n + 1 >= N0_ENTRADA_MAX) return false;
    e->texto[e->n] = ' ';
    cortar(e, (int16_t)(e->n + 1));
    return true;
}

// Deja `palabra` donde la de ahora. Si no cabe no toca nada.
static bool poner_palabra(n0_entrada_t *e, const char *palabra) {
    char antes[N0_PAL_MAX + 4];
    const int16_t n = e->n;
    memcpy(antes, e->texto + e->ini, (size_t)(n - e->ini) + 1);
    cortar(e, e->ini);
    int k;
    n0_pal_tecla(palabra, &k);
    char primera[3] = {palabra[0], k == 2 ? palabra[1] : 0, 0};
    const char *p = toca_mayuscula(e) ? mayuscula(primera) : primera;
    const size_t largo = strlen(palabra), np = strlen(p);
    if (e->ini + (int)largo < N0_ENTRADA_MAX) {
        memcpy(e->texto + e->ini, p, np);
        memcpy(e->texto + e->ini + np, palabra + k, largo - (size_t)k + 1);
        e->n = (int16_t)(e->ini + (int)largo);
        if (n0_entrada_caracteres(e) <= e->tope) return true;
    }
    memcpy(e->texto + e->ini, antes, (size_t)(n - e->ini) + 1);
    e->n = n;
    return false;
}

// Lo que se lleva pulsado, en el texto. Sin ninguna palabra que empiece así, un «?» por letra.
static bool componer(n0_entrada_t *e) {
    int enteras;
    char ver[N0_PAL_MAX];
    e->elegida = -1;
    e->nop = (int8_t)n0_pal_buscar(e->cifras, e->op, &enteras);
    e->enteras = (int8_t)enteras;
    size_t b = 0;
    if (e->nop) {
        for (int i = 0, k; i < e->nc; i++, b += (size_t)k) n0_pal_tecla(e->op[0] + b, &k);
        memcpy(ver, e->op[0], b);
    } else {
        for (; b < (size_t)e->nc; b++) ver[b] = '?';
    }
    ver[b] = 0;
    return poner_palabra(e, ver);
}

static void soltar(n0_entrada_t *e) {
    e->nc = e->nop = 0;
    e->cifras[0] = 0;
    e->elegida = -1;
}

static void grupo(n0_entrada_t *e, int g, int16_t veces) {
    for (; veces > 0; veces--) {
        if (e->elegida >= 0) soltar(e);
        if (e->nc == 0) {
            if (!separar(e)) return;
            e->ini = e->n;
        }
        if (e->nc == N0_PAL_LETRAS) return;
        e->cifras[e->nc++] = (char)('0' + g);
        e->cifras[e->nc] = 0;
        if (componer(e)) continue;
        e->cifras[--e->nc] = 0;  // no cabe otra letra
        if (e->nc) componer(e);
        return;
    }
}

// La palabra, y con más veces las siguientes opciones, dando la vuelta.
static void palabra(n0_entrada_t *e, int16_t veces) {
    if (e->nc == 0) {
        separar(e);
        return;
    }
    for (int i = 0; e->nop && i < veces; i++) {
        // La que no quepa se salta.
        for (int k = 0; k < e->nop; k++) {
            e->elegida = (int8_t)((e->elegida + 1) % e->nop);
            if (poner_palabra(e, e->op[e->elegida])) break;
        }
    }
    if (e->nop) separar(e);
}

static void borrar_rapido(n0_entrada_t *e, int16_t veces) {
    for (; veces > 0; veces--) {
        if (e->nc && e->elegida < 0) {
            e->cifras[--e->nc] = 0;
            if (e->nc) componer(e);
            else cortar(e, e->ini);
            continue;
        }
        soltar(e);
        if (e->n == 0) {
            e->estado = N0_ENTRADA_CANCELADA;
            return;
        }
        // Lo que ya está puesto se va por palabras: letra a letra no se acaba nunca.
        int16_t n = e->n;
        while (n > 0 && e->texto[n - 1] == ' ') n--;
        while (n > 0 && e->texto[n - 1] != ' ') n--;
        cortar(e, n);
    }
}

static void signo(n0_entrada_t *e, char s) {
    soltar(e);
    if (e->n == 0) return;
    if (e->texto[e->n - 1] == ' ') cortar(e, (int16_t)(e->n - 1));
    const char t[2] = {s, 0};
    escribe(e, t);
    separar(e);
}

static void a_las_letras(n0_entrada_t *e) {
    soltar(e);
    if (separar(e)) {
        e->ini = e->n;
        e->celda = 0;
        e->letras = true;
    }
}

// De vuelta de la rejilla: las palabras que se han escrito en ella, para la próxima.
static void de_las_letras(n0_entrada_t *e) {
    e->letras = false;
    for (int16_t i = e->ini < e->n ? e->ini : e->n; i < e->n;) {
        char w[N0_PAL_MAX];
        int16_t f = i;
        while (f < e->n && e->texto[f] != ' ') f++;
        // Sin el signo de detrás.
        int16_t fin = f;
        while (fin > i && strchr(".,:;?)", e->texto[fin - 1])) fin--;
        if (fin - i < N0_PAL_MAX) {
            memcpy(w, e->texto + i, (size_t)(fin - i));
            w[fin - i] = 0;
            // La mayúscula de principio de frase no es suya.
            const bool sola = w[0] >= 'A' && w[0] <= 'Z' && !(w[1] >= 'A' && w[1] <= 'Z');
            if (sola && (i == 0 || (i >= 2 && strchr(".?", e->texto[i - 2])))) w[0] = (char)(w[0] | 0x20);
            n0_pal_aprender(w);
        }
        i = (int16_t)(f + 1);
    }
    separar(e);
}

static bool evento_rapido(n0_entrada_t *e, const n0_evento_t *ev, int16_t paso) {
    int g = -1;
    for (int i = 0; i < 4; i++)
        if (DE_GRUPO[i] == ev->accion) g = i;
    if (e->signos) {
        e->signos = false;
        // Lo compuesto se da por bueno; lo que no es ninguna palabra se quita.
        if (g >= 0 && e->nc && e->elegida < 0) {
            if (e->nop) palabra(e, 1);
            else cortar(e, e->ini);
        }
        if (g == 3) a_las_letras(e);
        else if (g >= 0) signo(e, ".,?"[g]);
        if (g >= 0 || ev->accion == N0_ACT_IZQUIERDA || ev->accion == N0_ACT_DERECHA || ev->accion == N0_ACT_ELEGIR_LARGO) return true;
    }
    if (g >= 0) grupo(e, g, paso);
    else if (ev->accion == N0_ACT_DERECHA) palabra(e, paso);
    else if (ev->accion == N0_ACT_IZQUIERDA) borrar_rapido(e, paso);
    else if (ev->accion == N0_ACT_ELEGIR_LARGO) e->signos = true;
    else if (ev->accion == N0_ACT_ATRAS_LARGO) {
        if (e->nc && e->elegida < 0) {
            if (e->nop) palabra(e, 1);
            else {
                // Lo que no es ninguna palabra no se guarda, y se ve que se ha ido.
                cortar(e, e->ini);
                soltar(e);
                if (e->n) return true;
            }
        }
        while (e->n > 0 && e->texto[e->n - 1] == ' ') cortar(e, (int16_t)(e->n - 1));
        e->estado = e->n > 0 ? N0_ENTRADA_HECHA : N0_ENTRADA_CANCELADA;
    } else return false;
    return true;
}

bool n0_entrada_evento(n0_entrada_t *e, const n0_evento_t *ev) {
    if (!e || !ev || ev->tipo != N0_EV_ACCION) return false;
    if (e->estado != N0_ENTRADA_ESCRIBIENDO) return false;
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    const n0_celda_t *c = n0_teclado_celda(e->celda);

    if (e->rapido && !e->letras) return evento_rapido(e, ev, paso);
    // Prestada, lo que cerraría el campo devuelve al otro teclado.
    if (e->letras && (ev->accion == N0_ACT_ATRAS_LARGO || (ev->accion == N0_ACT_ATRAS && e->n == 0) ||
                      (ev->accion == N0_ACT_ELEGIR && c->tipo == N0_CELDA_HECHO))) {
        de_las_letras(e);
        return true;
    }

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
    const int16_t n = n0_entrada_nodo(v, padre, e->etiqueta, e->texto, e->celda, n0_entrada_caracteres(e), e->tope);
    if (!e->rapido || e->letras) return n;
    n0_entrada_rapida(v, n, e->nc && e->elegida < 0 ? e->texto + e->ini : NULL, e->elegida);
    for (int i = 0; e->nc && i < e->nop; i++) n0_fila(v, n, e->op[i], NULL, N0_MARCA_NINGUNA);
    if (e->nc && !e->nop) {
        n0_fila(v, n, NULL, "No conozco esa palabra.", N0_MARCA_NINGUNA);
        n0_fila(v, n, NULL, "Mantén la segunda tecla y", N0_MARCA_NINGUNA);
        n0_fila(v, n, NULL, "elige Letras para escribirla.", N0_MARCA_NINGUNA);
    } else if (!e->nc) {
        n0_fila(v, n, NULL, "Una pulsación por letra.", N0_MARCA_NINGUNA);
        n0_fila(v, n, NULL, "Lado derecho: aceptar o cambiar.", N0_MARCA_NINGUNA);
        n0_fila(v, n, NULL, "Lado izquierdo: borrar.", N0_MARCA_NINGUNA);
    }
    return n;
}

void n0_entrada_barra(n0_vista_t *v, int16_t padre, const n0_entrada_t *e, const char *hecho) {
    const int16_t b = n0_barra(v, padre);
    if (e->rapido && !e->letras) {
        static const char *const SIGNOS[4] = {"Punto", "Coma", "?", "Letras"};
        for (int i = 0; i < 4; i++) n0_accion(v, b, (n0_accion_t)DE_GRUPO[i], e->signos ? SIGNOS[i] : n0_pal_grupos[i]);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Borrar");
        n0_accion(v, b, N0_ACT_DERECHA, "Palabra");
        n0_accion(v, b, N0_ACT_ELEGIR_LARGO, e->signos ? "Volver" : "Signos");
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, hecho);
        return;
    }
    // Las dos laterales no se pintan —la barra son las cuatro de abajo—, pero se declaran: son
    // acciones que la pantalla acepta.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Escribir");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Mayúscula");
    n0_accion(v, b, N0_ACT_ATRAS, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, e->letras ? "Volver" : hecho);
}

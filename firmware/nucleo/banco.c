#include "banco.h"

#include <string.h>

// --- Un recorredor de JSON que sólo sabe la forma que le hace falta ----------
//
// Toda la lectura pasa por aquí: una posición dentro del buffer y el final. No
// hay estado escondido, así que dos lecturas de lo mismo dan lo mismo, que es
// lo que permite que n0_banco_pregunta vuelva a empezar desde el principio sin
// que nada se acuerde de la llamada anterior.
typedef struct {
    const char *p;
    const char *fin;
} lec_t;

static bool hay(const lec_t *l) { return l->p < l->fin; }

static void blancos(lec_t *l) {
    while (hay(l) && (*l->p == ' ' || *l->p == '\t' || *l->p == '\n' || *l->p == '\r')) l->p++;
}

static bool come(lec_t *l, char c) {
    blancos(l);
    if (!hay(l) || *l->p != c) return false;
    l->p++;
    return true;
}

static bool mira(lec_t *l, char c) {
    blancos(l);
    return hay(l) && *l->p == c;
}

// --- Cadenas, con sus escapes -----------------------------------------------
//
// LOS ESCAPES SE DECODIFICAN, no se copian tal cual. Un enunciado con una
// comilla dentro llega como «\"» y pintarlo literal pondría una barra invertida
// en la pantalla; uno con un acento escrito como «\u00f3» llegaría como seis
// caracteres de basura. El validador del servidor acepta UTF-8 tal cual, así
// que esto no pasa con lo que escribe una persona a mano, pero sí con lo que
// genera cualquier herramienta que escape de más, y entonces el fallo aparece
// en la pantalla del aparato y no en el formulario.
//
// `out` puede ser NULL para saltarse la cadena sin copiarla, que es lo que hace
// falta al recorrer preguntas buscando la número i.
static bool cadena(lec_t *l, char *out, size_t cap, bool *recortado) {
    if (!come(l, '"')) return false;
    size_t w = 0;
    bool lleno = false;
    for (;;) {
        if (!hay(l)) return false;  // cadena sin cerrar: el JSON está roto
        unsigned char c = (unsigned char)*l->p++;
        if (c == '"') break;
        char buf[4];
        size_t nb = 0;
        if (c == '\\') {
            if (!hay(l)) return false;
            char e = *l->p++;
            switch (e) {
                case '"': buf[nb++] = '"'; break;
                case '\\': buf[nb++] = '\\'; break;
                case '/': buf[nb++] = '/'; break;
                case 'b': buf[nb++] = '\b'; break;
                case 'f': buf[nb++] = '\f'; break;
                case 'n': buf[nb++] = '\n'; break;
                case 'r': buf[nb++] = '\r'; break;
                case 't': buf[nb++] = '\t'; break;
                case 'u': {
                    // Sólo el plano básico. Un par suplente (emoji) se rechaza
                    // entero en vez de medio leerse: medio par suplente es un
                    // byte inválido en UTF-8, y un texto inválido en la
                    // pantalla es peor que una pregunta que no sale.
                    if (l->fin - l->p < 4) return false;
                    unsigned v = 0;
                    for (int k = 0; k < 4; k++) {
                        char h = *l->p++;
                        unsigned d;
                        if (h >= '0' && h <= '9') d = (unsigned)(h - '0');
                        else if (h >= 'a' && h <= 'f') d = (unsigned)(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') d = (unsigned)(h - 'A' + 10);
                        else return false;
                        v = (v << 4) | d;
                    }
                    if (v >= 0xD800 && v <= 0xDFFF) return false;
                    if (v < 0x80) {
                        buf[nb++] = (char)v;
                    } else if (v < 0x800) {
                        buf[nb++] = (char)(0xC0 | (v >> 6));
                        buf[nb++] = (char)(0x80 | (v & 0x3F));
                    } else {
                        buf[nb++] = (char)(0xE0 | (v >> 12));
                        buf[nb++] = (char)(0x80 | ((v >> 6) & 0x3F));
                        buf[nb++] = (char)(0x80 | (v & 0x3F));
                    }
                    break;
                }
                default: return false;  // un escape que no existe es JSON roto
            }
        } else if (c < 0x20) {
            return false;  // un control sin escapar no es JSON válido
        } else {
            buf[nb++] = (char)c;
        }
        if (!out || lleno) continue;
        // Se corta en el límite de un carácter, no en el de un byte: partir un
        // carácter UTF-8 por la mitad deja un byte suelto que el renderizador
        // pinta como un rombo o se come, según el día.
        //
        // Y una vez lleno ya no entra nada más, aunque lo que venga detrás sea
        // más corto y cupiese: el texto se corta por donde se acaba, no se
        // queda con un agujero en medio y el final pegado.
        if (w + nb >= cap) {
            lleno = true;
            if (recortado) *recortado = true;
            continue;
        }
        memcpy(out + w, buf, nb);
        w += nb;
    }
    if (out) out[w] = 0;
    return true;
}

// --- Números ----------------------------------------------------------------
//
// Enteros sin signo y nada más. Ni decimales, ni exponentes, ni negativos: el
// esquema no los tiene, y aceptarlos aquí sería prometer algo que el resto del
// aparato no sabe usar.
static bool entero(lec_t *l, uint64_t *out) {
    blancos(l);
    const char *i = l->p;
    uint64_t v = 0;
    while (hay(l) && *l->p >= '0' && *l->p <= '9') {
        unsigned d = (unsigned)(*l->p - '0');
        if (v > (UINT64_MAX - d) / 10) return false;  // se desborda: no es un número nuestro
        v = v * 10 + d;
        l->p++;
    }
    if (l->p == i) return false;
    if (out) *out = v;
    return true;
}

static bool palabra(lec_t *l, const char *w) {
    blancos(l);
    size_t n = strlen(w);
    if ((size_t)(l->fin - l->p) < n || memcmp(l->p, w, n) != 0) return false;
    l->p += n;
    return true;
}

// Saltarse un valor cualquiera sin interpretarlo, para pasar de largo las
// claves que no interesan. Los objetos y las listas se saltan contando
// llaves, pero SIN mirar dentro de las cadenas: una llave dentro de un
// enunciado —«¿qué hace {esto}?»— descuadraría la cuenta, y el JSON parecería
// roto por culpa del texto de una pregunta.
static bool salta_valor(lec_t *l) {
    blancos(l);
    if (!hay(l)) return false;
    char c = *l->p;
    if (c == '"') return cadena(l, NULL, 0, NULL);
    if (c == 't') return palabra(l, "true");
    if (c == 'f') return palabra(l, "false");
    if (c == 'n') return palabra(l, "null");
    if (c == '{' || c == '[') {
        int hondo = 0;
        for (;;) {
            blancos(l);
            if (!hay(l)) return false;
            char d = *l->p;
            if (d == '"') {
                if (!cadena(l, NULL, 0, NULL)) return false;
                continue;
            }
            l->p++;
            if (d == '{' || d == '[') hondo++;
            else if (d == '}' || d == ']') {
                hondo--;
                if (hondo == 0) return true;
                if (hondo < 0) return false;
            }
        }
    }
    return entero(l, NULL);
}

// Entrar en el objeto de primer nivel y colocarse al principio de la lista de
// preguntas. Devuelve false si el JSON no tiene la forma de un banco.
static bool hasta_preguntas(lec_t *l) {
    if (!come(l, '{')) return false;
    if (mira(l, '}')) return false;  // un banco vacío no tiene preguntas
    for (;;) {
        char clave[32];
        if (!cadena(l, clave, sizeof(clave), NULL)) return false;
        if (!come(l, ':')) return false;
        if (strcmp(clave, "preguntas") == 0) return come(l, '[');
        if (!salta_valor(l)) return false;
        if (!come(l, ',')) return false;
    }
}

// La primera opción, cuando no era la única: a su sitio, y por un carácter entero.
static void recortar(n0_banco_pregunta_t *out) {
    char *o = out->opciones[0];
    if (!memchr(o, 0, N0_BANCO_MAX_OPCION)) {
        int k = N0_BANCO_MAX_OPCION - 1;
        while (k > 0 && ((unsigned char)o[k] & 0xC0) == 0x80) k--;
        o[k] = 0;
        out->recortado = true;
    }
}

// Una pregunta. `out` NULL la recorre sin copiarla.
static bool una_pregunta(lec_t *l, n0_banco_pregunta_t *out) {
    if (!come(l, '{')) return false;
    if (out) {
        memset(out, 0, sizeof(*out));
        out->correcta = -1;
    }
    bool hay_correcta = false;
    uint64_t correcta = 0;
    for (;;) {
        char clave[24];
        if (!cadena(l, clave, sizeof(clave), NULL)) return false;
        if (!come(l, ':')) return false;
        if (strcmp(clave, "enunciado") == 0) {
            if (!cadena(l, out ? out->enunciado : NULL,
                        out ? sizeof(out->enunciado) : 0,
                        out ? &out->recortado : NULL))
                return false;
        } else if (strcmp(clave, "question_id") == 0) {
            uint64_t v = 0;
            if (!entero(l, &v)) return false;
            if (out) out->question_id = v;
        } else if (strcmp(clave, "correcta") == 0) {
            blancos(l);
            if (mira(l, 'n')) {
                if (!palabra(l, "null")) return false;
            } else {
                if (!entero(l, &correcta)) return false;
                hay_correcta = true;
            }
        } else if (strcmp(clave, "opciones") == 0) {
            if (!come(l, '[')) return false;
            int k = 0;
            if (!mira(l, ']')) {
                for (;;) {
                    bool cabe = out && k < N0_BANCO_MAX_OPCIONES;
                    // Si es la única —el reverso de una tarjeta— se queda con el sitio de
                    // todas. Que lo era se sabe al ver que no viene otra.
                    const size_t sitio = k == 0 ? N0_BANCO_MAX_REVERSO : N0_BANCO_MAX_OPCION;
                    if (!cadena(l, cabe ? (char *)out->opciones + k * N0_BANCO_MAX_OPCION : NULL, cabe ? sitio : 0,
                                cabe ? &out->recortado : NULL))
                        return false;
                    k++;
                    if (!come(l, ',')) break;
                    if (out && k == 1) recortar(out);
                }
            }
            if (!come(l, ']')) return false;
            if (out) {
                // Un banco con más opciones de las que el aparato enseña se
                // marca como recortado en vez de enseñar las primeras como si
                // fueran todas: responder a una pregunta a la que le falta la
                // respuesta buena es peor que no responderla.
                if (k > N0_BANCO_MAX_OPCIONES) {
                    out->recortado = true;
                    k = N0_BANCO_MAX_OPCIONES;
                }
                out->n_opciones = (uint8_t)k;
            }
        } else if (!salta_valor(l)) {
            return false;
        }
        if (!come(l, ',')) break;
    }
    if (!come(l, '}')) return false;
    if (out && hay_correcta) {
        // Fuera de rango = no hay correcta. Es la misma respuesta que para un
        // banco que no la trae, y es deliberado: apuntar a una opción que no
        // existe no se puede corregir, así que no se finge que sí.
        out->correcta = (correcta < out->n_opciones) ? (int8_t)correcta : (int8_t)-1;
        if (correcta >= out->n_opciones) out->recortado = true;
    }
    return true;
}

int n0_banco_recorrer(const char *json, size_t n,
                      void (*ver)(void *ctx, int i, const n0_banco_pregunta_t *p), void *ctx) {
    static n0_banco_pregunta_t p;  // más de 1 KB: en la pila del aparato no
    if (!json || n == 0) return 0;
    lec_t l = {json, json + n};
    if (!hasta_preguntas(&l)) return 0;
    if (mira(&l, ']')) return 0;
    int k = 0;
    for (;;) {
        if (!una_pregunta(&l, ver ? &p : NULL)) return k;  // lo leído hasta aquí vale
        if (ver) ver(ctx, k, &p);
        k++;
        if (!come(&l, ',')) break;
    }
    return k;
}

int n0_banco_cuantas(const char *json, size_t n) { return n0_banco_recorrer(json, n, NULL, NULL); }

bool n0_banco_pregunta(const char *json, size_t n, int i, n0_banco_pregunta_t *out) {
    if (!json || n == 0 || i < 0 || !out) return false;
    lec_t l = {json, json + n};
    if (!hasta_preguntas(&l)) return false;
    if (mira(&l, ']')) return false;
    for (int k = 0;; k++) {
        if (k == i) return una_pregunta(&l, out);
        if (!una_pregunta(&l, NULL)) return false;
        if (!come(&l, ',')) return false;
    }
}

bool n0_banco_nombre(const char *json, size_t n, char *out, size_t cap) {
    if (!json || n == 0 || !out || cap == 0) return false;
    lec_t l = {json, json + n};
    if (!come(&l, '{')) return false;
    for (;;) {
        char clave[32];
        if (!cadena(&l, clave, sizeof(clave), NULL)) return false;
        if (!come(&l, ':')) return false;
        if (strcmp(clave, "nombre") == 0) return cadena(&l, out, cap, NULL);
        if (!salta_valor(&l)) return false;
        if (!come(&l, ',')) return false;
    }
}

uint32_t n0_banco_id(const char *json, size_t n) {
    if (!json || n == 0) return 0;
    lec_t l = {json, json + n};
    if (!come(&l, '{')) return 0;
    for (;;) {
        char clave[32];
        uint64_t v = 0;
        if (!cadena(&l, clave, sizeof(clave), NULL) || !come(&l, ':')) return 0;
        if (strcmp(clave, "bank_id") == 0) return entero(&l, &v) ? (uint32_t)v : 0;
        if (!salta_valor(&l) || !come(&l, ',')) return 0;
    }
}

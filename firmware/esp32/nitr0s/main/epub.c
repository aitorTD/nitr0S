// epub — ver epub.h para qué hace esto y por qué convierte en vez de leer.
#include "epub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>  // strcasecmp: en ESP-IDF lo arrastra string.h, pero eso es suerte

#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "miniz.h"

#include "../../../nucleo/lectura.h"  // las marcas de título y de capítulo

static const char *ETQ = "epub";

// El diccionario de deflate son 32 KB y no es negociable: es el tamaño de la
// ventana del formato. El descompresor son otros ~11 KB. Los dos se reservan
// al empezar y se sueltan al acabar, porque 43 KB es casi todo lo que le queda
// libre a este aparato con el lienzo puesto.
//
// tinfl_decompress vive en la ROM del ESP32-S3, así que todo esto no cuesta ni
// un byte de flash.
#define ENTRADA 2048

// --- ZIP ---------------------------------------------------------------------
//
// Solo lo que hace falta para un EPUB: el directorio central al final del
// fichero, y de cada entrada su nombre, su método y dónde empiezan sus datos.
// Ni cifrado, ni ZIP64, ni varios volúmenes. Un EPUB que use algo de eso no es
// un EPUB que vaya a aparecer en esta tarjeta.

typedef struct {
    FILE *f;
    long cd_off;   // dónde empieza el directorio central
    uint32_t cd_n; // cuántas entradas tiene
} zip_t;

typedef struct {
    uint32_t metodo;    // 0 = guardado tal cual, 8 = deflate
    uint32_t tam_comp;
    uint32_t tam_orig;
    long datos;         // offset del primer byte de datos
} entrada_t;

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

// El EOCD está al final, pero puede llevar un comentario detrás de hasta 64 KB.
// Se busca hacia atrás en una ventana razonable: un EPUB no lleva comentario.
static bool zip_abrir(zip_t *z, const char *ruta) {
    z->f = fopen(ruta, "rb");
    if (!z->f) {
        ESP_LOGW(ETQ, "no puedo abrir %s", ruta);
        return false;
    }
    if (fseek(z->f, 0, SEEK_END) != 0) goto mal;
    long fin = ftell(z->f);
    long ventana = fin < 4096 ? fin : 4096;
    if (ventana < 22) goto mal;

    uint8_t *buf = malloc((size_t)ventana);
    if (!buf) goto mal;
    if (fseek(z->f, fin - ventana, SEEK_SET) != 0 ||
        fread(buf, 1, (size_t)ventana, z->f) != (size_t)ventana) {
        free(buf);
        goto mal;
    }
    bool hay = false;
    for (long i = ventana - 22; i >= 0; i--) {
        if (le32(buf + i) == 0x06054b50u) {
            z->cd_n = le16(buf + i + 10);
            z->cd_off = (long)le32(buf + i + 16);
            hay = true;
            break;
        }
    }
    free(buf);
    if (!hay) {
        ESP_LOGW(ETQ, "%s no parece un ZIP: no encuentro el final del directorio", ruta);
        goto mal;
    }
    return true;
mal:
    fclose(z->f);
    z->f = NULL;
    return false;
}

static void zip_cerrar(zip_t *z) {
    if (z->f) fclose(z->f);
    z->f = NULL;
}

// Del encabezado local se saca dónde empiezan de verdad los datos: el
// directorio central da el offset del encabezado, no el de los bytes.
static bool datos_de(zip_t *z, long local, entrada_t *e) {
    uint8_t h[30];
    if (fseek(z->f, local, SEEK_SET) != 0 || fread(h, 1, 30, z->f) != 30) return false;
    if (le32(h) != 0x04034b50u) return false;
    e->datos = local + 30 + le16(h + 26) + le16(h + 28);
    return true;
}

// Recorre el directorio central. Si `nombre` no es NULL, busca esa entrada
// exacta. Si es NULL, se queda con la primera cuyo nombre acabe en `sufijo`.
static bool zip_buscar(zip_t *z, const char *nombre, const char *sufijo,
                       entrada_t *e, char *nombre_out, size_t cap_nombre) {
    if (fseek(z->f, z->cd_off, SEEK_SET) != 0) return false;
    char nom[256];
    for (uint32_t i = 0; i < z->cd_n; i++) {
        uint8_t h[46];
        if (fread(h, 1, 46, z->f) != 46) return false;
        if (le32(h) != 0x02014b50u) return false;
        uint16_t n_nom = le16(h + 28), n_extra = le16(h + 30), n_com = le16(h + 32);
        uint32_t metodo = le16(h + 10);
        uint32_t tam_c = le32(h + 20), tam_o = le32(h + 24);
        long local = (long)le32(h + 42);

        size_t leer = n_nom < sizeof(nom) - 1 ? n_nom : sizeof(nom) - 1;
        if (fread(nom, 1, leer, z->f) != leer) return false;
        nom[leer] = 0;
        if (n_nom > leer && fseek(z->f, n_nom - leer, SEEK_CUR) != 0) return false;
        if (fseek(z->f, n_extra + n_com, SEEK_CUR) != 0) return false;

        bool vale = false;
        if (nombre) {
            vale = strcmp(nom, nombre) == 0;
        } else if (sufijo) {
            size_t ln = strlen(nom), ls = strlen(sufijo);
            vale = ln >= ls && strcmp(nom + ln - ls, sufijo) == 0;
        }
        if (!vale) continue;

        e->metodo = metodo;
        e->tam_comp = tam_c;
        e->tam_orig = tam_o;
        if (nombre_out && cap_nombre) {
            strncpy(nombre_out, nom, cap_nombre - 1);
            nombre_out[cap_nombre - 1] = 0;
        }
        return datos_de(z, local, e);
    }
    return false;
}

// --- Sacar una entrada, descomprimiendo si hace falta -------------------------
//
// Va por trozos y llama a `salida` con cada uno. Nunca tiene el fichero entero
// en memoria: un capítulo descomprimido puede ser medio megabyte.

typedef void (*volcar_t)(void *ctx, const uint8_t *p, size_t n);

static bool zip_sacar(zip_t *z, const entrada_t *e, tinfl_decompressor *inf,
                      uint8_t *dict, volcar_t salida, void *ctx) {
    if (fseek(z->f, e->datos, SEEK_SET) != 0) return false;

    // EL BUFFER DE LECTURA NO VA EN LA PILA. Va pegado al diccionario, en los
    // ENTRADA bytes que se piden de más: ver el comentario de los 43 KB.
    //
    // Estaba en la pila y ahí reventó, con el aparato delante y el mensaje más
    // claro que hay: «***ERROR*** A stack overflow in task main has been
    // detected». La tarea main tiene 8 KB y esto se llevaba 2 —4 si el
    // compilador no solapa las dos ramas—, encima de una función que ya gasta
    // un par de KB en nombres de fichero y etiquetas, y debajo de FatFs. Dos
    // kilobytes en la pila de la tarea que lo hace TODO es un préstamo que
    // tarde o temprano se reclama.
    uint8_t *buf = dict + TINFL_LZ_DICT_SIZE;

    if (e->metodo == 0) {  // guardado tal cual
        uint32_t queda = e->tam_comp;
        while (queda) {
            size_t n = queda < ENTRADA ? queda : ENTRADA;
            if (fread(buf, 1, n, z->f) != n) return false;
            salida(ctx, buf, n);
            queda -= (uint32_t)n;
        }
        return true;
    }
    if (e->metodo != 8) {
        ESP_LOGW(ETQ, "método de compresión %u: no sé abrir eso", (unsigned)e->metodo);
        return false;
    }

    tinfl_init(inf);
    uint8_t *entrada = buf;
    size_t dict_ofs = 0;
    uint32_t queda = e->tam_comp;
    tinfl_status st = TINFL_STATUS_NEEDS_MORE_INPUT;
    for (;;) {
        size_t n = queda < ENTRADA ? queda : ENTRADA;
        if (n && fread(entrada, 1, n, z->f) != n) return false;
        queda -= (uint32_t)n;
        const uint8_t *p = entrada;
        size_t restan = n;
        for (;;) {
            size_t in_n = restan;
            size_t out_n = TINFL_LZ_DICT_SIZE - dict_ofs;
            st = tinfl_decompress(inf, p, &in_n, dict, dict + dict_ofs, &out_n,
                                  queda ? TINFL_FLAG_HAS_MORE_INPUT : 0);
            p += in_n;
            restan -= in_n;
            if (out_n) salida(ctx, dict + dict_ofs, out_n);
            dict_ofs = (dict_ofs + out_n) & (TINFL_LZ_DICT_SIZE - 1);
            if (st == TINFL_STATUS_DONE) return true;
            if (st < 0) {
                ESP_LOGW(ETQ, "deflate roto (%d)", (int)st);
                return false;
            }
            if (st == TINFL_STATUS_NEEDS_MORE_INPUT && restan == 0) break;
            if (restan == 0 && out_n == 0) break;
        }
        if (n == 0) return st == TINFL_STATUS_DONE;
    }
}

// --- De XHTML a texto --------------------------------------------------------
//
// Un conversor de HTML de verdad no cabe aquí ni hace falta: lo que se quiere
// es el texto que se lee, con los párrafos separados. Así que es una máquina
// de estados que va byte a byte, y va byte a byte a propósito: los trozos que
// llegan de deflate cortan por donde les da la gana, y una etiqueta o una
// entidad pueden quedar partidas entre dos. Con el estado guardado aquí, eso
// deja de ser un caso especial.

typedef struct {
    FILE *out;
    bool en_tag;
    // Dentro de <head>, <script> o <style>: no es texto para leer. Es una
    // CUENTA y no un sí/no porque anidan —un <style> dentro del <head> es lo
    // normal— y con un booleano el </style> devolvería el texto del head.
    int mudo;
    char tag[24];
    int n_tag;
    bool en_ent;
    char ent[16];
    int n_ent;
    char ultimo;       // el carácter anterior de la etiqueta, para ver el «/>»
    unsigned cp;       // carácter de varios bytes a medio leer
    int faltan;        // y cuántos le quedan
    bool blanco;       // hay un espacio pendiente de escribir
    bool salto;        // empieza párrafo
    bool capitulo;     // empieza capítulo
    bool titulo;       // lo que viene es un título
    bool en_titulo;    // y seguimos dentro de él
    bool raya;         // había un <hr>: cambio de escena
    bool algo;         // ya se ha escrito algo (para no abrir con huecos)
    size_t escritos;
} texto_t;

static void poner(texto_t *t, char c) {
    fputc(c, t->out);
    t->escritos++;
}

// Los huecos se guardan y se escriben solo cuando viene texto detrás. Así no
// queda ni una línea en blanco de más al final de un capítulo, ni sangrías
// raras al principio, que es lo que pasa cuando se escribe el hueco en cuanto
// se ve.
static void soltar_huecos(texto_t *t) {
    if (!t->algo) {  // al principio del fichero no se abre con huecos
        t->salto = t->blanco = t->raya = false;
    }
    if (t->capitulo) t->raya = false;
    if (t->raya) {
        for (const char *r = "\n* * *"; *r; r++) poner(t, *r);
        t->raya = false;
        t->salto = true;
    }
    // Un párrafo es UN salto de línea. La línea en blanco entre párrafos se
    // quitó: en esta pantalla era un renglón de cada cinco.
    if (t->salto || (t->algo && t->capitulo)) {
        poner(t, '\n');
        t->salto = t->blanco = false;
    }
    if (t->capitulo) poner(t, N0_LEC_CAPITULO);
    if (t->titulo) poner(t, N0_LEC_TITULO);
    t->capitulo = t->titulo = false;
    if (t->blanco) {
        poner(t, ' ');
        t->blanco = false;
    }
}

static void letra(texto_t *t, char c) {
    soltar_huecos(t);
    poner(t, c);
    t->algo = true;
}

static void utf8(texto_t *t, unsigned cp) {
    // LO QUE NO SE VE, FUERA. Los guiones opcionales y los espacios de ancho cero
    // los meten los programas de maquetar para su propio partido de palabras, y
    // aquí partían una palabra en dos o salían como interrogantes.
    if (cp == 0xAD || (cp >= 0x200B && cp <= 0x200F) || cp == 0x2060 || cp == 0xFEFF) return;
    // Los espacios especiales, espacios a secas.
    if (cp == ' ' || cp == 0xA0 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x202F || cp == 0x3000) {
        if (!t->salto) t->blanco = true;
        return;
    }
    // Ni un carácter de control: dos de ellos son marcas nuestras.
    if (cp < 0x20) return;
    soltar_huecos(t);
    if (cp < 0x80) {
        poner(t, (char)cp);
    } else if (cp < 0x800) {
        poner(t, (char)(0xC0 | (cp >> 6)));
        poner(t, (char)(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        poner(t, (char)(0xE0 | (cp >> 12)));
        poner(t, (char)(0x80 | ((cp >> 6) & 0x3F)));
        poner(t, (char)(0x80 | (cp & 0x3F)));
    } else {
        poner(t, (char)(0xF0 | (cp >> 18)));
        poner(t, (char)(0x80 | ((cp >> 12) & 0x3F)));
        poner(t, (char)(0x80 | ((cp >> 6) & 0x3F)));
        poner(t, (char)(0x80 | (cp & 0x3F)));
    }
    t->algo = true;
}

// Las entidades con nombre que de verdad salen en un libro en castellano. El
// resto se deja tal cual, que es mejor que comerse el texto.
static const struct { const char *n; unsigned cp; } ENTIDADES[] = {
    {"amp", 38}, {"lt", 60}, {"gt", 62}, {"quot", 34}, {"apos", 39},
    {"nbsp", 0xA0}, {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026},
    {"laquo", 0x00AB}, {"raquo", 0x00BB}, {"ldquo", 0x201C}, {"rdquo", 0x201D},
    {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"aacute", 0x00E1}, {"eacute", 0x00E9},
    {"iacute", 0x00ED}, {"oacute", 0x00F3}, {"uacute", 0x00FA}, {"ntilde", 0x00F1},
    {"Aacute", 0x00C1}, {"Eacute", 0x00C9}, {"Iacute", 0x00CD}, {"Oacute", 0x00D3},
    {"Uacute", 0x00DA}, {"Ntilde", 0x00D1}, {"uuml", 0x00FC}, {"Uuml", 0x00DC},
    {"shy", 0xAD}, {"ensp", 0x2002}, {"emsp", 0x2003}, {"thinsp", 0x2009},
    {"bull", 0x2022}, {"middot", 0xB7}, {"ordm", 0xBA}, {"ordf", 0xAA}, {"ccedil", 0xE7},
    {"agrave", 0xE0}, {"egrave", 0xE8}, {"ograve", 0xF2}, {"iuml", 0xEF}, {"times", 0xD7},
    {"iquest", 0x00BF}, {"iexcl", 0x00A1}, {"deg", 0x00B0}, {"euro", 0x20AC},
};

static void cerrar_entidad(texto_t *t) {
    t->ent[t->n_ent] = 0;
    const char *s = t->ent;
    if (s[0] == '#') {
        unsigned cp = 0;
        if (s[1] == 'x' || s[1] == 'X') cp = (unsigned)strtoul(s + 2, NULL, 16);
        else cp = (unsigned)strtoul(s + 1, NULL, 10);
        if (cp) { utf8(t, cp); t->en_ent = false; t->n_ent = 0; return; }
    }
    for (size_t i = 0; i < sizeof(ENTIDADES) / sizeof(ENTIDADES[0]); i++) {
        if (strcmp(s, ENTIDADES[i].n) == 0) {
            utf8(t, ENTIDADES[i].cp);
            t->en_ent = false;
            t->n_ent = 0;
            return;
        }
    }
    // No la conozco: se devuelve tal cual, con su & y su ;.
    letra(t, '&');
    for (int i = 0; i < t->n_ent; i++) poner(t, t->ent[i]);
    poner(t, ';');
    t->en_ent = false;
    t->n_ent = 0;
}

// Las etiquetas que empiezan párrafo.
static bool corta(const char *tag) {
    static const char *const SON[] = {"p", "div", "h1", "h2", "h3", "h4", "h5", "h6",
                                      "blockquote", "section", "article", "br", "li", "tr", "td",
                                      "dd", "dt", "figure", "figcaption", "aside", NULL};
    for (int i = 0; SON[i]; i++) if (strcmp(tag, SON[i]) == 0) return true;
    return false;
}

static void al_cerrar_tag(texto_t *t) {
    bool cierre = t->tag[0] == '/';
    const char *nom = cierre ? t->tag + 1 : t->tag;
    if (strcmp(nom, "script") == 0 || strcmp(nom, "style") == 0 || strcmp(nom, "head") == 0) {
        // El <head> entra aquí por el <title>: es el título del CAPÍTULO y
        // aparecería suelto encima de cada uno, como una línea que el libro no
        // tiene. Y <script src="x"/> se cierra solo: contarlo como abierto
        // dejaba mudo el resto del capítulo.
        if (cierre) { if (t->mudo > 0) t->mudo--; }
        else if (t->ultimo != '/') t->mudo++;
        return;
    }
    if (strcmp(nom, "hr") == 0) {
        t->raya = true;
        return;
    }
    // SOLO LAS QUE SEPARAN TOCAN EL ESPACIO. Antes lo borraba cualquiera, y
    // «dijo <i>nunca</i> más» salía «dijonuncamás».
    if (!corta(nom)) return;
    if (t->en_titulo && strcmp(nom, "br") == 0) {  // un título en dos renglones es uno
        t->blanco = true;
        return;
    }
    t->salto = true;
    t->blanco = false;
    if (nom[0] == 'h' && nom[1] >= '1' && nom[1] <= '6') {
        t->titulo = !cierre;
        t->en_titulo = !cierre;
    }
}

static void a_texto(void *ctx, const uint8_t *p, size_t n) {
    texto_t *t = ctx;
    for (size_t i = 0; i < n; i++) {
        char c = (char)p[i];
        if (t->en_tag) {
            if (c == '>') {
                t->tag[t->n_tag] = 0;
                al_cerrar_tag(t);
                t->en_tag = false;
                t->n_tag = 0;
            } else if (t->n_tag < (int)sizeof(t->tag) - 1) {
                // Solo el nombre: en cuanto hay un espacio, lo que sigue son
                // atributos y no interesan.
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    memset(t->tag + t->n_tag, 0, sizeof(t->tag) - (size_t)t->n_tag);
                    t->n_tag = (int)sizeof(t->tag) - 1;  // deja de acumular
                } else if (c != '/' || t->n_tag == 0) {
                    t->tag[t->n_tag++] = c;
                }
            }
            t->ultimo = c;
            continue;
        }
        if (c == '<') {
            t->en_tag = true;
            t->n_tag = 0;
            t->faltan = 0;
            if (t->en_ent) { t->en_ent = false; t->n_ent = 0; }
            continue;
        }
        if (t->mudo > 0) continue;
        if (t->en_ent) {
            if (c == ';') { cerrar_entidad(t); }
            else if (t->n_ent < (int)sizeof(t->ent) - 1 &&
                     ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                      (c >= '0' && c <= '9') || c == '#')) {
                t->ent[t->n_ent++] = c;
            } else {  // entidad mal cerrada: se escupe lo acumulado
                letra(t, '&');
                for (int k = 0; k < t->n_ent; k++) poner(t, t->ent[k]);
                t->en_ent = false;
                t->n_ent = 0;
                i--;  // y se vuelve a mirar este carácter sin estado
            }
            continue;
        }
        if (c == '&') { t->en_ent = true; t->n_ent = 0; continue; }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!t->salto) t->blanco = true;
            continue;
        }
        // Los caracteres de varios bytes se juntan antes de escribirse, para
        // poder tirar los que no se ven.
        unsigned u = p[i];
        if (u < 0x80) {
            t->faltan = 0;
            utf8(t, u);
        } else if (u >= 0xC0) {
            t->faltan = u >= 0xF0 ? 3 : u >= 0xE0 ? 2 : 1;
            t->cp = u & (0x3Fu >> t->faltan);
        } else if (t->faltan > 0) {
            t->cp = (t->cp << 6) | (u & 0x3F);
            if (--t->faltan == 0) utf8(t, t->cp);
        }
    }
}

// --- El OPF: qué capítulos hay y en qué orden --------------------------------
//
// El orden de los capítulos NO es el orden alfabético de los ficheros, aunque
// casi siempre lo parezca. Lo dice el <spine> del OPF, y fiarse del alfabeto
// es exactamente el tipo de atajo que funciona en veinte libros y baraja los
// capítulos del vigesimoprimero sin avisar.
//
// Se recorre con una máquina de estados sobre el fichero, no cargándolo en
// memoria: un OPF de un libro gordo son cientos de kilobytes y aquí no hay.

typedef void (*al_tag_t)(void *ctx, const char *tag, const char *antes);

static void recorrer_tags(FILE *f, al_tag_t cb, void *ctx) {
    char tag[512], antes[256];
    int n_tag = 0, n_antes = 0;
    bool en_tag = false;
    int c;
    rewind(f);
    while ((c = fgetc(f)) != EOF) {
        if (en_tag) {
            if (c == '>') {
                tag[n_tag] = 0;
                antes[n_antes] = 0;
                cb(ctx, tag, antes);
                n_tag = 0;
                n_antes = 0;
                en_tag = false;
            } else if (n_tag < (int)sizeof(tag) - 1) {
                tag[n_tag++] = (char)c;
            }
        } else if (c == '<') {
            en_tag = true;
            n_tag = 0;
        } else if (n_antes < (int)sizeof(antes) - 1) {
            antes[n_antes++] = (char)c;
        }
    }
}

// nombre="valor" o nombre='valor' dentro del texto de una etiqueta.
static bool atributo(const char *tag, const char *nombre, char *out, size_t cap) {
    size_t ln = strlen(nombre);
    for (const char *p = tag; *p; p++) {
        if (strncmp(p, nombre, ln) != 0) continue;
        // Que sea el atributo entero y no el final de otro: delante, espacio.
        if (p == tag || !strchr(" \t\r\n", p[-1])) continue;
        const char *q = p + ln;
        while (*q && strchr(" \t\r\n", *q)) q++;
        if (*q != '=') continue;
        q++;
        while (*q && strchr(" \t\r\n", *q)) q++;
        char comilla = *q;
        if (comilla != '"' && comilla != '\'') continue;
        q++;
        size_t i = 0;
        while (*q && *q != comilla && i < cap - 1) out[i++] = *q++;
        out[i] = 0;
        return i > 0;
    }
    return false;
}

// Junta la carpeta del OPF con un href relativo, y deshace el %20 que meten
// algunos programas al exportar.
static void resolver(const char *base, const char *href, char *out, size_t cap) {
    char limpio[256];
    size_t j = 0;
    for (size_t i = 0; href[i] && j < sizeof(limpio) - 1; i++) {
        if (href[i] == '%' && href[i + 1] && href[i + 2]) {
            char h[3] = {href[i + 1], href[i + 2], 0};
            limpio[j++] = (char)strtoul(h, NULL, 16);
            i += 2;
        } else if (href[i] == '#') {
            break;  // el ancla no es parte del fichero
        } else {
            limpio[j++] = href[i];
        }
    }
    limpio[j] = 0;
    if (limpio[0] == '/') {
        snprintf(out, cap, "%s", limpio + 1);
        return;
    }
    snprintf(out, cap, "%s%s", base, limpio);
}

// El texto de un campo del OPF: blancos juntados y las entidades de siempre.
static void campo(const char *de, char *a, size_t cap) {
    size_t n = 0;
    while (*de && n + 5 < cap) {
        if (strchr(" \t\r\n", *de)) {
            if (n && a[n - 1] != ' ') a[n++] = ' ';
            de++;
            continue;
        }
        if (*de == '&') {
            static const struct { const char *n; char c; } E[] = {
                {"&amp;", '&'}, {"&quot;", '"'}, {"&apos;", '\''}, {"&#39;", '\''},
                {"&lt;", '<'}, {"&gt;", '>'}};
            size_t k = 0;
            for (; k < sizeof(E) / sizeof(E[0]); k++)
                if (strncmp(de, E[k].n, strlen(E[k].n)) == 0) break;
            if (k < sizeof(E) / sizeof(E[0])) {
                a[n++] = E[k].c;
                de += strlen(E[k].n);
                continue;
            }
        }
        // El carácter entero o nada: cortar media «ñ» se vería como un fallo.
        int b = (*de & 0x80) == 0 ? 1 : (*de & 0xE0) == 0xC0 ? 2 : (*de & 0xF0) == 0xE0 ? 3 : 4;
        while (b-- && *de) a[n++] = *de++;
    }
    while (n && a[n - 1] == ' ') n--;
    a[n] = 0;
}

static bool contiene(const char *s, const char *aguja) {
    size_t n = strlen(aguja);
    for (; *s; s++) if (strncasecmp(s, aguja, n) == 0) return true;
    return false;
}

static bool es_imagen(const char *href) {
    return contiene(href, ".jpg") || contiene(href, ".jpeg") || contiene(href, ".png");
}

typedef struct {
    FILE *items;
    FILE *spine;
    bool en_spine;
    char *abierto;       // el campo cuyo texto se espera, o NULL
    char titulo[128];
    char autor[128];
    char tapa_id[128];   // <meta name="cover" content="…">
    char tapa[200];      // y el fichero, si se dice o se adivina
    int tapa_segura;     // 0 = nada, 1 = por el nombre, 2 = lo declara
} opf_t;

static void al_tag_opf(void *ctx, const char *tag, const char *antes) {
    opf_t *o = ctx;
    if (o->abierto) {
        // Solo el primero que diga algo: el segundo suele ser el subtítulo, o el
        // traductor.
        if (tag[0] == '/') campo(antes, o->abierto, 128);
        o->abierto = NULL;
    }
    if (strncmp(tag, "dc:title", 8) == 0 || strcmp(tag, "title") == 0) {
        if (!o->titulo[0]) o->abierto = o->titulo;
        return;
    }
    if (strncmp(tag, "dc:creator", 10) == 0) {
        if (!o->autor[0]) o->abierto = o->autor;
        return;
    }
    if (strncmp(tag, "meta", 4) == 0) {
        char nom[32];
        if (!o->tapa_id[0] && atributo(tag, "name", nom, sizeof(nom)) && strcmp(nom, "cover") == 0)
            atributo(tag, "content", o->tapa_id, sizeof(o->tapa_id));
        return;
    }
    if (strncmp(tag, "spine", 5) == 0) { o->en_spine = true; return; }
    if (strncmp(tag, "/spine", 6) == 0) { o->en_spine = false; return; }
    if (strncmp(tag, "item", 4) == 0 && tag[4] && strchr(" \t\r\n", tag[4])) {
        char id[128], href[200], prop[64];
        if (atributo(tag, "id", id, sizeof(id)) &&
            atributo(tag, "href", href, sizeof(href))) {
            fprintf(o->items, "%s\t%s\n", id, href);
            int seguro = 0;
            if (atributo(tag, "properties", prop, sizeof(prop)) && strstr(prop, "cover-image"))
                seguro = 2;
            else if (es_imagen(href) && (contiene(id, "cover") || contiene(href, "cover") ||
                                         contiene(id, "portada") || contiene(href, "portada")))
                seguro = 1;
            if (seguro > o->tapa_segura) {
                o->tapa_segura = seguro;
                snprintf(o->tapa, sizeof(o->tapa), "%s", href);
            }
        }
        return;
    }
    if (o->en_spine && strncmp(tag, "itemref", 7) == 0) {
        char idref[128];
        if (atributo(tag, "idref", idref, sizeof(idref)))
            fprintf(o->spine, "%s\n", idref);
    }
}

// La primera imagen de una página del libro.
static void al_tag_pagina(void *ctx, const char *tag, const char *antes) {
    (void)antes;
    char *img = ctx;  // 200 bytes
    if (img[0]) return;
    if (strncmp(tag, "img", 3) == 0) atributo(tag, "src", img, 200);
    else if (strncmp(tag, "image", 5) == 0 || strncmp(tag, "svg:image", 9) == 0)
        if (!atributo(tag, "xlink:href", img, 200)) atributo(tag, "href", img, 200);
}

// Busca el href de un id en el fichero de items. Es una pasada entera por un
// fichero pequeño, por cada capítulo: cuadrático sobre unos kilobytes, que en
// una tarjeta SD es nada, y a cambio no hay que guardar el manifiesto en RAM.
static bool href_de(FILE *items, const char *id, char *out, size_t cap) {
    rewind(items);
    char linea[352];
    while (fgets(linea, sizeof(linea), items)) {
        char *tab = strchr(linea, '\t');
        if (!tab) continue;
        *tab = 0;
        if (strcmp(linea, id) != 0) continue;
        char *v = tab + 1;
        size_t n = strlen(v);
        while (n && (v[n - 1] == '\n' || v[n - 1] == '\r')) v[--n] = 0;
        snprintf(out, cap, "%s", v);
        return true;
    }
    return false;
}

// --- Lo público --------------------------------------------------------------

bool epub_es(const char *nombre) {
    if (!nombre) return false;
    size_t n = strlen(nombre);
    return n > 5 && strcasecmp(nombre + n - 5, ".epub") == 0;
}

static void a_fichero(void *ctx, const uint8_t *p, size_t n) {
    fwrite(p, 1, n, (FILE *)ctx);
}

// Saca una entrada del ZIP a un fichero suelto. Para el container y el OPF,
// que hay que recorrer dos veces y por tanto no sirve verlos pasar.
static bool a_disco(zip_t *z, const char *nombre, tinfl_decompressor *inf,
                    uint8_t *dict, const char *destino) {
    entrada_t e;
    if (!zip_buscar(z, nombre, NULL, &e, NULL, 0)) return false;
    FILE *f = fopen(destino, "wb");
    if (!f) return false;
    bool ok = zip_sacar(z, &e, inf, dict, a_fichero, f);
    fclose(f);
    if (!ok) remove(destino);
    return ok;
}

// Memoria grande: la PSRAM primero, la interna si no hay. Ver el comentario
// de los 43 KB, más abajo, para por qué el orden es ese.
static void *pedir(size_t n) {
#ifdef MALLOC_CAP_SPIRAM
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (p) return p;
#endif
    return malloc(n);
}

// --- Un libro abierto ---------------------------------------------------------
//
// Lo que comparten sacar el texto y sacar la portada: el ZIP, los buffers de
// descomprimir y lo que dice el OPF.
typedef struct {
    zip_t z;
    tinfl_decompressor *inf;
    uint8_t *dict;
    char tmp_opf[256], tmp_items[256], tmp_spine[256];
    char base[256];  // la carpeta del OPF: los href son relativos a ella
    opf_t opf;
} libro_t;

static void al_tag_container(void *ctx, const char *tag, const char *antes) {
    (void)antes;
    char *ruta = ctx;  // 256 bytes
    if (!ruta[0] && strncmp(tag, "rootfile", 8) == 0) atributo(tag, "full-path", ruta, 256);
}

static void carpeta_de(const char *ruta, char *base, size_t cap) {
    const char *barra = strrchr(ruta, '/');
    size_t n = barra ? (size_t)(barra - ruta + 1) : 0;
    if (n >= cap) n = cap - 1;
    memcpy(base, ruta, n);
    base[n] = 0;
}

static void cerrar(libro_t *b) {
    if (!b) return;
    if (b->opf.items) fclose(b->opf.items);
    if (b->opf.spine) fclose(b->opf.spine);
    remove(b->tmp_opf);
    remove(b->tmp_items);
    remove(b->tmp_spine);
    free(b->inf);
    free(b->dict);
    zip_cerrar(&b->z);
    free(b);
}

// `tmp` es la ruta de la que cuelgan los ficheros de trabajo.
static libro_t *abrir(const char *ruta, const char *tmp) {
    libro_t *b = pedir(sizeof(*b));
    if (!b) return NULL;
    memset(b, 0, sizeof(*b));
    snprintf(b->tmp_opf, sizeof(b->tmp_opf), "%s.opf", tmp);
    snprintf(b->tmp_items, sizeof(b->tmp_items), "%s.itm", tmp);
    snprintf(b->tmp_spine, sizeof(b->tmp_spine), "%s.spn", tmp);
    if (!zip_abrir(&b->z, ruta)) goto mal;

    // LOS 43 KB, Y DE DÓNDE SALEN. Se piden una vez y se sueltan al cerrar.
    //
    // De la PSRAM si la hay, porque son 43 KB SEGUIDOS y en la SRAM interna no
    // los hay: con el lienzo del panel puesto quedan ~70 KB libres repartidos
    // en huecos de 31. Fue exactamente así como falló la primera conversión en
    // el aparato de verdad, y lo que hizo encender los 8 MB embebidos.
    //
    // Y de la interna si no la hay, que es el caso del simulador y el de un
    // aparato cuya PSRAM no arrancara: aquí no se da por supuesta.
    b->inf = pedir(sizeof(tinfl_decompressor));
    b->dict = pedir(TINFL_LZ_DICT_SIZE + ENTRADA);
    if (!b->inf || !b->dict) {
        ESP_LOGE(ETQ, "sin memoria para descomprimir (hacen falta ~43 KB)");
        goto mal;
    }

    // 1. El container dice dónde está el OPF. Es lo único que está en un sitio
    //    fijo en un EPUB; todo lo demás se encuentra a partir de aquí.
    if (!a_disco(&b->z, "META-INF/container.xml", b->inf, b->dict, b->tmp_opf)) {
        ESP_LOGW(ETQ, "%s no tiene META-INF/container.xml: no es un EPUB", ruta);
        goto mal;
    }
    char opf_ruta[256] = {0};
    FILE *f = fopen(b->tmp_opf, "rb");
    if (!f) goto mal;
    recorrer_tags(f, al_tag_container, opf_ruta);
    fclose(f);
    if (!opf_ruta[0]) {
        ESP_LOGW(ETQ, "el container no dice dónde está el OPF");
        goto mal;
    }

    // 2. El OPF: el manifiesto y el orden de lectura.
    if (!a_disco(&b->z, opf_ruta, b->inf, b->dict, b->tmp_opf)) {
        ESP_LOGW(ETQ, "no encuentro el OPF (%s)", opf_ruta);
        goto mal;
    }
    carpeta_de(opf_ruta, b->base, sizeof(b->base));
    b->opf.items = fopen(b->tmp_items, "w+b");
    b->opf.spine = fopen(b->tmp_spine, "w+b");
    f = fopen(b->tmp_opf, "rb");
    if (!b->opf.items || !b->opf.spine || !f) {
        if (f) fclose(f);
        goto mal;
    }
    recorrer_tags(f, al_tag_opf, &b->opf);
    fclose(f);
    fflush(b->opf.items);
    fflush(b->opf.spine);
    return b;
mal:
    cerrar(b);
    return NULL;
}

// --- La ficha: título, autor y portada ------------------------------------------

typedef struct { uint8_t *p; size_t n, cap; } memoria_t;

static void a_memoria(void *ctx, const uint8_t *p, size_t n) {
    memoria_t *m = ctx;
    if (n > m->cap - m->n) n = m->cap - m->n;
    memcpy(m->p + m->n, p, n);
    m->n += n;
}

// Más de esto no es una portada, es un error o un regalo envenenado.
#define IMAGEN_TOPE (3u * 1024 * 1024)

static uint8_t *sacar_imagen(libro_t *b, const char *dentro, size_t *n) {
    entrada_t e;
    if (!zip_buscar(&b->z, dentro, NULL, &e, NULL, 0)) return NULL;
    if (e.tam_orig == 0 || e.tam_orig > IMAGEN_TOPE) return NULL;
    memoria_t m = {.p = pedir(e.tam_orig), .cap = e.tam_orig};
    if (!m.p) return NULL;
    if (!zip_sacar(&b->z, &e, b->inf, b->dict, a_memoria, &m) || m.n == 0) {
        free(m.p);
        return NULL;
    }
    *n = m.n;
    return m.p;
}

bool epub_ficha(const char *ruta, const char *tmp, epub_ficha_t *out) {
    memset(out, 0, sizeof(*out));
    libro_t *b = abrir(ruta, tmp);
    if (!b) return false;
    snprintf(out->titulo, sizeof(out->titulo), "%s", b->opf.titulo);
    snprintf(out->autor, sizeof(out->autor), "%s", b->opf.autor);

    // DÓNDE ESTÁ LA PORTADA, por orden de cuánto fiarse: lo que el libro declara
    // (EPUB 3, y luego la manera de EPUB 2), una imagen que se llame «cover» o
    // «portada», y si no, la primera imagen de la primera página.
    char dentro[256], href[200];
    for (int intento = 0; intento < 3 && !out->imagen; intento++) {
        if (intento == 0) {
            if (b->opf.tapa_segura != 2) continue;
            snprintf(href, sizeof(href), "%s", b->opf.tapa);
        } else if (intento == 1) {
            if (!b->opf.tapa_id[0] || !href_de(b->opf.items, b->opf.tapa_id, href, sizeof(href)))
                continue;
        } else {
            if (b->opf.tapa_segura != 1) continue;
            snprintf(href, sizeof(href), "%s", b->opf.tapa);
        }
        if (!es_imagen(href)) continue;
        resolver(b->base, href, dentro, sizeof(dentro));
        out->imagen = sacar_imagen(b, dentro, &out->n_imagen);
    }
    if (!out->imagen) {
        char idref[160], carpeta[256];
        rewind(b->opf.spine);
        if (fgets(idref, sizeof(idref), b->opf.spine)) {
            idref[strcspn(idref, "\r\n")] = 0;
            if (href_de(b->opf.items, idref, href, sizeof(href))) {
                resolver(b->base, href, dentro, sizeof(dentro));
                carpeta_de(dentro, carpeta, sizeof(carpeta));
                FILE *f = a_disco(&b->z, dentro, b->inf, b->dict, b->tmp_opf)
                              ? fopen(b->tmp_opf, "rb") : NULL;
                href[0] = 0;
                if (f) {
                    recorrer_tags(f, al_tag_pagina, href);
                    fclose(f);
                }
                if (href[0]) {
                    // «../imagenes/x.jpg»: se sube una carpeta por cada «../».
                    const char *h = href;
                    while (strncmp(h, "../", 3) == 0) {
                        h += 3;
                        size_t n = strlen(carpeta);
                        if (n) n--;
                        while (n && carpeta[n - 1] != '/') n--;
                        carpeta[n] = 0;
                    }
                    resolver(carpeta, h, dentro, sizeof(dentro));
                    out->imagen = sacar_imagen(b, dentro, &out->n_imagen);
                }
            }
        }
    }
    cerrar(b);
    return true;
}

// --- El texto --------------------------------------------------------------------

bool epub_a_texto(const char *ruta, const char *destino, void (*progreso)(int pct)) {
    libro_t *b = abrir(ruta, destino);
    if (!b) {
        remove(destino);
        return false;
    }
    bool ok = false;
    FILE *items = b->opf.items, *spine = b->opf.spine, *salida = NULL;

    // Cuántos capítulos hay, para poder decir por dónde va.
    int total = 0;
    {
        rewind(spine);
        char l[160];
        while (fgets(l, sizeof(l), spine)) total++;
    }
    if (total == 0) {
        ESP_LOGW(ETQ, "el OPF no tiene orden de lectura: no sé por dónde empezar");
        goto fin;
    }

    // 3. Capítulo a capítulo, en el orden que manda el spine.
    salida = fopen(destino, "wb");
    if (!salida) goto fin;
    texto_t t = {.out = salida};
    rewind(spine);
    char idref[160];
    int hechos = 0, pintado = -1;
    while (fgets(idref, sizeof(idref), spine)) {
        size_t n = strlen(idref);
        while (n && (idref[n - 1] == '\n' || idref[n - 1] == '\r')) idref[--n] = 0;
        if (!n) continue;

        char href[200], dentro[256];
        if (!href_de(items, idref, href, sizeof(href))) {
            ESP_LOGW(ETQ, "el spine nombra «%s» y el manifiesto no lo tiene", idref);
            hechos++;
            continue;
        }
        resolver(b->base, href, dentro, sizeof(dentro));

        entrada_t e;
        if (zip_buscar(&b->z, dentro, NULL, &e, NULL, 0)) {
            // Capítulo nuevo, estado limpio: una etiqueta sin cerrar en uno no
            // puede dejar mudo el siguiente. No se inventa un título: el que
            // tenga ya viene dentro del HTML.
            t = (texto_t){.out = salida, .algo = t.algo, .escritos = t.escritos, .capitulo = true};
            if (!zip_sacar(&b->z, &e, b->inf, b->dict, a_texto, &t))
                ESP_LOGW(ETQ, "capítulo ilegible: %s", dentro);
        } else {
            ESP_LOGW(ETQ, "no encuentro %s dentro del epub", dentro);
        }
        hechos++;
        int pct = hechos * 100 / total;
        if (progreso && pct != pintado) {
            pintado = pct;
            progreso(pct);
        }
    }
    ok = t.algo;
    poner(&t, '\n');
    if (!ok) ESP_LOGW(ETQ, "la conversión no sacó ni un byte de texto");
    ESP_LOGI(ETQ, "%s -> %u bytes de texto en %d capítulos", ruta,
             (unsigned)t.escritos, total);

fin:
    if (salida && fclose(salida) != 0) ok = false;  // tarjeta llena
    // Medio libro convertido es peor que ninguno: se lee como si estuviera
    // entero y se corta sin avisar a la mitad.
    if (!ok) remove(destino);
    cerrar(b);
    // CUÁNTA PILA HA SOBRADO. Esto no es curiosidad: convertir un .epub es lo
    // más hondo que hace este firmware —FatFs debajo de deflate debajo del
    // analizador— y ya desbordó la pila de main una vez. Un número en la
    // consola cada vez que se convierte un libro es la única forma de
    // enterarse de que el margen se está comiendo ANTES de que reviente.
    ESP_LOGI(ETQ, "pila libre al acabar: %u B",
             (unsigned)(uxTaskGetStackHighWaterMark(NULL)));
    return ok;
}

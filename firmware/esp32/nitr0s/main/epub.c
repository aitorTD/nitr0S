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
    bool blanco;       // hay un espacio pendiente de escribir
    int saltos;        // saltos de línea pendientes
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
        t->saltos = 0;
        t->blanco = false;
        return;
    }
    while (t->saltos > 0) {
        poner(t, '\n');
        t->saltos--;
    }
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
    {"nbsp", 32}, {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026},
    {"laquo", 0x00AB}, {"raquo", 0x00BB}, {"ldquo", 0x201C}, {"rdquo", 0x201D},
    {"lsquo", 0x2018}, {"rsquo", 0x2019}, {"aacute", 0x00E1}, {"eacute", 0x00E9},
    {"iacute", 0x00ED}, {"oacute", 0x00F3}, {"uacute", 0x00FA}, {"ntilde", 0x00F1},
    {"Aacute", 0x00C1}, {"Eacute", 0x00C9}, {"Iacute", 0x00CD}, {"Oacute", 0x00D3},
    {"Uacute", 0x00DA}, {"Ntilde", 0x00D1}, {"uuml", 0x00FC}, {"Uuml", 0x00DC},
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

// Las etiquetas que separan. Un <p> vale por una línea en blanco; un <br> por
// un salto a secas.
static int corta(const char *tag) {
    static const char *DOBLE[] = {"p", "div", "h1", "h2", "h3", "h4", "h5", "h6",
                                  "blockquote", "section", "article", "hr", NULL};
    static const char *SIMPLE[] = {"br", "li", "tr", "td", "dd", "dt", NULL};
    for (int i = 0; DOBLE[i]; i++) if (strcmp(tag, DOBLE[i]) == 0) return 2;
    for (int i = 0; SIMPLE[i]; i++) if (strcmp(tag, SIMPLE[i]) == 0) return 1;
    return 0;
}

static void a_texto(void *ctx, const uint8_t *p, size_t n) {
    texto_t *t = ctx;
    for (size_t i = 0; i < n; i++) {
        char c = (char)p[i];
        if (t->en_tag) {
            if (c == '>') {
                t->tag[t->n_tag] = 0;
                bool cierre = t->tag[0] == '/';
                const char *nom = cierre ? t->tag + 1 : t->tag;
                if (strcmp(nom, "script") == 0 || strcmp(nom, "style") == 0 ||
                    strcmp(nom, "head") == 0) {
                    // El <head> entra aquí por el <title>: es el título del
                    // CAPÍTULO y aparecería suelto encima de cada uno, como
                    // una línea que el libro no tiene.
                    if (cierre) { if (t->mudo > 0) t->mudo--; }
                    else t->mudo++;
                } else {
                    int s = corta(nom);
                    if (s > t->saltos) t->saltos = s;
                    t->blanco = false;  // un salto se come el espacio
                }
                t->en_tag = false;
                t->n_tag = 0;
            } else if (t->n_tag < (int)sizeof(t->tag) - 1) {
                // Solo el nombre: en cuanto hay un espacio, lo que sigue son
                // atributos y no interesan.
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    t->tag[t->n_tag] = 0;
                    t->n_tag = (int)sizeof(t->tag) - 1;  // deja de acumular
                } else if (c != '/' || t->n_tag == 0) {
                    t->tag[t->n_tag++] = c;
                }
            }
            continue;
        }
        if (c == '<') {
            t->en_tag = true;
            t->n_tag = 0;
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
            if (t->saltos == 0) t->blanco = true;
            continue;
        }
        letra(t, c);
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
        if (p != tag && p[-1] != ' ' && p[-1] != '\t') continue;
        const char *q = p + ln;
        while (*q == ' ') q++;
        if (*q != '=') continue;
        q++;
        while (*q == ' ') q++;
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

typedef struct {
    FILE *items;
    FILE *spine;
    bool en_spine;
    bool titulo_abierto;
    char titulo[128];
} opf_t;

static void al_tag_opf(void *ctx, const char *tag, const char *antes) {
    opf_t *o = ctx;
    if (o->titulo_abierto) {
        if (tag[0] == '/' && strstr(tag, "title")) {
            snprintf(o->titulo, sizeof(o->titulo), "%s", antes);
        }
        o->titulo_abierto = false;
    }
    if (strncmp(tag, "dc:title", 8) == 0 || strncmp(tag, "title", 5) == 0) {
        o->titulo_abierto = true;
        return;
    }
    if (strncmp(tag, "spine", 5) == 0) { o->en_spine = true; return; }
    if (strncmp(tag, "/spine", 6) == 0) { o->en_spine = false; return; }
    if (strncmp(tag, "item ", 5) == 0 || strncmp(tag, "item\t", 5) == 0) {
        char id[128], href[200];
        if (atributo(tag, "id", id, sizeof(id)) &&
            atributo(tag, "href", href, sizeof(href)))
            fprintf(o->items, "%s\t%s\n", id, href);
        return;
    }
    if (o->en_spine && strncmp(tag, "itemref", 7) == 0) {
        char idref[128];
        if (atributo(tag, "idref", idref, sizeof(idref)))
            fprintf(o->spine, "%s\n", idref);
    }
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

bool epub_a_texto(const char *ruta, const char *destino, char *titulo,
                  size_t cap_titulo, void (*progreso)(int pct)) {
    if (titulo && cap_titulo) titulo[0] = 0;

    zip_t z = {0};
    if (!zip_abrir(&z, ruta)) return false;

    // LOS 43 KB, Y DE DÓNDE SALEN. Se piden una vez y se sueltan al salir por
    // donde sea.
    //
    // De la PSRAM si la hay, porque son 43 KB SEGUIDOS y en la SRAM interna no
    // los hay: con el lienzo del panel puesto quedan ~70 KB libres repartidos
    // en huecos de 31. Fue exactamente así como falló la primera conversión en
    // el aparato de verdad, y lo que hizo encender los 8 MB embebidos.
    //
    // Y de la interna si no la hay, que es el caso del simulador y el de un
    // aparato cuya PSRAM no arrancara: aquí no se da por supuesta. Pedir con
    // MALLOC_CAP_SPIRAM cuando no hay PSRAM devuelve NULL, no basura, así que
    // la vuelta atrás es mirar el NULL y pedirlo otra vez sin exigir dónde.
    tinfl_decompressor *inf = pedir(sizeof(tinfl_decompressor));
    uint8_t *dict = pedir(TINFL_LZ_DICT_SIZE + ENTRADA);
    char *tmp_opf = malloc(256), *tmp_items = malloc(256), *tmp_spine = malloc(256);
    bool ok = false;
    FILE *items = NULL, *spine = NULL, *salida = NULL;
    if (!inf || !dict || !tmp_opf || !tmp_items || !tmp_spine) {
        ESP_LOGE(ETQ, "sin memoria para descomprimir (hacen falta ~43 KB)");
        goto fin;
    }
    snprintf(tmp_opf, 256, "%s.opf", destino);
    snprintf(tmp_items, 256, "%s.itm", destino);
    snprintf(tmp_spine, 256, "%s.spn", destino);

    // 1. El container dice dónde está el OPF. Es lo único que está en un sitio
    //    fijo en un EPUB; todo lo demás se encuentra a partir de aquí.
    if (!a_disco(&z, "META-INF/container.xml", inf, dict, tmp_opf)) {
        ESP_LOGW(ETQ, "%s no tiene META-INF/container.xml: no es un EPUB", ruta);
        goto fin;
    }
    char opf_ruta[256] = {0};
    {
        FILE *c = fopen(tmp_opf, "rb");
        if (!c) goto fin;
        char tag[512], antes[256];
        int n_tag = 0;
        bool en_tag = false;
        int ch;
        while ((ch = fgetc(c)) != EOF) {
            if (en_tag) {
                if (ch == '>') {
                    tag[n_tag] = 0;
                    if (strncmp(tag, "rootfile", 8) == 0 &&
                        atributo(tag, "full-path", opf_ruta, sizeof(opf_ruta)))
                        break;
                    n_tag = 0;
                    en_tag = false;
                } else if (n_tag < (int)sizeof(tag) - 1) {
                    tag[n_tag++] = (char)ch;
                }
            } else if (ch == '<') {
                en_tag = true;
                n_tag = 0;
            }
        }
        (void)antes;
        fclose(c);
    }
    if (!opf_ruta[0]) {
        ESP_LOGW(ETQ, "el container no dice dónde está el OPF");
        goto fin;
    }

    // 2. El OPF: el manifiesto y el orden de lectura.
    if (!a_disco(&z, opf_ruta, inf, dict, tmp_opf)) {
        ESP_LOGW(ETQ, "no encuentro el OPF (%s)", opf_ruta);
        goto fin;
    }
    char base[256];
    {
        const char *barra = strrchr(opf_ruta, '/');
        size_t n = barra ? (size_t)(barra - opf_ruta + 1) : 0;
        if (n >= sizeof(base)) n = sizeof(base) - 1;
        memcpy(base, opf_ruta, n);
        base[n] = 0;
    }

    items = fopen(tmp_items, "w+b");
    spine = fopen(tmp_spine, "w+b");
    if (!items || !spine) goto fin;
    {
        FILE *o = fopen(tmp_opf, "rb");
        if (!o) goto fin;
        opf_t est = {.items = items, .spine = spine};
        recorrer_tags(o, al_tag_opf, &est);
        fclose(o);
        fflush(items);
        fflush(spine);
        if (titulo && cap_titulo && est.titulo[0])
            snprintf(titulo, cap_titulo, "%s", est.titulo);
    }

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
        resolver(base, href, dentro, sizeof(dentro));

        entrada_t e;
        if (zip_buscar(&z, dentro, NULL, &e, NULL, 0)) {
            // Entre capítulos, una línea en blanco. No se inventa un título:
            // el que tenga el capítulo ya viene dentro del HTML.
            t.saltos = 2;
            if (!zip_sacar(&z, &e, inf, dict, a_texto, &t))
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
    poner(&t, '\n');
    ok = t.escritos > 0;
    if (!ok) ESP_LOGW(ETQ, "la conversión no sacó ni un byte de texto");
    ESP_LOGI(ETQ, "%s -> %u bytes de texto en %d capítulos", ruta,
             (unsigned)t.escritos, total);

fin:
    if (salida) fclose(salida);
    if (items) fclose(items);
    if (spine) fclose(spine);
    if (tmp_opf) remove(tmp_opf);
    if (tmp_items) remove(tmp_items);
    if (tmp_spine) remove(tmp_spine);
    // Medio libro convertido es peor que ninguno: se lee como si estuviera
    // entero y se corta sin avisar a la mitad.
    if (!ok && destino) remove(destino);
    free(inf);
    free(dict);
    free(tmp_opf);
    free(tmp_items);
    free(tmp_spine);
    zip_cerrar(&z);
    // CUÁNTA PILA HA SOBRADO. Esto no es curiosidad: convertir un .epub es lo
    // más hondo que hace este firmware —FatFs debajo de deflate debajo del
    // analizador— y ya desbordó la pila de main una vez. Un número en la
    // consola cada vez que se convierte un libro es la única forma de
    // enterarse de que el margen se está comiendo ANTES de que reviente.
    ESP_LOGI(ETQ, "pila libre al acabar: %u B",
             (unsigned)(uxTaskGetStackHighWaterMark(NULL)));
    return ok;
}

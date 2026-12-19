// libroteca — los libros de la tarjeta, servidos a la app.
//
// Lo que la app pide en abstracto («el libro número 3», «texto desde el byte
// 40 000») aquí son ficheros de una FAT. Todo lo que sabe de formatos vive en
// este fichero: la app no se entera de que hay rutas, ni extensiones, ni
// tarjeta.
//
// LO QUE SE ESPERA EN LA TARJETA:
//
//   /nitr0s/libros/Moby Dick.txt    el libro, UTF-8 en texto plano
//   /nitr0s/libros/Moby Dick.pbm    su portada, opcional, PBM binario (P4)
//   /nitr0s/libros/Moby Dick.pos    por dónde vas; lo escribe el aparato
//
// TEXTO PLANO Y NO EPUB, de momento. Un epub es un zip con XHTML dentro, y
// eso son dos formatos más y un descompresor en un aparato con decenas de KB
// libres. El texto plano se lee hoy y no obliga a nada: el día que haya epub,
// se convierte a esto mismo al copiarlo o se añade otro lector aquí, y la app
// no se entera de ninguna de las dos cosas.
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>  // strcasecmp: en ESP-IDF lo arrastra string.h, pero eso es suerte

#include <sys/stat.h>

#include "epub.h"
#include "esp_log.h"
#include "libroteca.h"
#include "tarjeta.h"

static const char *ETQ = "libros";

// DE DÓNDE SALEN LOS LIBROS, Y DÓNDE SE ESCRIBE.
//
// Dos sitios, y la diferencia importa:
//
//   PUSHED  es la carpeta donde el aparato original deja los libros, en .epub.
//           Es DE QUIEN USA EL APARATO: aquí solo se lee. Ni se escribe, ni se
//           renombra, ni se borra nada.
//   PROPIO  es la carpeta de quien quiera dejar un .txt a mano. También de
//           lectura.
//   CACHE   es la nuestra, y es la única donde se escribe: ahí van los .epub
//           convertidos a texto y las marcas de por dónde ibas.
#define PUSHED TARJETA_RAIZ "/Pushed Books"
#define PROPIO TARJETA_RAIZ "/nitr0s/libros"
#define CACHE TARJETA_RAIZ "/nitr0s/cache"

// Un libro de más de los que caben en la pantalla sigue siendo un libro que
// hay que poder abrir, así que de cada uno se guarda de dónde salió.
typedef struct {
    char origen[224];  // la ruta del fichero de verdad, .txt o .epub
    bool es_epub;
    bool listo;    // si es epub: ya está convertido en la caché
    // Ya se intentó convertirlo y no se pudo. Hace falta distinguirlo de «aún
    // no se ha intentado», porque si no la app pide prepararlo, falla, vuelve
    // a pedirlo y se queda enseñando «Preparando el libro...» para siempre.
    bool fallido;
} fuente_t;

static n0_libro_t g_libros[LIBROTECA_MAX];
static fuente_t g_fuente[LIBROTECA_MAX];
static int g_n;
static bool g_leido;
static void (*g_avisar)(int pct);

void libroteca_al_trabajar(void (*cb)(int pct)) { g_avisar = cb; }

// Compone una ruta dentro de la caché: CACHE/<id><ext>.
static bool ruta(char *dst, size_t tope, const char *id, const char *ext) {
    int n = snprintf(dst, tope, "%s/%s%s", CACHE, id, ext);
    return n > 0 && (size_t)n < tope;
}

static bool hay_fichero(const char *r) {
    FILE *f = fopen(r, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static long tam_de(const char *r) {
    FILE *f = fopen(r, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return -1;
    }
    long n = ftell(f);
    fclose(f);
    return n;
}

// La caché se crea al vuelo. mkdir sobre una que ya está devuelve EEXIST, y
// eso no es un fallo: el resultado que se pedía es que exista.
static void asegurar_cache(void) {
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    mkdir(CACHE, 0777);
}

static uint32_t leer_marca(const char *id) {
    char r[160];
    if (!ruta(r, sizeof(r), id, ".pos")) return 0;
    FILE *f = fopen(r, "rb");
    if (!f) return 0;
    unsigned long v = 0;
    if (fscanf(f, "%lu", &v) != 1) v = 0;
    fclose(f);
    return (uint32_t)v;
}

// El título sale del nombre del fichero, con los guiones bajos como espacios.
// No se lee de dentro del libro a propósito: un .txt no tiene sitio donde
// ponga el título, y adivinarlo de la primera línea acierta unas veces y otras
// pone «CAPÍTULO I» en la estantería.
// El título por defecto: el nombre del fichero sin extensión y con los
// guiones bajos convertidos en espacios. Es lo que hay hasta que el libro
// diga el suyo, y un .epub solo lo dice cuando se convierte.
static void titulo_de(const char *nombre, size_t quitar, char *dst, size_t tope) {
    size_t len = strlen(nombre);
    size_t fin = len > quitar ? len - quitar : len;
    size_t n = 0;
    for (size_t i = 0; i < fin && n + 1 < tope; i++)
        dst[n++] = (nombre[i] == '_') ? ' ' : nombre[i];
    while (n && dst[n - 1] == ' ') n--;
    dst[n] = 0;
}

// El id es el nombre sin extensión, y es lo que nombra todo lo de la caché.
// Los caracteres que en un nombre de fichero dan problemas se cambian por
// «_»: los libros de la carpeta de origen traen espacios, comas y apóstrofos.
//
// UN NOMBRE LARGO NO PUEDE HACER DESAPARECER UN LIBRO. Antes esto devolvía
// `false` y el libro se saltaba, y el resultado fue que la tarjeta de quien
// pidió esta función tenía dos libros y la estantería salía vacía: los dos
// nombres pasaban del tope. Un tope de longitud es una cosa nuestra, interna,
// y no puede decidir qué libros existen. Así que ahora el nombre largo se
// recorta y se le pega una firma del nombre entero, que es lo que impide que
// dos libros recortados al mismo trozo acaben compartiendo caché y marca de
// lectura —compartir la marca sería perder por dónde ibas en uno de los dos.
static uint32_t firma_de(const char *s) {
    uint32_t h = 2166136261u;  // FNV-1a de 32 bits
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

static bool id_de(const char *nombre, size_t quitar, char *dst) {
    size_t len = strlen(nombre);
    size_t fin = len > quitar ? len - quitar : len;
    if (fin == 0) return false;

    // El recorte deja sitio para «_» más ocho dígitos hexadecimales.
    const size_t TOPE = N0_LIBRO_ID - 1;
    bool recortado = fin > TOPE;
    size_t copiar = recortado ? TOPE - 9 : fin;

    for (size_t i = 0; i < copiar; i++) {
        char c = nombre[i];
        bool bien = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '-' || c == '.';
        dst[i] = bien ? c : '_';
    }
    dst[copiar] = 0;
    if (recortado) {
        snprintf(dst + copiar, N0_LIBRO_ID - copiar, "_%08x",
                 (unsigned)firma_de(nombre));
        ESP_LOGI(ETQ, "nombre largo, el id va recortado: %s -> %s", nombre, dst);
    }
    return true;
}

// El título que dejó una conversión anterior, si lo dejó.
static bool titulo_guardado(const char *id, char *dst, size_t tope) {
    char r[224];
    if (!ruta(r, sizeof(r), id, ".tit")) return false;
    FILE *f = fopen(r, "rb");
    if (!f) return false;
    bool ok = fgets(dst, (int)tope, f) != NULL;
    fclose(f);
    if (!ok) return false;
    size_t n = strlen(dst);
    while (n && (dst[n - 1] == '\n' || dst[n - 1] == '\r')) dst[--n] = 0;
    return n > 0;
}

// Mete un libro en la lista. `quitar` son los caracteres de extensión que
// sobran del nombre (4 para .txt, 5 para .epub).
static void anotar(const char *carpeta, const char *nombre, bool es_epub) {
    size_t quitar = es_epub ? 5 : 4;
    n0_libro_t *b = &g_libros[g_n];
    fuente_t *fu = &g_fuente[g_n];
    memset(b, 0, sizeof(*b));
    memset(fu, 0, sizeof(*fu));

    if (!id_de(nombre, quitar, b->id)) {
        ESP_LOGW(ETQ, "nombre sin nada aprovechable, me lo salto: %s", nombre);
        return;
    }
    if (snprintf(fu->origen, sizeof(fu->origen), "%s/%s", carpeta, nombre) >=
        (int)sizeof(fu->origen)) {
        ESP_LOGW(ETQ, "ruta demasiado larga, me la salto: %s", nombre);
        return;
    }
    fu->es_epub = es_epub;

    if (!titulo_guardado(b->id, b->titulo, sizeof(b->titulo)))
        titulo_de(nombre, quitar, b->titulo, sizeof(b->titulo));

    if (es_epub) {
        // El tamaño que vale es el del TEXTO, no el del .epub: es sobre el
        // texto sobre el que se cuenta el porcentaje leído. Mientras no esté
        // convertido no se sabe, y eso es exactamente lo que hay que decir.
        char cache[224];
        if (!ruta(cache, sizeof(cache), b->id, ".txt")) return;
        long tam = tam_de(cache);
        fu->listo = tam > 0;
        b->bytes = fu->listo ? (uint32_t)tam : 0;
    } else {
        long tam = tam_de(fu->origen);
        if (tam <= 0) return;
        b->bytes = (uint32_t)tam;
        fu->listo = true;
    }

    b->leido = leer_marca(b->id);
    if (b->bytes && b->leido > b->bytes) b->leido = 0;
    // La portada se busca al lado del libro, en su carpeta de origen.
    char pbm[240];
    snprintf(pbm, sizeof(pbm), "%s/%.*s.pbm", carpeta,
             (int)(strlen(nombre) - quitar), nombre);
    b->portada = hay_fichero(pbm);
    g_n++;
}

static void explorar_carpeta(const char *carpeta, bool epubs) {
    DIR *d = opendir(carpeta);
    if (!d) {
        ESP_LOGI(ETQ, "no hay «%s» en la tarjeta", carpeta);
        return;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL && g_n < LIBROTECA_MAX) {
        const char *nom = e->d_name;
        size_t len = strlen(nom);
        if (epubs) {
            if (!epub_es(nom)) continue;
        } else {
            if (len < 5 || strcasecmp(nom + len - 4, ".txt") != 0) continue;
        }
        anotar(carpeta, nom, epubs);
    }
    closedir(d);
}

static void explorar(void) {
    g_n = 0;
    g_leido = true;
    if (!tarjeta_montada()) return;
    asegurar_cache();
    explorar_carpeta(PUSHED, true);
    explorar_carpeta(PROPIO, false);
    ESP_LOGI(ETQ, "%d libro(s) en la tarjeta", g_n);
}

// Deja el libro legible: si es un .epub sin convertir, lo convierte ahora.
// Tarda, y por eso avisa.
static bool preparar(int i) {
    fuente_t *fu = &g_fuente[i];
    n0_libro_t *b = &g_libros[i];
    if (fu->listo) return true;
    if (!fu->es_epub) {
        fu->fallido = true;
        return false;
    }

    char cache[224], tit[224];
    if (!ruta(cache, sizeof(cache), b->id, ".txt")) return false;
    ESP_LOGI(ETQ, "convirtiendo %s (esto tarda, es un ZIP con HTML dentro)", fu->origen);
    if (g_avisar) g_avisar(0);

    char titulo[N0_LIBRO_TITULO];
    if (!epub_a_texto(fu->origen, cache, titulo, sizeof(titulo), g_avisar)) {
        ESP_LOGW(ETQ, "no pude convertir %s", fu->origen);
        fu->fallido = true;
        return false;
    }
    long tam = tam_de(cache);
    if (tam <= 0) {
        fu->fallido = true;
        return false;
    }
    b->bytes = (uint32_t)tam;
    if (b->leido > b->bytes) b->leido = 0;
    fu->listo = true;

    // El título que dice el libro, guardado al lado para no volver a
    // descomprimir el OPF solo por leerlo.
    if (titulo[0] && ruta(tit, sizeof(tit), b->id, ".tit")) {
        FILE *f = fopen(tit, "wb");
        if (f) {
            fprintf(f, "%s\n", titulo);
            fclose(f);
        }
        snprintf(b->titulo, sizeof(b->titulo), "%s", titulo);
    }
    return true;
}

static int indice_de(const char *id) {
    for (int i = 0; i < g_n; i++)
        if (strcmp(g_libros[i].id, id) == 0) return i;
    return -1;
}

static void asegurar(void) {
    if (!g_leido) explorar();
}

void libroteca_releer(void) { g_leido = false; }

n0_err_t libroteca_n(n0_ctx_t *c, int *n) {
    (void)c;
    asegurar();
    if (n) *n = g_n;
    return N0_OK;
}

n0_err_t libroteca_info(n0_ctx_t *c, int i, n0_libro_t *out) {
    (void)c;
    asegurar();
    if (i < 0 || i >= g_n || !out) return N0_ERR_ARG;
    *out = g_libros[i];
    return N0_OK;
}

// DEJAR UN LIBRO LEGIBLE, QUE TARDA. Esto es lo que convierte un .epub, y por
// eso no lo llama ningún manejador de evento: lo llama el bucle del aparato
// cuando la app lo ha pedido con el servicio libros_preparar. Ver app.h.
//
// Devuelve true también si ya estaba listo: preparar algo preparado es que
// esté preparado, no un error.
bool libroteca_preparar(const char *id) {
    if (!id) return false;
    asegurar();
    int i = indice_de(id);
    if (i < 0) return false;
    return preparar(i);
}

n0_err_t libroteca_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope,
                         uint32_t *puestos) {
    (void)c;
    if (!id || !buf || tope == 0) return N0_ERR_ARG;
    asegurar();
    int i = indice_de(id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    // AQUÍ NO SE CONVIERTE NADA. Un .epub no se puede leer a trozos —deflate no
    // se rebobina—, así que la primera vez hay que convertirlo entero a texto
    // en la caché; pero eso tarda segundos y esto se llama desde el manejador
    // de un evento, que tiene 50 ms de plazo. Convertir aquí dentro devolvía
    // APP-04 con la conversión ya hecha y bien. Ver libroteca_preparar.
    // N0_ERR_ESTADO significa «todavía no, pídelo»; N0_ERR_ALMACEN significa
    // «ya se intentó y este libro no se puede abrir». La app los trata
    // distinto, y por eso no son el mismo error.
    if (!g_fuente[i].listo)
        return g_fuente[i].fallido ? N0_ERR_ALMACEN : N0_ERR_ESTADO;

    char r[224];
    const char *abrir;
    if (g_fuente[i].es_epub) {
        if (!ruta(r, sizeof(r), id, ".txt")) return N0_ERR_ARG;
        abrir = r;
    } else {
        abrir = g_fuente[i].origen;
    }
    FILE *f = fopen(abrir, "rb");
    if (!f) return N0_ERR_NO_ENCONTRADO;
    if (fseek(f, (long)desde, SEEK_SET) != 0) {
        fclose(f);
        return N0_ERR_ARG;
    }
    size_t n = fread(buf, 1, tope, f);
    fclose(f);

    // NO SE CORTA UN CARÁCTER POR LA MITAD. Si el último byte empieza una
    // secuencia UTF-8 que no cabe entera, se deja fuera: media eñe no es nada,
    // y el renderizador pintaría un interrogante que parece un error del
    // libro.
    while (n > 0 && (buf[n - 1] & 0xC0) == 0x80) n--;
    if (n > 0 && (buf[n - 1] & 0x80)) n--;

    if (puestos) *puestos = (uint32_t)n;
    return N0_OK;
}

n0_err_t libroteca_marcar(n0_ctx_t *c, const char *id, uint32_t leido) {
    (void)c;
    if (!id) return N0_ERR_ARG;
    asegurar_cache();
    char r[224];
    if (!ruta(r, sizeof(r), id, ".pos")) return N0_ERR_ARG;
    FILE *f = fopen(r, "wb");
    if (!f) return N0_ERR_ESTADO;
    fprintf(f, "%lu\n", (unsigned long)leido);
    fclose(f);
    for (int i = 0; i < g_n; i++)
        if (strcmp(g_libros[i].id, id) == 0) g_libros[i].leido = leido;
    return N0_OK;
}

// --- La portada --------------------------------------------------------------
//
// PBM binario (P4): «P4», ancho, alto y luego las filas empaquetadas a 8
// píxeles por byte, con el bit a 1 = NEGRO, que es justo lo que pinta el
// aparato. Es el formato que ya usa el simulador para volcar pantallas, así
// que hacer una portada es convertir una imagen con cualquier herramienta y
// copiarla al lado del libro.
//
// Se escala por vecino más próximo. Un filtro bueno daría grises, y aquí no
// hay grises: lo que no es tinta es papel.

static int leer_entero(FILE *f) {
    int c, v = -1;
    // Saltar blancos y comentarios, que el formato permite entre cada campo.
    do {
        c = fgetc(f);
        if (c == '#') {
            while (c != EOF && c != '\n') c = fgetc(f);
        }
    } while (c == ' ' || c == '\t' || c == '\n' || c == '\r');
    while (c >= '0' && c <= '9') {
        if (v < 0) v = 0;
        v = v * 10 + (c - '0');
        c = fgetc(f);
    }
    return v;
}

n0_err_t libroteca_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                           int16_t alto) {
    (void)c;
    if (!id || !bits || ancho <= 0 || alto <= 0) return N0_ERR_ARG;
    asegurar();
    int i = indice_de(id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    // La portada se busca AL LADO DEL LIBRO, no en la caché: es algo que pone
    // quien tiene la tarjeta, junto al fichero que ha copiado, y ahí es donde
    // se le ocurre ponerla.
    char r[240];
    const char *o = g_fuente[i].origen;
    const char *punto = strrchr(o, '.');
    int corte = punto ? (int)(punto - o) : (int)strlen(o);
    if (snprintf(r, sizeof(r), "%.*s.pbm", corte, o) >= (int)sizeof(r))
        return N0_ERR_ARG;
    FILE *f = fopen(r, "rb");
    if (!f) return N0_ERR_NO_ENCONTRADO;

    if (fgetc(f) != 'P' || fgetc(f) != '4') {
        fclose(f);
        ESP_LOGW(ETQ, "%s.pbm no es un PBM binario (P4)", id);
        return N0_ERR_ESQUEMA;
    }
    int aw = leer_entero(f), ah = leer_entero(f);
    if (aw <= 0 || ah <= 0 || aw > 2048 || ah > 2048) {
        fclose(f);
        return N0_ERR_ESQUEMA;
    }
    const int paso_o = (aw + 7) / 8;
    const int paso_d = (ancho + 7) / 8;
    memset(bits, 0, (size_t)paso_d * alto);

    // Se lee FILA A FILA y no entero: una portada de 600×800 son 60 KB y aquí
    // no hay 60 KB. Las filas del destino se recorren en orden, así que el
    // fichero se lee hacia delante y basta con saltar las que no tocan.
    static uint8_t fila[256];
    if (paso_o > (int)sizeof(fila)) {
        fclose(f);
        ESP_LOGW(ETQ, "%s.pbm es de %d px de ancho, demasiado", id, aw);
        return N0_ERR_ESQUEMA;
    }
    long inicio = ftell(f);
    int ultima = -1;
    for (int16_t y = 0; y < alto; y++) {
        int oy = (int)((long)y * ah / alto);
        if (oy != ultima) {
            if (fseek(f, inicio + (long)oy * paso_o, SEEK_SET) != 0) break;
            if (fread(fila, 1, (size_t)paso_o, f) != (size_t)paso_o) break;
            ultima = oy;
        }
        for (int16_t x = 0; x < ancho; x++) {
            int ox = (int)((long)x * aw / ancho);
            if (fila[ox / 8] & (0x80 >> (ox % 8)))
                bits[y * paso_d + x / 8] |= (uint8_t)(0x80 >> (x % 8));
        }
    }
    fclose(f);
    return N0_OK;
}

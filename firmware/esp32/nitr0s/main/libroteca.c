// libroteca — los libros de la tarjeta, servidos a la app.
//
// Lo que la app pide en abstracto («el libro número 3», «texto desde el byte
// 40 000») aquí son ficheros de una FAT. Todo lo que sabe de formatos vive en
// este fichero: la app no se entera de que hay rutas, ni extensiones, ni
// tarjeta.
//
// LO QUE HAY EN LA TARJETA:
//
//   /Pushed Books/Moby Dick.epub    un libro. Solo se lee
//   /nitr0s/libros/Moby Dick.txt    un libro en texto plano, UTF-8, o un .epub
//   /nitr0s/libros/Moby ~1f2e3d4c.epub   uno que ha mandado la Pi, con su hash en el nombre
//   (al lado) Moby Dick.pbm         portada puesta a mano, PBM binario (P4)
//
//   /nitr0s/cache/<id>.lec          el .epub ya convertido
//   /nitr0s/cache/<id>.tp1          su portada, 128×176 a 1 bit; vacío = no tiene
//   /nitr0s/cache/<id>.tit          título y autor, un renglón cada uno
//   /nitr0s/cache/<id>.pos          por dónde vas
//   /nitr0s/cache/lector.cfg        el tamaño de letra
//
// La caché se puede borrar entera: se rehace. Lo único que se pierde es por dónde
// ibas.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>  // strcasecmp: en ESP-IDF lo arrastra string.h, pero eso es suerte

#include <sys/stat.h>

#include "epub.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "libroteca.h"
#include "tapa.h"
#include "tarjeta.h"

static const char *ETQ = "libros";

// DE DÓNDE SALEN LOS LIBROS, Y DÓNDE SE ESCRIBE.
//
// Tres sitios, y la diferencia importa:
//
//   PUSHED  es la carpeta donde el aparato original deja los libros, en .epub.
//           Es DE QUIEN USA EL APARATO: aquí solo se lee. Ni se escribe, ni se
//           renombra, ni se borra nada.
//   PROPIO  es donde van los que manda la Pi, y donde quien quiera puede dejar los
//           suyos. Se escriben y se borran los de la Pi; los demás no se tocan.
//   CACHE   es la nuestra: ahí van los .epub convertidos a texto y las marcas de por
//           dónde ibas.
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
    bool sin_tapa;       // ya se miró y no tiene
    bool tapa_pedida;    // hay que sacarla en cuanto se pueda
    bool marca_sucia;    // por dónde vas ha cambiado y no está en la tarjeta
} fuente_t;

static n0_libro_t *g_libros;  // LIBROTECA_MAX de cada, en la PSRAM
static fuente_t *g_fuente;
static int g_n;
static bool g_leido;
static void (*g_avisar)(int pct);
// Las portadas, en memoria. NULL = no está. La estantería las pide a cada cambio de
// página y ahí no hay tiempo para abrir ficheros.
static uint8_t *g_tapas[LIBROTECA_MAX];
static int g_letra = -1;     // -1 = nadie la ha elegido
static bool g_letra_sucia;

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
    dst[n] = 0;
    // El « ~1f2e3d4c» de los que manda la Pi no es parte del título.
    if (n > 9 && dst[n - 9] == '~' && strspn(dst + n - 8, "0123456789abcdef") == 8) n -= 9;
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

static void renglon(FILE *f, char *dst, size_t tope) {
    char l[160];
    if (!fgets(l, sizeof(l), f)) return;
    l[strcspn(l, "\r\n")] = 0;
    size_t n = strlen(l);
    if (n == 0) return;
    if (n >= tope) {
        // Se corta, pero no por la mitad de una letra.
        n = tope - 1;
        while (n && (l[n] & 0xC0) == 0x80) n--;
    }
    memcpy(dst, l, n);
    dst[n] = 0;
}

static void escribir_ficha(const char *r, const char *titulo, const char *autor) {
    FILE *f = fopen(r, "wb");
    if (!f) return;
    fprintf(f, "%s\n%s\n", titulo, autor);
    fclose(f);
}

// El título y el autor que dijo el libro, si ya se miraron.
static void ficha_guardada(n0_libro_t *b) {
    char r[224];
    if (!ruta(r, sizeof(r), b->id, ".tit")) return;
    FILE *f = fopen(r, "rb");
    if (!f) return;
    renglon(f, b->titulo, sizeof(b->titulo));
    renglon(f, b->autor, sizeof(b->autor));
    fclose(f);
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

    titulo_de(nombre, quitar, b->titulo, sizeof(b->titulo));
    ficha_guardada(b);

    if (es_epub) {
        // El tamaño que vale es el del TEXTO, no el del .epub: es sobre el
        // texto sobre el que se cuenta el porcentaje leído. Mientras no esté
        // convertido no se sabe, y eso es exactamente lo que hay que decir.
        char cache[224];
        if (!ruta(cache, sizeof(cache), b->id, ".lec")) return;
        long tam = tam_de(cache);
        fu->listo = tam > 0;
        // Convertido por un firmware anterior: hay que rehacerlo, pero mientras
        // tanto su tamaño sirve para decir por dónde ibas.
        if (!fu->listo && ruta(cache, sizeof(cache), b->id, ".txt")) tam = tam_de(cache);
        b->bytes = tam > 0 ? (uint32_t)tam : 0;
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
    b->portada = es_epub || hay_fichero(pbm);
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
        // Los «._loquesea» que deja un Mac al copiar no son libros.
        if (nom[0] == '.') continue;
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
    if (!g_libros) {
        const size_t n = LIBROTECA_MAX * (sizeof(*g_libros) + sizeof(*g_fuente));
        g_libros = heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM);
        if (!g_libros) g_libros = calloc(1, n);
        if (!g_libros) return;
        g_fuente = (fuente_t *)(void *)(g_libros + LIBROTECA_MAX);
    }
    asegurar_cache();
    // Los propios, delante: si no caben todos, que no falte el que se acaba de mandar.
    explorar_carpeta(PROPIO, true);
    explorar_carpeta(PROPIO, false);
    explorar_carpeta(PUSHED, true);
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

    char cache[224], obra[224], vieja[224];
    if (!ruta(cache, sizeof(cache), b->id, ".lec") || !ruta(obra, sizeof(obra), b->id, ".tmp") ||
        !ruta(vieja, sizeof(vieja), b->id, ".txt"))
        return false;
    ESP_LOGI(ETQ, "convirtiendo %s (esto tarda, es un ZIP con HTML dentro)", fu->origen);
    if (g_avisar) g_avisar(0);

    // Se escribe con otro nombre y se renombra al acabar: si el aparato se apaga a
    // medias, medio libro no puede pasar por uno entero.
    long tam = -1;
    if (epub_a_texto(fu->origen, obra, g_avisar)) {
        remove(cache);
        if (rename(obra, cache) == 0) tam = tam_de(cache);
    }
    if (tam <= 0) {
        ESP_LOGW(ETQ, "no pude convertir %s", fu->origen);
        remove(obra);
        fu->fallido = true;
        return false;
    }

    // POR DÓNDE IBAS, si venía de la conversión anterior: el texto es el mismo y
    // las marcas no, así que se va al mismo sitio en proporción y de ahí al
    // principio del párrafo. Perderse media página se perdona; volver a empezar, no.
    long antes = tam_de(vieja);
    if (antes > 0) {
        if (b->leido) {
            uint32_t p = (uint32_t)((uint64_t)b->leido * (uint32_t)tam / (uint32_t)antes);
            char trozo[1024];
            uint32_t desde = p > sizeof(trozo) ? p - sizeof(trozo) : 0;
            FILE *f = fopen(cache, "rb");
            if (f) {
                size_t n = 0;
                if (fseek(f, (long)desde, SEEK_SET) == 0) n = fread(trozo, 1, p - desde, f);
                fclose(f);
                while (n && trozo[n - 1] != '\n') n--;
                if (n) p = desde + (uint32_t)n - 1;
                else if (desde == 0) p = 0;
            }
            b->leido = p;
            fu->marca_sucia = true;
            libroteca_guardar();
        }
        remove(vieja);  // es de nuestra caché, no de quien usa el aparato
    }
    b->bytes = (uint32_t)tam;
    if (b->leido > b->bytes) b->leido = 0;
    fu->listo = true;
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

const char *libroteca_origen(int i) { return i >= 0 && i < g_n ? g_fuente[i].origen : NULL; }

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
        if (!ruta(r, sizeof(r), id, ".lec")) return N0_ERR_ARG;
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
    bool acaba = n < tope || fgetc(f) == EOF;
    fclose(f);

    // NO SE CORTA UN CARÁCTER POR LA MITAD. Si el último byte empieza una
    // secuencia UTF-8 que no cabe entera, se deja fuera: media eñe no es nada,
    // y el renderizador pintaría un interrogante que parece un error del
    // libro.
    if (!acaba) {
        while (n > 0 && (buf[n - 1] & 0xC0) == 0x80) n--;
        if (n > 0 && (buf[n - 1] & 0x80)) n--;
    }

    if (puestos) *puestos = (uint32_t)n;
    return N0_OK;
}

// Se llama en cada pase de página, dentro del plazo de un evento, así que solo
// apunta. A la tarjeta va en libroteca_guardar(), con la página ya en el cristal.
n0_err_t libroteca_marcar(n0_ctx_t *c, const char *id, uint32_t leido) {
    (void)c;
    if (!id) return N0_ERR_ARG;
    int i = indice_de(id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    if (g_libros[i].leido == leido) return N0_OK;
    g_libros[i].leido = leido;
    g_fuente[i].marca_sucia = true;
    return N0_OK;
}

n0_err_t libroteca_letra(n0_ctx_t *c, int *letra, bool poner) {
    (void)c;
    if (!letra) return N0_ERR_ARG;
    if (poner) {
        g_letra = *letra;
        g_letra_sucia = true;
        return N0_OK;
    }
    if (g_letra < 0) {
        FILE *f = fopen(CACHE "/lector.cfg", "rb");
        if (!f) return N0_ERR_NO_ENCONTRADO;
        int v = -1;
        if (fscanf(f, "%d", &v) == 1) g_letra = v;
        fclose(f);
    }
    if (g_letra < 0) return N0_ERR_NO_ENCONTRADO;
    *letra = g_letra;
    return N0_OK;
}

static bool escribir_numero(const char *r, unsigned long v) {
    FILE *f = fopen(r, "wb");
    if (!f) return false;
    fprintf(f, "%lu\n", v);
    return fclose(f) == 0;
}

void libroteca_guardar(void) {
    char r[224];
    for (int i = 0; i < g_n; i++) {
        if (!g_fuente[i].marca_sucia) continue;
        g_fuente[i].marca_sucia = false;  // si falla, el siguiente pase lo reintenta
        if (!ruta(r, sizeof(r), g_libros[i].id, ".pos") ||
            !escribir_numero(r, (unsigned long)g_libros[i].leido))
            ESP_LOGW(ETQ, "no pude guardar por dónde ibas en %s", g_libros[i].id);
    }
    if (g_letra_sucia) {
        g_letra_sucia = false;
        if (!escribir_numero(CACHE "/lector.cfg", (unsigned long)g_letra))
            ESP_LOGW(ETQ, "no pude guardar el tamaño de letra");
    }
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

static uint8_t *pedir_tapa(void) {
    uint8_t *p = heap_caps_malloc(N0_PORTADA_BYTES, MALLOC_CAP_SPIRAM);
    return p ? p : malloc(N0_PORTADA_BYTES);
}

// LA PORTADA QUE TRAE EL LIBRO. Sacarla es descomprimir una imagen de medio mega y
// tarda uno o dos segundos, así que aquí solo se mira si ya está hecha; si no,
// queda apuntada y la saca libroteca_tapas() cuando el aparato no esté a otra cosa.
static n0_err_t tapa_del_libro(int i, uint8_t *bits, int16_t ancho, int16_t alto) {
    fuente_t *fu = &g_fuente[i];
    if (!fu->es_epub || fu->sin_tapa) return N0_ERR_NO_ENCONTRADO;
    if (ancho != N0_PORTADA_ANCHO || alto != N0_PORTADA_ALTO) return N0_ERR_ARG;
    char r[224];
    if (!ruta(r, sizeof(r), g_libros[i].id, ".tp1")) return N0_ERR_ARG;
    FILE *f = fopen(r, "rb");
    if (!f) {
        fu->tapa_pedida = true;
        return N0_ERR_ESTADO;
    }
    size_t n = fread(bits, 1, N0_PORTADA_BYTES, f);
    fclose(f);
    if (n == N0_PORTADA_BYTES) return N0_OK;
    fu->sin_tapa = true;  // vacío: se miró y no tiene
    return N0_ERR_NO_ENCONTRADO;
}

bool libroteca_tapa_pendiente(void) {
    for (int i = 0; i < g_n; i++)
        if (g_fuente[i].tapa_pedida) return true;
    return false;
}

void libroteca_tapa_sacar(void) {
    int i = 0;
    while (i < g_n && !g_fuente[i].tapa_pedida) i++;
    if (i == g_n) return;
    fuente_t *fu = &g_fuente[i];
    n0_libro_t *b = &g_libros[i];
    fu->tapa_pedida = false;
    char r[224], tmp[224];
    if (!ruta(r, sizeof(r), b->id, ".tp1") || !ruta(tmp, sizeof(tmp), b->id, ".tap")) return;
    asegurar_cache();

    epub_ficha_t ficha;
    bool leido = epub_ficha(fu->origen, tmp, &ficha);
    uint8_t *bits = malloc(N0_PORTADA_BYTES);
    if (!bits) {  // sin memoria no se apunta que no tenga: se reintenta otro día
        free(ficha.imagen);
        fu->sin_tapa = true;
        return;
    }
    bool hay = leido && ficha.imagen &&
               tapa_de_imagen(ficha.imagen, ficha.n_imagen, bits, N0_PORTADA_ANCHO, N0_PORTADA_ALTO);
    ESP_LOGI(ETQ, "portada de %s: %s (%u bytes de imagen)", b->id,
             hay ? "hecha" : leido ? "no tiene, o no se entiende" : "el libro no se abre",
             (unsigned)ficha.n_imagen);
    FILE *f = fopen(r, "wb");
    if (f) {
        bool bien = !hay || fwrite(bits, 1, N0_PORTADA_BYTES, f) == N0_PORTADA_BYTES;
        if (fclose(f) != 0) bien = false;
        // Tarjeta llena: media portada se leería como «no tiene» para siempre.
        if (!bien) remove(r);
        if (!bien) fu->sin_tapa = true;
    } else {
        fu->sin_tapa = true;  // que no se pida en bucle
    }
    if (hay) {
        free(g_tapas[i]);
        g_tapas[i] = pedir_tapa();
        if (g_tapas[i]) memcpy(g_tapas[i], bits, N0_PORTADA_BYTES);
        fu->sin_tapa = !g_tapas[i];
    } else {
        fu->sin_tapa = true;
    }
    free(bits);
    free(ficha.imagen);

    if (leido && ficha.titulo[0] && ruta(r, sizeof(r), b->id, ".tit")) {
        escribir_ficha(r, ficha.titulo, ficha.autor);
        ficha_guardada(b);
    }
}

static n0_err_t portada_del_disco(int i, uint8_t *bits, int16_t ancho, int16_t alto) {
    // La portada se busca AL LADO DEL LIBRO, no en la caché: es algo que pone
    // quien tiene la tarjeta, junto al fichero que ha copiado, y ahí es donde
    // se le ocurre ponerla.
    char r[240];
    const char *id = g_libros[i].id;
    const char *o = g_fuente[i].origen;
    const char *punto = strrchr(o, '.');
    int corte = punto ? (int)(punto - o) : (int)strlen(o);
    if (snprintf(r, sizeof(r), "%.*s.pbm", corte, o) >= (int)sizeof(r))
        return N0_ERR_ARG;
    FILE *f = fopen(r, "rb");
    // La puesta a mano manda. Si no hay, la que trae el libro.
    if (!f) return tapa_del_libro(i, bits, ancho, alto);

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

// Trae la portada `i` a memoria si está hecha.
static n0_err_t traer_tapa(int i) {
    if (g_tapas[i]) return N0_OK;
    uint8_t *p = pedir_tapa();
    if (!p) return N0_ERR_CUOTA;
    n0_err_t e = portada_del_disco(i, p, N0_PORTADA_ANCHO, N0_PORTADA_ALTO);
    if (e == N0_OK) g_tapas[i] = p;
    else free(p);
    return e;
}

void libroteca_calentar(void) {
    asegurar();
    int n = 0;
    for (int i = 0; i < g_n; i++) {
        n0_err_t e = traer_tapa(i);
        if (e == N0_OK) n++;
        else if (e != N0_ERR_ESTADO) g_fuente[i].sin_tapa = true;
        // Las que faltan se sacan cuando la estantería las enseñe, no todas ya.
        g_fuente[i].tapa_pedida = false;
    }
    int letra;
    (void)libroteca_letra(NULL, &letra, false);
    ESP_LOGI(ETQ, "%d portada(s) en memoria", n);
}

// SOLO MIRA LA MEMORIA. La que falte queda apuntada para libroteca_tapa_sacar().
n0_err_t libroteca_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                           int16_t alto) {
    (void)c;
    if (!id || !bits || ancho != N0_PORTADA_ANCHO || alto != N0_PORTADA_ALTO) return N0_ERR_ARG;
    int i = indice_de(id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    if (g_tapas[i]) {
        memcpy(bits, g_tapas[i], N0_PORTADA_BYTES);
        return N0_OK;
    }
    if (g_fuente[i].sin_tapa) return N0_ERR_NO_ENCONTRADO;
    g_fuente[i].tapa_pedida = true;
    return N0_ERR_ESTADO;
}

// --- Los que manda la Pi ----------------------------------------------------------------

static size_t extension(const char *nombre) { return epub_es(nombre) ? 5 : 4; }

bool libroteca_poner(const char *de, const char *nombre, const char *titulo, const char *autor) {
    char r[224], id[N0_LIBRO_ID];
    if (snprintf(r, sizeof(r), "%s/%s", PROPIO, nombre) >= (int)sizeof(r) || !id_de(nombre, extension(nombre), id)) return false;
    remove(r);  // uno a medias, de otra vez: FAT no renombra encima
    if (rename(de, r) != 0) {
        ESP_LOGE(ETQ, "no se pudo dejar «%s» en su sitio", nombre);
        return false;
    }
    if (ruta(r, sizeof(r), id, ".tit")) escribir_ficha(r, titulo, autor);
    return true;
}

bool libroteca_quitar(const char *nombre) {
    static const char *const SUYOS[] = {".lec", ".tp1", ".tit", ".pos", ".tmp", ".tap", ".txt"};
    char r[224], id[N0_LIBRO_ID];
    if (snprintf(r, sizeof(r), "%s/%s", PROPIO, nombre) >= (int)sizeof(r) || remove(r) != 0) return false;
    if (!id_de(nombre, extension(nombre), id)) return true;
    const int i = indice_de(id);
    if (i >= 0) g_fuente[i].marca_sucia = false;  // que no la vuelva a escribir libroteca_guardar()
    for (size_t i = 0; i < sizeof(SUYOS) / sizeof(SUYOS[0]); i++)
        if (ruta(r, sizeof(r), id, SUYOS[i])) remove(r);
    return true;
}

void libroteca_releer(void) {
    libroteca_guardar();
    for (int i = 0; i < LIBROTECA_MAX; i++) {
        free(g_tapas[i]);
        g_tapas[i] = NULL;
    }
    g_n = 0;
    g_leido = false;
    libroteca_calentar();
}

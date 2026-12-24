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
//   /nitr0s/cache/<0..f>/<id>.lec   el .epub ya convertido
//   (al lado)            <id>.tp1   su portada, 128×176 a 1 bit; vacío = no tiene
//                        <id>.tit   título y autor, un renglón cada uno
//                        <id>.pos   por dónde vas
//   /nitr0s/cache/estante.idx       la ficha de todos, junta
//   /nitr0s/cache/lector.cfg        el tamaño de letra
//
// La caché se puede borrar entera: se rehace. Lo único que se pierde es por dónde
// ibas.
//
// CABEN CIENTOS, y las dos cosas que lo permiten son las dieciséis carpetas y el índice. En una
// FAT, abrir un fichero es leer su carpeta de arriba abajo: con trescientos libros y cuatro
// ficheros de cada uno en la misma, cada página que se pasa costaría un tercio de segundo, y
// mirarlos todos al encender, minutos. Con el índice, al encender se listan los nombres y se
// lee un fichero; solo se mira por dentro el libro que no estuviera ya apuntado.
#include <dirent.h>
#include <stddef.h>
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

#define INDICE CACHE "/estante.idx"

// Un libro. Lo de delante de `fallido` es lo que va al índice, tal cual.
typedef struct {
    n0_libro_t b;
    char origen[224];  // la ruta del fichero de verdad, .txt o .epub
    bool es_epub;
    bool listo;    // si es epub: ya está convertido en la caché
    bool pbm;      // tiene una portada puesta a mano, al lado
    // Ya se intentó convertirlo y no se pudo. Hace falta distinguirlo de «aún
    // no se ha intentado», porque si no la app pide prepararlo, falla, vuelve
    // a pedirlo y se queda enseñando «Preparando el libro...» para siempre.
    bool fallido;
    bool sin_tapa;       // ya se miró y no tiene
    bool tapa_pedida;    // hay que sacarla en cuanto se pueda
    bool tapa_mirada;    // adelantar() ya lo ha intentado
    bool marca_sucia;    // por dónde vas ha cambiado y no está en la tarjeta
    uint32_t firma;      // de `origen`
    int renglon;         // cuál es en el índice, o -1
    uint8_t *tapa;       // la portada, en memoria, o NULL
} tomo_t;
#define APUNTE offsetof(tomo_t, fallido)

typedef struct {
    uint32_t que, version, mide, n;
} cabecera_t;
#define INDICE_QUE 0x4553304eu  // «N0SE»
#define INDICE_VERSION 1u

static tomo_t *g_t;  // LIBROTECA_MAX, en la PSRAM; en el orden de la estantería
static int g_n;
static bool g_leido;
static void (*g_avisar)(int pct);
// Las portadas que hay a la vez en memoria, a 2,8 KB. La estantería las pide a cada cambio de
// página y ahí no hay tiempo para abrir ficheros: se traen antes las de alrededor.
#define TAPAS_MAX 48
#define TAPAS_CERCA 9
static int g_tapas, g_ultima;  // cuántas hay, y cerca de qué libro se está mirando
static int g_letra = -1;     // -1 = nadie la ha elegido
static bool g_letra_sucia;

void libroteca_al_trabajar(void (*cb)(int pct)) { g_avisar = cb; }

static uint32_t firma_de(const char *s) {
    uint32_t h = 2166136261u;  // FNV-1a de 32 bits
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h;
}

// Compone una ruta dentro de la caché: CACHE/<0..f>/<id><ext>.
static bool ruta(char *dst, size_t tope, const char *id, const char *ext) {
    int n = snprintf(dst, tope, "%s/%x/%s%s", CACHE, (unsigned)(firma_de(id) & 15u), id, ext);
    return n > 0 && (size_t)n < tope;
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
    char r[sizeof(CACHE) + 4];
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    mkdir(CACHE, 0777);
    for (unsigned i = 0; i < 16; i++) {
        snprintf(r, sizeof(r), "%s/%x", CACHE, i);
        mkdir(r, 0777);
    }
}

// Hasta la 0.9.24 estaba todo suelto en la caché: a su carpeta. Por tandas, que mover ficheros
// mientras se recorre la carpeta no es de fiar en una FAT.
static void mudar(void) {
    static const char *const SUYOS[] = {".lec", ".tp1", ".tit", ".pos", ".txt"};
    enum { TANDA = 32, LARGO = N0_LIBRO_ID + 8 };
    char(*nombres)[LARGO] = malloc((size_t)TANDA * LARGO);
    if (!nombres) return;
    for (int n = TANDA, movidos = 1; n == TANDA && movidos > 0;) {
        n = movidos = 0;
        DIR *d = opendir(CACHE);
        if (!d) break;
        for (struct dirent *e; n < TANDA && (e = readdir(d)) != NULL;) {
            const char *punto = strrchr(e->d_name, '.');
            bool suyo = false;
            for (size_t k = 0; punto && k < sizeof(SUYOS) / sizeof(SUYOS[0]); k++) suyo = suyo || strcmp(punto, SUYOS[k]) == 0;
            if (suyo && strlen(e->d_name) < LARGO) strcpy(nombres[n++], e->d_name);
        }
        closedir(d);
        for (int i = 0; i < n; i++) {
            char de[224], a[224];
            snprintf(de, sizeof(de), "%s/%s", CACHE, nombres[i]);
            char *punto = strrchr(nombres[i], '.'), ext[8];
            snprintf(ext, sizeof(ext), "%s", punto);
            *punto = 0;
            if (ruta(a, sizeof(a), nombres[i], ext) && rename(de, a) == 0) movidos++;
        }
    }
    free(nombres);
}

// --- El índice ---------------------------------------------------------------------------

// Lo que había apuntado, o NULL si no hay índice o no se entiende.
static tomo_t *leer_indice(int *n) {
    *n = 0;
    FILE *f = fopen(INDICE, "rb");
    if (!f) return NULL;
    cabecera_t c;
    tomo_t *v = NULL;
    if (fread(&c, sizeof(c), 1, f) == 1 && c.que == INDICE_QUE && c.version == INDICE_VERSION && c.mide == APUNTE && c.n <= LIBROTECA_MAX) {
        v = heap_caps_calloc(c.n + 1, sizeof(*v), MALLOC_CAP_SPIRAM);
        for (uint32_t i = 0; v && i < c.n; i++) {
            tomo_t *t = &v[i];
            if (fread(t, APUNTE, 1, f) != 1) {
                free(v);
                v = NULL;
                break;
            }
            // Viene de una tarjeta: puede venir cualquier cosa.
            t->b.id[sizeof(t->b.id) - 1] = t->b.titulo[sizeof(t->b.titulo) - 1] = 0;
            t->b.autor[sizeof(t->b.autor) - 1] = t->origen[sizeof(t->origen) - 1] = 0;
            if (t->b.leido > t->b.bytes) t->b.leido = 0;
            t->firma = firma_de(t->origen);
            t->renglon = (int)i;
        }
        if (v) *n = (int)c.n;
    }
    fclose(f);
    return v;
}

static void escribir_indice(void) {
    const cabecera_t c = {INDICE_QUE, INDICE_VERSION, APUNTE, (uint32_t)g_n};
    FILE *f = fopen(INDICE ".tmp", "wb");
    bool bien = f && fwrite(&c, sizeof(c), 1, f) == 1;
    for (int i = 0; bien && i < g_n; i++) {
        g_t[i].renglon = i;
        bien = fwrite(&g_t[i], APUNTE, 1, f) == 1;
    }
    if (f && fclose(f) != 0) bien = false;
    remove(INDICE);
    if (bien && rename(INDICE ".tmp", INDICE) == 0) return;
    ESP_LOGW(ETQ, "no pude apuntar los libros: al encender se mirarán uno a uno");
    for (int i = 0; i < g_n; i++) g_t[i].renglon = -1;
}

// Uno que ha cambiado, en su sitio.
static void apuntar(int i) {
    if (g_t[i].renglon < 0) return;
    FILE *f = fopen(INDICE, "r+b");
    if (!f) return;
    if (fseek(f, (long)(sizeof(cabecera_t) + (size_t)g_t[i].renglon * APUNTE), SEEK_SET) == 0)
        (void)!fwrite(&g_t[i], APUNTE, 1, f);
    fclose(f);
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

// Lo que se va sabiendo mientras se explora.
typedef struct {
    tomo_t *viejos;
    int n_viejos;
    uint32_t *pbm;  // las portadas puestas a mano: la firma de su ruta sin extensión
    int n_pbm;
    bool cambiado;
} explora_t;

// Mete un libro en la lista. `quitar` son los caracteres de extensión que
// sobran del nombre (4 para .txt, 5 para .epub).
static void anotar(explora_t *x, const char *carpeta, const char *nombre, bool es_epub) {
    size_t quitar = es_epub ? 5 : 4;
    tomo_t *t = &g_t[g_n];
    n0_libro_t *b = &t->b;
    memset(t, 0, sizeof(*t));

    if (snprintf(t->origen, sizeof(t->origen), "%s/%s", carpeta, nombre) >=
        (int)sizeof(t->origen)) {
        ESP_LOGW(ETQ, "ruta demasiado larga, me la salto: %s", nombre);
        return;
    }
    t->firma = firma_de(t->origen);
    for (int i = 0; i < x->n_viejos; i++)
        if (x->viejos[i].firma == t->firma && strcmp(x->viejos[i].origen, t->origen) == 0) {
            *t = x->viejos[i];
            g_n++;
            return;
        }

    // Uno nuevo: se mira qué hay de él en la caché.
    x->cambiado = true;
    if (!id_de(nombre, quitar, b->id)) {
        ESP_LOGW(ETQ, "nombre sin nada aprovechable, me lo salto: %s", nombre);
        return;
    }
    t->es_epub = es_epub;

    titulo_de(nombre, quitar, b->titulo, sizeof(b->titulo));
    ficha_guardada(b);

    if (es_epub) {
        // El tamaño que vale es el del TEXTO, no el del .epub: es sobre el
        // texto sobre el que se cuenta el porcentaje leído. Mientras no esté
        // convertido no se sabe, y eso es exactamente lo que hay que decir.
        char cache[224];
        if (!ruta(cache, sizeof(cache), b->id, ".lec")) return;
        long tam = tam_de(cache);
        t->listo = tam > 0;
        // Convertido por un firmware anterior: hay que rehacerlo, pero mientras
        // tanto su tamaño sirve para decir por dónde ibas.
        if (!t->listo && ruta(cache, sizeof(cache), b->id, ".txt")) tam = tam_de(cache);
        b->bytes = tam > 0 ? (uint32_t)tam : 0;
    } else {
        long tam = tam_de(t->origen);
        if (tam <= 0) return;
        b->bytes = (uint32_t)tam;
        t->listo = true;
    }

    b->leido = leer_marca(b->id);
    if (b->bytes && b->leido > b->bytes) b->leido = 0;
    g_n++;
}

static void explorar_carpeta(explora_t *x, const char *carpeta, bool textos) {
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
        if (nom[0] == '.' || len < 5) continue;
        if (epub_es(nom)) anotar(x, carpeta, nom, true);
        else if (textos && strcasecmp(nom + len - 4, ".txt") == 0) anotar(x, carpeta, nom, false);
        else if (strcasecmp(nom + len - 4, ".pbm") == 0 && x->pbm && x->n_pbm < LIBROTECA_MAX) {
            char r[224];
            if (snprintf(r, sizeof(r), "%s/%.*s", carpeta, (int)(len - 4), nom) < (int)sizeof(r)) x->pbm[x->n_pbm++] = firma_de(r);
        }
    }
    closedir(d);
}

static void soltar_tapa(int i) {
    if (!g_t[i].tapa) return;
    free(g_t[i].tapa);
    g_t[i].tapa = NULL;
    g_t[i].tapa_mirada = false;
    g_tapas--;
}

static int por_orden(const void *a, const void *b) {
    return n0_libro_orden(&((const tomo_t *)a)->b, &((const tomo_t *)b)->b);
}

static void explorar(void) {
    for (int i = 0; i < g_n; i++) soltar_tapa(i);
    g_n = g_ultima = 0;
    g_leido = true;
    if (!tarjeta_montada()) return;
    if (!g_t) g_t = heap_caps_calloc(LIBROTECA_MAX, sizeof(*g_t), MALLOC_CAP_SPIRAM);
    if (!g_t) return;
    explora_t x = {.pbm = malloc(LIBROTECA_MAX * sizeof(uint32_t))};
    x.viejos = leer_indice(&x.n_viejos);
    if (!x.viejos) {
        asegurar_cache();
        mudar();
        x.cambiado = true;
    }
    explorar_carpeta(&x, PROPIO, true);
    explorar_carpeta(&x, PUSHED, false);
    for (int i = 0; i < g_n; i++) {
        tomo_t *t = &g_t[i];
        char r[224];
        snprintf(r, sizeof(r), "%.*s", (int)(strrchr(t->origen, '.') - t->origen), t->origen);
        const uint32_t f = firma_de(r);
        bool hay = false;
        for (int k = 0; k < x.n_pbm && !hay; k++) hay = x.pbm[k] == f;
        if (hay != t->pbm) x.cambiado = true;
        t->pbm = hay;
        t->b.portada = t->es_epub || hay;
    }
    if (x.cambiado || g_n != x.n_viejos) escribir_indice();
    free(x.viejos);
    free(x.pbm);
    qsort(g_t, (size_t)g_n, sizeof(*g_t), por_orden);
    ESP_LOGI(ETQ, "%d libro(s) en la tarjeta", g_n);
}

// Deja el libro legible: si es un .epub sin convertir, lo convierte ahora.
// Tarda, y por eso avisa.
static bool preparar(int i) {
    tomo_t *fu = &g_t[i];
    n0_libro_t *b = &fu->b;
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
    apuntar(i);
    return true;
}

static int indice_de(const char *id) {
    for (int i = 0; i < g_n; i++)
        if (strcmp(g_t[i].b.id, id) == 0) return i;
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
    *out = g_t[i].b;
    return N0_OK;
}

const char *libroteca_origen(int i) { return i >= 0 && i < g_n ? g_t[i].origen : NULL; }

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
    if (!g_t[i].listo)
        return g_t[i].fallido ? N0_ERR_ALMACEN : N0_ERR_ESTADO;

    char r[224];
    const char *abrir;
    if (g_t[i].es_epub) {
        if (!ruta(r, sizeof(r), id, ".lec")) return N0_ERR_ARG;
        abrir = r;
    } else {
        abrir = g_t[i].origen;
    }
    FILE *f = fopen(abrir, "rb");
    if (!f) {
        // Han borrado lo convertido: se vuelve a hacer.
        if (g_t[i].es_epub) g_t[i].listo = false;
        return g_t[i].es_epub ? N0_ERR_ESTADO : N0_ERR_NO_ENCONTRADO;
    }
    // Un texto lo ha podido cambiar cualquiera desde un ordenador.
    if (!g_t[i].es_epub && fseek(f, 0, SEEK_END) == 0) {
        const long tam = ftell(f);
        if (tam > 0) g_t[i].b.bytes = (uint32_t)tam;
        if (g_t[i].b.leido > g_t[i].b.bytes) g_t[i].b.leido = 0;
    }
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
    if (g_t[i].b.leido == leido) return N0_OK;
    g_t[i].b.leido = leido;
    g_t[i].marca_sucia = true;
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
        if (!g_t[i].marca_sucia) continue;
        g_t[i].marca_sucia = false;  // si falla, el siguiente pase lo reintenta
        if (!ruta(r, sizeof(r), g_t[i].b.id, ".pos") ||
            !escribir_numero(r, (unsigned long)g_t[i].b.leido))
            ESP_LOGW(ETQ, "no pude guardar por dónde ibas en %s", g_t[i].b.id);
        apuntar(i);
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

// Sitio para la portada `i`. Si no caben más, se suelta la que quede más lejos.
static uint8_t *pedir_tapa(int i) {
    if (g_tapas >= TAPAS_MAX) {
        int lejos = -1;
        for (int k = 0; k < g_n; k++)
            if (g_t[k].tapa && k != i && (lejos < 0 || abs(k - g_ultima) > abs(lejos - g_ultima))) lejos = k;
        if (lejos >= 0) soltar_tapa(lejos);
    }
    uint8_t *p = heap_caps_malloc(N0_PORTADA_BYTES, MALLOC_CAP_SPIRAM);
    return p ? p : malloc(N0_PORTADA_BYTES);
}

static void poner_tapa(int i, uint8_t *p) {
    soltar_tapa(i);
    g_t[i].tapa = p;
    g_tapas++;
}

// LA PORTADA QUE TRAE EL LIBRO. Sacarla es descomprimir una imagen de medio mega y
// tarda uno o dos segundos, así que aquí solo se mira si ya está hecha; si no,
// queda apuntada y la saca libroteca_tapas() cuando el aparato no esté a otra cosa.
static n0_err_t tapa_del_libro(int i, uint8_t *bits, int16_t ancho, int16_t alto) {
    tomo_t *fu = &g_t[i];
    if (!fu->es_epub || fu->sin_tapa) return N0_ERR_NO_ENCONTRADO;
    if (ancho != N0_PORTADA_ANCHO || alto != N0_PORTADA_ALTO) return N0_ERR_ARG;
    char r[224];
    if (!ruta(r, sizeof(r), g_t[i].b.id, ".tp1")) return N0_ERR_ARG;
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

static n0_err_t traer_tapa(int i);

bool libroteca_tapa_pendiente(void) {
    for (int i = 0; i < g_n; i++)
        if (g_t[i].tapa_pedida) return true;
    return false;
}

void libroteca_tapa_sacar(void) {
    int i = 0;
    while (i < g_n && !g_t[i].tapa_pedida) i++;
    if (i == g_n) return;
    tomo_t *fu = &g_t[i];
    n0_libro_t *b = &fu->b;
    fu->tapa_pedida = false;
    // Puede estar hecha de otro día, y que solo falte traerla.
    if (traer_tapa(i) == N0_OK) return;
    const bool falta = fu->tapa_pedida;
    fu->tapa_pedida = false;
    if (!falta) {
        fu->sin_tapa = true;
        return;
    }
    char r[224], tmp[224];
    if (!ruta(r, sizeof(r), b->id, ".tp1") || !ruta(tmp, sizeof(tmp), b->id, ".tap")) return;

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
        uint8_t *p = pedir_tapa(i);
        if (p) poner_tapa(i, memcpy(p, bits, N0_PORTADA_BYTES));
        fu->sin_tapa = !p;
    } else {
        fu->sin_tapa = true;
    }
    free(bits);
    free(ficha.imagen);

    if (leido && ficha.titulo[0] && ruta(r, sizeof(r), b->id, ".tit")) {
        escribir_ficha(r, ficha.titulo, ficha.autor);
        ficha_guardada(b);
        apuntar(i);
    }
}

static n0_err_t portada_del_disco(int i, uint8_t *bits, int16_t ancho, int16_t alto) {
    // La portada se busca AL LADO DEL LIBRO, no en la caché: es algo que pone
    // quien tiene la tarjeta, junto al fichero que ha copiado, y ahí es donde
    // se le ocurre ponerla.
    char r[240];
    const char *id = g_t[i].b.id;
    const char *o = g_t[i].origen;
    const char *punto = strrchr(o, '.');
    int corte = punto ? (int)(punto - o) : (int)strlen(o);
    if (snprintf(r, sizeof(r), "%.*s.pbm", corte, o) >= (int)sizeof(r))
        return N0_ERR_ARG;
    // La puesta a mano manda. Si no hay, la que trae el libro. Se mira la marca y no el disco:
    // buscar lo que no está es leer la carpeta entera.
    FILE *f = g_t[i].pbm ? fopen(r, "rb") : NULL;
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
    if (g_t[i].tapa) return N0_OK;
    uint8_t *p = pedir_tapa(i);
    if (!p) return N0_ERR_CUOTA;
    n0_err_t e = portada_del_disco(i, p, N0_PORTADA_ANCHO, N0_PORTADA_ALTO);
    if (e == N0_OK) poner_tapa(i, p);
    else free(p);
    return e;
}

bool libroteca_adelantar(void) {
    if (!tarjeta_montada()) return false;
    for (int k = 0; k < 2 * TAPAS_CERCA; k++) {
        const int i = g_ultima + (k & 1 ? -(k / 2 + 1) : k / 2 + 1);
        if (i < 0 || i >= g_n || g_t[i].tapa || g_t[i].tapa_mirada || g_t[i].sin_tapa) continue;
        const n0_err_t e = traer_tapa(i);
        g_t[i].tapa_mirada = true;
        // Las que no estén hechas se sacan cuando la estantería las enseñe, no todas ya.
        g_t[i].tapa_pedida = false;
        if (e != N0_OK && e != N0_ERR_ESTADO) g_t[i].sin_tapa = true;
        return true;
    }
    return false;
}

void libroteca_calentar(void) {
    asegurar();
    while (libroteca_adelantar()) {}
    if (g_n > 0 && !g_t[0].tapa) {
        (void)traer_tapa(0);
        g_t[0].tapa_pedida = false;
    }
    int letra;
    (void)libroteca_letra(NULL, &letra, false);
    ESP_LOGI(ETQ, "%d portada(s) en memoria", g_tapas);
}

// SOLO MIRA LA MEMORIA. La que falte queda apuntada para libroteca_tapa_sacar().
n0_err_t libroteca_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                           int16_t alto) {
    (void)c;
    if (!id || !bits || ancho != N0_PORTADA_ANCHO || alto != N0_PORTADA_ALTO) return N0_ERR_ARG;
    int i = indice_de(id);
    if (i < 0) return N0_ERR_NO_ENCONTRADO;
    g_ultima = i;
    if (g_t[i].tapa) {
        memcpy(bits, g_t[i].tapa, N0_PORTADA_BYTES);
        return N0_OK;
    }
    if (g_t[i].sin_tapa) return N0_ERR_NO_ENCONTRADO;
    // Lo que se pidió en páginas por las que ya se ha pasado de largo no corre prisa.
    for (int k = 0; k < g_n; k++)
        if (abs(k - i) >= TAPAS_CERCA) g_t[k].tapa_pedida = false;
    g_t[i].tapa_pedida = true;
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
    if (i >= 0) g_t[i].marca_sucia = false;  // que no la vuelva a escribir libroteca_guardar()
    for (size_t k = 0; k < sizeof(SUYOS) / sizeof(SUYOS[0]); k++)
        if (ruta(r, sizeof(r), id, SUYOS[k])) remove(r);
    return true;
}

void libroteca_releer(void) {
    libroteca_guardar();
    explorar();
    libroteca_calentar();
}

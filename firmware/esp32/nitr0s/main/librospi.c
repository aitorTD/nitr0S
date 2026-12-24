// librospi — ver librospi.h.
//
// EL HASH VA EN EL NOMBRE: «Moby Dick ~a1b2c3d4.epub». Así se sabe cuáles son de la Pi sin
// llevar ninguna lista aparte, y el mismo título subido otra vez, corregido, es otro fichero
// y no hereda la conversión del viejo.
#include "librospi.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "esp_heap_caps.h"
#include "esp_log.h"

#include "../../../nucleo/almacen.h"
#include "../../../nucleo/sha256.h"
#include "libroteca.h"
#include "red.h"
#include "tarjeta.h"

static const char *ETQ = "librospi";

#define PROPIO TARJETA_RAIZ "/nitr0s/libros"
#define CACHE TARJETA_RAIZ "/nitr0s/cache"
#define MEDIAS ".par"
#define LISTA CACHE "/libros.lis"
#define LISTA_MAX (64u * 1024)  // la más larga posible, con todos los títulos enteros, son 45 KB
#define ASENTAR (256u * 1024)  // cada cuánto se asienta lo bajado: es lo más que se pierde

typedef struct {
    FILE *f;
    uint32_t off, tope, asentado;
    bool lleno, corta;
    bool (*prisa)(void);
} bajada_t;

static bool hay_prisa(bool (*prisa)(void)) { return prisa && prisa(); }

// La lista, y lo que hay que buscar en ella muchas veces: el principio de cada hash.
typedef struct {
    uint8_t *v;
    size_t n;
    uint32_t cortos[LIBROTECA_MAX];
    bool esta[LIBROTECA_MAX];
    int cuantos;
} lista_t;

static long mide(const char *ruta) {
    struct stat st;
    return stat(ruta, &st) == 0 ? (long)st.st_size : -1;
}

// Un nombre que valga en cualquier FAT, sin tildes: el título de verdad se guarda aparte.
static void nombre_de(const n0_libro_pi_t *l, char *dst, size_t cap) {
    static const char LATINAS[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo-ouuuuyty";
    char t[N0_LIBRO_TITULO];
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)l->titulo; *p && n + 1 < sizeof(t); p++) {
        char c = (char)*p;
        if (*p == 0xC3 && p[1] >= 0x80 && p[1] < 0xC0) c = LATINAS[*++p - 0x80];
        else if (*p >= 0x80) {
            while ((p[1] & 0xC0) == 0x80) p++;
            c = '_';
        } else if (*p < 0x20 || strchr("\"*/:<>?\\|~", c)) c = '_';
        t[n++] = c;
    }
    while (n && (t[n - 1] == ' ' || t[n - 1] == '.')) n--;
    t[n] = 0;
    // El punto de delante lo escondería.
    snprintf(dst, cap, "%s ~%.8s.%s", t[0] == '.' || !t[0] ? "Libro" : t, l->hash, l->epub ? "epub" : "txt");
}

// ¿Es un fichero que puso esto? Y de qué libro.
static bool nuestro(const char *nombre, char corto[9]) {
    const char *punto = strrchr(nombre, '.');
    if (!punto || punto - nombre < 9 || punto[-9] != '~') return false;
    if (strcmp(punto, ".epub") != 0 && strcmp(punto, ".txt") != 0) return false;
    memcpy(corto, punto - 8, 8);
    corto[8] = 0;
    return strspn(corto, "0123456789abcdef") == 8;
}

static uint32_t corto_de(const char *hash) {
    char c[9];
    memcpy(c, hash, 8);
    c[8] = 0;
    return (uint32_t)strtoul(c, NULL, 16);
}

static int cual_es(const lista_t *l, const char *hash) {
    const uint32_t c = corto_de(hash);
    for (int i = 0; i < l->cuantos; i++)
        if (l->cortos[i] == c) return i;
    return -1;
}

// Repasa una carpeta: apunta los de la lista que ya están, y junta en `sobran` los que no están
// en ella. De ahí en adelante se borra, que hacerlo mientras se recorre no es de fiar en una FAT.
enum { SOBRAN = 32, NOMBRE = 256 };
static int repasar(const char *carpeta, bool medias, lista_t *l, char (*sobran)[NOMBRE]) {
    DIR *d = opendir(carpeta);
    if (!d) return 0;
    int n = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;) {
        char corto[9];
        int k;
        if (medias) {
            if (strlen(e->d_name) != 64 + sizeof(MEDIAS) - 1 || strcmp(e->d_name + 64, MEDIAS) != 0) continue;
            k = cual_es(l, e->d_name);
        } else {
            if (!nuestro(e->d_name, corto)) continue;
            k = cual_es(l, corto);
            if (k >= 0) l->esta[k] = true;
        }
        if (k < 0 && n < SOBRAN && strlen(e->d_name) < NOMBRE) strcpy(sobran[n++], e->d_name);
    }
    closedir(d);
    return n;
}

static bool trozo(void *ctx, const uint8_t *b, size_t n) {
    bajada_t *d = ctx;
    if (n > d->tope - d->off) return false;
    if (fwrite(b, 1, n, d->f) != n) {
        d->lleno = true;
        return false;
    }
    d->off += (uint32_t)n;
    if (d->off - d->asentado >= ASENTAR) {
        d->asentado = d->off;
        if (fflush(d->f) != 0 || fsync(fileno(d->f)) != 0) d->lleno = true;
    }
    d->corta = hay_prisa(d->prisa);
    return !d->corta && !d->lleno;
}

static bool cuadra(const uint8_t h[N0_SHA256_LEN], const char *hash) {
    char hx[2 * N0_SHA256_LEN + 1];
    for (int i = 0; i < N0_SHA256_LEN; i++) snprintf(hx + 2 * i, 3, "%02x", h[i]);
    return strcmp(hx, hash) == 0;
}

typedef enum { ENTERO, OTRA_COSA, A_MEDIAS } comprobado_t;

static comprobado_t comprobar(const char *ruta, const n0_libro_pi_t *l, bool (*prisa)(void)) {
    enum { TROZO = 8192 };
    uint8_t *b = malloc(TROZO);
    FILE *f = b ? fopen(ruta, "rb") : NULL;
    comprobado_t como = A_MEDIAS;
    if (f) {
        n0_sha256_t s;
        n0_sha256_init(&s);
        size_t n;
        while ((n = fread(b, 1, TROZO, f)) > 0 && !hay_prisa(prisa)) n0_sha256_add(&s, b, n);
        if (n == 0 && !ferror(f)) {
            uint8_t h[N0_SHA256_LEN];
            n0_sha256_fin(&s, h);
            como = cuadra(h, l->hash) ? ENTERO : OTRA_COSA;
        }
        fclose(f);
    }
    free(b);
    return como;
}

static bool bajar(const n0_libro_pi_t *l, const char *nombre, bool (*prisa)(void)) {
    char medias[160], ruta[96];
    snprintf(medias, sizeof(medias), "%s/%s" MEDIAS, CACHE, l->hash);
    snprintf(ruta, sizeof(ruta), "/v1/content/%s", l->hash);
    long hay = mide(medias);
    if (hay > (long)l->tamano) hay = 0;
    bajada_t d = {.off = hay > 0 ? (uint32_t)hay : 0, .tope = l->tamano, .prisa = prisa};
    ESP_LOGI(ETQ, "«%s», desde el byte %u de %u", nombre, (unsigned)d.off, (unsigned)d.tope);
    // Si se corta, se sigue; si no avanza, se deja para otro día.
    for (bool vacio = false; d.off < d.tope;) {
        const uint32_t antes = d.asentado = d.off;
        d.f = fopen(medias, d.off ? "ab" : "wb");
        if (!d.f) return false;
        int http = 0;
        red_bajar_flujo(ruta, d.off, trozo, &d, &http);
        if (fclose(d.f) != 0) d.lleno = true;
        if (d.lleno) {
            ESP_LOGE(ETQ, "no cabe en la tarjeta, o no se deja escribir");
            remove(medias);
            return false;
        }
        if (d.corta || hay_prisa(prisa)) return false;
        if (d.off > antes) continue;
        // Un servidor que no sabe seguir por la mitad: desde el principio, una vez.
        if (d.off == 0 || vacio || (http != 200 && http != 416)) {
            ESP_LOGW(ETQ, "se queda en %u de %u (HTTP %d)", (unsigned)d.off, (unsigned)d.tope, http);
            return false;
        }
        vacio = true;
        d.off = 0;
    }
    switch (comprobar(medias, l, prisa)) {
        case A_MEDIAS: return false;
        case OTRA_COSA:
            ESP_LOGE(ETQ, "lo que ha llegado no es «%s»: se vuelve a bajar", nombre);
            remove(medias);
            return false;
        case ENTERO: break;
    }
    return libroteca_poner(medias, nombre, l->titulo, l->autor);
}

// La lista: la que se guardó la última vez, si sigue siendo la misma, o la de la Pi.
static bool traer_lista(const char *hash, lista_t *l) {
    uint8_t h[N0_SHA256_LEN];
    FILE *f = fopen(LISTA, "rb");
    if (f) {
        l->n = fread(l->v, 1, LISTA_MAX, f);
        fclose(f);
        n0_sha256(l->v, l->n, h);
    }
    if (!f || !cuadra(h, hash)) {
        char ruta[96];
        int http = 0;
        l->n = 0;
        snprintf(ruta, sizeof(ruta), "/v1/content/%s", hash);
        if (red_bajar(ruta, l->v, LISTA_MAX, &l->n, &http) != 0 || http != 200) {
            ESP_LOGW(ETQ, "no llega la lista de libros (HTTP %d)", http);
            return false;
        }
        n0_sha256(l->v, l->n, h);
        if (!cuadra(h, hash)) {
            ESP_LOGE(ETQ, "la lista de libros ha llegado mal");
            return false;
        }
        f = fopen(LISTA, "wb");
        if (f) {
            fwrite(l->v, 1, l->n, f);
            fclose(f);
        }
    }
    // De una versión que no se conoce no se saca nada, y menos que se han quitado todos.
    if (l->n == 0 || l->v[0] != 1) return false;
    n0_libro_pi_t b;
    size_t va = 0;
    while (l->cuantos < LIBROTECA_MAX && n0_libro_pi_leer(l->v, l->n, &va, &b)) l->cortos[l->cuantos++] = corto_de(b.hash);
    return l->cuantos == LIBROTECA_MAX || va == l->n || l->n == 1;
}

static int al_dia(const char *hash, lista_t *l, char (*sobran)[NOMBRE], bool (*prisa)(void)) {
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    mkdir(PROPIO, 0777);
    mkdir(CACHE, 0777);
    if (!traer_lista(hash, l)) return 0;
    int que = 0;
    char ruta[NOMBRE + sizeof(PROPIO) + 1];
    for (int n = SOBRAN; n == SOBRAN;) {
        n = repasar(PROPIO, false, l, sobran);
        for (int i = 0; i < n; i++) {
            if (hay_prisa(prisa)) return que;
            ESP_LOGI(ETQ, "«%s» ya no está en el panel: fuera", sobran[i]);
            if (libroteca_quitar(sobran[i])) que = LIBROSPI_ESTANTE;
            else n = 0;  // no se deja: otro día
        }
    }
    for (int i = repasar(CACHE, true, l, sobran); i-- > 0;) {
        snprintf(ruta, sizeof(ruta), "%s/%s", CACHE, sobran[i]);
        remove(ruta);
    }

    n0_libro_pi_t b;
    char nombre[N0_LIBRO_TITULO + 96];
    size_t va = 0;
    for (int i = 0; i < l->cuantos && !hay_prisa(prisa) && n0_libro_pi_leer(l->v, l->n, &va, &b); i++) {
        if (l->esta[i]) continue;
        nombre_de(&b, nombre, sizeof(nombre));
        if (bajar(&b, nombre, prisa)) que = LIBROSPI_ESTANTE;
    }
    return que;
}

int librospi_poner_al_dia(bool (*prisa)(void)) {
    char hash[65];
    if (!tarjeta_montada() || !n0_almacen_libros_pi(hash)) return 0;
    lista_t *l = heap_caps_calloc(1, sizeof(*l) + LISTA_MAX, MALLOC_CAP_SPIRAM);
    char(*sobran)[NOMBRE] = heap_caps_malloc((size_t)SOBRAN * NOMBRE, MALLOC_CAP_SPIRAM);
    int que = 0;
    if (l && sobran) {
        l->v = (uint8_t *)(l + 1);
        que = al_dia(hash, l, sobran, prisa);
    }
    free(l);
    free(sobran);
    if (que & LIBROSPI_ESTANTE) libroteca_releer();
    if (librospi_contar()) que |= LIBROSPI_DICHO;
    return que;
}

bool librospi_contar(void) {
    if (!tarjeta_montada()) return false;
    int cuantos = 0;
    if (libroteca_n(NULL, &cuantos) != N0_OK) return false;
    uint8_t *v = malloc(N0_MAX_VALOR);
    if (!v) return false;
    bool nuevo = false;
    int i = 0;
    for (int pagina = 0; pagina < N0_ESTANTE_PAGINAS; pagina++) {
        size_t n = 0;
        v[n++] = 1;
        n0_libro_t b;
        for (; i < cuantos && n + N0_ESTANTE_LIBRO <= N0_MAX_VALOR && libroteca_info(NULL, i, &b) == N0_OK; i++) {
            // De los de la Pi, además, cuál es: el panel lo junta con el que se subió.
            uint8_t hash[4] = {0};
            const char *de = libroteca_origen(i);
            char corto[9];
            if (de && !strncmp(de, PROPIO "/", sizeof(PROPIO)) && nuestro(de + sizeof(PROPIO), corto)) {
                const uint32_t h = corto_de(corto);
                for (int k = 0; k < 4; k++) hash[k] = (uint8_t)(h >> (24 - 8 * k));
            }
            n += n0_estante_libro(v + n, &b, hash);
        }
        if (n0_almacen_estante(pagina, v, n)) nuevo = true;
    }
    if (i < cuantos) ESP_LOGW(ETQ, "al panel se le dicen %d libros de %d", i, cuantos);
    free(v);
    return nuevo;
}

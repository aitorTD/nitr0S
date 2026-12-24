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
#define ASENTAR (256u * 1024)  // cada cuánto se asienta lo bajado: es lo más que se pierde

typedef struct {
    FILE *f;
    uint32_t off, tope, asentado;
    bool lleno, corta;
    bool (*prisa)(void);
} bajada_t;

static bool hay_prisa(bool (*prisa)(void)) { return prisa && prisa(); }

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

static bool esta_en_la_lista(const char *hash, size_t n) {
    n0_libro_pi_t l;
    for (int i = 0; n0_almacen_libro_pi(i, &l); i++)
        if (strncmp(l.hash, hash, n) == 0) return true;
    return false;
}

// El primero que sobra de una carpeta. De uno en uno, que borrar mientras se recorre no es
// de fiar en una FAT.
static bool sobra(const char *carpeta, bool medias, char *nombre, size_t cap) {
    DIR *d = opendir(carpeta);
    if (!d) return false;
    bool hay = false;
    for (struct dirent *e; !hay && (e = readdir(d)) != NULL;) {
        char corto[9];
        if (medias) hay = strlen(e->d_name) == 64 + sizeof(MEDIAS) - 1 && !strcmp(e->d_name + 64, MEDIAS) && !esta_en_la_lista(e->d_name, 64);
        else hay = nuestro(e->d_name, corto) && !esta_en_la_lista(corto, 8);
        if (hay) hay = (size_t)snprintf(nombre, cap, "%s", e->d_name) < cap;
    }
    closedir(d);
    return hay;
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
            char hx[2 * N0_SHA256_LEN + 1];
            n0_sha256_fin(&s, h);
            for (int i = 0; i < N0_SHA256_LEN; i++) snprintf(hx + 2 * i, 3, "%02x", h[i]);
            como = strcmp(hx, l->hash) == 0 ? ENTERO : OTRA_COSA;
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

int librospi_poner_al_dia(bool (*prisa)(void)) {
    if (!tarjeta_montada() || !n0_almacen_libros_pi_hay()) return 0;
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    mkdir(PROPIO, 0777);
    mkdir(CACHE, 0777);
    int que = 0;
    char nombre[N0_LIBRO_TITULO + 96], ruta[sizeof(nombre) + sizeof(PROPIO)];
    for (int i = 0; i < 64 && sobra(PROPIO, false, nombre, sizeof(nombre)); i++) {
        ESP_LOGI(ETQ, "«%s» ya no está en el panel: fuera", nombre);
        if (!libroteca_quitar(nombre)) break;
        que |= LIBROSPI_ESTANTE;
    }
    for (int i = 0; i < 64 && sobra(CACHE, true, nombre, sizeof(nombre)); i++) {
        snprintf(ruta, sizeof(ruta), "%s/%s", CACHE, nombre);
        if (remove(ruta) != 0) break;
    }

    uint8_t tiene[N0_LIBROS_PI_MAX * 8];
    int n = 0;
    n0_libro_pi_t l;
    for (int i = 0; n0_almacen_libro_pi(i, &l); i++) {
        nombre_de(&l, nombre, sizeof(nombre));
        snprintf(ruta, sizeof(ruta), "%s/%s", PROPIO, nombre);
        bool esta = mide(ruta) == (long)l.tamano;
        if (!esta && !hay_prisa(prisa) && bajar(&l, nombre, prisa)) {
            esta = true;
            que |= LIBROSPI_ESTANTE;
        }
        if (esta) memcpy(tiene + 8 * n++, l.corto, 8);
    }
    if (n0_almacen_libros_pi_tengo(tiene, n)) que |= LIBROSPI_DICHO;
    if (que & LIBROSPI_ESTANTE) libroteca_releer();
    if (librospi_contar()) que |= LIBROSPI_DICHO;
    return que;
}

_Static_assert(1 + LIBROTECA_MAX * (N0_ESTANTE_LIBRO - 2) <= N0_MAX_VALOR, "la estantería no cabe en un valor");

bool librospi_contar(void) {
    if (!tarjeta_montada()) return false;
    int cuantos = 0;
    if (libroteca_n(NULL, &cuantos) != N0_OK) return false;
    uint8_t *v = malloc(1 + (size_t)cuantos * N0_ESTANTE_LIBRO);
    if (!v) return false;
    size_t n = 0;
    v[n++] = 1;
    n0_libro_t b;
    for (int i = 0; i < cuantos && libroteca_info(NULL, i, &b) == N0_OK; i++) {
        // De los de la Pi, además, cuál es: el panel lo junta con el que se subió.
        uint8_t hash[4] = {0};
        const char *de = libroteca_origen(i);
        char corto[9];
        if (de && !strncmp(de, PROPIO "/", sizeof(PROPIO)) && nuestro(de + sizeof(PROPIO), corto)) {
            const unsigned long h = strtoul(corto, NULL, 16);
            for (int k = 0; k < 4; k++) hash[k] = (uint8_t)(h >> (24 - 8 * k));
        }
        n += n0_estante_libro(v + n, &b, hash);
    }
    const bool nuevo = n0_almacen_estante(v, n);
    free(v);
    return nuevo;
}

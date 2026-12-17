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

#include "esp_log.h"
#include "libroteca.h"
#include "tarjeta.h"

static const char *ETQ = "libros";

#define DIRECTORIO TARJETA_RAIZ "/nitr0s/libros"

static n0_libro_t g_libros[LIBROTECA_MAX];
static int g_n;
static bool g_leido;

// Compone una ruta: DIRECTORIO/<id><ext>. Devuelve false si no cabe, que es
// mejor que componer una ruta a medias y abrir otro fichero.
static bool ruta(char *dst, size_t tope, const char *id, const char *ext) {
    int n = snprintf(dst, tope, "%s/%s%s", DIRECTORIO, id, ext);
    return n > 0 && (size_t)n < tope;
}

static bool existe(const char *id, const char *ext) {
    char r[160];
    if (!ruta(r, sizeof(r), id, ext)) return false;
    FILE *f = fopen(r, "rb");
    if (!f) return false;
    fclose(f);
    return true;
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
static void titulo_de(const char *nombre, char *dst, size_t tope) {
    size_t n = 0;
    for (const char *p = nombre; *p && n + 1 < tope; p++) {
        if (p[0] == '.' && (strcmp(p, ".txt") == 0)) break;
        dst[n++] = (*p == '_') ? ' ' : *p;
    }
    dst[n] = 0;
}

static void explorar(void) {
    g_n = 0;
    g_leido = true;
    if (!tarjeta_montada()) return;

    DIR *d = opendir(DIRECTORIO);
    if (!d) {
        ESP_LOGI(ETQ, "no hay %s en la tarjeta", DIRECTORIO);
        return;
    }
    struct dirent *e;
    while ((e = readdir(d)) != NULL && g_n < LIBROTECA_MAX) {
        const char *nom = e->d_name;
        size_t len = strlen(nom);
        if (len < 5 || strcmp(nom + len - 4, ".txt") != 0) continue;

        n0_libro_t *b = &g_libros[g_n];
        memset(b, 0, sizeof(*b));
        // El id es el nombre sin «.txt». Si no cabe se salta el libro: un id
        // recortado abriría el fichero equivocado al pedir su texto.
        if (len - 4 >= N0_LIBRO_ID) {
            ESP_LOGW(ETQ, "nombre demasiado largo, me lo salto: %s", nom);
            continue;
        }
        memcpy(b->id, nom, len - 4);
        b->id[len - 4] = 0;
        titulo_de(nom, b->titulo, sizeof(b->titulo));

        char r[160];
        if (!ruta(r, sizeof(r), b->id, ".txt")) continue;
        FILE *f = fopen(r, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long tam = ftell(f);
        fclose(f);
        if (tam <= 0) continue;
        b->bytes = (uint32_t)tam;
        b->leido = leer_marca(b->id);
        if (b->leido > b->bytes) b->leido = 0;
        b->portada = existe(b->id, ".pbm");
        g_n++;
    }
    closedir(d);
    ESP_LOGI(ETQ, "%d libro(s) en la tarjeta", g_n);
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

n0_err_t libroteca_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope,
                         uint32_t *puestos) {
    (void)c;
    if (!id || !buf || tope == 0) return N0_ERR_ARG;
    char r[160];
    if (!ruta(r, sizeof(r), id, ".txt")) return N0_ERR_ARG;
    FILE *f = fopen(r, "rb");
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
    char r[160];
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
    char r[160];
    if (!ruta(r, sizeof(r), id, ".pbm")) return N0_ERR_ARG;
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

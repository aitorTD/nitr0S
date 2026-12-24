// Los libros que se suben al panel: que bajen enteros aunque se corte, que se quiten, y que
// no se toque ni uno que no haya puesto la Pi. La tarjeta es una carpeta de este ordenador.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../esp32/nitr0s/main/librospi.h"
#include "../esp32/nitr0s/main/libroteca.h"
#include "../esp32/nitr0s/main/red.h"
#include "../esp32/nitr0s/main/tarjeta.h"
#include "../nucleo/almacen.h"
#include "../nucleo/sha256.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "miniz.h"

// Los libros de prueba van sin comprimir.
tinfl_status tinfl_decompress(tinfl_decompressor *r, const uint8_t *a, size_t *b, uint8_t *c,
                              uint8_t *d, size_t *e, const uint32_t f) {
    (void)r; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
    return TINFL_STATUS_FAILED;
}
void *heap_caps_malloc(size_t n, uint32_t donde) { (void)donde; return malloc(n); }
void *heap_caps_calloc(size_t k, size_t n, uint32_t donde) { (void)donde; return calloc(k, n); }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t) { (void)t; return 0; }

static int comprobaciones, fallos;
#define COMPRUEBA(c, ...)                                                     \
    do {                                                                      \
        comprobaciones++;                                                     \
        if (!(c)) {                                                           \
            fallos++;                                                         \
            printf("FALLO %s:%d: ", __FILE__, __LINE__);                      \
            printf(__VA_ARGS__);                                              \
            printf("\n");                                                     \
        }                                                                     \
    } while (0)

bool tarjeta_montada(void) { return true; }

// --- La Pi -----------------------------------------------------------------------------
typedef struct {
    const char *titulo, *autor;
    uint8_t *b;
    uint32_t n;
    bool epub;
    char hash[65];
} suyo_t;
static suyo_t g_pi[4];
static uint8_t g_lista[64 * 1024];  // la lista, y su hash
static size_t g_n_lista;
static char g_hash_lista[65];
static int g_listas;  // cuántas veces se ha pedido
static int g_peticiones, g_corte, g_codigo;  // g_corte: a los cuántos bytes se corta la red
static uint32_t g_desde;
static bool g_malo;
static int g_prisa = -1;  // a las cuántas veces que se pregunta

static bool prisa(void) { return g_prisa >= 0 && g_prisa-- == 0 ? (g_prisa = 0, true) : false; }

int red_bajar_flujo(const char *ruta, uint32_t desde, bool (*f)(void *, const uint8_t *, size_t), void *ctx, int *http) {
    g_peticiones++;
    g_desde = desde;
    *http = 404;
    if (g_codigo) return *http = g_codigo, 0;
    for (int i = 0; i < 4; i++) {
        if (!g_pi[i].b || strcmp(ruta + strlen("/v1/content/"), g_pi[i].hash) != 0) continue;
        *http = desde ? 206 : 200;
        uint32_t enviado = 0;
        for (uint32_t o = desde; o < g_pi[i].n;) {
            uint8_t t[4096];
            uint32_t k = g_pi[i].n - o < sizeof(t) ? g_pi[i].n - o : (uint32_t)sizeof(t);
            memcpy(t, g_pi[i].b + o, k);
            if (g_malo) t[0] ^= 1;
            if (g_corte && enviado + k > (uint32_t)g_corte) return -1;
            if (!f(ctx, t, k)) return -1;
            o += k;
            enviado += k;
        }
        return 0;
    }
    return 0;
}

int red_bajar(const char *ruta, uint8_t *resp, size_t cap, size_t *n, int *http) {
    g_listas++;
    *http = 404;
    if (strcmp(ruta + strlen("/v1/content/"), g_hash_lista) != 0 || g_n_lista > cap) return 0;
    *http = 200;
    memcpy(resp, g_lista, *n = g_n_lista);
    if (g_malo) resp[0] ^= 2;
    return 0;
}

static void en_hexa(const uint8_t h[32], char *hx) {
    for (int k = 0; k < 32; k++) snprintf(hx + 2 * k, 3, "%02x", h[k]);
}

static void poner(int i, const char *titulo, const char *autor, bool epub, uint8_t *b, uint32_t n) {
    uint8_t h[32];
    g_pi[i] = (suyo_t){.titulo = titulo, .autor = autor, .epub = epub, .b = b, .n = n};
    n0_sha256(b, n, h);
    en_hexa(h, g_pi[i].hash);
}

static n0_almacen_t g_al;
static uint64_t g_lam;
static void op_de_la_pi(n0_op_kind_t que, uint16_t campo, const uint8_t *v, uint16_t n) {
    static n0_op_t op;
    static uint8_t buf[8192];
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = que;
    op.autor = 1;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = ++g_lam;
    op.version_campo = que == N0_OP_FIJAR ? g_lam : 0;
    op.tipo_entidad = 90;
    op.entidad = (n0_entidad_t){1, 1};
    op.campo = campo;
    op.n_valor = n;
    if (n) memcpy(op.valor, v, n);
    n0_almacen_recibir(&g_al, buf, n0_op_codificar(buf, sizeof(buf), &op));
}

static size_t uno_mas(uint8_t *v, size_t n, const char *titulo, const char *autor, bool epub, uint32_t mide, const char *hash) {
    v[n++] = epub ? 1 : 2;
    for (int k = 24; k >= 0; k -= 8) v[n++] = (uint8_t)(mide >> k);
    for (int k = 0; k < 32; k++) {
        unsigned x;
        sscanf(hash + 2 * k, "%2x", &x);
        v[n++] = (uint8_t)x;
    }
    const char *t[] = {titulo, autor};
    for (int k = 0; k < 2; k++) {
        v[n++] = (uint8_t)strlen(t[k]);
        memcpy(v + n, t[k], strlen(t[k]));
        n += strlen(t[k]);
    }
    return n;
}

static void publicar(size_t n) {
    uint8_t h[32];
    g_n_lista = n;
    n0_sha256(g_lista, n, h);
    en_hexa(h, g_hash_lista);
    op_de_la_pi(N0_OP_FIJAR, 3, h, 32);
}

static void anunciar(void) {
    size_t n = 0;
    g_lista[n++] = 1;
    for (int i = 0; i < 4; i++) {
        const suyo_t *s = &g_pi[i];
        if (!s->b) continue;
        n = uno_mas(g_lista, n, s->titulo, s->autor, s->epub, s->n, s->hash);
    }
    publicar(n);
}

// --- La tarjeta ----------------------------------------------------------------------------
static void escribe(const char *r, const void *b, size_t n) {
    FILE *f = fopen(r, "wb");
    if (!f || fwrite(b, 1, n, f) != n || fclose(f) != 0) {
        perror(r);
        exit(1);
    }
}
static long mide(const char *r) {
    struct stat st;
    return stat(r, &st) == 0 ? (long)st.st_size : -1;
}
static int hay(const char *titulo, n0_libro_t *out) {
    int n = 0;
    libroteca_n(NULL, &n);
    for (int i = 0; i < n; i++)
        if (libroteca_info(NULL, i, out) == N0_OK && strcmp(out->titulo, titulo) == 0) return i;
    return -1;
}
// Lo que se le ha dicho al panel: el porcentaje de un libro, por su título o, si es de la Pi,
// por su hash; o -1 si no está. Con los dos a NULL, cuántos de la Pi hay.
static int contado(const char *titulo, const char *hash) {
    int suyos = 0;
    const n0_ent_t *e = n0_fusion_entidad(&g_al.fus, (n0_entidad_t){N0_CREADOR_AJUSTES, N0_ESTANTE});
    for (uint16_t campo = 1; e && campo <= N0_ESTANTE_PAGINAS; campo++) {
        uint16_t n = 0;
        const uint8_t *v = n0_ent_valor(&g_al.fus, e, campo, &n);
        for (size_t o = 1; v && o + 6 < n;) {
            const uint8_t *b = v + o;
            char hx[9];
            snprintf(hx, sizeof(hx), "%02x%02x%02x%02x", b[1], b[2], b[3], b[4]);
            const bool suyo = strcmp(hx, "00000000") != 0;
            suyos += suyo;
            if (hash && suyo && !strncmp(hx, hash, 8)) return b[5] == 0 ? b[0] : -2;
            if (titulo && !suyo && b[5] == strlen(titulo) && !memcmp(b + 6, titulo, b[5])) return b[0];
            o += 6 + (size_t)b[5];
            o += 1 + (size_t)v[o];
        }
    }
    return titulo || hash ? -1 : suyos;
}
static int dichos(void) { return contado(NULL, NULL); }

// Lo que deja en la tarjeta un libro que ya estaba con la 0.9.24, suelto en la caché.
static void de_antes(const char *id, const char *ext, const char *que) {
    char r[256];
    snprintf(r, sizeof(r), "%s/nitr0s/cache/%s%s", TARJETA_RAIZ, id, ext);
    escribe(r, que, strlen(que));
}

static n0_dueno_t dueno_de_todos(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

int main(void) {
    static uint8_t log[64 * 1024], val[64 * 1024];
    if (system("rm -rf " TARJETA_RAIZ " && mkdir -p '" TARJETA_RAIZ "/Pushed Books' " TARJETA_RAIZ "/nitr0s/libros " TARJETA_RAIZ "/nitr0s/cache") != 0) return 1;
    n0_almacen_init(&g_al, log, sizeof(log), 0xD0, dueno_de_todos, val, sizeof(val));
    n0_almacen_activar(&g_al);

    // Lo que ya había, puesto por otro. Uno se llama casi como los nuestros.
    escribe(TARJETA_RAIZ "/Pushed Books/De fabrica.epub", "x", 1);
    escribe(TARJETA_RAIZ "/nitr0s/libros/A mano.txt", "hola", 4);
    escribe(TARJETA_RAIZ "/nitr0s/libros/Raro ~nohexahe.txt", "hola", 4);

    de_antes("De_fabrica", ".tit", "De fabrica, el bueno\nQuien\n");
    de_antes("De_fabrica", ".lec", "convertid");
    de_antes("De_fabrica", ".pos", "3\n");
    n0_libro_t b;

    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && g_peticiones + g_listas == 0, "sin lista hace algo");
    COMPRUEBA(hay("De fabrica, el bueno", &b) >= 0 && b.leido == 3 && b.bytes == 9 && !strcmp(b.autor, "Quien"), "no se encuentra lo que dejó la versión anterior");
    COMPRUEBA(system("test -z \"$(find " TARJETA_RAIZ "/nitr0s/cache -maxdepth 1 -name 'De_*')\"") == 0, "sigue suelto");
    // Al panel se le dicen todos aunque no se le haya subido nunca ninguno, y una sola vez.
    COMPRUEBA(librospi_contar() && contado("A mano", NULL) == 0 && contado("De fabrica, el bueno", NULL) == 33 && contado("Raro ~nohexahe", NULL) == 0 && dichos() == 0,
              "no se cuentan los que ya había");
    COMPRUEBA(!librospi_contar(), "se cuenta lo mismo dos veces");
    op_de_la_pi(N0_OP_CREAR, 0, NULL, 0);
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0, "con la entidad a medias hace algo");

    // Un EPUB de verdad, un texto largo y uno con un título imposible.
    FILE *f = fopen("pruebas/datos/epub/dos.epub", "rb");
    static uint8_t epub[1 << 20], texto[700000], corto[] = "Era una vez.";
    const uint32_t ne = f ? (uint32_t)fread(epub, 1, sizeof(epub), f) : 0;
    if (f) fclose(f);
    for (uint32_t i = 0; i < sizeof(texto); i++) texto[i] = (uint8_t)('a' + i * 7 % 23);
    poner(0, "El niño", "Alguien", true, epub, ne);
    poner(1, "Largo", "", false, texto, sizeof(texto));
    poner(2, "¿Qué?: A/B \"C\" 日本", "Ñ", false, corto, sizeof(corto) - 1);
    anunciar();

    // Se corta la red a mitad del largo: sigue solo, y no empieza de nuevo.
    g_corte = 300000;
    int q = librospi_poner_al_dia(NULL);
    COMPRUEBA(q == (LIBROSPI_ESTANTE | LIBROSPI_DICHO) && dichos() == 3, "devuelve %d y dice %d", q, dichos());
    COMPRUEBA(g_peticiones == 5 && g_desde == 0, "%d peticiones", g_peticiones);
    g_corte = 0;
    COMPRUEBA(hay("El niño", &b) >= 0 && !strcmp(b.autor, "Alguien") && b.portada, "no está el EPUB, o sin su título");
    COMPRUEBA(libroteca_preparar(b.id) && hay("El niño", &b) >= 0 && b.bytes > 0, "no se abre");
    COMPRUEBA(hay("Largo", &b) >= 0 && b.bytes == sizeof(texto), "no está el largo");
    COMPRUEBA(hay("¿Qué?: A/B \"C\" 日本", &b) >= 0 && !strcmp(b.autor, "Ñ"), "el del título imposible");
    char leido[64];
    uint32_t n = 0;
    COMPRUEBA(libroteca_texto(NULL, b.id, 0, leido, sizeof(leido), &n) == N0_OK && n == sizeof(corto) - 1 && !memcmp(leido, corto, n), "no se lee");
    COMPRUEBA(hay("A mano", &b) >= 0 && hay("De fabrica, el bueno", &b) >= 0 && hay("Raro ~nohexahe", &b) >= 0, "faltan los que ya había");

    // Con todo en su sitio no se pide ni se escribe nada.
    const size_t antes = g_al.n;
    g_peticiones = 0;
    g_listas = 0;
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && g_peticiones + g_listas == 0 && g_al.n == antes, "vuelve a hacer lo hecho");

    // Por dónde se va leyendo, de los suyos y de los demás.
    COMPRUEBA(contado(NULL, g_pi[1].hash) == 0 && contado(NULL, g_pi[2].hash) == 0, "los de la Pi no se cuentan como suyos");
    COMPRUEBA(hay("Largo", &b) >= 0 && libroteca_marcar(NULL, b.id, sizeof(texto) / 2) == N0_OK && librospi_contar() && contado(NULL, g_pi[1].hash) == 50, "va por el %d", contado(NULL, g_pi[1].hash));
    // Y al volver a encender sale del índice, y el primero, que está empezado.
    libroteca_releer();
    COMPRUEBA(hay("Largo", &b) == 1 && b.leido == sizeof(texto) / 2 && hay("De fabrica, el bueno", &b) == 0 && b.leido == 3, "por dónde iba, tras apagar");
    COMPRUEBA(hay("El niño", &b) >= 0 && b.bytes > 0 && !strcmp(b.autor, "Alguien"), "la ficha, tras apagar");

    // Una tecla a medias: se deja, y la vez siguiente sigue por donde iba.
    COMPRUEBA(hay("Largo", &b) >= 0 && libroteca_marcar(NULL, b.id, 1234) == N0_OK, "no se marca");
    static uint8_t otro[500000];
    memset(otro, 'z', sizeof(otro));
    poner(1, "Largo", "", false, otro, sizeof(otro));
    anunciar();
    g_prisa = 40;
    q = librospi_poner_al_dia(prisa);
    COMPRUEBA(g_peticiones == 1 && dichos() == 2 && (q & LIBROSPI_ESTANTE), "con prisa: %d peticiones, dice %d", g_peticiones, dichos());
    COMPRUEBA(hay("Largo", &b) < 0, "el viejo sigue, o el nuevo está a medias");
    g_prisa = -1;
    q = librospi_poner_al_dia(NULL);
    COMPRUEBA(g_desde > 100000 && g_desde < sizeof(otro) && dichos() == 3, "sigue desde %u", (unsigned)g_desde);
    COMPRUEBA(hay("Largo", &b) >= 0 && b.bytes == sizeof(otro) && b.leido == 0, "el nuevo hereda por dónde ibas en el viejo");

    // Llega otra cosa: no se guarda, y no queda nada a medias.
    static uint8_t mas[9000];
    memset(mas, 'm', sizeof(mas));
    poner(3, "Malo", "", false, mas, sizeof(mas));
    anunciar();
    g_malo = true;
    g_peticiones = 0;
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && hay("Malo", &b) < 0 && dichos() == 3 && g_peticiones == 0, "vale una lista que no es");
    g_malo = false;
    char cache[] = TARJETA_RAIZ "/nitr0s/cache/libros.lis";
    escribe(cache, g_lista, g_n_lista);
    g_malo = true;
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && hay("Malo", &b) < 0 && dichos() == 3 && g_peticiones == 1, "se guarda lo que no es");
    g_malo = false;
    char medias[256];
    snprintf(medias, sizeof(medias), "%s/nitr0s/cache/%s.par", TARJETA_RAIZ, g_pi[3].hash);
    COMPRUEBA(mide(medias) < 0, "queda lo malo a medias");
    // La Pi no lo tiene, o no hay red: no insiste.
    g_codigo = 404;
    g_peticiones = 0;
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && g_peticiones == 1, "insiste %d veces", g_peticiones);
    g_codigo = 0;
    // Un servidor que no sabe seguir por la mitad.
    escribe(medias, mas, 5000);
    g_codigo = 416;
    librospi_poner_al_dia(NULL);
    g_codigo = 0;

    // Se quita del panel: fuera, con todo lo suyo, y los de otros siguen.
    escribe(medias, mas, 5000);
    memset(g_pi, 0, sizeof(g_pi));
    anunciar();
    q = librospi_poner_al_dia(NULL);
    COMPRUEBA(q == (LIBROSPI_ESTANTE | LIBROSPI_DICHO) && dichos() == 0 && mide(medias) < 0, "vaciar: %d", q);
    int k = 0;
    libroteca_n(NULL, &k);
    COMPRUEBA(k == 3 && hay("A mano", &b) >= 0 && hay("De fabrica, el bueno", &b) >= 0 && hay("Raro ~nohexahe", &b) >= 0, "quedan %d", k);
    COMPRUEBA(system("test \"$(cd " TARJETA_RAIZ "/nitr0s/cache; find . -type f | sort | sed 's|/./|/|' | tr -d '\\n')\" = ./De_fabrica.lec./De_fabrica.pos./De_fabrica.tit./estante.idx./libros.lis") == 0, "queda algo suyo en la caché");
    COMPRUEBA(contado("A mano", NULL) == 0, "ya no se cuentan los de otros");

    // CIENTOS. Los que ya están se saben con un repaso de la carpeta, sin pedir nada.
    enum { MUCHOS = 300 };
    n = 0;
    g_lista[n++] = 1;
    for (int i = 0; i < MUCHOS; i++) {
        char titulo[32], hx[65], r[256];
        uint8_t h[32];
        snprintf(titulo, sizeof(titulo), "Libro %03d", (i * 7) % MUCHOS);
        n0_sha256((const uint8_t *)titulo, strlen(titulo), h);
        en_hexa(h, hx);
        n = (uint32_t)uno_mas(g_lista, n, titulo, "", false, 9, hx);
        snprintf(r, sizeof(r), "%s/nitr0s/libros/%s ~%.8s.txt", TARJETA_RAIZ, titulo, hx);
        escribe(r, titulo, strlen(titulo));
    }
    publicar(n);
    g_peticiones = 0;
    libroteca_releer();
    COMPRUEBA(librospi_poner_al_dia(NULL) == LIBROSPI_DICHO && g_peticiones == 0 && dichos() == MUCHOS, "se piden %d y se dicen %d", g_peticiones, dichos());
    libroteca_n(NULL, &k);
    COMPRUEBA(k == MUCHOS + 3, "hay %d", k);
    COMPRUEBA(hay("Libro 010", &b) == hay("Libro 009", &b) + 1, "no van por orden");
    for (int i = 0; i < MUCHOS; i += 50) {
        char titulo[32];
        snprintf(titulo, sizeof(titulo), "Libro %03d", i);
        COMPRUEBA(hay(titulo, &b) >= 0 && libroteca_texto(NULL, b.id, 0, leido, sizeof(leido), &n) == N0_OK && n == 9 && !memcmp(leido, titulo, 9), "«%s» no es el suyo", titulo);
        libroteca_marcar(NULL, b.id, 5);
    }
    libroteca_releer();
    COMPRUEBA(hay("Libro 250", &b) >= 0 && b.leido == 5 && hay("Libro 250", &b) < 7, "por dónde iban, tras apagar");
    // Un índice roto se rehace, y no se pierde nada.
    escribe(TARJETA_RAIZ "/nitr0s/cache/estante.idx", "basura", 6);
    libroteca_releer();
    COMPRUEBA(hay("Libro 250", &b) >= 0 && b.leido == 5 && hay("De fabrica, el bueno", &b) >= 0 && b.leido == 3, "sin índice se pierde algo");
    // Y se quitan todos de golpe.
    g_lista[0] = 1;
    publicar(1);
    librospi_poner_al_dia(NULL);
    libroteca_n(NULL, &k);
    COMPRUEBA(k == 3 && dichos() == 0 && hay("A mano", &b) >= 0, "quedan %d", k);

    printf("%d comprobaciones, %d fallos\n", comprobaciones, fallos);
    return fallos ? 1 : 0;
}

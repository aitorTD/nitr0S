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

static void poner(int i, const char *titulo, const char *autor, bool epub, uint8_t *b, uint32_t n) {
    uint8_t h[32];
    g_pi[i] = (suyo_t){.titulo = titulo, .autor = autor, .epub = epub, .b = b, .n = n};
    n0_sha256(b, n, h);
    for (int k = 0; k < 32; k++) snprintf(g_pi[i].hash + 2 * k, 3, "%02x", h[k]);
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

static void anunciar(void) {
    static uint8_t v[4096];
    size_t n = 0;
    v[n++] = 1;
    for (int i = 0; i < 4; i++) {
        const suyo_t *s = &g_pi[i];
        if (!s->b) continue;
        v[n++] = s->epub ? 1 : 2;
        for (int k = 24; k >= 0; k -= 8) v[n++] = (uint8_t)(s->n >> k);
        for (int k = 0; k < 32; k++) {
            unsigned x;
            sscanf(s->hash + 2 * k, "%2x", &x);
            v[n++] = (uint8_t)x;
        }
        const char *t[] = {s->titulo, s->autor};
        for (int k = 0; k < 2; k++) {
            v[n++] = (uint8_t)strlen(t[k]);
            memcpy(v + n, t[k], strlen(t[k]));
            n += strlen(t[k]);
        }
    }
    op_de_la_pi(N0_OP_FIJAR, 1, v, (uint16_t)n);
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
// Los que dice que tiene.
static int dichos(void) {
    uint16_t n = 0;
    n0_ent_valor(&g_al.fus, n0_fusion_entidad(&g_al.fus, (n0_entidad_t){1, 1}), 2, &n);
    return n / 8;
}

// Lo que se le ha dicho al panel de un libro: su porcentaje, o -1 si no está. En `hash`, si es
// de la Pi.
static int contado(const char *titulo, bool *de_la_pi) {
    uint16_t n = 0;
    const n0_ent_t *e = n0_fusion_entidad(&g_al.fus, (n0_entidad_t){N0_CREADOR_AJUSTES, N0_ESTANTE});
    const uint8_t *v = e ? n0_ent_valor(&g_al.fus, e, 1, &n) : NULL;
    for (size_t o = 1; v && o + 6 < n;) {
        const uint8_t *b = v + o;
        if (b[5] == strlen(titulo) && !memcmp(b + 6, titulo, b[5])) {
            *de_la_pi = b[1] || b[2] || b[3] || b[4];
            return b[0];
        }
        o += 6 + (size_t)b[5];
        o += 1 + (size_t)v[o];
    }
    return -1;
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

    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && g_peticiones == 0, "sin lista hace algo");
    // Al panel se le dicen todos aunque no se le haya subido nunca ninguno, y una sola vez.
    bool suyo = true;
    COMPRUEBA(librospi_contar() && contado("A mano", &suyo) == 0 && !suyo && contado("De fabrica", &suyo) == 0 && contado("Raro ~nohexahe", &suyo) == 0 && !suyo,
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
    n0_libro_t b;
    COMPRUEBA(hay("El niño", &b) >= 0 && !strcmp(b.autor, "Alguien") && b.portada, "no está el EPUB, o sin su título");
    COMPRUEBA(libroteca_preparar(b.id) && hay("El niño", &b) >= 0 && b.bytes > 0, "no se abre");
    COMPRUEBA(hay("Largo", &b) >= 0 && b.bytes == sizeof(texto), "no está el largo");
    COMPRUEBA(hay("¿Qué?: A/B \"C\" 日本", &b) >= 0 && !strcmp(b.autor, "Ñ"), "el del título imposible");
    char leido[64];
    uint32_t n = 0;
    COMPRUEBA(libroteca_texto(NULL, b.id, 0, leido, sizeof(leido), &n) == N0_OK && n == sizeof(corto) - 1 && !memcmp(leido, corto, n), "no se lee");
    COMPRUEBA(hay("A mano", &b) >= 0 && hay("De fabrica", &b) >= 0 && hay("Raro ~nohexahe", &b) >= 0, "faltan los que ya había");

    // Con todo en su sitio no se pide ni se escribe nada.
    const size_t antes = g_al.n;
    g_peticiones = 0;
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && g_peticiones == 0 && g_al.n == antes, "vuelve a hacer lo hecho");

    // Por dónde se va leyendo, de los suyos y de los demás.
    COMPRUEBA(contado("Largo", &suyo) == 0 && suyo && contado("¿Qué?: A/B \"C\" 日本", &suyo) == 0 && suyo, "los de la Pi no se cuentan como suyos");
    COMPRUEBA(hay("Largo", &b) >= 0 && libroteca_marcar(NULL, b.id, sizeof(texto) / 2) == N0_OK && librospi_contar() && contado("Largo", &suyo) == 50, "va por el %d", contado("Largo", &suyo));

    // Una tecla a medias: se deja, y la vez siguiente sigue por donde iba.
    libroteca_marcar(NULL, b.id, 1234);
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
    COMPRUEBA(librospi_poner_al_dia(NULL) == 0 && hay("Malo", &b) < 0 && dichos() == 3, "se guarda lo que no es");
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
    COMPRUEBA(k == 3 && hay("A mano", &b) >= 0 && hay("De fabrica", &b) >= 0 && hay("Raro ~nohexahe", &b) >= 0, "quedan %d", k);
    COMPRUEBA(system("test -z \"$(ls " TARJETA_RAIZ "/nitr0s/cache)\"") == 0, "queda algo suyo en la caché");
    COMPRUEBA(contado("Largo", &suyo) == -1 && contado("El niño", &suyo) == -1 && contado("A mano", &suyo) == 0, "se siguen contando los quitados");

    printf("%d comprobaciones, %d fallos\n", comprobaciones, fallos);
    return fallos ? 1 : 0;
}

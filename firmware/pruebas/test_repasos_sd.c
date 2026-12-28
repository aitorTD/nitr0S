// El registro de respuestas de la tarjeta, contra una Pi de mentira que habla el sobre de verdad:
// que con otra tarjeta, con otro dispositivo o con la NVS borrada vuelva todo, y que no se pierda
// ni se repita nada de lo que hubiera, se corte donde se corte.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../esp32/nitr0s/main/ajustes.h"
#include "../esp32/nitr0s/main/reloj.h"
#include "../esp32/nitr0s/main/repasos_sd.h"
#include "../esp32/nitr0s/main/tarjeta.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"

#define DATOS TARJETA_RAIZ "/nitr0s/datos"
#define FICHERO DATOS "/repasos.log"
#define REG N0_REPASO_BYTES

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

// --- El aparato ------------------------------------------------------------------------
void *heap_caps_calloc(size_t k, size_t n, uint32_t donde) { (void)donde; return calloc(k, n); }
int64_t esp_timer_get_time(void) { return 0; }
bool tarjeta_montada(void) { return true; }
bool reloj_fiable(void) { return true; }
static int64_t g_hora = 1764300000;
int64_t reloj_ahora_s(void) { return g_hora; }

static struct { uint64_t techo, subido; bool cotejados; } g_nvs;
uint64_t ajustes_repasos_techo(void) { return g_nvs.techo; }
bool ajustes_fijar_repasos_techo(uint64_t v) { return g_nvs.techo = v, true; }
uint64_t ajustes_repasos_subido(void) { return g_nvs.subido; }
bool ajustes_fijar_repasos_subido(uint64_t v) { return g_nvs.subido = v, true; }
bool ajustes_repasos_cotejados(void) { return g_nvs.cotejados; }
bool ajustes_fijar_repasos_cotejados(bool si) { return g_nvs.cotejados = si, true; }

// --- La Pi -----------------------------------------------------------------------------
enum { MAX = 40000 };
static uint8_t g_pi[MAX][REG];
static int g_n_pi, g_por_viaje = 40, g_pedidas, g_llegan, g_red = -1;  // g_red: cuántos viajes quedan
static bool g_vieja, g_eco, g_repite;
static const uint8_t CLAVE[] = "clave";

static uint64_t lee(const uint8_t *p, int n) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) v |= (uint64_t)p[i] << (8 * i);
    return v;
}
static uint64_t autor(const uint8_t *reg) { return lee(reg + 6, 8); }
static uint64_t numero(const uint8_t *reg) { return lee(reg + 15, 8); }
static uint64_t sesion(const uint8_t *reg) { return lee(reg + 4 + N0_OP_CARGA + 13, 8); }

static int post(void *ctx, const char *ruta, const uint8_t *cuerpo, size_t n, uint8_t *resp, size_t cap,
                size_t *n_resp, int *http) {
    (void)ctx;
    if (g_red == 0) return -1;
    if (g_red > 0) g_red--;
    n0_sobre_t s;
    const uint8_t *ops;
    size_t k;
    COMPRUEBA(n0_sobre_desempaquetar(cuerpo, n, &s, &ops, &k, CLAVE, 5) == N0_SOBRE_OK, "sobre malo");
    *http = 200;
    if (!strstr(ruta, "mias=1") || g_vieja) {
        g_llegan += (int)s.n_ops;
        for (size_t i = 0; i < k; i += REG) {
            bool hay = false;
            for (int j = 0; j < g_n_pi && !hay; j++)
                hay = autor(g_pi[j]) == autor(ops + i) && numero(g_pi[j]) == numero(ops + i);
            if (!hay && g_n_pi < MAX) memcpy(g_pi[g_n_pi++], ops + i, REG);
        }
        *n_resp = (size_t)snprintf((char *)resp, cap, "{\"accepted\":%u,\"new\":0}", (unsigned)s.n_ops);
        return 0;
    }
    g_pedidas++;
    static uint8_t van[300 * REG];
    uint32_t cuantas = 0;
    uint64_t salta = s.confirmado_hasta;
    for (int i = 0; i < g_n_pi && cuantas < (uint32_t)g_por_viaje; i++) {
        if (autor(g_pi[i]) != s.emisor && lee(g_pi[i] + 31, 2) != N0_TIPO_REPASO) continue;
        if (salta) { salta--; continue; }
        memcpy(van + cuantas++ * REG, g_pi[i], REG);
    }
    n0_sobre_t r = {.proto = N0_PROTO_VERSION, .dataset = s.dataset, .emisor = 1, .emisor_tipo = N0_AUTOR_CONSOLA,
                    .sobre_seq = s.sobre_seq, .n_ops = cuantas};
    if (g_eco) r.emisor = s.emisor;
    if (g_repite) r.sobre_seq--;
    *n_resp = n0_sobre_empaquetar(resp, cap, &r, van, cuantas * REG, CLAVE, 5);
    return 0;
}
static const n0_transporte_t PI = {.post = post};
static n0_sinc_t g_s;

// --- Lo que se hace --------------------------------------------------------------------
static uint64_t g_quien = 0xD0, g_pregunta;

static void encender(void) { repasos_init(g_quien); }
static void otra_tarjeta(void) { COMPRUEBA(system("rm -rf " TARJETA_RAIZ " && mkdir " TARJETA_RAIZ) == 0, "sin tarjeta"); }
static void nvs_borrada(void) { memset(&g_nvs, 0, sizeof(g_nvs)); }
static void de_cero(void) {
    otra_tarjeta();
    nvs_borrada();
    g_n_pi = g_pedidas = 0;
    g_red = -1;
    g_quien = 0xD0;
    n0_sinc_init(&g_s, g_quien, 2001, CLAVE, 5);
    encender();
}
static void contestar(int n) {
    for (int i = 0; i < n; i++) {
        const n0_respuesta_t r = {.question_id = ++g_pregunta, .acierto = true, .primera = i == 0};
        COMPRUEBA(repasos_anotar(&r), "no se apunta");
    }
    repasos_vaciar();
}
static void muestra(void) {
    const n0_nivel_t m = {.hora_s = g_hora, .pct = 50};
    COMPRUEBA(repasos_anotar_muestra(&m), "no se apunta la muestra");
    repasos_vaciar();
}
static int g_prisa = -1;
static bool prisa(void) { return g_prisa >= 0 && g_prisa-- == 0 ? (g_prisa = 0, true) : false; }
static void sincronizar(void) {
    repasos_recuperar(&g_s, &PI, prisa);
    repasos_subir(&g_s, &PI, prisa);
}

static uint8_t g_log[MAX][REG];
static int leer_log(void) {
    FILE *f = fopen(FICHERO, "rb");
    if (!f) return 0;
    const int n = (int)fread(g_log, REG, MAX, f);
    fclose(f);
    return n;
}

// Todas las respuestas de la 1 a la última, una vez cada una, en un sitio y en el otro.
static void entero(const char *cuando) {
    static uint8_t aqui[MAX + 1], alli[MAX + 1];
    memset(aqui, 0, sizeof(aqui));
    memset(alli, 0, sizeof(alli));
    uint64_t q, antes = 0;
    bool bien;
    int64_t s;
    const int n = leer_log();
    for (int i = 0; i < n; i++) {
        if (n0_repaso_leer(g_log[i], 0, &q, &bien, &s)) aqui[q]++;
        if (autor(g_log[i]) != g_quien) continue;
        COMPRUEBA(numero(g_log[i]) > antes, "%s: el %d va detrás del %d", cuando, (int)numero(g_log[i]), (int)antes);
        antes = numero(g_log[i]);
    }
    for (int i = 0; i < g_n_pi; i++)
        if (n0_repaso_leer(g_pi[i], 0, &q, &bien, &s)) alli[q]++;
    int mal = 0;
    for (uint64_t i = 1; i <= g_pregunta; i++) mal += aqui[i] != 1 || alli[i] != 1;
    COMPRUEBA(mal == 0, "%s: %d de %d faltan o se repiten", cuando, mal, (int)g_pregunta);
}

static void test_lo_normal(void) {
    g_pregunta = 0;
    de_cero();
    contestar(100);
    muestra();
    contestar(200);
    sincronizar();
    entero("la primera vez");
    COMPRUEBA(g_nvs.cotejados && g_n_pi == 301, "no queda cotejado");
    const int pedidas = g_pedidas;
    encender();
    contestar(5);
    sincronizar();
    entero("la segunda");
    COMPRUEBA(g_pedidas == pedidas && g_n_pi == 306, "se lo vuelve a bajar");
}

static void test_otra_tarjeta(void) {
    g_pregunta = 0;
    de_cero();
    contestar(300);
    sincronizar();
    otra_tarjeta();
    encender();
    // La batería se apunta antes de que haya red: que ya no parezca vacía no puede despistar.
    muestra();
    encender();
    contestar(7);
    COMPRUEBA(repasos_plan()->n == 7, "el plan, antes: %u", (unsigned)repasos_plan()->n);
    sincronizar();
    entero("con otra tarjeta");
    COMPRUEBA(repasos_plan()->n == 307, "el plan, después: %u", (unsigned)repasos_plan()->n);
    COMPRUEBA(g_n_pi == 308, "en la Pi hay %d", g_n_pi);
    // Y la de antes otra vez en su sitio: lo que solo tenía ella tampoco se pierde.
    COMPRUEBA(rename(TARJETA_RAIZ, TARJETA_RAIZ "-b") == 0, "no se guarda la tarjeta");
    otra_tarjeta();
    encender();
    contestar(3);
    COMPRUEBA(system("rm -rf " TARJETA_RAIZ " && mv " TARJETA_RAIZ "-b " TARJETA_RAIZ) == 0, "no vuelve");
    g_pregunta -= 3;  // esas se quedaron en la otra
    encender();
    contestar(2);
    sincronizar();
    entero("con la de antes");
}

static void test_otro_dispositivo(void) {
    g_pregunta = 0;
    de_cero();
    contestar(50);
    muestra();
    sincronizar();
    otra_tarjeta();
    nvs_borrada();
    g_quien = 0xD1;
    n0_sinc_init(&g_s, g_quien, 2001, CLAVE, 5);
    encender();
    contestar(4);
    sincronizar();
    entero("en otro dispositivo");
    COMPRUEBA(repasos_plan()->n == 54, "el plan: %u", (unsigned)repasos_plan()->n);
    COMPRUEBA(leer_log() == 54, "se ha traído la batería del otro");
    // Y con la tarjeta del primero en el segundo, que también vale.
    encender();
    contestar(4);
    sincronizar();
    entero("y después");
}

static void test_la_numeracion_perdida(void) {
    g_pregunta = 0;
    de_cero();
    contestar(60);
    sincronizar();
    otra_tarjeta();
    nvs_borrada();
    encender();
    contestar(20);  // otra vez del 1 al 20: en la Pi esos números son de otras
    g_llegan = 0;
    sincronizar();
    COMPRUEBA(g_llegan == 20, "se suben %d", g_llegan);
    entero("sin la numeración");
    const int n = leer_log();
    COMPRUEBA(n == 80 && numero(g_log[60]) == 61, "la primera nueva es la %d", (int)numero(g_log[60]));
    for (int i = 60; i < n; i++)
        COMPRUEBA(sesion(g_log[i]) == 61, "la %d es de la sesión %d", i, (int)sesion(g_log[i]));
    const n0_respuesta_t r = {.question_id = ++g_pregunta};
    COMPRUEBA(repasos_anotar(&r), "no se apunta");
    repasos_vaciar();
    COMPRUEBA(sesion(g_log[leer_log() - 1]) == 61, "la sesión que seguía abierta cambia de nombre");
    sincronizar();
    entero("sin la numeración, y después");
}

// La Pi se restaura de una copia de hace días y se da de alta el aparato otra vez.
static void test_la_pi_restaurada(void) {
    g_pregunta = 0;
    de_cero();
    contestar(40);
    sincronizar();
    const int copia = g_n_pi;
    contestar(25);
    sincronizar();
    g_n_pi = copia;
    ajustes_fijar_repasos_cotejados(false);  // lo hace ajustes_fijar_identidad()
    encender();
    contestar(3);
    sincronizar();
    entero("con la Pi restaurada");
    COMPRUEBA(g_n_pi == 68, "en la Pi hay %d", g_n_pi);
}

static void test_se_corta(void) {
    g_pregunta = 0;
    de_cero();
    contestar(500);
    sincronizar();
    // Se va la red cada tres viajes, y no se vuelve a bajar lo ya bajado.
    otra_tarjeta();
    encender();
    g_pedidas = 0;
    for (int i = 0; i < 5; i++) {
        g_red = 3;
        sincronizar();
        encender();
    }
    COMPRUEBA(g_nvs.cotejados && g_pedidas == 14, "en %d viajes", g_pedidas);
    g_red = -1;
    entero("con la red a trozos");
    // Una tecla, que lo deja para luego.
    otra_tarjeta();
    encender();
    g_prisa = 2;
    sincronizar();
    COMPRUEBA(!g_nvs.cotejados && leer_log() == 0, "no hace caso de la tecla");
    g_prisa = -1;
    // Un registro a medias al final de lo bajado.
    FILE *f = fopen(DATOS "/repasos-d0.pi", "ab");
    COMPRUEBA(f && fwrite("a medias", 1, 8, f) == 8 && fclose(f) == 0, "no hay nada a medias");
    encender();
    sincronizar();
    entero("con un trozo de más");
    // Se apaga justo entre un cambio de nombre y el otro, con algo que la Pi no tiene.
    contestar(2);
    COMPRUEBA(rename(FICHERO, DATOS "/repasos.viejo") == 0, "no hay registro");
    COMPRUEBA(system("cp " DATOS "/repasos.viejo " DATOS "/repasos.nuevo") == 0, "no se copia");
    encender();
    contestar(1);
    sincronizar();
    entero("cortado entre los dos nombres");
}

static void test_no_es_la_pi_de_ahora(void) {
    g_pregunta = 0;
    de_cero();
    contestar(30);
    g_vieja = true;
    sincronizar();
    COMPRUEBA(!g_nvs.cotejados && g_n_pi == 30, "con una de antes no sube");
    g_vieja = false;
    // Con firma buena, pero no es la respuesta: la petición devuelta, y una de otro día.
    bool *const MAL[] = {&g_eco, &g_repite};
    for (int i = 0; i < 2; i++) {
        *MAL[i] = true;
        sincronizar();
        COMPRUEBA(!g_nvs.cotejados && g_s.ultimo_sobre == N0_SOBRE_OTRO, "se cree lo que no es (%d)", i);
        *MAL[i] = false;
    }
    sincronizar();
    entero("al actualizar la Pi");
    COMPRUEBA(g_nvs.cotejados, "no queda cotejado");
}

// Todo mezclado y al azar. Lo que haya en la Pi o en la tarjeta que está puesta, no se pierde.
static void test_al_azar(void) {
    for (unsigned semilla = 1; semilla <= 60; semilla++) {
        srand(semilla);
        g_pregunta = 0;
        de_cero();
        static uint8_t hay[MAX + 1];
        for (int paso = 0; paso < 25; paso++) {
            switch (rand() % 9) {
                case 0: case 1: case 2: contestar(1 + rand() % 15); break;
                case 3: muestra(); break;
                case 4: case 5:
                    g_por_viaje = 5 + rand() % 60;
                    g_red = rand() % 2 ? rand() % 12 : -1;
                    sincronizar();
                    break;
                case 6: otra_tarjeta(); encender(); break;
                case 7: if (rand() % 2) nvs_borrada(); encender(); break;
                case 8: otra_tarjeta(); nvs_borrada(); encender(); break;
            }
        }
        memset(hay, 0, sizeof(hay));
        uint64_t q;
        bool bien;
        int64_t s;
        const int n = leer_log();
        for (int i = 0; i < n; i++)
            if (n0_repaso_leer(g_log[i], 0, &q, &bien, &s)) hay[q] = 1;
        for (int i = 0; i < g_n_pi; i++)
            if (n0_repaso_leer(g_pi[i], 0, &q, &bien, &s)) hay[q] = 1;
        g_red = -1;
        nvs_borrada();  // lo peor de lo que se puede partir
        encender();
        sincronizar();
        static uint8_t aqui[MAX + 1], alli[MAX + 1];
        memset(aqui, 0, sizeof(aqui));
        memset(alli, 0, sizeof(alli));
        const int m = leer_log();
        for (int i = 0; i < m; i++)
            if (n0_repaso_leer(g_log[i], 0, &q, &bien, &s)) aqui[q]++;
        for (int i = 0; i < g_n_pi; i++)
            if (n0_repaso_leer(g_pi[i], 0, &q, &bien, &s)) alli[q]++;
        int faltan = 0, repes = 0;
        for (uint64_t i = 1; i <= g_pregunta; i++) {
            faltan += hay[i] && (!aqui[i] || !alli[i]);
            repes += aqui[i] > 1 || alli[i] > 1;
        }
        COMPRUEBA(faltan == 0 && repes == 0, "semilla %u: faltan %d y se repiten %d", semilla, faltan, repes);
        const int pedidas = g_pedidas;
        encender();
        sincronizar();
        COMPRUEBA(g_pedidas == pedidas && m == leer_log(), "semilla %u: no se queda quieto", semilla);
    }
}

int main(void) {
    if (!freopen(TARJETA_RAIZ ".txt", "w", stdout)) return 1;
    test_lo_normal();
    test_otra_tarjeta();
    test_otro_dispositivo();
    test_la_numeracion_perdida();
    test_la_pi_restaurada();
    test_se_corta();
    test_no_es_la_pi_de_ahora();
    test_al_azar();
    printf("FIN\n");
    fprintf(stderr, "registro de respuestas: %d comprobaciones, %d fallos\n", comprobaciones, fallos);
    return fallos != 0;
}

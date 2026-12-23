// repasos_sd — ver repasos_sd.h.
#include "repasos_sd.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ajustes.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "reloj.h"
#include "tarjeta.h"

static const char *ETQ = "repasos";

#define DIR_DATOS TARJETA_RAIZ "/nitr0s/datos"
#define FICHERO DIR_DATOS "/repasos.log"
#define REG N0_REPASO_BYTES

// EL NÚMERO DE CADA RESPUESTA NO SE REPITE NUNCA: el servidor tira en silencio lo que llegue
// con uno ya visto. Con mirar el último de la tarjeta no basta —puede ser otra tarjeta, o
// esta misma borrada—, así que en la NVS va un techo que se sube de RESERVA en RESERVA
// ANTES de usar los números. En cada arranque se saltan unos cuantos y no pasa nada.
#define RESERVA 64

#define COLA 16
static struct {
    bool es_muestra;
    union {
        n0_respuesta_t r;
        n0_nivel_t m;
    };
    int64_t hora_s;
} g_cola[COLA];
static int g_n;

static bool g_hay;
static uint64_t g_aparato, g_siguiente, g_techo, g_sesion;

static long cuantos(FILE *f) {
    if (fseek(f, 0, SEEK_END) != 0) return 0;
    return ftell(f) / REG;
}

static bool leer(FILE *f, long i, uint8_t *dst) {
    return fseek(f, i * REG, SEEK_SET) == 0 && fread(dst, 1, REG, f) == REG;
}

// Lo que cabe en un sobre. Uno solo para escribir y para subir, que no coinciden.
// En la RAM interna, así que no crece con el búfer de sinc.c.
#define POR_LOTE ((4096 - N0_SOBRE_CAB - N0_SHA256_LEN) / REG)
static uint8_t g_lote[POR_LOTE * REG];
_Static_assert(POR_LOTE >= COLA, "la cola entera tiene que caber en el lote");

void repasos_init(uint64_t aparato) {
    g_aparato = aparato;
    g_hay = false;
    if (!tarjeta_montada() || !aparato) return;
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    mkdir(DIR_DATOS, 0777);
    struct stat st;
    if (stat(DIR_DATOS, &st) != 0) {
        ESP_LOGE(ETQ, "no se pudo crear %s", DIR_DATOS);
        return;
    }
    // Un corte a mitad de una escritura deja un trozo al final: fuera, o descolocaría todo
    // lo que viniera detrás.
    if (stat(FICHERO, &st) == 0 && st.st_size % REG != 0) {
        ESP_LOGW(ETQ, "el último registro quedó a medias: se quita");
        if (truncate(FICHERO, st.st_size - st.st_size % REG) != 0) {
            ESP_LOGE(ETQ, "no se pudo: no se apunta nada");
            return;
        }
    }
    g_techo = g_siguiente = ajustes_repasos_techo();
    if (g_siguiente == 0) g_techo = g_siguiente = 1;
    // Y si lo que se borró fue la NVS, manda la tarjeta.
    FILE *f = fopen(FICHERO, "rb");
    if (f) {
        uint8_t reg[REG];
        for (long i = cuantos(f); i > 0; i--) {
            uint64_t num = leer(f, i - 1, reg) ? n0_repaso_numero(reg, aparato) : 0;
            if (num == 0) continue;
            if (num >= g_siguiente) g_techo = g_siguiente = num + 1;
            break;
        }
        fclose(f);
    }
    g_hay = true;
}

void repasos_niveles(n0_niveles_t *h) {
    FILE *f = g_hay ? fopen(FICHERO, "rb") : NULL;
    if (!f) return;
    // Catorce días de muestras, una por hora, con sitio para las respuestas de en medio.
    const long total = cuantos(f), desde = total > 800 ? total - 800 : 0;
    size_t n = 0;
    if (fseek(f, desde * REG, SEEK_SET) == 0)
        while ((n = fread(g_lote, REG, POR_LOTE, f)) > 0)
            for (size_t i = 0; i < n; i++) {
                int64_t s;
                int pct;
                bool cable;
                if (n0_nivel_leer(g_lote + i * REG, g_aparato, &s, &pct, &cable))
                    n0_niveles_apunta(h, s, pct, cable);
            }
    fclose(f);
}

// EL PLAN NO SE GUARDA: se saca del registro la primera vez que se entra en los tests desde que
// se encendió. Un año de repasos y de muestras es algo más de 1 MB: si algún día se nota,
// lo que falta es la caché de diseno/registro-de-repasos-y-planificador.md §5.
#define PLAN_CAP 8192  // 128 KB de PSRAM y sitio para seis mil preguntas
static n0_plan_tabla_t g_plan;

static void planificar(const n0_respuesta_t *r, int64_t hora_s) {
    if (g_plan.t && !n0_plan_apunta(&g_plan, r->question_id, r->acierto, hora_s))
        ESP_LOGW(ETQ, "el plan está lleno: hay preguntas sin programar");
}

const n0_plan_tabla_t *repasos_plan(void) {
    if (!g_hay) return NULL;
    if (g_plan.t) return &g_plan;
    const int64_t t0 = esp_timer_get_time();
    repasos_vaciar();
    n0_plan_t *t = heap_caps_calloc(PLAN_CAP, sizeof(*t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!t) return NULL;
    g_plan = (n0_plan_tabla_t){.t = t, .cap = PLAN_CAP};
    FILE *f = fopen(FICHERO, "rb");
    if (f) {
        size_t n = 0;
        while ((n = fread(g_lote, REG, POR_LOTE, f)) > 0)
            for (size_t i = 0; i < n; i++) {
                n0_respuesta_t r;
                int64_t s;
                if (n0_repaso_leer(g_lote + i * REG, g_aparato, &r.question_id, &r.acierto, &s))
                    planificar(&r, s);
            }
        fclose(f);
    }
    // Lo que no se haya podido escribir también se ha contestado.
    for (int i = 0; i < g_n; i++)
        if (!g_cola[i].es_muestra) planificar(&g_cola[i].r, g_cola[i].hora_s);
    ESP_LOGI(ETQ, "plan %d: %u pregunta(s) en %d ms", N0_PLAN_VERSION, (unsigned)g_plan.n,
             (int)((esp_timer_get_time() - t0) / 1000));
    return &g_plan;
}

static bool hay_sitio(void) {
    if (g_hay && g_n == COLA) repasos_vaciar();
    return g_hay && g_n < COLA;
}

bool repasos_anotar_muestra(const n0_nivel_t *m) {
    if (!hay_sitio()) return false;
    g_cola[g_n].es_muestra = true;
    g_cola[g_n++].m = *m;
    return true;
}

bool repasos_anotar(const n0_respuesta_t *r) {
    if (!hay_sitio()) return false;
    g_cola[g_n].es_muestra = false;
    g_cola[g_n].r = *r;
    g_cola[g_n].hora_s = reloj_fiable() ? reloj_ahora_s() : 0;
    planificar(r, g_cola[g_n++].hora_s);
    return true;
}

void repasos_vaciar(void) {
    if (g_n == 0 || !g_hay) return;
    if (g_siguiente + (uint64_t)g_n > g_techo) {
        const uint64_t techo = g_siguiente + RESERVA;
        if (!ajustes_fijar_repasos_techo(techo)) {
            ESP_LOGE(ETQ, "no se pudo reservar numeración: siguen en cola");
            return;
        }
        g_techo = techo;
    }
    FILE *f = fopen(FICHERO, "ab");
    if (!f) {
        ESP_LOGE(ETQ, "no se abre %s: %d registro(s) en cola", FICHERO, g_n);
        return;
    }
    long antes = cuantos(f);
    size_t n = 0;
    for (int i = 0; i < g_n; i++) {
        if (g_cola[i].es_muestra) {
            n += n0_nivel_codificar(g_lote + n, sizeof(g_lote) - n, &g_cola[i].m, g_aparato,
                                      g_siguiente++);
            continue;
        }
        if (g_cola[i].r.primera || g_sesion == 0) g_sesion = g_siguiente;
        n += n0_repaso_codificar(g_lote + n, sizeof(g_lote) - n, &g_cola[i].r, g_aparato, g_siguiente++,
                                 g_sesion, g_cola[i].hora_s);
    }
    bool ok = fwrite(g_lote, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (!ok) {
        // Lo que entrara a medias se quita y se reintenta con números nuevos.
        ESP_LOGE(ETQ, "no se pudo escribir: %d registro(s) en cola", g_n);
        if (truncate(FICHERO, antes * REG) != 0) g_hay = false;
        return;
    }
    ESP_LOGI(ETQ, "%d registro(s) guardadas, %ld en total", g_n, antes + g_n);
    g_n = 0;
}

void repasos_subir(n0_sinc_t *s, const n0_transporte_t *t, bool (*prisa)(void)) {
    repasos_vaciar();
    if (!g_hay) return;
    FILE *f = fopen(FICHERO, "rb");
    if (!f) return;  // aún no se ha contestado nada
    const uint64_t subido = ajustes_repasos_subido();
    const long total = cuantos(f);
    // Del final hacia atrás hasta el primero que ya tiene. Los números solo crecen, y lo
    // normal es que falten unas pocas.
    long i = total;
    while (i > 0) {
        uint8_t reg[REG];
        if (!leer(f, i - 1, reg)) break;
        uint64_t num = n0_repaso_numero(reg, g_aparato);
        if (num != 0 && num <= subido) break;
        i--;
    }
    int subidas = 0;
    n0_sinc_res_t r = N0_SINC_OK;
    while (i < total && r == N0_SINC_OK && !(prisa && prisa())) {
        size_t n = 0;
        uint64_t ultimo = 0;
        for (; i < total && n + REG <= sizeof(g_lote); i++) {
            if (!leer(f, i, g_lote + n)) break;
            uint64_t num = n0_repaso_numero(g_lote + n, g_aparato);
            if (num == 0) continue;  // roto o ajeno: ese no se manda
            ultimo = num;
            n += REG;
        }
        if (n == 0) break;
        r = n0_sinc_eventos(s, g_lote, n, t);
        if (r == N0_SINC_OK) {
            ajustes_fijar_repasos_subido(ultimo);
            subidas += (int)(n / REG);
        }
    }
    fclose(f);
    if (subidas) ESP_LOGI(ETQ, "%d registro(s) subidas", subidas);
    if (r != N0_SINC_OK)
        ESP_LOGW(ETQ, "quedan registros sin subir: %s (HTTP %d)%s", n0_sinc_str(r), s->ultimo_http,
                 s->ultimo_http == 404 ? ". ¿Está publicada /v1/sync/events en el Funnel?" : "");
}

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
#define NUEVO DIR_DATOS "/repasos.nuevo"  // lo de la Pi y lo de aquí, juntándose
#define VIEJO DIR_DATOS "/repasos.viejo"  // lo que había antes de juntarlo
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

// Lo que cabe en un sobre. Uno solo para escribir y para subir, que no coinciden.
// En la RAM interna, así que no crece con el búfer de sinc.c.
#define POR_LOTE ((4096 - N0_SOBRE_CAB - N0_SHA256_LEN) / REG)
static uint8_t g_lote[POR_LOTE * REG];
_Static_assert(POR_LOTE >= COLA, "la cola entera tiene que caber en el lote");

// El índice que sigue al último registro de este aparato que no pase de `hasta`, y su número. De
// atrás adelante: lo normal es que esté casi al final.
static long tras_el_ultimo(FILE *f, uint64_t hasta, uint64_t *numero) {
    *numero = 0;
    for (long fin = cuantos(f); fin > 0;) {
        const long desde = fin > (long)POR_LOTE ? fin - (long)POR_LOTE : 0;
        long i = fseek(f, desde * REG, SEEK_SET) == 0 ? (long)fread(g_lote, REG, (size_t)(fin - desde), f) : 0;
        for (; i > 0; i--) {
            const uint64_t num = n0_repaso_numero(g_lote + (i - 1) * REG, g_aparato);
            if (num == 0 || num > hasta) continue;
            *numero = num;
            return desde + i;
        }
        fin = desde;
    }
    return 0;
}

// Un corte a mitad de una escritura deja un trozo al final: fuera, o descolocaría todo lo que
// viniera detrás.
static bool enderezar(const char *ruta) {
    struct stat st;
    if (stat(ruta, &st) != 0 || st.st_size % REG == 0) return true;
    ESP_LOGW(ETQ, "%s: el último registro quedó a medias y se quita", ruta);
    return truncate(ruta, st.st_size - st.st_size % REG) == 0;
}

static bool existe(const char *ruta) {
    struct stat st;
    return stat(ruta, &st) == 0;
}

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
    // El cambio de uno por otro, que se quedó a medias: el nuevo ya estaba entero.
    if (!existe(FICHERO) && existe(NUEVO)) rename(NUEVO, FICHERO);
    if (!enderezar(FICHERO)) {
        ESP_LOGE(ETQ, "no se pudo: no se apunta nada");
        return;
    }
    g_techo = g_siguiente = ajustes_repasos_techo();
    if (g_siguiente == 0) g_techo = g_siguiente = 1;
    // Y si lo que se borró fue la NVS, manda la tarjeta.
    uint64_t num = 0;
    FILE *f = fopen(FICHERO, "rb");
    if (f) {
        tras_el_ultimo(f, UINT64_MAX, &num);
        fclose(f);
    }
    if (num >= g_siguiente) g_techo = g_siguiente = num + 1;
    // Lo último que se subió no está: es otra tarjeta, o la han vaciado. Se deja dicho ya, que en
    // cuanto se apunte algo dejará de notarse.
    if (num < ajustes_repasos_subido() && ajustes_repasos_cotejados()) ajustes_fijar_repasos_cotejados(false);
    g_hay = true;
}

void repasos_bateria(n0_niveles_t *h, n0_autonomia_t *a) {
    FILE *f = g_hay ? fopen(FICHERO, "rb") : NULL;
    if (!f) return;
    // Catorce días de muestras, una por hora, con sitio para las respuestas de en medio.
    const long total = cuantos(f), desde = total > 800 ? total - 800 : 0;
    size_t n = 0;
    if (fseek(f, desde * REG, SEEK_SET) == 0)
        while ((n = fread(g_lote, REG, POR_LOTE, f)) > 0)
            for (size_t i = 0; i < n; i++) {
                n0_nivel_t m;
                if (!n0_nivel_leer(g_lote + i * REG, g_aparato, &m)) continue;
                n0_niveles_apunta(h, &m);
                n0_autonomia_mira(a, &m);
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

static void cargar_plan(void) {
    const int64_t t0 = esp_timer_get_time();
    repasos_vaciar();
    memset(g_plan.t, 0, PLAN_CAP * sizeof(*g_plan.t));
    g_plan.n = 0;
    FILE *f = fopen(FICHERO, "rb");
    if (f) {
        size_t n = 0;
        while ((n = fread(g_lote, REG, POR_LOTE, f)) > 0)
            for (size_t i = 0; i < n; i++) {
                n0_respuesta_t r;
                int64_t s;
                // De cualquiera: lo que se contestó en otro dispositivo también cuenta.
                if (n0_repaso_leer(g_lote + i * REG, 0, &r.question_id, &r.acierto, &s))
                    planificar(&r, s);
            }
        fclose(f);
    }
    // Lo que no se haya podido escribir también se ha contestado.
    for (int i = 0; i < g_n; i++)
        if (!g_cola[i].es_muestra) planificar(&g_cola[i].r, g_cola[i].hora_s);
    ESP_LOGI(ETQ, "plan %d: %u pregunta(s) en %d ms", N0_PLAN_VERSION, (unsigned)g_plan.n,
             (int)((esp_timer_get_time() - t0) / 1000));
}

const n0_plan_tabla_t *repasos_plan(void) {
    if (!g_hay) return NULL;
    if (g_plan.t) return &g_plan;
    n0_plan_t *t = heap_caps_calloc(PLAN_CAP, sizeof(*t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!t) return NULL;
    g_plan = (n0_plan_tabla_t){.t = t, .cap = PLAN_CAP};
    cargar_plan();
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

// --- Recuperar lo que tiene el servidor -------------------------------------------------
//
// Se baja entero a un fichero aparte, por trozos y por donde se quedó la vez anterior. Cuando está
// completo se le añade lo de aquí que la Pi no tenga, y ese pasa a ser el registro.
//
// NO SE PIERDE NADA DE LO QUE HUBIERA: lo que tuviera un número que en la Pi es de otra respuesta
// —pasa si se borró la NVS y la numeración volvió a empezar— se lleva uno nuevo y se sube después.

// Los que ya están en lo bajado. Un registro es el mismo si lo son su número y su CRC, que
// cubre el resto.
typedef struct {
    uint64_t *t;
    uint32_t cap;  // potencia de dos, y al menos el doble de los que entran
} vistos_t;

static bool esta(const vistos_t *v, const uint8_t *reg, uint64_t numero, bool ponerlo) {
    uint32_t crc;
    memcpy(&crc, reg + REG - 4, 4);
    const uint64_t k = ((uint64_t)crc << 32 | (uint32_t)numero) | 1ull << 63;  // cero es hueco
    for (uint32_t i = (uint32_t)((k * 0x9E3779B97F4A7C15ull) >> 32);; i++) {
        uint64_t *h = &v->t[i & (v->cap - 1)];
        if (*h == k) return true;
        if (*h) continue;
        if (ponerlo) *h = k;
        return false;
    }
}

// Lo que se ha bajado: qué registros son, el último número de este aparato y el mayor.
static bool mirar_lo_bajado(const char *pi, vistos_t *v, uint64_t *ultimo, uint64_t *mayor) {
    FILE *f = fopen(pi, "rb");
    if (!f) return false;
    const long total = cuantos(f);
    for (v->cap = 64; v->cap < 2 * (uint32_t)total;) v->cap *= 2;
    v->t = heap_caps_calloc(v->cap, sizeof(*v->t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    long leidos = 0;
    *ultimo = *mayor = 0;
    rewind(f);
    for (size_t n; v->t && (n = fread(g_lote, REG, POR_LOTE, f)) > 0; leidos += (long)n)
        for (size_t i = 0; i < n; i++) {
            const uint8_t *reg = g_lote + i * REG;
            const uint64_t mio = n0_repaso_numero(reg, g_aparato);
            esta(v, reg, n0_repaso_numero(reg, 0), true);
            if (mio) *ultimo = mio;
            if (mio > *mayor) *mayor = mio;
        }
    fclose(f);
    return v->t && leidos == total;
}

// Añade a NUEVO lo del registro que no esté en lo bajado. `siguiente` es el primer número libre.
static int anadir_lo_de_aqui(const vistos_t *v, uint64_t *siguiente, n0_sesion_t *sesion) {
    FILE *de = fopen(FICHERO, "rb");
    if (!de) return existe(FICHERO) ? -1 : 0;
    FILE *a = fopen(NUEVO, "ab");
    int van = 0;
    bool ok = a != NULL;
    const long total = cuantos(de);
    long leidos = 0;
    rewind(de);
    for (size_t n; ok && (n = fread(g_lote, REG, POR_LOTE, de)) > 0; leidos += (long)n)
        for (size_t i = 0; ok && i < n; i++) {
            uint8_t *reg = g_lote + i * REG;
            const uint64_t num = n0_repaso_numero(reg, 0);
            if (num == 0 || esta(v, reg, num, false)) continue;
            if (n0_repaso_numero(reg, g_aparato)) {
                if (num > *siguiente) *siguiente = num;
                n0_repaso_renumerar(reg, (*siguiente)++, sesion);
            }
            ok = fwrite(reg, 1, REG, a) == REG;
            van++;
        }
    fclose(de);
    if (a) ok = fclose(a) == 0 && ok;
    return ok && leidos == total ? van : -1;
}

static bool juntar(const char *pi, int *van) {
    vistos_t v = {0};
    uint64_t ultimo, mayor;
    n0_sesion_t sesion = {0};
    bool ok = mirar_lo_bajado(pi, &v, &ultimo, &mayor);
    if (ok) {
        remove(NUEVO);  // de otra vez que no se llegó a acabar
        uint64_t siguiente = mayor + 1;
        ok = rename(pi, NUEVO) == 0 && (*van = anadir_lo_de_aqui(&v, &siguiente, &sesion)) >= 0;
        // La numeración, antes que nada: si se corta aquí, solo se han saltado unos números.
        if (ok && siguiente > g_techo) ok = ajustes_fijar_repasos_techo(siguiente);
        if (ok && siguiente > g_siguiente) {
            if (siguiente > g_techo) g_techo = siguiente;
            g_siguiente = siguiente;
        }
    }
    free(v.t);
    if (!ok) return false;
    // Si se corta entre los dos cambios de nombre, repasos_init() hace el que falta.
    if (existe(FICHERO)) {
        remove(VIEJO);
        if (rename(FICHERO, VIEJO) != 0) return false;
    }
    if (rename(NUEVO, FICHERO) != 0) {
        rename(VIEJO, FICHERO);
        return false;
    }
    if (g_sesion && g_sesion == sesion.era) g_sesion = sesion.es;
    if (g_plan.t) cargar_plan();
    return ajustes_fijar_repasos_subido(ultimo) && ajustes_fijar_repasos_cotejados(true);
}

void repasos_recuperar(n0_sinc_t *s, const n0_transporte_t *t, bool (*prisa)(void)) {
    if (!g_hay || ajustes_repasos_cotejados()) return;
    repasos_vaciar();
    // Con el aparato en el nombre: en otro, el servidor contesta otra cosa y no se puede seguir.
    char pi[sizeof(DIR_DATOS) + 32];
    snprintf(pi, sizeof(pi), DIR_DATOS "/repasos-%llx.pi", (unsigned long long)g_aparato);
    FILE *f = enderezar(pi) ? fopen(pi, "ab") : NULL;
    if (!f) {
        ESP_LOGE(ETQ, "no se abre %s", pi);
        return;
    }
    long hay = cuantos(f);
    const uint8_t *ops = NULL;
    size_t n = 0;
    n0_sinc_res_t r;
    bool escrito = true, corta = false;
    while ((r = n0_sinc_recuperar(s, (uint64_t)hay, &ops, &n, t)) == N0_SINC_OK && n > 0) {
        // Todos miden lo mismo, y de eso vive este fichero.
        if (n % REG != 0) {
            r = N0_SINC_RESPUESTA_MALA;
            break;
        }
        for (size_t off = 0, k; escrito && off < n; off += k) {
            k = n - off < sizeof(g_lote) ? n - off : sizeof(g_lote);
            memcpy(g_lote, ops + off, k);  // la tarjeta lee de la RAM interna
            escrito = fwrite(g_lote, 1, k, f) == k;
        }
        hay += (long)(n / REG);
        if (!escrito || (corta = prisa && prisa())) break;
    }
    escrito = fclose(f) == 0 && escrito;
    if (corta || !escrito || r != N0_SINC_OK) {
        ESP_LOGW(ETQ, "quedan respuestas por recuperar (%ld): %s", hay,
                 corta ? "sigue otro día" : !escrito ? "no se pudo escribir en la tarjeta" : n0_sinc_str(r));
        return;
    }
    int van = 0;
    if (juntar(pi, &van))
        ESP_LOGI(ETQ, "cotejado con la Pi: %ld registro(s) suyos y %d que no tenía", hay, van);
    else
        ESP_LOGE(ETQ, "no se pudo juntar lo de la Pi con lo de aquí: se intenta otra vez en la próxima");
}

void repasos_subir(n0_sinc_t *s, const n0_transporte_t *t, bool (*prisa)(void)) {
    repasos_vaciar();
    if (!g_hay) return;
    FILE *f = fopen(FICHERO, "rb");
    if (!f) return;  // aún no se ha contestado nada
    const uint64_t subido = ajustes_repasos_subido();
    const long total = cuantos(f);
    uint64_t ultimo;
    long i = tras_el_ultimo(f, subido, &ultimo);
    if (fseek(f, i * REG, SEEK_SET) != 0) i = total;
    int subidas = 0;
    n0_sinc_res_t r = N0_SINC_OK;
    while (i < total && r == N0_SINC_OK && !(prisa && prisa())) {
        size_t n = 0;
        for (; i < total && n + REG <= sizeof(g_lote); i++) {
            if (fread(g_lote + n, 1, REG, f) != REG) break;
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

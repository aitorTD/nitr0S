// actualiza — ver actualiza.h.
#include "actualiza.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_system.h"

#include "../../../nucleo/almacen.h"
#include "../../../nucleo/novedad.h"
#include "../../../nucleo/sha256.h"
#include "ajustes.h"
#include "energia.h"
#include "red.h"
#include "relevo.h"

#ifndef NITR0S_VERSION
#define NITR0S_VERSION "sin versión"
#endif

static const char *ETQ = "actualiza";

static n0_novedad_t g_nov;

// Un corte a mitad de la copia deja el aparato con la fábrica hasta que haya cable.
static bool corriente(void) {
    energia_t e;
    if (usb_serial_jtag_is_connected()) return true;
    return energia_leer(&e) && (e.cargando || e.pct >= 30);
}

void actualiza_arranca(void) {
    ajustes_novedad(&g_nov);
    // Quedarse sin pila no es culpa de la versión.
    if (esp_reset_reason() == ESP_RST_BROWNOUT) return;
    bool guardar;
    n0_novedad_t n = g_nov;
    const bool volver = n0_nov_arranca(&n, relevo_fecha(), &guardar);
    if (volver) {
        energia_init();
        // Sin corriente no se copia nada: se deja apuntado y se mira en el próximo.
        if (!corriente()) return;
        ESP_LOGE(ETQ, "esta versión no aguanta en pie: vuelvo a la anterior");
    }
    g_nov = n;
    if (guardar) ajustes_fijar_novedad(&g_nov);
    if (volver) relevo_copiar(RELEVO_ANTERIOR);  // si vuelve es que no hay: se sigue con esta
    if (g_nov.prueba) ESP_LOGW(ETQ, "versión a prueba, arranque %u", (unsigned)g_nov.arranques);
}

void actualiza_sana(void) {
    if (!n0_nov_sana(&g_nov)) return;
    ajustes_fijar_novedad(&g_nov);
    ESP_LOGI(ETQ, "la versión nueva funciona: se queda");
}

typedef struct {
    uint32_t off, tope;
    bool (*prisa)(void);
} bajada_t;

static bool trozo(void *ctx, const uint8_t *b, size_t n) {
    bajada_t *d = ctx;
    if (n > d->tope - d->off || !relevo_escribir(RELEVO_ESPERA, d->off, b, n)) return false;
    d->off += (uint32_t)n;
    const uint32_t hecho = d->off - d->off % N0_NOV_BLOQUE;
    if (hecho != g_nov.bajado) {
        g_nov.bajado = hecho;
        ajustes_fijar_novedad(&g_nov);
    }
    return !(d->prisa && d->prisa());
}

static bool es_la_anunciada(const n0_firmware_t *f) {
    static uint8_t b[1024];
    n0_sha256_t s;
    n0_sha256_init(&s);
    for (uint32_t o = 0; o < f->tamano;) {
        const size_t k = f->tamano - o < sizeof(b) ? f->tamano - o : sizeof(b);
        if (!relevo_leer(RELEVO_ESPERA, o, b, k)) return false;
        n0_sha256_add(&s, b, k);
        o += (uint32_t)k;
    }
    uint8_t h[32];
    char hx[65];
    n0_sha256_fin(&s, h);
    for (int i = 0; i < 32; i++) snprintf(hx + 2 * i, 3, "%02x", h[i]);
    return strcmp(hx, f->hash) == 0;
}

void actualiza_bajar(bool (*prisa)(void)) {
    n0_firmware_t f;
    if (!n0_almacen_firmware(&f) || f.tamano == 0 || f.tamano > RELEVO_HUECO) return;
    if (!n0_nov_toca_bajar(&g_nov, &f, relevo_fecha()) || !corriente()) return;

    char ruta[96];
    snprintf(ruta, sizeof(ruta), "/v1/content/%s", f.hash);
    bajada_t d = {.off = g_nov.bajado < f.tamano ? g_nov.bajado : 0, .tope = f.tamano, .prisa = prisa};
    ESP_LOGI(ETQ, "bajo la %s desde el byte %u de %u", f.version, (unsigned)d.off, (unsigned)f.tamano);
    int http = 0;
    red_bajar_flujo(ruta, d.off, trozo, &d, &http);
    if (d.off < f.tamano) {
        ESP_LOGW(ETQ, "se queda en %u de %u (HTTP %d)", (unsigned)d.off, (unsigned)f.tamano, http);
        // Un servidor que no sabe seguir por la mitad: desde el principio.
        if (d.off == g_nov.bajado && d.off > 0 && (http == 200 || http == 416)) g_nov.bajado = 0;
        ajustes_fijar_novedad(&g_nov);
        return;
    }
    relevo_imagen_t im;
    if (!es_la_anunciada(&f)) {
        ESP_LOGE(ETQ, "lo que ha llegado no es lo anunciado: se vuelve a bajar");
        g_nov.bajado = 0;
    } else if (!relevo_mirar(RELEVO_ESPERA, &im) || im.fecha != (uint32_t)f.fecha_s) {
        ESP_LOGE(ETQ, "la %s no es un nitr0S que se pueda poner", f.version);
        memcpy(g_nov.mala, g_nov.hash, sizeof(g_nov.mala));
    } else {
        g_nov.entera = true;
        ESP_LOGI(ETQ, "la %s está lista", f.version);
    }
    ajustes_fijar_novedad(&g_nov);
}

n0_err_t actualiza_estado(n0_ctx_t *c, n0_fw_t *out) {
    (void)c;
    memset(out, 0, sizeof(*out));
    n0_firmware_t f;
    const bool hay = n0_almacen_firmware(&f);
    out->estado = (uint8_t)n0_nov_estado(&g_nov, hay ? &f : NULL, relevo_fecha());
    out->corriente = corriente();
    snprintf(out->esta, sizeof(out->esta), "%s", NITR0S_VERSION);
    if (hay && out->estado != N0_FW_AL_DIA) {
        snprintf(out->nueva, sizeof(out->nueva), "%s", f.version);
        if (f.tamano && !strcmp(g_nov.hash, f.hash))
            out->bajado = g_nov.entera ? 100 : (uint8_t)((uint64_t)g_nov.bajado * 100 / f.tamano % 101);
    }
    relevo_imagen_t im;
    if (relevo_leer_version(RELEVO_ANTERIOR, &im) && im.fecha != relevo_fecha())
        memcpy(out->anterior, im.version, sizeof(out->anterior));
    return N0_OK;
}

bool actualiza_preparar(bool anterior) {
    relevo_imagen_t im;
    if (!corriente()) return false;
    if (anterior) return relevo_mirar(RELEVO_ANTERIOR, &im);
    return g_nov.entera && relevo_mirar(RELEVO_ESPERA, &im) && relevo_guardar_esta();
}

void actualiza_poner(bool anterior) {
    relevo_imagen_t im;
    // La anterior ya demostró que arranca.
    if (!anterior && relevo_leer_version(RELEVO_ESPERA, &im)) {
        n0_nov_a_prueba(&g_nov, im.fecha);
        if (!ajustes_fijar_novedad(&g_nov)) esp_restart();  // sin red de seguridad, no
    }
    relevo_copiar(anterior ? RELEVO_ANTERIOR : RELEVO_ESPERA);
    esp_restart();
}

// relevo — ver relevo.h.
#include "relevo.h"

#include <string.h>

#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_cpu.h"
#include "esp_flash.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_private/esp_flash_internal.h"
#include "soc/rtc.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/timer_group_struct.h"
#include "esp_ipc_isr.h"
#include "hal/mmu_ll.h"
#include "hal/wdt_hal.h"
#include "rom/cache.h"

#ifndef NITR0S_FECHA
#define NITR0S_FECHA 0
#endif

static const char *ETQ = "relevo";

#define BLOQUE 0x10000u
#define SECTOR 0x1000u
#define DESC (sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t))

const __attribute__((used, section(".rodata_custom_desc"))) relevo_marca_t g_marca = {
    .firma = RELEVO_FIRMA, .fecha = NITR0S_FECHA};

// Leída de verdad y no como constante: si nadie la mira, el enlazador la quita de la imagen.
uint32_t relevo_fecha(void) { return ((const volatile relevo_marca_t *)&g_marca)->fecha; }

// Dónde empieza app1, o 0 si no es la que corre. Es la única puerta a escribir: con
// cualquier otra tabla, o corriendo desde app0, aquí no se escribe nada.
static uint32_t base(void) {
    const esp_partition_t *p = esp_ota_get_running_partition();
    if (!p || p->subtype != ESP_PARTITION_SUBTYPE_APP_OTA_1 || p->size < 3 * RELEVO_HUECO + BLOQUE ||
        p->address % BLOQUE != 0)
        return 0;
    return p->address;
}

static bool cabe(relevo_sitio_t s, uint32_t off, size_t n) {
    return (s == RELEVO_ESPERA || s == RELEVO_ANTERIOR) && n <= RELEVO_HUECO && off <= RELEVO_HUECO - n;
}

bool relevo_escribir(relevo_sitio_t s, uint32_t off, const void *datos, size_t n) {
    const uint32_t b = base();
    if (!b || !cabe(s, off, n)) return false;
    const uint32_t donde = b + (uint32_t)s * RELEVO_HUECO + off;
    const uint8_t *d = datos;
    // ESP-IDF no deja escribir en la partición de la que se corre. Se le levanta la mano
    // solo mientras dura esto, que ya ha comprobado que cae fuera de la imagen viva.
    esp_flash_set_dangerous_write_protection(esp_flash_default_chip, false);
    esp_err_t e = ESP_OK;
    for (size_t h = 0; h < n && e == ESP_OK;) {
        const uint32_t p = donde + h;
        size_t k = BLOQUE - p % BLOQUE;
        if (k > n - h) k = n - h;
        if (p % BLOQUE == 0) e = esp_flash_erase_region(esp_flash_default_chip, p, BLOQUE);
        if (e == ESP_OK) e = esp_flash_write(esp_flash_default_chip, d + h, p, k);
        h += k;
    }
    esp_flash_set_dangerous_write_protection(esp_flash_default_chip, true);
    if (e != ESP_OK) ESP_LOGE(ETQ, "no se pudo escribir en 0x%x: %s", (unsigned)donde, esp_err_to_name(e));
    return e == ESP_OK;
}

bool relevo_leer(relevo_sitio_t s, uint32_t off, void *datos, size_t n) {
    const uint32_t b = base();
    return b && cabe(s, off, n) &&
           esp_flash_read(esp_flash_default_chip, datos, b + (uint32_t)s * RELEVO_HUECO + off, n) == ESP_OK;
}

static bool descripcion(uint32_t dir, relevo_imagen_t *out) {
    static struct {
        esp_app_desc_t app;
        relevo_marca_t marca;
    } d;
    if (esp_flash_read(esp_flash_default_chip, &d, dir + DESC, sizeof(d)) != ESP_OK) return false;
    if (d.app.magic_word != ESP_APP_DESC_MAGIC_WORD || d.marca.firma != RELEVO_FIRMA ||
        strncmp(d.app.project_name, esp_app_get_description()->project_name, sizeof(d.app.project_name)) != 0)
        return false;
    out->n = 0;
    out->fecha = d.marca.fecha;
    memcpy(out->version, d.app.version, sizeof(out->version));
    out->version[sizeof(out->version) - 1] = 0;
    return true;
}

static bool mirar_en(uint32_t dir, relevo_imagen_t *out) {
    // La comprobación entera de ESP-IDF, la misma que hace el gestor de arranque.
    const esp_partition_pos_t pos = {.offset = dir, .size = RELEVO_HUECO};
    esp_image_metadata_t m;
    if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &m) != ESP_OK) return false;
    if (!descripcion(dir, out)) return false;
    out->n = m.image_len;
    return true;
}

bool relevo_leer_version(relevo_sitio_t s, relevo_imagen_t *out) {
    const uint32_t b = base();
    return b && cabe(s, 0, 0) && descripcion(b + (uint32_t)s * RELEVO_HUECO, out);
}

bool relevo_mirar(relevo_sitio_t s, relevo_imagen_t *out) {
    const uint32_t b = base();
    return b && cabe(s, 0, 0) && mirar_en(b + (uint32_t)s * RELEVO_HUECO, out);
}

// Internos y alineados: con la caché suspendida no hay otra memoria.
static DRAM_ATTR __attribute__((aligned(16))) uint8_t g_buf[SECTOR];
static DRAM_ATTR __attribute__((aligned(16))) uint8_t g_ver[SECTOR];

// Cuánto mide la que corre, de su cabecera. No se usa mirar_en() con ella porque vuelve a
// mapear la flash desde la que se ejecuta y el emulador, al soltarla, borra ese código.
// Que ha quedado entera se comprueba después, sobre la copia.
static uint32_t mide_esta(uint32_t b) {
    esp_image_header_t h;
    if (esp_flash_read(esp_flash_default_chip, &h, b, sizeof(h)) != ESP_OK ||
        h.magic != ESP_IMAGE_HEADER_MAGIC || !h.hash_appended)
        return 0;
    uint32_t n = sizeof(h);
    for (int i = 0; i < h.segment_count; i++) {
        esp_image_segment_header_t g;
        if (n > RELEVO_HUECO || esp_flash_read(esp_flash_default_chip, &g, b + n, sizeof(g)) != ESP_OK ||
            g.data_len > RELEVO_HUECO)
            return 0;
        n += sizeof(g) + g.data_len;
    }
    n = ((n + 16) & ~15u) + 32;  // la suma, a 16, y el resumen
    return n <= RELEVO_HUECO ? n : 0;
}

bool relevo_guardar_esta(void) {
    const uint32_t b = base(), n = b ? mide_esta(b) : 0;
    relevo_imagen_t ya;
    if (!n) return false;
    for (uint32_t o = 0; o < n; o += SECTOR) {
        const size_t k = n - o < SECTOR ? n - o : SECTOR;
        if (esp_flash_read(esp_flash_default_chip, g_buf, b + o, k) != ESP_OK ||
            !relevo_escribir(RELEVO_ANTERIOR, o, g_buf, k))
            return false;
        if (o % BLOQUE == 0) vTaskDelay(1);
    }
    return relevo_mirar(RELEVO_ANTERIOR, &ya) && ya.n == n;
}

// --- De aquí al final, NADA QUE VIVA EN LA FLASH ----------------------------------
//
// Ni una función, ni una cadena, ni la tabla de un switch. Lo que se llama desde aquí es
// ROM o está en la IRAM: es el mismo camino por el que ESP-IDF escribe un volcado de
// memoria tras un pánico. herramientas/en-la-ram.py lo comprueba sobre el .elf.

static IRAM_ATTR __attribute__((noinline)) bool pasar_sector(uint32_t a, uint32_t de) {
    for (int intento = 0; intento < 4; intento++) {
        if (esp_flash_read(esp_flash_default_chip, g_buf, de, SECTOR) != ESP_OK) continue;
        // La primera vez ya está borrado; si no salió, se borra y se repite.
        if (intento > 0 && esp_flash_erase_region(esp_flash_default_chip, a, SECTOR) != ESP_OK) continue;
        if (esp_flash_write(esp_flash_default_chip, g_buf, a, SECTOR) != ESP_OK) continue;
        if (esp_flash_read(esp_flash_default_chip, g_ver, a, SECTOR) != ESP_OK) continue;
        uint32_t dif = 0;
        const uint32_t *x = (const uint32_t *)g_buf, *y = (const uint32_t *)g_ver;
        for (unsigned i = 0; i < SECTOR / 4; i++) dif |= x[i] ^ y[i];
        if (dif == 0) return true;
    }
    return false;
}

// EL ENSAYO, ANTES DE BORRAR NADA. El 23-12-2026 la primera actualización de verdad dejó el
// hueco borrado y sin escribir: esp_flash_read() llama por una tabla de punteros a una
// función que vivía en la flash. Aquí se quita de en medio la flash entera, como si ya
// estuviera borrada, y se copia un sector a un sitio que no usa nadie. Si falta algo se
// cae ahora, el guardián reinicia, y arranca la versión de siempre.
static IRAM_ATTR __attribute__((noinline)) bool a_ciegas(uint32_t prueba, uint32_t de) {
    mmu_ll_unmap_all(0);
    Cache_Invalidate_ICache_All();
    Cache_Invalidate_DCache_All();
    return esp_flash_erase_region(esp_flash_default_chip, prueba, BLOQUE) == ESP_OK &&
           pasar_sector(prueba, de);
}

static IRAM_ATTR __attribute__((noinline, noreturn)) void pisar(uint32_t a, uint32_t de, uint32_t n) {
    bool ok = a_ciegas(a + 3 * RELEVO_HUECO, de);
    for (uint32_t o = 0; o < n && ok; o += BLOQUE)
        ok = esp_flash_erase_region(esp_flash_default_chip, a + o, BLOQUE) == ESP_OK;
    for (uint32_t o = SECTOR; o < n && ok; o += SECTOR) ok = pasar_sector(a + o, de + o);
    // La cabecera, la última: hasta aquí no arranca. Si algo ha fallado, no se pone.
    if (ok) pasar_sector(a, de);
    esp_rom_software_reset_system();
    for (;;) {}
}

static void parar_guardianes(void) {
    wdt_hal_context_t t0 = {.inst = WDT_MWDT0, .mwdt_dev = &TIMERG0};
    wdt_hal_context_t t1 = {.inst = WDT_MWDT1, .mwdt_dev = &TIMERG1};
    wdt_hal_write_protect_disable(&t0);
    wdt_hal_disable(&t0);
    wdt_hal_write_protect_enable(&t0);
    wdt_hal_write_protect_disable(&t1);
    wdt_hal_disable(&t1);
    wdt_hal_write_protect_enable(&t1);
    // Y uno que sí: este aparato no tiene botón de reinicio. Si la copia se atasca, a los
    // noventa segundos se reinicia solo.
    wdt_hal_context_t r = RWDT_HAL_CONTEXT_DEFAULT();
    wdt_hal_init(&r, WDT_RWDT, 0, false);
    wdt_hal_write_protect_disable(&r);
    wdt_hal_config_stage(&r, WDT_STAGE0, 90u * rtc_clk_slow_freq_get_hz(), WDT_STAGE_ACTION_RESET_SYSTEM);
    wdt_hal_enable(&r);
    wdt_hal_write_protect_enable(&r);
}

void relevo_copiar(relevo_sitio_t s) {
    const uint32_t b = base();
    relevo_imagen_t im;
    if (!b || !relevo_mirar(s, &im) || im.n > RELEVO_HUECO) {
        ESP_LOGE(ETQ, "lo que hay en el sitio %d no es un nitr0S entero: no toco nada", (int)s);
        return;
    }
    ESP_LOGW(ETQ, "pongo la %s (%u bytes). No me apagues.", im.version, (unsigned)im.n);
    vTaskDelay(pdMS_TO_TICKS(100));  // que la línea salga por el cable
    const uint32_t de = b + (uint32_t)s * RELEVO_HUECO;

    // El otro núcleo, primero a un bucle que vive en la RAM y luego parado del todo: si se le
    // para donde pille, puede quedarse a medio leer de la flash.
    esp_ipc_isr_stall_other_cpu();
    portDISABLE_INTERRUPTS();
    esp_cpu_stall(!esp_cpu_get_core_id());
    parar_guardianes();
    esp_flash_app_disable_os_functions(esp_flash_default_chip);
    pisar(b, de, im.n);
}

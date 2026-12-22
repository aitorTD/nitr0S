// movil — ver movil.h.
#include "movil.h"

#include <string.h>

#include "ajustes.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *ETQ = "movil";

// No tiene cabecera propia en NimBLE; los ejemplos de Espressif la declaran así.
void ble_store_config_init(void);

static volatile bool g_lista;      // la pila contesta
static volatile bool g_dentro;     // conectado, cifrado y emparejado
static volatile bool g_llamando;   // se acepta que alguien entre
static volatile bool g_enlazando;  // se acepta a uno NUEVO
static volatile uint16_t g_con = BLE_HS_CONN_HANDLE_NONE;
static bool g_arriba;
static SemaphoreHandle_t g_fin;
static uint8_t g_bateria;
static ble_addr_t g_conocido;
static bool g_hay_conocido;

// --- El mando ----------------------------------------------------------------

// Un byte con dos teclas de volumen que no se pulsan nunca: iOS pide que un mando tenga
// teclas para tratarlo como tal.
static const uint8_t MAPA[] = {
    0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01, 0x85, 0x01, 0x15, 0x00, 0x25, 0x01, 0x75,
    0x01, 0x95, 0x02, 0x09, 0xE9, 0x09, 0xEA, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, 0xC0,
};
static const uint8_t INFO[] = {0x11, 0x01, 0x00, 0x02};       // HID 1.11, sin país, conectable
static const uint8_t REF[] = {0x01, 0x01};                    // informe 1, de entrada
static const uint8_t PNP[] = {0x02, 0x3A, 0x30, 0x01, 0x00, 0x00, 0x01};  // Espressif
static const uint8_t NADA[] = {0x00};
static const char FABRICANTE[] = "nitr0S";

enum { D_MAPA = 1, D_INFO, D_REF, D_INFORME, D_PNP, D_FABRICANTE, D_BATERIA, D_CONTROL };

static int al_acceso(uint16_t con, uint16_t atr, struct ble_gatt_access_ctxt *x, void *arg) {
    (void)con;
    (void)atr;
    if (x->op == BLE_GATT_ACCESS_OP_WRITE_CHR) return 0;  // «suspende», «despierta»: vale
    const void *d = NADA;
    uint16_t n = 1;
    switch ((int)(intptr_t)arg) {
        case D_MAPA: d = MAPA; n = sizeof(MAPA); break;
        case D_INFO: d = INFO; n = sizeof(INFO); break;
        case D_REF: d = REF; n = sizeof(REF); break;
        case D_PNP: d = PNP; n = sizeof(PNP); break;
        case D_FABRICANTE: d = FABRICANTE; n = sizeof(FABRICANTE) - 1; break;
        case D_BATERIA: d = &g_bateria; break;
        default: break;
    }
    return os_mbuf_append(x->om, d, n) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

#define U16(x) BLE_UUID16_DECLARE(x)
#define DATO(x) .access_cb = al_acceso, .arg = (void *)(intptr_t)(x)
#define LEER_CIFRADO (BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC)
static uint16_t g_informe;

static const struct ble_gatt_svc_def SERVICIOS[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = U16(0x1812),  // HID
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {.uuid = U16(0x2A4A), DATO(D_INFO), .flags = LEER_CIFRADO},
             {.uuid = U16(0x2A4B), DATO(D_MAPA), .flags = LEER_CIFRADO},
             {.uuid = U16(0x2A4C), DATO(D_CONTROL), .flags = BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_WRITE_ENC},
             {.uuid = U16(0x2A4D),
              DATO(D_INFORME),
              .val_handle = &g_informe,
              .flags = LEER_CIFRADO | BLE_GATT_CHR_F_NOTIFY,
              .descriptors =
                  (struct ble_gatt_dsc_def[]){
                      {.uuid = U16(0x2908), .att_flags = BLE_ATT_F_READ | BLE_ATT_F_READ_ENC, DATO(D_REF)},
                      {0},
                  }},
             {0},
         }},
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = U16(0x180A),  // quién es
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {.uuid = U16(0x2A29), DATO(D_FABRICANTE), .flags = BLE_GATT_CHR_F_READ},
             {.uuid = U16(0x2A50), DATO(D_PNP), .flags = BLE_GATT_CHR_F_READ},
             {0},
         }},
    {.type = BLE_GATT_SVC_TYPE_PRIMARY,
     .uuid = U16(0x180F),  // la batería: sale en el teléfono
     .characteristics =
         (struct ble_gatt_chr_def[]){
             {.uuid = U16(0x2A19), DATO(D_BATERIA), .flags = BLE_GATT_CHR_F_READ},
             {0},
         }},
    {0},
};

// --- La conexión -------------------------------------------------------------

static int al_suceso(struct ble_gap_event *ev, void *arg);

static void anunciarse(void) {
    static const ble_uuid16_t HID = BLE_UUID16_INIT(0x1812);
    struct ble_hs_adv_fields f = {0};
    // Al llamar no se deja ver: solo tiene que encontrarlo quien ya lo conoce.
    f.flags = BLE_HS_ADV_F_BREDR_UNSUP | (g_enlazando ? BLE_HS_ADV_F_DISC_GEN : 0);
    f.uuids16 = &HID;
    f.num_uuids16 = 1;
    f.uuids16_is_complete = 1;
    f.appearance = 0x0180;  // mando a distancia
    f.appearance_is_present = 1;
    f.name = (const uint8_t *)FABRICANTE;
    f.name_len = sizeof(FABRICANTE) - 1;
    f.name_is_complete = 1;
    struct ble_gap_adv_params p = {0};
    p.conn_mode = BLE_GAP_CONN_MODE_UND;
    p.disc_mode = g_enlazando ? BLE_GAP_DISC_MODE_GEN : BLE_GAP_DISC_MODE_NON;
    // Cada 20 ms, que es lo que pide Apple para que el teléfono lo pille al momento.
    p.itvl_min = p.itvl_max = BLE_GAP_ADV_ITVL_MS(20);
    int e = ble_gap_adv_set_fields(&f);
    if (e == 0) e = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER, &p, al_suceso, NULL);
    if (e != 0 && e != BLE_HS_EALREADY) ESP_LOGW(ETQ, "no se pudo anunciar: %d", e);
}

static int al_suceso(struct ble_gap_event *ev, void *arg) {
    (void)arg;
    struct ble_gap_conn_desc d;
    switch (ev->type) {
        case BLE_GAP_EVENT_CONNECT:
            if (ev->connect.status != 0) {
                if (g_llamando) anunciarse();
                return 0;
            }
            g_con = ev->connect.conn_handle;
            // Se pide cifrar ya. Con uno conocido es inmediato; con uno nuevo es lo que le
            // saca al teléfono el «¿enlazar?».
            ble_gap_security_initiate(g_con);
            return 0;
        case BLE_GAP_EVENT_DISCONNECT:
            g_con = BLE_HS_CONN_HANDLE_NONE;
            g_dentro = false;
            if (g_llamando) anunciarse();
            return 0;
        case BLE_GAP_EVENT_ENC_CHANGE:
            if (ev->enc_change.status != 0 || ble_gap_conn_find(ev->enc_change.conn_handle, &d) != 0) {
                ESP_LOGW(ETQ, "no se cifró: %d", ev->enc_change.status);
                ble_gap_terminate(ev->enc_change.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                return 0;
            }
            if (!g_enlazando && (!g_hay_conocido || ble_addr_cmp(&d.peer_id_addr, &g_conocido) != 0)) {
                // Un desconocido que ha entrado mientras se llamaba al nuestro.
                ESP_LOGW(ETQ, "no es el teléfono enlazado: fuera");
                ble_gap_unpair(&d.peer_id_addr);
                ble_gap_terminate(ev->enc_change.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                return 0;
            }
            if (d.sec_state.bonded) g_dentro = true;
            return 0;
        case BLE_GAP_EVENT_REPEAT_PAIRING:
            // El teléfono lo ha olvidado y quiere volver a empezar. Solo si se está enlazando.
            if (!g_enlazando || ble_gap_conn_find(ev->repeat_pairing.conn_handle, &d) != 0)
                return BLE_GAP_REPEAT_PAIRING_IGNORE;
            ble_store_util_delete_peer(&d.peer_id_addr);
            return BLE_GAP_REPEAT_PAIRING_RETRY;
        default:
            return 0;
    }
}

// --- Subir y bajar -----------------------------------------------------------

static void al_sincronizar(void) {
    ble_hs_util_ensure_addr(0);
    g_lista = true;
}

static void tarea(void *arg) {
    (void)arg;
    nimble_port_run();  // hasta nimble_port_stop()
    xSemaphoreGive(g_fin);
    nimble_port_freertos_deinit();
}

static bool subir(int bateria_pct) {
    if (g_arriba) return true;
    if (!g_fin) g_fin = xSemaphoreCreateBinary();
    if (!g_fin) return false;
    g_bateria = (uint8_t)(bateria_pct < 0 ? 0 : bateria_pct > 100 ? 100 : bateria_pct);
    g_lista = g_dentro = false;
    g_con = BLE_HS_CONN_HANDLE_NONE;
    esp_err_t e = nimble_port_init();
    if (e != ESP_OK) {
        ESP_LOGE(ETQ, "el Bluetooth no arranca: %s", esp_err_to_name(e));
        return false;
    }
    ble_hs_cfg.sync_cb = al_sincronizar;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    int r = ble_gatts_count_cfg(SERVICIOS);
    if (r == 0) r = ble_gatts_add_svcs(SERVICIOS);
    if (r == 0) r = ble_svc_gap_device_name_set(FABRICANTE);
    if (r != 0) {
        ESP_LOGE(ETQ, "los servicios no entran: %d", r);
        nimble_port_deinit();
        return false;
    }
    ble_svc_gap_device_appearance_set(0x0180);
    ble_store_config_init();
    nimble_port_freertos_init(tarea);
    g_arriba = true;
    for (int i = 0; i < 100 && !g_lista; i++) vTaskDelay(pdMS_TO_TICKS(20));
    if (!g_lista) {
        ESP_LOGE(ETQ, "la pila no contesta");
        movil_colgar();
        return false;
    }
    int n = 0;
    g_hay_conocido = ble_store_util_bonded_peers(&g_conocido, &n, 1) == 0 && n > 0;
    ESP_LOGI(ETQ, "Bluetooth encendido, memoria interna: %u libres, hueco mayor %u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    return true;
}

void movil_colgar(void) {
    if (!g_arriba) return;
    g_llamando = g_enlazando = false;
    if (g_lista) {
        ble_gap_adv_stop();
        // Se despide, para que el teléfono lo sepa ya y no al cabo de unos segundos.
        uint16_t c = g_con;
        if (c != BLE_HS_CONN_HANDLE_NONE && ble_gap_terminate(c, BLE_ERR_REM_USER_CONN_TERM) == 0)
            for (int i = 0; i < 25 && g_con != BLE_HS_CONN_HANDLE_NONE; i++) vTaskDelay(pdMS_TO_TICKS(20));
    }
    if (nimble_port_stop() == 0) xSemaphoreTake(g_fin, pdMS_TO_TICKS(2000));
    nimble_port_deinit();
    g_arriba = g_dentro = g_lista = false;
    ESP_LOGI(ETQ, "Bluetooth apagado");
}

static bool esperar(int ms, bool (*prisa)(void)) {
    const int64_t t0 = esp_timer_get_time();
    while (!g_dentro && esp_timer_get_time() - t0 < (int64_t)ms * 1000) {
        if (prisa && prisa()) break;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    if (g_dentro) ESP_LOGI(ETQ, "teléfono dentro a los %d ms", (int)((esp_timer_get_time() - t0) / 1000));
    return g_dentro;
}

// --- Lo que se usa desde fuera -----------------------------------------------

bool movil_enlazado(void) { return ajustes_movil(); }

bool movil_enlazar(int bateria_pct, bool (*prisa)(void)) {
    movil_colgar();
    if (!subir(bateria_pct)) return false;
    ble_store_clear();
    ajustes_fijar_movil(false);
    g_enlazando = g_llamando = true;
    anunciarse();
    bool ok = esperar(MOVIL_ENLAZAR_MS, prisa);
    if (ok) {
        ajustes_fijar_movil(true);
        // Que termine de leer lo que es el aparato, o no lo guardará como mando.
        for (int i = 0; i < 40 && g_dentro; i++) vTaskDelay(pdMS_TO_TICKS(100));
    }
    movil_colgar();
    return ok;
}

bool movil_llamar(int bateria_pct, bool (*prisa)(void)) {
    if (!movil_enlazado() || !subir(bateria_pct)) return false;
    g_llamando = true;
    anunciarse();
    if (esperar(MOVIL_LLAMAR_MS, prisa)) return true;
    ESP_LOGW(ETQ, "el teléfono no contesta");
    movil_colgar();
    return false;
}

void movil_olvidar(void) {
    if (subir(0)) ble_store_clear();
    movil_colgar();
    ajustes_fijar_movil(false);
}

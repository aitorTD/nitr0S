// ajustes — NVS, espacio de nombres propio, sin borrar nunca lo de fábrica.
#include "ajustes.h"

#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *ETQ = "ajustes";
static bool g_listo;

bool ajustes_init(void) {
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // ESP-IDF propone aquí nvs_flash_erase(). NO SE HACE: esta partición
        // es la de fábrica y guarda la calibración de radio del firmware
        // original. Mejor arrancar sin ajustes y decirlo que dejar el aparato
        // con la radio descalibrada para siempre.
        ESP_LOGE(ETQ, "NVS llena o de otra versión. NO se borra: es la de fábrica "
                      "y lleva la calibración de radio. El aparato seguirá sin ajustes.");
        return false;
    }
    if (e != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo abrir NVS");
        return false;
    }
    g_listo = true;
    return true;
}

// --- Leer y escribir ---------------------------------------------------------

static bool con_nvs(bool escritura, nvs_handle_t *h) {
    if (!g_listo) return false;
    return nvs_open(AJUSTES_ESPACIO, escritura ? NVS_READWRITE : NVS_READONLY, h) == ESP_OK;
}

bool ajustes_identidad(uint64_t *device_id, uint8_t *secreto, size_t cap, size_t *n) {
    if (!device_id || !secreto || !n) return false;
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return false;
    bool ok = false;
    size_t largo = cap;
    if (nvs_get_u64(h, "dev_id", device_id) == ESP_OK &&
        nvs_get_blob(h, "secreto", secreto, &largo) == ESP_OK && largo > 0) {
        *n = largo;
        ok = true;
    }
    nvs_close(h);
    return ok;
}

bool ajustes_fijar_identidad(uint64_t device_id, const uint8_t *secreto, size_t n) {
    if (!secreto || n == 0 || n > AJUSTES_MAX_SECRETO) return false;
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u64(h, "dev_id", device_id) == ESP_OK &&
              nvs_set_blob(h, "secreto", secreto, n) == ESP_OK &&
              nvs_commit(h) == ESP_OK;
    nvs_close(h);
    // El secreto NO se registra, ni truncado. Un secreto en el log de la
    // consola es un secreto en la pantalla de quien esté mirando.
    if (ok) ESP_LOGI(ETQ, "identidad guardada: aparato %llu", (unsigned long long)device_id);
    return ok;
}

static bool leer_cadena(const char *clave, char *dst, size_t cap) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return false;
    size_t largo = cap;
    bool ok = nvs_get_str(h, clave, dst, &largo) == ESP_OK && largo > 1;
    nvs_close(h);
    return ok;
}

static bool fijar_cadena(const char *clave, const char *valor) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_str(h, clave, valor) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool ajustes_wifi(char *ssid, size_t ssid_cap, char *clave, size_t clave_cap) {
    if (!ssid || !clave) return false;
    return leer_cadena("ssid", ssid, ssid_cap) && leer_cadena("clave", clave, clave_cap);
}

bool ajustes_fijar_wifi(const char *ssid, const char *clave) {
    if (!ssid || !clave || !*ssid) return false;
    // Se registra el SSID, que es público —va en el aire en cada baliza— y
    // NUNCA la contraseña.
    if (!fijar_cadena("ssid", ssid) || !fijar_cadena("clave", clave)) return false;
    ESP_LOGI(ETQ, "red guardada: %s", ssid);
    return true;
}

bool ajustes_servidor(char *url, size_t cap) { return leer_cadena("url", url, cap); }
bool ajustes_fijar_servidor(const char *url) {
    if (!url || !*url) return false;
    return fijar_cadena("url", url);
}

uint64_t ajustes_marca(void) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return 0;
    uint64_t v = 0;
    if (nvs_get_u64(h, "marca", &v) != ESP_OK) v = 0;
    nvs_close(h);
    return v;
}

bool ajustes_fijar_marca(uint64_t bytes) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u64(h, "marca", bytes) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

// --- El aprovisionamiento por consola ----------------------------------------

// LA CONSOLA TIENE QUE BLOQUEAR, Y POR DEFECTO NO LO HACE.
//
// Con CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG, la entrada estándar va por un VFS
// primitivo que devuelve en el acto: `fgets` no espera a que escribas nada,
// devuelve NULL, y el aprovisionamiento se da por fallido SIN DECIR POR QUÉ.
// Parece que el aparato ignora el teclado.
//
// Se arregla instalando el driver de verdad y diciéndole al VFS que lo use.
// Y de paso las terminaciones de línea: un Enter llega como CR, y sin
// traducirlo `fgets` nunca ve el '\n' que está esperando, con lo que vuelve a
// quedarse colgado aunque escribas.
static bool g_consola_lista;

static bool consola_bloqueante(void) {
    if (g_consola_lista) return true;
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    if (usb_serial_jtag_driver_install(&cfg) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo instalar el driver de la consola: no podré leer");
        return false;
    }
    usb_serial_jtag_vfs_use_driver();
    usb_serial_jtag_vfs_set_rx_line_endings(ESP_LINE_ENDINGS_CR);
    usb_serial_jtag_vfs_set_tx_line_endings(ESP_LINE_ENDINGS_CRLF);
    setvbuf(stdin, NULL, _IONBF, 0);
    g_consola_lista = true;
    return true;
}

// Lee una línea de la consola y le quita el salto. Devuelve false si se cerró.
static bool linea(const char *pregunta, char *dst, size_t cap) {
    printf("%s", pregunta);
    fflush(stdout);
    if (!fgets(dst, (int)cap, stdin)) return false;
    size_t n = strlen(dst);
    while (n > 0 && (dst[n - 1] == '\n' || dst[n - 1] == '\r')) dst[--n] = 0;
    return n > 0;
}

static int nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool ajustes_pedir_por_consola(void) {
    if (!g_listo) return false;
    if (!consola_bloqueante()) return false;
    char buf[256];

    printf("\n== nitr0S sin aprovisionar ==\n");
    printf("Lo que se escriba aquí va a NVS, en la flash interna. No se escribe\n");
    printf("en la tarjeta ni sale en el volcado.\n\n");

    uint64_t dev = 0;
    uint8_t secreto[AJUSTES_MAX_SECRETO];
    size_t n_sec = 0;
    if (!ajustes_identidad(&dev, secreto, sizeof(secreto), &n_sec)) {
        if (!linea("device_id (decimal): ", buf, sizeof(buf))) return false;
        if (sscanf(buf, "%llu", (unsigned long long *)&dev) != 1 || dev == 0) {
            printf("device_id no válido.\n");
            return false;
        }
        if (!linea("secreto (hexadecimal, 32 o 64 caracteres): ", buf, sizeof(buf))) return false;
        size_t largo = strlen(buf);
        if (largo % 2 != 0 || largo / 2 > AJUSTES_MAX_SECRETO || largo < 32) {
            printf("el secreto tiene que ser hexadecimal y de 16 bytes para arriba.\n");
            return false;
        }
        n_sec = largo / 2;
        for (size_t i = 0; i < n_sec; i++) {
            int a = nibble(buf[2 * i]), b = nibble(buf[2 * i + 1]);
            if (a < 0 || b < 0) {
                printf("el secreto no es hexadecimal.\n");
                return false;
            }
            secreto[i] = (uint8_t)((a << 4) | b);
        }
        // Se borra de la pila en cuanto está guardado.
        bool ok = ajustes_fijar_identidad(dev, secreto, n_sec);
        memset(secreto, 0, sizeof(secreto));
        memset(buf, 0, sizeof(buf));
        if (!ok) return false;
    }

    char ssid[AJUSTES_MAX_SSID + 1], clave[AJUSTES_MAX_CLAVE + 1];
    if (!ajustes_wifi(ssid, sizeof(ssid), clave, sizeof(clave))) {
        if (!linea("SSID del wifi: ", ssid, sizeof(ssid))) return false;
        if (!linea("contraseña del wifi: ", clave, sizeof(clave))) return false;
        bool ok = ajustes_fijar_wifi(ssid, clave);
        memset(clave, 0, sizeof(clave));
        if (!ok) return false;
    }

    char url[AJUSTES_MAX_URL];
    if (!ajustes_servidor(url, sizeof(url))) {
        if (!linea("URL del servidor (sin barra final): ", url, sizeof(url))) return false;
        if (!ajustes_fijar_servidor(url)) return false;
    }

    printf("\nAprovisionado. Reiniciando para arrancar con ello.\n");
    return true;
}

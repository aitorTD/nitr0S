// ajustes — NVS, espacio de nombres propio, sin borrar nunca lo de fábrica.
#include "ajustes.h"

#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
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

// Guardar un ajuste son unos milisegundos, y cuando a la NVS le toca hacer limpieza, más de
// cien. Eso no es de la app que lo pide: contándoselo, cambiar un ajuste cerraba Ajustes con un
// APP-04 (24-12-2026).
static void (*g_al_tardar)(uint64_t us);
static int64_t g_desde;

void ajustes_al_tardar(void (*f)(uint64_t us)) { g_al_tardar = f; }

static void cerrar(nvs_handle_t h) {
    nvs_close(h);
    if (g_al_tardar) g_al_tardar((uint64_t)(esp_timer_get_time() - g_desde));
}

static bool con_nvs(bool escritura, nvs_handle_t *h) {
    if (!g_listo) return false;
    g_desde = esp_timer_get_time();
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
    cerrar(h);
    return ok;
}

bool ajustes_fijar_identidad(uint64_t device_id, const uint8_t *secreto, size_t n) {
    if (!secreto || n == 0 || n > AJUSTES_MAX_SECRETO) return false;
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    // Otra Pi, o la misma restaurada de una copia: puede faltarle algo de lo que ya se subió.
    nvs_erase_key(h, "rep_cotejo");
    bool ok = nvs_set_u64(h, "dev_id", device_id) == ESP_OK &&
              nvs_set_blob(h, "secreto", secreto, n) == ESP_OK &&
              nvs_commit(h) == ESP_OK;
    cerrar(h);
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
    cerrar(h);
    return ok;
}

static bool fijar_cadena(const char *clave, const char *valor) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_str(h, clave, valor) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

int ajustes_redes(ajustes_red_t out[AJUSTES_REDES]) {
    memset(out, 0, AJUSTES_REDES * sizeof(*out));
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return 0;
    size_t largo = AJUSTES_REDES * sizeof(*out);
    bool ok = nvs_get_blob(h, "redes", out, &largo) == ESP_OK && largo == AJUSTES_REDES * sizeof(*out);
    if (!ok) {
        // De cuando solo se guardaba una.
        memset(out, 0, AJUSTES_REDES * sizeof(*out));
        largo = sizeof(out[0].ssid);
        if (nvs_get_str(h, "ssid", out[0].ssid, &largo) != ESP_OK) out[0].ssid[0] = 0;
        largo = sizeof(out[0].clave);
        if (nvs_get_str(h, "clave", out[0].clave, &largo) != ESP_OK) out[0].clave[0] = 0;
    }
    cerrar(h);
    int n = 0;
    while (n < AJUSTES_REDES && out[n].ssid[0]) {
        out[n].ssid[sizeof(out[n].ssid) - 1] = 0;
        out[n].clave[sizeof(out[n].clave) - 1] = 0;
        n++;
    }
    return n;
}

bool ajustes_wifi(char *ssid, size_t ssid_cap, char *clave, size_t clave_cap) {
    if (!ssid || !clave) return false;
    ajustes_red_t r[AJUSTES_REDES];
    int n = ajustes_redes(r);
    if (n > 0) {
        snprintf(ssid, ssid_cap, "%s", r[0].ssid);
        snprintf(clave, clave_cap, "%s", r[0].clave);
    }
    memset(r, 0, sizeof(r));
    return n > 0;
}

static bool guardar_redes(const ajustes_red_t r[AJUSTES_REDES]) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_blob(h, "redes", r, AJUSTES_REDES * sizeof(*r)) == ESP_OK;
    // La de cuando solo se guardaba una: si se quedara, volvería al olvidarla.
    nvs_erase_key(h, "ssid");
    nvs_erase_key(h, "clave");
    ok = ok && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

bool ajustes_fijar_wifi(const char *ssid, const char *clave) {
    if (!ssid || !clave || !*ssid) return false;
    ajustes_red_t r[AJUSTES_REDES];
    int n = ajustes_redes(r), i = 0;
    while (i < n && strcmp(r[i].ssid, ssid) != 0) i++;
    if (i == AJUSTES_REDES) i--;  // llena: se pierde la última
    snprintf(r[i].ssid, sizeof(r[i].ssid), "%s", ssid);
    snprintf(r[i].clave, sizeof(r[i].clave), "%s", clave);
    const bool ok = guardar_redes(r);
    memset(r, 0, sizeof(r));
    if (ok) ESP_LOGI(ETQ, "red guardada: %s", ssid);
    return ok;
}

bool ajustes_olvidar_red(const char *ssid) {
    ajustes_red_t r[AJUSTES_REDES];
    const int n = ajustes_redes(r);
    int i = 0;
    while (i < n && strcmp(r[i].ssid, ssid) != 0) i++;
    bool ok = i < n;
    if (ok) {
        memmove(&r[i], &r[i + 1], (size_t)(AJUSTES_REDES - 1 - i) * sizeof(r[0]));
        memset(&r[AJUSTES_REDES - 1], 0, sizeof(r[0]));
        ok = guardar_redes(r);
    }
    memset(r, 0, sizeof(r));
    return ok;
}

// --- El interruptor del wifi -------------------------------------------------
bool ajustes_tests(uint32_t *v) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return false;
    bool ok = nvs_get_u32(h, "tests", v) == ESP_OK;
    cerrar(h);
    return ok;
}

bool ajustes_fijar_tests(uint32_t v) {
    uint32_t hay = 0;
    if (ajustes_tests(&hay) && hay == v) return true;  // no se gasta flash por lo mismo
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u32(h, "tests", v) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

static const char *const GUSTOS[N0_GUSTO__N] = {"aspecto", "inicio", "apagado", "orden", "ocultas", "orden2", "teclado", "sinc"};

uint32_t ajustes_gusto(n0_gusto_t cual, uint32_t si_no) {
    nvs_handle_t h;
    uint32_t v = si_no;
    if (!con_nvs(false, &h)) return si_no;
    uint8_t viejo = 0;
    if (nvs_get_u32(h, GUSTOS[cual], &v) != ESP_OK) {
        v = si_no;
        // Hasta la 0.9.8 el tema iba en otra clave, y el 4 era Noche, que ya no está.
        if (cual == N0_GUSTO_TEMA && nvs_get_u8(h, "tema", &viejo) == ESP_OK)
            v = viejo < 4 ? viejo : viejo == 4 ? 0 : viejo - 1u;
    }
    cerrar(h);
    return v;
}

bool ajustes_fijar_gusto(n0_gusto_t cual, uint32_t v) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u32(h, GUSTOS[cual], v) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

bool ajustes_palabras(char *dst, size_t cap) { return leer_cadena("palabras", dst, cap); }
bool ajustes_fijar_palabras(const char *texto) { return fijar_cadena("palabras", texto); }

bool ajustes_novedad(n0_novedad_t *n) {
    memset(n, 0, sizeof(*n));
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return false;
    size_t k = sizeof(*n);
    const bool ok = nvs_get_blob(h, "novedad", n, &k) == ESP_OK && k == sizeof(*n);
    cerrar(h);
    if (!ok) memset(n, 0, sizeof(*n));
    n->hash[sizeof(n->hash) - 1] = n->mala[sizeof(n->mala) - 1] = 0;
    return ok;
}

bool ajustes_fijar_novedad(const n0_novedad_t *n) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    const bool ok = nvs_set_blob(h, "novedad", n, sizeof(*n)) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

bool ajustes_wifi_permitido(void) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return true;
    uint8_t v = 1;
    if (nvs_get_u8(h, "wifi_on", &v) != ESP_OK) v = 1;
    cerrar(h);
    return v != 0;
}

bool ajustes_fijar_wifi_permitido(bool si) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u8(h, "wifi_on", si ? 1 : 0) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    if (ok) ESP_LOGI(ETQ, "wifi %s", si ? "encendido" : "APAGADO: no se sincroniza");
    return ok;
}

bool ajustes_servidor(char *url, size_t cap) { return leer_cadena("url", url, cap); }
bool ajustes_fijar_servidor(const char *url) {
    if (!url || !*url) return false;
    // Otro servidor: por dónde se llegaba al de antes ya no vale.
    nvs_handle_t h;
    if (con_nvs(true, &h)) {
        nvs_erase_key(h, "casa");
        nvs_commit(h);
        cerrar(h);
    }
    return fijar_cadena("url", url);
}

bool ajustes_casa(char *dst, size_t cap) { return leer_cadena("casa", dst, cap); }
bool ajustes_fijar_casa(const char *donde) {
    // Solo números, puntos, dos puntos y comas: esto acaba en una URL.
    if (!donde || !*donde || strlen(donde) >= AJUSTES_MAX_CASA || strspn(donde, "0123456789.:,") != strlen(donde))
        return false;
    char hay[AJUSTES_MAX_CASA];
    if (ajustes_casa(hay, sizeof(hay)) && strcmp(hay, donde) == 0) return true;
    return fijar_cadena("casa", donde);
}

static uint64_t leer_u64(const char *clave) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return 0;
    uint64_t v = 0;
    if (nvs_get_u64(h, clave, &v) != ESP_OK) v = 0;
    cerrar(h);
    return v;
}

static bool fijar_u64(const char *clave, uint64_t v) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_u64(h, clave, v) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

uint64_t ajustes_marca(void) { return leer_u64("marca"); }
uint64_t ajustes_repasos_techo(void) { return leer_u64("rep_techo"); }
bool ajustes_fijar_repasos_techo(uint64_t v) { return fijar_u64("rep_techo", v); }
uint64_t ajustes_repasos_subido(void) { return leer_u64("rep_subido"); }
bool ajustes_fijar_repasos_subido(uint64_t v) { return fijar_u64("rep_subido", v); }
bool ajustes_repasos_cotejados(void) { return leer_u64("rep_cotejo") == 1; }
bool ajustes_fijar_repasos_cotejados(bool si) { return fijar_u64("rep_cotejo", si); }

// LA CLAVE LLEVA NÚMERO, y hay que subirlo cada vez que cambie el SIGNIFICADO
// de lo guardado. Un mapa es un montón de bytes, y cada byte es un n0_accion_t
// por su número: añadir una acción en medio de ese enumerado, o quitarla,
// cambia lo que quería decir un mapa viejo sin cambiar ni un bit.
//
// Pasó el 16-12-2026 con N0_ACT_SINCRONIZAR: antes el número 11 era
// N0_ACT__MAX, o sea «sin uso», y después pasó a ser «sincronizar». Un mapa
// guardado con teclas sin uso habría arrancado sincronizando solo.
//
// La comprobación de utilizable NO habría salvado eso: el mapa seguía siendo
// perfectamente utilizable, solo que decía otra cosa. Por eso el número.
//
// Y subió a 3 el mismo día, por el otro motivo posible: lo que cambió no fue
// el significado de las ACCIONES sino el de las POSICIONES. Se midió qué pata
// es cada tecla y la fila de abajo resultó ir 9, 8, 5, 2 donde el firmware
// creía 5, 2, 8, 9. Un mapa guardado con el orden viejo sigue siendo
// utilizable y sigue diciendo lo mismo; lo que pasa es que ahora se lo dice a
// otros botones.
#define CLAVE_TECLAS "teclas5"

bool ajustes_teclas(n0_teclas_t *out) {
    n0_teclas_defecto(out);
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return false;
    n0_teclas_t leido;
    size_t largo = sizeof(leido);
    bool ok = nvs_get_blob(h, CLAVE_TECLAS, &leido, &largo) == ESP_OK && largo == sizeof(leido);
    cerrar(h);
    // UN MAPA GUARDADO QUE NO SIRVE NO SE CARGA. Puede venir de una versión
    // anterior con otras acciones, o de un apagón a mitad de escritura. Si no
    // se puede manejar el aparato con él, se queda el de fábrica y el aparato
    // arranca usable, que es la única propiedad que no se puede perder aquí.
    if (ok && n0_teclas_utilizable(&leido, NULL)) {
        *out = leido;
        return true;
    }
    return false;
}

bool ajustes_fijar_teclas(const n0_teclas_t *t) {
    if (!n0_teclas_utilizable(t, NULL)) return false;
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_blob(h, CLAVE_TECLAS, t, sizeof(*t)) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

static size_t leer_bloque(const char *clave, void *out, size_t cap) {
    nvs_handle_t h;
    if (!con_nvs(false, &h)) return 0;
    size_t largo = cap;
    bool ok = nvs_get_blob(h, clave, out, &largo) == ESP_OK;
    cerrar(h);
    return ok ? largo : 0;
}

static bool fijar_bloque(const char *clave, const void *b, size_t n) {
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    bool ok = nvs_set_blob(h, clave, b, n) == ESP_OK && nvs_commit(h) == ESP_OK;
    cerrar(h);
    return ok;
}

size_t ajustes_pomodoro(void *out, size_t cap) { return leer_bloque("pomodoro", out, cap); }
bool ajustes_fijar_pomodoro(const void *b, size_t n) { return fijar_bloque("pomodoro", b, n); }
size_t ajustes_diario(void *out, size_t cap) { return leer_bloque("diario", out, cap); }
bool ajustes_fijar_diario(const void *b, size_t n) { return fijar_bloque("diario", b, n); }

bool ajustes_fijar_marca(uint64_t bytes) { return fijar_u64("marca", bytes); }
bool ajustes_conciliado(void) { return leer_u64("concilia") == 1; }
bool ajustes_fijar_conciliado(bool si) { return fijar_u64("concilia", si); }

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

// --- Decir y rehacer ---------------------------------------------------------

void ajustes_decir(void) {
    if (!g_listo) {
        ESP_LOGW(ETQ, "sin NVS: no hay ajustes que contar");
        return;
    }
    uint64_t dev = 0;
    uint8_t secreto[AJUSTES_MAX_SECRETO];
    size_t n_sec = 0;
    if (ajustes_identidad(&dev, secreto, sizeof(secreto), &n_sec)) {
        ESP_LOGI(ETQ, "identidad: device_id %llu (0x%llx), secreto de %u B",
                 (unsigned long long)dev, (unsigned long long)dev, (unsigned)n_sec);
    } else {
        ESP_LOGW(ETQ, "identidad: NO hay");
    }
    // Se borra en cuanto se ha contado su tamaño; no se mira su contenido.
    memset(secreto, 0, sizeof(secreto));

    // De la clave no se dice nada, ni su longitud.
    ajustes_red_t redes[AJUSTES_REDES];
    int n_redes = ajustes_redes(redes);
    for (int i = 0; i < n_redes; i++) ESP_LOGI(ETQ, "wifi %d: «%s»", i + 1, redes[i].ssid);
    if (n_redes == 0) ESP_LOGW(ETQ, "wifi: NO hay credenciales");
    memset(redes, 0, sizeof(redes));

    char url[AJUSTES_MAX_URL];
    if (ajustes_servidor(url, sizeof(url))) {
        // Entre comillas angulares a propósito: así se ve un espacio colado al
        // final o una barra de más, que es justo el tipo de error de tecleo
        // que se tarda una tarde en descartar si no se ve.
        ESP_LOGI(ETQ, "servidor: «%s»", url);
    } else {
        ESP_LOGW(ETQ, "servidor: NO hay URL");
    }
}

bool ajustes_olvidar(bool wifi, bool url, bool identidad) {
    if (!wifi && !url && !identidad) return true;
    nvs_handle_t h;
    if (!con_nvs(true, &h)) return false;
    // nvs_erase_key devuelve NOT_FOUND si la clave no estaba, y eso no es un
    // fallo: olvidar lo que ya no existe es el resultado que se pedía.
    esp_err_t a = wifi ? nvs_erase_key(h, "ssid") : ESP_OK;
    esp_err_t b = wifi ? nvs_erase_key(h, "clave") : ESP_OK;
    esp_err_t g = wifi ? nvs_erase_key(h, "redes") : ESP_OK;
    esp_err_t c = url ? nvs_erase_key(h, "url") : ESP_OK;
    esp_err_t d = identidad ? nvs_erase_key(h, "dev_id") : ESP_OK;
    esp_err_t e = identidad ? nvs_erase_key(h, "secreto") : ESP_OK;
    // La marca de hasta dónde se envió es DE ESTA identidad: con un secreto
    // nuevo el servidor no ha visto nada de este aparato, así que dejarla
    // puesta haría que el primer ciclo se saltara todo lo ya escrito.
    esp_err_t f = identidad ? nvs_erase_key(h, "marca") : ESP_OK;
    esp_err_t errs[] = {a, b, c, d, e, f, g};
    bool mal = false;
    for (size_t i = 0; i < sizeof(errs) / sizeof(errs[0]); i++)
        if (errs[i] != ESP_OK && errs[i] != ESP_ERR_NVS_NOT_FOUND) mal = true;
    bool ok = !mal && nvs_commit(h) == ESP_OK;
    cerrar(h);
    if (ok && (wifi || url)) ESP_LOGW(ETQ, "olvidado lo de la red que se pidió");
    if (ok && identidad)
        ESP_LOGW(ETQ, "olvidada la identidad: hay que dar de alta el aparato otra vez");
    return ok;
}

bool ajustes_ventana_reconfigurar(unsigned segundos) {
    if (!g_listo) return false;
    if (!consola_bloqueante()) return false;

    printf("\n[%u s] pulsa cualquier tecla y Enter para cambiar wifi o servidor...\n",
           segundos);
    fflush(stdout);

    // Se lee del driver directamente y no con fgets, porque fgets no sabe
    // rendirse: espera para siempre. Aquí lo que se necesita es justo lo
    // contrario, que el arranque siga solo si no hay nadie delante.
    uint8_t c = 0;
    int n = usb_serial_jtag_read_bytes(&c, 1, pdMS_TO_TICKS(segundos * 1000u));
    if (n <= 0) {
        printf("...nadie. Sigo con lo que hay.\n");
        fflush(stdout);
        return false;
    }

    // Vaciar lo que venga detrás (el Enter, o una línea entera pegada) para que
    // no se cuele como respuesta a la primera pregunta de abajo.
    uint8_t basura[64];
    while (usb_serial_jtag_read_bytes(basura, sizeof(basura), pdMS_TO_TICKS(50)) > 0) {
    }

    // QUÉ se quiere cambiar, en vez de borrarlo todo.
    //
    // Esto borraba el wifi Y el servidor y volvía a preguntar las tres cosas.
    // Cambiar a qué servidor habla el aparato obligaba entonces a teclear otra
    // vez la contraseña del wifi, que es la que uno no se sabe de memoria y la
    // que acaba apuntada en un papel por culpa de cosas como esta. Son dos
    // ajustes distintos y no tenían por qué ir juntos.
    printf("\n  1) el servidor\n  2) el wifi\n  3) las dos cosas\n");
    // 4 ESTÁ AQUÍ PORQUE SIN ELLA NO HABÍA SALIDA.
    //
    // La identidad era intocable a propósito: cambiar de router no debería
    // costar un device_id nuevo. Pero «intocable» acabó significando «sin
    // arreglo»: el 19-12-2026 el aparato habló con el servidor de casa por
    // primera vez y contestó 401, que es lo que da un servidor que no conoce
    // al aparato. Y para que lo conozca hay que darlo de alta allí, lo que
    // genera un secreto NUEVO, y meterlo aquí no se podía: esta ventana solo
    // ofrecía wifi y servidor, y la NVS no se puede borrar entera porque es la
    // de fábrica y lleva la calibración de radio.
    //
    // O sea que dos cosas razonables por separado —no tocar la identidad, no
    // borrar la NVS— dejaban el aparato sin forma de volver a hablar con nadie.
    // Por eso la 4 va aparte y no dentro de «las dos cosas»: sigue sin ser algo
    // que se haga al cambiar de router, pero ya no es imposible.
    printf("  4) la identidad (el aparato y su secreto)\n");
    printf("qué cambio (1/2/3/4, Enter = nada): ");
    fflush(stdout);
    char que[8];
    if (!linea("", que, sizeof(que)) || que[0] == 0) {
        printf("nada entonces. Sigo con lo que hay.\n");
        fflush(stdout);
        return false;
    }
    bool toca_url = (que[0] == '1' || que[0] == '3');
    bool toca_wifi = (que[0] == '2' || que[0] == '3');
    bool toca_id = (que[0] == '4');
    if (!toca_url && !toca_wifi && !toca_id) {
        printf("no te he entendido. Sigo con lo que hay.\n");
        fflush(stdout);
        return false;
    }

    if (toca_id)
        printf("\nVale. El wifi y el servidor se quedan; hará falta el device_id y el\n"
               "secreto que haya dado de alta el servidor.\n");
    else
        printf("\nVale. La identidad se queda.\n");
    fflush(stdout);
    if (!ajustes_olvidar(toca_wifi, toca_url, toca_id)) {
        printf("no pude borrar los ajustes; no toco nada.\n");
        fflush(stdout);
        return false;
    }
    return ajustes_pedir_por_consola();
}

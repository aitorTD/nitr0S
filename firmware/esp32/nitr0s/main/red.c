// red — wifi a demanda y POST firmado por esp_http_client.
#include "red.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>  // strcasecmp, que no está en <string.h>

#include "ajustes.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_tls.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "reloj.h"

static const char *ETQ = "red";

#define BIT_IP (1u << 0)
#define BIT_FALLO (1u << 1)

static EventGroupHandle_t g_ev;
static bool g_init;
static bool g_encendida;
static int g_intentos;
static char g_url[AJUSTES_MAX_URL];
static esp_netif_t *g_netif;

// Qué resolutor de nombres tenemos de verdad.
//
// Esto no es adorno: la primera vez que el aparato salió a la red, la
// sincronización falló con «getaddrinfo() returns 202» DIEZ MILISEGUNDOS
// después de coger IP. Una consulta DNS que se rinde de verdad tarda
// segundos; fallar en diez milisegundos solo pasa si no se llegó a
// preguntar. Sin este volcado la única forma de distinguir «no hay
// servidor» de «el servidor no contesta» es adivinar, y las dos se
// arreglan de maneras distintas.
//
// 202 es EAI_FAIL de lwip. Lo devuelve, entre otras cosas, cuando la tabla
// de servidores está vacía.
static void decir_dns(void) {
    if (!g_netif) return;
    esp_netif_dns_info_t d;
    static const char *CUAL[] = {"principal", "reserva", "respaldo"};
    bool alguno = false;
    for (int i = 0; i < 3; i++) {
        if (esp_netif_get_dns_info(g_netif, (esp_netif_dns_type_t)i, &d) != ESP_OK) continue;
        uint32_t ip = d.ip.u_addr.ip4.addr;
        if (ip == 0 || ip == 0xffffffff) continue;
        alguno = true;
        ESP_LOGI(ETQ, "DNS %s: " IPSTR, CUAL[i], IP2STR(&d.ip.u_addr.ip4));
    }
    if (!alguno) ESP_LOGE(ETQ, "SIN servidor DNS: ningún nombre se podrá resolver");
}

static void al_evento(void *arg, esp_event_base_t base, int32_t id, void *datos) {
    (void)arg;
    (void)datos;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        // Tres intentos y se deja. Reintentar en bucle con la radio encendida
        // es exactamente el modo de fallo que el brief señala como más
        // probable: el aparato no duerme y la batería se va en eso.
        if (++g_intentos < 3) {
            esp_wifi_connect();
        } else {
            xEventGroupSetBits(g_ev, BIT_FALLO);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        g_intentos = 0;
        xEventGroupSetBits(g_ev, BIT_IP);
    }
}

// La CA de casa, empotrada por EMBED_TXTFILES (ver CMakeLists.txt).
extern const char ca_de_casa_pem_start[] asm("_binary_ca_de_casa_pem_start");
extern const char ca_de_casa_pem_end[] asm("_binary_ca_de_casa_pem_end");

static bool hay_ca_de_casa(void) {
    // El fichero trae una explicación en texto mientras nadie haya puesto el
    // certificado de verdad. Lo que decide no es que tenga bytes, es que tenga
    // un certificado.
    size_t n = (size_t)(ca_de_casa_pem_end - ca_de_casa_pem_start);
    return n > 32 && strstr(ca_de_casa_pem_start, "-----BEGIN CERTIFICATE-----") != NULL;
}

// ¿El servidor configurado es el de casa, o uno público?
//
// La diferencia no es de confianza: es de QUIÉN PUEDE FIRMARLO. Una CA pública
// no firma, ni debe firmar, un certificado para 192.168.0.36 ni para un
// nombre .local, porque nadie puede demostrar que esa dirección sea suya. Así
// que un servidor que se llama así solo puede ir con certificado propio, y uno
// que se llama nitros.example.com solo puede ir con el paquete público.
//
// Por eso esto no es una preferencia ni un ajuste más: se deduce del nombre, y
// no hay forma de configurarlo mal.
static bool de_casa(const char *url) {
    if (!url) return false;
    const char *h = strstr(url, "://");
    h = h ? h + 3 : url;
    // El host acaba en el primer «:», «/» o fin de cadena.
    size_t n = 0;
    while (h[n] && h[n] != ':' && h[n] != '/') n++;
    if (n == 0) return false;
    if (n >= 6 && memcmp(h + n - 6, ".local", 6) == 0) return true;
    // ¿IPv4 literal? Solo dígitos y puntos, y al menos un punto.
    bool punto = false;
    for (size_t i = 0; i < n; i++) {
        if (h[i] == '.') punto = true;
        else if (h[i] < '0' || h[i] > '9') return false;
    }
    return punto;
}

bool red_init(void) {
    if (g_init) return true;
    if (!ajustes_servidor(g_url, sizeof(g_url))) {
        ESP_LOGE(ETQ, "no hay URL de servidor en los ajustes");
        return false;
    }
    g_ev = xEventGroupCreate();
    if (!g_ev) return false;
    if (esp_netif_init() != ESP_OK) return false;
    if (esp_event_loop_create_default() != ESP_OK) return false;
    g_netif = esp_netif_create_default_wifi_sta();
    if (!g_netif) return false;

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&cfg) != ESP_OK) return false;
    if (esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, al_evento, NULL, NULL) != ESP_OK)
        return false;
    if (esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, al_evento, NULL, NULL) != ESP_OK)
        return false;
    g_init = true;
    // Qué certificado se le va a exigir al servidor. Se dice en el arranque y
    // no al fallar, porque el caso malo —servidor de casa sin CA empotrada— da
    // un error de TLS que no se parece en nada a su causa.
    if (de_casa(g_url)) {
        if (hay_ca_de_casa())
            ESP_LOGI(ETQ, "servidor: %s (certificado de la CA de casa)", g_url);
        else
            ESP_LOGE(ETQ, "servidor: %s, pero NO HAY CA DE CASA empotrada. "
                          "Una CA pública no firma una IP ni un .local, así que "
                          "el saludo TLS va a fallar. Falta copiar ca.crt de la "
                          "Pi a firmware/esp32/nitr0s/main/ca-de-casa.pem y "
                          "volver a flashear.", g_url);
    } else {
        ESP_LOGI(ETQ, "servidor: %s (paquete de CA públicas)", g_url);
    }
    return true;
}

bool red_conectada(void) { return g_encendida; }

bool red_encender(void) {
    if (!g_init && !red_init()) return false;
    if (g_encendida) return true;

    char ssid[AJUSTES_MAX_SSID + 1] = {0};
    char clave[AJUSTES_MAX_CLAVE + 1] = {0};
    if (!ajustes_wifi(ssid, sizeof(ssid), clave, sizeof(clave))) {
        ESP_LOGE(ETQ, "no hay credenciales de red en NVS");
        return false;
    }

    // NO con snprintf: estos campos NO son cadenas con cero al final, son
    // arrays de 32 y 64 bytes exactos. Un SSID de 32 caracteres es legal y
    // snprintf lo cortaría a 31 para meter el cero, con lo que el aparato no
    // encontraría esa red y el fallo parecería del router.
    wifi_config_t wc = {0};
    size_t n_ssid = strlen(ssid);
    if (n_ssid > sizeof(wc.sta.ssid)) n_ssid = sizeof(wc.sta.ssid);
    memcpy(wc.sta.ssid, ssid, n_ssid);
    size_t n_clave = strlen(clave);
    if (n_clave > sizeof(wc.sta.password)) n_clave = sizeof(wc.sta.password);
    memcpy(wc.sta.password, clave, n_clave);
    // Anidado: wifi_sta_config_t lleva un wifi_scan_threshold_t, no un campo
    // suelto. Sin esto el aparato se conectaría a una red abierta con el mismo
    // nombre, que es el ataque de toda la vida.
    wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    // La contraseña se borra de la pila en cuanto está en la configuración.
    memset(clave, 0, sizeof(clave));

    g_intentos = 0;
    xEventGroupClearBits(g_ev, BIT_IP | BIT_FALLO);
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK) return false;
    if (esp_wifi_set_config(WIFI_IF_STA, &wc) != ESP_OK) return false;
    memset(&wc, 0, sizeof(wc));
    if (esp_wifi_start() != ESP_OK) return false;
    g_encendida = true;

    EventBits_t b = xEventGroupWaitBits(g_ev, BIT_IP | BIT_FALLO, pdFALSE, pdFALSE,
                                       pdMS_TO_TICKS(RED_ESPERA_MS));
    if (b & BIT_IP) {
        ESP_LOGI(ETQ, "conectado a %s", ssid);
        decir_dns();
        return true;
    }
    ESP_LOGW(ETQ, "sin IP tras %d ms", RED_ESPERA_MS);
    red_apagar();
    return false;
}

void red_apagar(void) {
    if (!g_encendida) return;
    esp_wifi_disconnect();
    esp_wifi_stop();
    g_encendida = false;
    ESP_LOGI(ETQ, "radio apagada");
}

// --- El transporte -----------------------------------------------------------

// La cabecera `Date` de la RESPUESTA, que es por donde entra la hora de pared.
//
// POR QUÉ UN MANEJADOR DE EVENTOS Y NO esp_http_client_get_header().
//
// Porque esp_http_client_get_header() lee las cabeceras de la PETICIÓN, no las
// de la respuesta: por dentro mira client->request->headers. O sea que le
// estábamos preguntando a nuestro propio POST por un `Date` que nunca
// mandamos. Siempre contestaba que no lo tenía, y la hora de pared no se ponía
// NUNCA: el aparato enseñaba "--:--" en la pantalla de inicio con el servidor
// mandándole la fecha en cada respuesta. Y no dejaba ni un rastro en el
// registro, porque «esa cabecera no está» no es un error y la función se iba
// de puntillas.
//
// Sí existe esp_http_client_get_response_header(), pero va detrás de
// CONFIG_ESP_HTTP_CLIENT_SAVE_RESPONSE_HEADERS, que guarda TODAS las cabeceras
// de TODAS las respuestas para poder consultarlas luego. Esto no guarda nada:
// mira la cabecera al pasar y la suelta.
//
// La comparación es SIN DISTINGUIR MAYÚSCULAS porque los nombres de cabecera
// son así por norma, y en HTTP/2 van en minúsculas siempre.
static esp_err_t al_evento_http(esp_http_client_event_t *evt) {
    if (evt && evt->event_id == HTTP_EVENT_ON_HEADER && evt->header_key &&
        evt->header_value && strcasecmp(evt->header_key, "Date") == 0)
        reloj_fijar_desde_http(evt->header_value);
    return ESP_OK;
}

static int post(void *ctx, const char *ruta, const uint8_t *cuerpo, size_t n,
                uint8_t *resp, size_t cap, size_t *n_resp, int *http) {
    (void)ctx;
    if (!ruta || !cuerpo || !resp || !n_resp || !http) return -1;
    *n_resp = 0;
    *http = 0;
    if (!g_encendida) return -1;

    char url[AJUSTES_MAX_URL + 64];
    snprintf(url, sizeof(url), "%s%s", g_url, ruta);

    esp_http_client_config_t cfg = {0};
    cfg.url = url;
    cfg.method = HTTP_METHOD_POST;
    cfg.timeout_ms = RED_ESPERA_MS;
    // Para pescar el `Date` de la respuesta al vuelo. Ver al_evento_http().
    cfg.event_handler = al_evento_http;
    if (de_casa(g_url) && hay_ca_de_casa()) {
        // La CA de casa. Ver el comentario largo de de_casa().
        cfg.cert_pem = ca_de_casa_pem_start;
    } else {
        // El paquete de certificados de ESP-IDF, para un servidor público.
        //
        // Es un PUNTERO A FUNCIÓN, no una bandera: se le pasa la función que
        // monta el paquete, no un «sí». Puesto a 1 compilaba contra unas
        // cabeceras de mentira mal escritas y habría reventado contra las de
        // verdad.
        cfg.crt_bundle_attach = esp_crt_bundle_attach;
    }

    esp_http_client_handle_t cli = esp_http_client_init(&cfg);
    if (!cli) return -1;

    // Declarado todo ANTES del primer `goto`: saltar por encima de una
    // declaración es C válido, pero deja la variable sin inicializar en un
    // camino y sin que se vea de un vistazo cuál.
    int fallo = -1;
    int leido = 0;

    esp_http_client_set_header(cli, "Content-Type", "application/octet-stream");
    esp_err_t abierta = esp_http_client_open(cli, (int)n);
    if (abierta != ESP_OK) {
        // NO VALE CON DECIR «no se pudo». Esto costó una sesión entera: el
        // aparato decía «sin red (HTTP 0)» y el único rastro era un
        // `mbedtls_ssl_handshake returned -0x7280` del propio ESP-IDF, que no
        // dice ni qué host ni qué significa.
        //
        // -0x7280 es MBEDTLS_ERR_SSL_CONN_EOF: el nombre resolvió, el TCP se
        // abrió, y el otro lado colgó a mitad del saludo. Con un servidor
        // detrás de Tailscale eso quiere decir casi siempre una cosa concreta:
        // se está llamando a un puerto que NO está publicado con Funnel —el
        // 443 es Serve y solo contesta dentro de la tailnet— y el ingress,
        // que encamina por SNI, cierra sin más. El aparato es un ESP32 y nunca
        // va a estar en la tailnet, así que para él esa puerta no existe.
        //
        // Se dice aquí y no en el despliegue porque esto es lo que uno está
        // mirando cuando pasa.
        ESP_LOGE(ETQ, "no se abrió la conexión con %s: %s", url, esp_err_to_name(abierta));
        if (abierta == ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT ||
            abierta == ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST)
            ESP_LOGE(ETQ, "  no se llegó al servidor: ¿está encendido y en ese puerto?");
        else
            ESP_LOGE(ETQ, "  el nombre resuelve pero el TLS no se completa. Si el "
                          "servidor va detrás de Tailscale, comprueba que ESE PUERTO "
                          "esté publicado con Funnel: el 443 es Serve y solo contesta "
                          "dentro de la tailnet, y este aparato nunca está en ella.");
        goto fin;
    }
    if (n > 0 && esp_http_client_write(cli, (const char *)cuerpo, (int)n) != (int)n) goto fin;
    if (esp_http_client_fetch_headers(cli) < 0) goto fin;

    *http = esp_http_client_get_status_code(cli);

    // La hora de pared ya entró por al_evento_http() mientras se leían las
    // cabeceras, y sale gratis: esta petición ya se estaba haciendo, así que
    // no hace falta ni SNTP ni otro agujero en el cortafuegos.

    leido = esp_http_client_read_response(cli, (char *)resp, (int)cap);
    if (leido < 0) goto fin;
    *n_resp = (size_t)leido;

    // ¿CABÍA? esp_http_client_read_response llena el buffer y tira lo que
    // sobra, sin decir nada. Y el sobre de nitr0S no lleva campo de longitud
    // —el HMAC son los últimos 32 bytes de lo que haya llegado—, así que una
    // respuesta cortada no se distingue de una firmada con otro secreto: da
    // N0_SOBRE_FIRMA, que manda a mirar el alta del aparato en vez del tamaño
    // del buffer. Eso es exactamente lo que pasó el 19-12-2026, con los 4096
    // bytes del tope clavados en el mensaje de error.
    //
    // Así que se pregunta, que se puede: si el cuerpo no se recibió entero, no
    // es una respuesta, es un trozo, y se trata como el fallo que es.
    if (!esp_http_client_is_complete_data_received(cli)) {
        ESP_LOGE(ETQ, "la respuesta de %s no cabe: %d bytes leídos de %lld, tope %u",
                 ruta, leido, (long long)esp_http_client_get_content_length(cli),
                 (unsigned)cap);
        *n_resp = 0;
        goto fin;
    }
    fallo = 0;

fin:
    esp_http_client_close(cli);
    esp_http_client_cleanup(cli);
    if (fallo != 0) ESP_LOGW(ETQ, "la petición a %s no se pudo hacer", ruta);
    return fallo;
}

static const n0_transporte_t TRANSPORTE = {.post = post, .ctx = NULL};

const n0_transporte_t *red_transporte(void) { return &TRANSPORTE; }

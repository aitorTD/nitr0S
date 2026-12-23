// red — wifi a demanda y POST firmado por esp_http_client.
#include "red.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>  // strcasecmp, que no está en <string.h>

#include "ajustes.h"
#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_tls.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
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
// ¿La radio está encendida para CONECTAR, o solo para mirar? De esto depende
// que el aparato intente entrar en una red al arrancar la interfaz.
static bool g_conectando;
// ¿Hay IP? No es lo mismo que «la radio está encendida»: buscando redes la
// radio está encendida y no hay ninguna conexión, y una petición HTTP hecha
// ahí fallaría de una forma que no se parece a su causa.
static bool g_con_ip;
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
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        // SOLO si se está intentando entrar en una red. Desde que se puede
        // buscar redes desde el aparato, la radio también se enciende para
        // mirar y nada más: conectar ahí sería entrar en la última red
        // guardada cada vez que alguien abre la pantalla del wifi.
        if (g_conectando) esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (!g_conectando) return;
        const wifi_event_sta_disconnected_t *d = datos;
        if (!g_con_ip) ESP_LOGW(ETQ, "la red no deja entrar: motivo %d, señal %d", d->reason, d->rssi);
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
    // SIN URL TAMBIÉN SE SIGUE. Antes esto se rendía aquí, y tenía sentido
    // cuando lo único que hacía la radio era sincronizar. Desde que se puede
    // elegir la red de casa desde el aparato ya no: un aparato recién
    // flasheado no tiene servidor todavía, y no poder ni mirar qué redes hay
    // porque falta una URL es dejarlo sin la pantalla que lo arregla.
    //
    // Quien sí lo exige es post(), que es donde la URL hace falta de verdad.
    if (!ajustes_servidor(g_url, sizeof(g_url))) {
        g_url[0] = 0;
        ESP_LOGW(ETQ, "no hay URL de servidor: se puede buscar red, no sincronizar");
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
    if (g_url[0] == 0) {
        /* nada que decir del servidor: no hay servidor */
    } else if (de_casa(g_url)) {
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

static bool g_habia;
static bool (*g_prisa)(void);

bool red_habia(void) { return g_habia; }
void red_cortar_si(bool (*prisa)(void)) { g_prisa = prisa; }
static bool hay_prisa(void) { return g_prisa && g_prisa(); }

// Arriba y SIN entrar en ningún sitio: con g_conectando en false, el manejador de
// WIFI_EVENT_STA_START no llama a esp_wifi_connect().
static RTC_DATA_ATTR uint32_t g_ms_radio;
static int64_t g_desde_us;

static bool radio_arriba(void) {
    g_conectando = false;
    if (esp_wifi_set_mode(WIFI_MODE_STA) != ESP_OK || esp_wifi_start() != ESP_OK) return false;
    g_encendida = true;
    g_desde_us = esp_timer_get_time();
    return true;
}

// En qué canal se oye mejor cada una de las conocidas; 0, la que no está.
static bool mirar_canales(const ajustes_red_t *redes, int n, uint8_t *canal) {
    int8_t mejor[AJUSTES_REDES];
    // Dos vueltas como mucho. La segunda pregunta por su nombre a la primera de la lista:
    // así salen las ocultas, y la que justo no se había oído.
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        uint8_t nombre[AJUSTES_MAX_SSID + 1];
        memcpy(nombre, redes[0].ssid, sizeof(nombre));
        wifi_scan_config_t sc = {0};
        if (vuelta) {
            sc.ssid = nombre;
            sc.show_hidden = true;
        }
        if (esp_wifi_scan_start(&sc, true) != ESP_OK) return false;
        uint16_t hay = 0;
        esp_wifi_scan_get_ap_num(&hay);
        if (hay > 40) hay = 40;
        wifi_ap_record_t *recs = hay ? calloc(hay, sizeof(*recs)) : NULL;
        if (recs && esp_wifi_scan_get_ap_records(&hay, recs) != ESP_OK) hay = 0;
        if (!recs) esp_wifi_clear_ap_list();
        bool alguna = false;
        for (uint16_t k = 0; recs && k < hay; k++)
            for (int i = 0; i < n; i++) {
                if (strcmp((const char *)recs[k].ssid, redes[i].ssid) != 0) continue;
                if (canal[i] && recs[k].rssi <= mejor[i]) continue;
                canal[i] = recs[k].primary;
                mejor[i] = recs[k].rssi;
                alguna = true;
            }
        free(recs);
        if (alguna || hay_prisa()) break;
    }
    return true;
}

// Entrar en una red con la radio ya arriba. `canal` 0 es «no sé cuál».
static bool entrar(const char *ssid, const char *clave, uint8_t canal) {
    // Lo que quedara del intento anterior.
    g_conectando = false;
    esp_wifi_disconnect();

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
    // El suelo de seguridad. Con contraseña se exige WPA2, que es lo que
    // impide que una red abierta con el mismo nombre se haga pasar por la de
    // casa. Sin contraseña se pide OPEN explícitamente: dejar el suelo en WPA2
    // en una red abierta hace que no se conecte nunca y el fallo parece del
    // router.
    wc.sta.threshold.authmode = n_clave ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    // Los iPhone ofrecen WPA3 además de WPA2, y hay que saber las dos formas.
    wc.sta.sae_pwe_h2e = WPA3_SAE_PWE_BOTH;
    wc.sta.channel = canal;
    bool puesta = esp_wifi_set_config(WIFI_IF_STA, &wc) == ESP_OK;
    // La contraseña sale de la pila en cuanto está en la configuración del driver.
    memset(&wc, 0, sizeof(wc));
    if (!puesta) return false;

    g_intentos = 0;
    xEventGroupClearBits(g_ev, BIT_IP | BIT_FALLO);
    g_conectando = true;
    if (esp_wifi_connect() != ESP_OK) return false;
    // A trozos, para poder dejarlo si alguien pulsa algo.
    for (int ms = 0; ms < RED_ESPERA_MS; ms += 100) {
        EventBits_t b = xEventGroupWaitBits(g_ev, BIT_IP | BIT_FALLO, pdFALSE, pdFALSE,
                                            pdMS_TO_TICKS(100));
        if (b & BIT_IP) {
            g_con_ip = true;
            return true;
        }
        if ((b & BIT_FALLO) || hay_prisa()) break;
    }
    return false;
}

bool red_encender(void) {
    // EL INTERRUPTOR DE LA PANTALLA DE WIFI, y se mira lo primero. Apagado
    // quiere decir apagado: ni para sincronizar. Quien lo apagó lo apagó
    // sabiendo que deja al aparato sin red, porque la pantalla lo dice.
    if (!ajustes_wifi_permitido()) {
        ESP_LOGW(ETQ, "el wifi está apagado en Ajustes");
        return false;
    }
    if (!g_init && !red_init()) return false;
    if (g_con_ip) return true;
    // Encendida para mirar y ahora hace falta para conectar: se baja y se
    // vuelve a subir con la configuración puesta.
    if (g_encendida) red_apagar();

    g_habia = false;
    ajustes_red_t redes[AJUSTES_REDES];
    int n = ajustes_redes(redes);
    if (n == 0) {
        ESP_LOGE(ETQ, "no hay credenciales de red en NVS");
        return false;
    }
    uint8_t canal[AJUSTES_REDES] = {0};
    bool entro = false;
    const int64_t t0 = esp_timer_get_time();
    if (radio_arriba() && mirar_canales(redes, n, canal)) {
        ESP_LOGI(ETQ, "mirar el aire: %d ms", (int)((esp_timer_get_time() - t0) / 1000));
        for (int i = 0; i < n && !entro && !hay_prisa(); i++) {
            if (!canal[i]) continue;
            g_habia = true;
            entro = entrar(redes[i].ssid, redes[i].clave, canal[i]);
            if (entro) ESP_LOGI(ETQ, "dentro a los %d ms", (int)((esp_timer_get_time() - t0) / 1000));
        }
    }
    memset(redes, 0, sizeof(redes));
    if (entro) {
        decir_dns();
        // Sin hora no se puede mirar si el certificado ha caducado: entonces, y solo
        // entonces, se pregunta antes de hablar con la Pi, que son hasta cuatro segundos.
        // Con hora la trae la propia respuesta; y si la Pi falla, se pregunta después.
        if (!reloj_fiable()) reloj_poner_en_hora_por_red();
        return true;
    }
    ESP_LOGW(ETQ, "%s", g_habia ? "no se pudo entrar en ninguna red" : "ninguna red conocida a la vista");
    red_apagar();
    return false;
}

uint32_t red_ms_total(void) {
    return g_ms_radio + (g_encendida ? (uint32_t)((esp_timer_get_time() - g_desde_us) / 1000) : 0);
}

void red_apagar(void) {
    if (!g_encendida) return;
    g_ms_radio = red_ms_total();
    esp_wifi_disconnect();
    esp_wifi_stop();
    g_encendida = false;
    g_conectando = false;
    g_con_ip = false;
    ESP_LOGI(ETQ, "radio apagada");
}

// --- Elegir la red desde el aparato -----------------------------------------

static n0_wifi_red_t g_halladas[RED_MAX_HALLADAS];
static int g_n_halladas;

// De dBm a barras. Los cortes son los de siempre: por encima de -55 se oye
// bien, por debajo de -70 se oye mal y en medio se oye. No hay un cuarto
// escalón porque con tres ya se decide, y con cuatro habría que explicar la
// diferencia entre dos de ellos.
static uint8_t barras(int8_t rssi) {
    if (rssi >= -55) return 3;
    if (rssi >= -70) return 2;
    return 1;
}

// Las que el aparato ya conoce, para marcarlas en la lista.
static void marcar_las_apuntadas(void) {
    ajustes_red_t r[AJUSTES_REDES];
    int n = ajustes_redes(r);
    for (int i = 0; i < g_n_halladas; i++)
        for (int k = 0; k < n; k++)
            if (strcmp(g_halladas[i].ssid, r[k].ssid) == 0) g_halladas[i].guardada = true;
    memset(r, 0, sizeof(r));  // traen las claves, que aquí no pintan nada
}

int red_explorar(void) {
    g_n_halladas = 0;
    if (!ajustes_wifi_permitido()) return -1;
    if (!g_init && !red_init()) return -1;

    bool ya_estaba = g_encendida;
    if (!ya_estaba) {
        if (!radio_arriba()) return -1;
    }

    wifi_scan_config_t sc = {0};
    sc.show_hidden = false;  // una red oculta no se puede elegir de una lista
    esp_err_t e = esp_wifi_scan_start(&sc, true);  // bloqueante: unos segundos
    if (e != ESP_OK) {
        ESP_LOGW(ETQ, "no se pudo buscar redes: %s", esp_err_to_name(e));
        if (!ya_estaba) red_apagar();
        return -1;
    }

    uint16_t n = 0;
    esp_wifi_scan_get_ap_num(&n);
    // El tope de lo que se PIDE, que no es el de lo que se enseña: hay que
    // mirar más de diez para quedarse con las diez que mejor se oyen.
    const uint16_t TOPE = 32;
    if (n > TOPE) n = TOPE;
    wifi_ap_record_t *recs = n > 0 ? calloc(n, sizeof(*recs)) : NULL;
    if (recs && esp_wifi_scan_get_ap_records(&n, recs) != ESP_OK) n = 0;
    // SIEMPRE, haya o no registros: el escaneo deja los suyos en el driver y
    // no liberarlos los deja ahí hasta el siguiente.
    if (!recs) esp_wifi_clear_ap_list();

    for (uint16_t i = 0; i < n && recs; i++) {
        const wifi_ap_record_t *r = &recs[i];
        if (r->ssid[0] == 0) continue;  // oculta
        // ¿YA ESTABA? Un repetidor o una malla sacan el mismo SSID por varios
        // puntos: en el aire son varias redes y para quien mira es una sola.
        // Se queda la que mejor se oye, que es la que se va a usar.
        bool repe = false;
        for (int k = 0; k < g_n_halladas; k++) {
            if (strcmp(g_halladas[k].ssid, (const char *)r->ssid) != 0) continue;
            repe = true;
            if (barras(r->rssi) > g_halladas[k].fuerza)
                g_halladas[k].fuerza = barras(r->rssi);
            break;
        }
        if (repe) continue;
        if (g_n_halladas >= RED_MAX_HALLADAS) continue;
        n0_wifi_red_t *d = &g_halladas[g_n_halladas++];
        memset(d, 0, sizeof(*d));
        snprintf(d->ssid, sizeof(d->ssid), "%s", (const char *)r->ssid);
        d->fuerza = barras(r->rssi);
        d->abierta = (r->authmode == WIFI_AUTH_OPEN);
    }
    free(recs);

    // Por lo bien que se oyen, de mejor a peor. Es una inserción sobre diez
    // elementos: cualquier cosa más lista sería más código para el mismo
    // microsegundo.
    for (int i = 1; i < g_n_halladas; i++) {
        n0_wifi_red_t t = g_halladas[i];
        int j = i - 1;
        while (j >= 0 && g_halladas[j].fuerza < t.fuerza) {
            g_halladas[j + 1] = g_halladas[j];
            j--;
        }
        g_halladas[j + 1] = t;
    }
    marcar_las_apuntadas();

    if (!ya_estaba) red_apagar();
    ESP_LOGI(ETQ, "%d red(es) a la vista", g_n_halladas);
    return g_n_halladas;
}

int red_halladas(void) { return g_n_halladas; }

bool red_hallada(int i, n0_wifi_red_t *out) {
    if (!out || i < 0 || i >= g_n_halladas) return false;
    *out = g_halladas[i];
    return true;
}

bool red_conectar_a(const char *ssid, const char *clave) {
    if (!ssid || !*ssid) return false;
    if (!ajustes_wifi_permitido()) return false;
    if (!g_init && !red_init()) return false;
    red_apagar();  // se empieza de cero: puede venir de estar mirando

    const bool abierta = (clave == NULL || clave[0] == 0);
    bool entro = radio_arriba() && entrar(ssid, abierta ? "" : clave, 0);
    if (entro) {
        // APUNTADA. Hasta aquí era un intento; a partir de aquí es la red del
        // aparato, y la contraseña vive en la NVS, que no se monta en ningún
        // ordenador cuando se enchufa el cable (ver ajustes.h).
        if (!ajustes_fijar_wifi(ssid, abierta ? "" : clave))
            ESP_LOGE(ETQ, "se entró en la red pero no se pudo guardar");
        // Y la hora, que es el único momento en que esta red se va a usar: de
        // aquí se sale apagando la radio. Acabar de entrar en una red ajena es
        // exactamente cuando hace falta, porque la Pi no está al alcance.
        reloj_poner_en_hora_por_red();
    } else {
        ESP_LOGW(ETQ, "no se pudo entrar en la red elegida");
    }
    // Y SE APAGA, haya entrado o no. Lo que se quería era dejarla apuntada,
    // no quedarse dentro: este aparato enciende la radio para un ciclo y la
    // apaga, y eso no cambia porque la red se acabe de elegir.
    red_apagar();
    return entro;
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

// El cliente ya configurado: de qué CA se fía según el nombre, y el `Date` al vuelo.
static esp_http_client_handle_t cliente(esp_http_client_method_t metodo, const char *ruta) {
    if (!g_con_ip) return NULL;
    if (g_url[0] == 0) {
        ESP_LOGE(ETQ, "no hay URL de servidor en los ajustes: no hay a quién hablarle");
        return NULL;
    }
    char url[AJUSTES_MAX_URL + 64];
    snprintf(url, sizeof(url), "%s%s", g_url, ruta);

    esp_http_client_config_t cfg = {0};
    cfg.url = url;
    cfg.method = metodo;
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

    return esp_http_client_init(&cfg);
}

// El cuerpo de las dos peticiones que hace el aparato, con el método por
// parámetro. Lo que cambia entre un POST del sobre y un GET de contenido son
// tres líneas; lo que NO cambia es todo lo caro de acertar: de qué CA se fía
// según el nombre, el `Date` al vuelo, y el diagnóstico del saludo TLS que
// costó una sesión entera averiguar. Duplicarlo sería duplicar eso.
static int peticion(esp_http_client_method_t metodo, const char *ruta, const uint8_t *cuerpo,
                    size_t n, uint8_t *resp, size_t cap, size_t *n_resp, int *http) {
    if (!ruta || !resp || !n_resp || !http) return -1;
    if (metodo == HTTP_METHOD_POST && !cuerpo) return -1;
    *n_resp = 0;
    *http = 0;
    esp_http_client_handle_t cli = cliente(metodo, ruta);
    if (!cli) return -1;

    // Declarado todo ANTES del primer `goto`: saltar por encima de una
    // declaración es C válido, pero deja la variable sin inicializar en un
    // camino y sin que se vea de un vistazo cuál.
    int fallo = -1;
    int leido = 0;

    if (metodo == HTTP_METHOD_POST)
        esp_http_client_set_header(cli, "Content-Type", "application/octet-stream");
    esp_err_t abierta = esp_http_client_open(cli, metodo == HTTP_METHOD_POST ? (int)n : 0);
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
        ESP_LOGE(ETQ, "no se abrió la conexión con %s%s: %s", g_url, ruta, esp_err_to_name(abierta));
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
    if (metodo == HTTP_METHOD_POST && n > 0 &&
        esp_http_client_write(cli, (const char *)cuerpo, (int)n) != (int)n)
        goto fin;
    if (esp_http_client_fetch_headers(cli) < 0) goto fin;

    *http = esp_http_client_get_status_code(cli);

    // La hora de pared ya entró por al_evento_http() mientras se leían las
    // cabeceras, y no cuesta ni una petición: esta ya se estaba haciendo. Es la
    // hora BUENA, la del servidor del proyecto. SNTP, que se añadió el
    // 20-12-2026, es la de respaldo para cuando la Pi no está al alcance.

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

static int post(void *ctx, const char *ruta, const uint8_t *cuerpo, size_t n,
                uint8_t *resp, size_t cap, size_t *n_resp, int *http) {
    (void)ctx;
    if (!cuerpo) return -1;
    return peticion(HTTP_METHOD_POST, ruta, cuerpo, n, resp, cap, n_resp, http);
}

// BAJAR CONTENIDO, QUE NO VA FIRMADO Y NO PASA POR EL SOBRE.
//
// El canal de contenido —clase C1— es otra cosa que el registro de
// operaciones. El registro lleva el PUNTERO (hash, nombre, categoría) dentro
// de un sobre con HMAC; los bytes del banco se piden aparte, por su hash, a un
// sitio que no pide credencial ninguna.
//
// Y no la pide a propósito, no por descuido. Un contenido direccionado por
// hash no tiene nada que autenticar: quien pide ya sabe el resumen de lo que
// quiere, así que lo único que puede llegar es eso o nada, y comprobar el
// resumen de lo que llegó es más fuerte que cualquier credencial. Firmar la
// petición solo añadiría un secreto que gestionar para proteger unos bytes que
// el propio hash ya protege. Quien comprueba el resumen es contenido.c, que es
// quien lo tiene; red.c solo trae bytes.
int red_bajar(const char *ruta, uint8_t *resp, size_t cap, size_t *n_resp, int *http) {
    return peticion(HTTP_METHOD_GET, ruta, NULL, 0, resp, cap, n_resp, http);
}

int red_bajar_flujo(const char *ruta, uint32_t desde, bool (*f)(void *, const uint8_t *, size_t),
                    void *ctx, int *http) {
    *http = 0;
    esp_http_client_handle_t cli = cliente(HTTP_METHOD_GET, ruta);
    if (!cli) return -1;
    enum { TROZO = 4096 };
    uint8_t *b = malloc(TROZO);
    int fallo = -1;
    if (desde > 0) {
        char r[32];
        snprintf(r, sizeof(r), "bytes=%u-", (unsigned)desde);
        esp_http_client_set_header(cli, "Range", r);
    }
    if (b && esp_http_client_open(cli, 0) == ESP_OK && esp_http_client_fetch_headers(cli) >= 0) {
        *http = esp_http_client_get_status_code(cli);
        if (*http == (desde > 0 ? 206 : 200)) {
            for (;;) {
                const int k = esp_http_client_read_response(cli, (char *)b, TROZO);
                if (k == 0 && esp_http_client_is_complete_data_received(cli)) fallo = 0;
                if (k <= 0 || !f(ctx, b, (size_t)k)) break;
            }
        }
    }
    free(b);
    esp_http_client_close(cli);
    esp_http_client_cleanup(cli);
    return fallo;
}

static const n0_transporte_t TRANSPORTE = {.post = post, .ctx = NULL};

const n0_transporte_t *red_transporte(void) { return &TRANSPORTE; }

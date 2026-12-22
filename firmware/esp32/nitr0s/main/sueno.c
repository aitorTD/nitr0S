// sueno — el árbitro decide, esp_sleep obedece.
#include "sueno.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rtc_time.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "sueno";

// En memoria RTC: sobrevive al sueño profundo, no a un corte de corriente.
static RTC_DATA_ATTR n0_contabilidad_t g_cont;
static RTC_DATA_ATTR uint32_t g_firma;
#define FIRMA 0x6E307331u  // «n0s1»: distingue RAM conservada de RAM basura

// ¿El aparato está APAGADO, y no solo dormido? También en memoria RTC, y con
// su propio valor centinela en vez de colgar de FIRMA: esto se pregunta antes
// que nada en el arranque, y no puede depender de que la contabilidad se haya
// validado ya.
static RTC_DATA_ATTR uint32_t g_apagado;
#define APAGADO_SI 0x4150414Du  // «APAM»

// Qué patas se encontraron bajas al ir a dormir. Ver sueno.h.
static RTC_DATA_ATTR uint64_t g_caidas;

uint64_t sueno_patas_caidas(void) { return g_caidas; }

uint64_t sueno_patas_que_despertaron(void) {
    switch (esp_sleep_get_wakeup_cause()) {
        case ESP_SLEEP_WAKEUP_EXT1:
        case ESP_SLEEP_WAKEUP_GPIO: return esp_sleep_get_ext1_wakeup_status();
        default: return 0;
    }
}

bool sueno_vengo_de_apagado(void) { return g_apagado == APAGADO_SI; }

n0_contabilidad_t *sueno_contabilidad(void) {
    if (g_firma != FIRMA) {
        memset(&g_cont, 0, sizeof(g_cont));
        g_firma = FIRMA;
    }
    return &g_cont;
}

n0_causa_t sueno_causa(void) {
    rtc_gpio_deinit(PATA_CARGA);  // la dejó en manos del RTC el despertar por carga
    switch (esp_sleep_get_wakeup_cause()) {
        case ESP_SLEEP_WAKEUP_TIMER: return N0_DESPERTAR_TEMPORIZADOR;
        case ESP_SLEEP_WAKEUP_EXT0: return N0_DESPERTAR_CARGA;
        case ESP_SLEEP_WAKEUP_EXT1:
        case ESP_SLEEP_WAKEUP_GPIO: return N0_DESPERTAR_BOTON;
        default: break;
    }
    // No venimos de dormir. ¿Fue un arranque limpio o un cuelgue?
    return sueno_fue_fallo() ? N0_DESPERTAR_FALLO : N0_DESPERTAR_ARRANQUE;
}

bool sueno_fue_fallo(void) {
    switch (esp_reset_reason()) {
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
        case ESP_RST_BROWNOUT:
            return true;
        default:
            return false;
    }
}

// --- Despertar por botón -----------------------------------------------------
//
// AQUÍ HABÍA UN RAZONAMIENTO ENTERO SOBRE UNA ESCALERA QUE NO EXISTE.
//
// Decía que los cuatro botones eran una sola pata con resistencias, calculaba
// a cuántos voltios quedaba cada uno con 12 dB de atenuación, y concluía con
// elegancia que «atrás» no podría despertar al aparato porque sus 2,71 V
// quedaban por encima del umbral digital. Hasta tenía una justificación de
// diseño para ello: con el aparato dormido no hay pantalla de la que volver.
//
// Era todo mentira, construida sobre una medición mal interpretada. Son SIETE
// patas digitales sueltas, activas a nivel bajo, y las siete despiertan:
// medido con el aparato delante el 16-12-2026, pulsando una por una. Se deja
// escrito porque el error no fue el número: fue lo convincente que sonaba la
// explicación que se construyó encima, incluida la parte donde la limitación
// se presentaba como una decisión.
//
// Están las SIETE. Antes faltaban las dos de las que no se sabía si existían,
// y existen.
//
// El de encendido entra también en la máscara del sueño normal. Si no
// estuviera, mantenerlo con el aparato dormido no haría nada y parecería
// averiado; estando, despierta como cualquier otra tecla y, si se sigue
// manteniendo, el bucle ve el aguante y apaga de verdad.
#define MASCARA_DESPERTAR                                           \
    ((1ULL << PATA_LAT_SUP) | (1ULL << PATA_LAT_INF) |              \
     (1ULL << PATA_INF_1) | (1ULL << PATA_INF_2) |                  \
     (1ULL << PATA_INF_3) | (1ULL << PATA_INF_4) |                  \
     (1ULL << PATA_BOTON_ENCENDIDO))

// LA RESISTENCIA DE SUBIDA NO SOBREVIVE AL SUEÑO PROFUNDO POR SÍ SOLA.
//
// Las patas se configuran en botones.c con gpio_config() y su pull-up, y eso
// vale mientras el chip está despierto. En sueño profundo el periférico GPIO
// digital se apaga: la que manda entonces es la copia RTC de la pata, que es
// OTRA, y que por omisión no tiene resistencia ninguna. Una pata sin
// resistencia FLOTA, y una pata que flota se lee baja tan a menudo como alta.
//
// Con ANY_LOW eso significa: el aparato se duerme y despierta en el mismo
// instante, arranca entero, pinta la pantalla —un barrido completo, que es
// esa inversión de colores de un segundo— y a los pocos segundos vuelve a
// dormirse. Para siempre. Que es exactamente lo que se vio el 17-12-2026.
static void sujetar_patas(uint64_t mascara) {
    for (int p = 0; p < 32; p++) {
        if (!(mascara & (1ULL << p))) continue;
        rtc_gpio_pullup_en((gpio_num_t)p);
        rtc_gpio_pulldown_dis((gpio_num_t)p);
    }
    // Y el dominio RTC encendido, porque es quien alimenta esas resistencias.
    // Cuesta corriente; cuesta menos que arrancar cada cuatro segundos.
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
}

// Devuelve la máscara que de verdad se puede armar: la de diseño MENOS las
// patas que ya están bajas antes de dormir.
//
// Armar ANY_LOW con una pata ya baja es pedir que te despierten ahora mismo.
// Pasa con una tecla atascada, con un cable mal, y pasaba con el pull-up
// perdido de aquí arriba. Sea cual sea la causa, la respuesta correcta es la
// misma: esa pata hoy no despierta a nadie, y las demás sí.
static uint64_t mascara_sana(void) {
    uint64_t buena = 0, caidas = 0;
    for (int p = 0; p < 32; p++) {
        if (!(MASCARA_DESPERTAR & (1ULL << p))) continue;
        if (gpio_get_level((gpio_num_t)p) == 0) caidas |= 1ULL << p;
        else buena |= 1ULL << p;
    }
    g_caidas = caidas;
    if (caidas)
        ESP_LOGW(ETQ, "patas bajas al dormir (0x%08x): fuera de la máscara",
                 (unsigned)caidas);
    return buena;
}

// Lo del localizador, en memoria RTC: el arranque que emite no lee nada más.
static RTC_DATA_ATTR struct {
    uint32_t cada_s;    // 0: no hay
    uint32_t cupo;      // cuántas veces más
    bool turno;         // el próximo temporizador es para emitir
    bool carga;         // al dormir se armó el cargador
    uint64_t teclas;    // y estas patas
    int64_t resta_ms;   // lo que falta para la cita de verdad, o -1
    uint64_t hora_us;   // cuándo tocaba despertar, en el reloj RTC
    uint32_t n, fallos, cortados;
    uint64_t arranque_ms, despierto_ms;
} g_faro;

// El temporizador del sueño profundo: la cita, o antes un turno del localizador.
static void armar_reloj(int64_t resta_ms) {
    int64_t tramo = resta_ms;
    const int64_t cada = (int64_t)g_faro.cada_s * 1000;
    g_faro.turno = cada > 0 && g_faro.cupo > 0 && (resta_ms < 0 || resta_ms > cada);
    if (g_faro.turno) tramo = cada;
    g_faro.resta_ms = resta_ms;
    if (tramo < 0) return;
    g_faro.hora_us = esp_rtc_get_time_us() + (uint64_t)tramo * 1000u;
    esp_sleep_enable_timer_wakeup((uint64_t)tramo * 1000u);
}

// Arma el despertar por botón. Devuelve false si no quedó ni una pata: con
// ninguna, dormir profundo sería no volver nunca.
static bool armar_botones(void) {
    uint64_t m = mascara_sana();
    if (!m) {
        ESP_LOGE(ETQ, "TODAS las patas están bajas: no duermo profundo, "
                      "porque de ahí no se vuelve");
        return false;
    }
    g_faro.teclas = m;
    sujetar_patas(m);
    // ANY_LOW: en reposo la resistencia de subida las deja altas, así que
    // pulsar BAJA la pata.
    if (esp_sleep_enable_ext1_wakeup_io(m, ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK) {
        ESP_LOGW(ETQ, "no se pudo armar el despertar por botón");
        return false;
    }
    return true;
}

// Despertares por carga en los que no había carga, seguidos. A la tercera se deja de armar:
// una pata que baila sería el aparato arrancando toda la noche.
static RTC_DATA_ATTR uint8_t g_carga_falsa;

void sueno_carga_resultado(bool de_verdad) {
    g_carga_falsa = de_verdad ? 0 : (uint8_t)(g_carga_falsa + 1);
}

// Que enchufarlo despierte. Va por EXT0 porque EXT1 mira las teclas, y las teclas son
// «alguna baja» y esto es «esta alta». Si ya está alta no se arma: despertaría en el acto.
static void armar_carga(void) {
    g_faro.carga = false;
    if (g_carga_falsa >= 3 || gpio_get_level(PATA_CARGA) != 0) return;
    g_faro.carga = esp_sleep_enable_ext0_wakeup(PATA_CARGA, 1) == ESP_OK;
    if (!g_faro.carga) ESP_LOGW(ETQ, "no se pudo armar el despertar por carga");
}

void sueno_ejecutar(n0_arbitro_t *a, n0_decision_t d, int64_t despertar_s) {
    // La contabilidad se cierra ANTES de dormir, no después: después no hay
    // después.
    n0_arbitro_dormir(a, d);

    // Un sueño normal BORRA la marca de apagado. Sin esto, el primer sueño
    // después de encender dejaría al aparato creyéndose apagado, y entonces
    // despertar con una tecla cualquiera lo mandaría otra vez a dormir sin
    // pintar: el aparato parecería muerto y lo que estaría es confundido.
    g_apagado = 0;

    if (d == N0_SEGUIR) return;

    ESP_LOGI(ETQ, "%s, %u ms despierto, %u forzados, culpable «%s»",
             n0_decision_str(d), (unsigned)g_cont.ms_despierto_total,
             (unsigned)g_cont.suenos_forzados,
             g_cont.ultimo_culpable[0] ? g_cont.ultimo_culpable : "nadie");

    // Lo que dejara armado una cabezada no vale aquí.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    bool hay_teclas = armar_botones();
    if (d != N0_DORMIR_LIGERO) armar_carga();
    // Un minuto de propina: el oscilador del sueño se adelanta o se atrasa, y llegar antes
    // de hora es despertar para nada.
    uint64_t espera = despertar_s >= 0 ? ((uint64_t)despertar_s + 60) * 1000u : 0;
    if (d != N0_DORMIR_LIGERO && hay_teclas) armar_reloj(espera > 0 ? (int64_t)espera : -1);
    else if (espera > 0) esp_sleep_enable_timer_wakeup(espera * 1000u);

    // Sin ninguna tecla que despierte, el sueño profundo deja de ser dormir y
    // pasa a ser apagarse sin avisar. Se degrada a ligero con un plazo corto:
    // se gasta más, pero el bucle de arriba sigue girando y el aparato sigue
    // respondiendo en cuanto la pata se recupere.
    if (!hay_teclas) {
        if (espera == 0 || espera > 2000) esp_sleep_enable_timer_wakeup(2000u * 1000u);
        d = N0_DORMIR_LIGERO;
    }

    if (d == N0_DORMIR_LIGERO) {
        // Ligero: la RAM se conserva y se vuelve de la llamada siguiente, así
        // que el bucle de arriba continúa donde estaba.
        if (esp_light_sleep_start() != ESP_OK)
            ESP_LOGW(ETQ, "el sueño ligero no entró");
        return;
    }

    // Profundo: esto NO VUELVE. Al despertar, el aparato arranca otra vez y el
    // registro se relee de la flash. Que la RAM se pierda es el diseño, no un
    // efecto secundario: obliga a que lo que importe esté guardado ANTES.
    esp_deep_sleep_start();
}

// --- La cabezada -------------------------------------------------------------
//
// EL SUEÑO PROFUNDO COSTABA UN ARRANQUE POR PULSACIÓN, y era lo gordo de «la
// navegación va lentísima». A los diez segundos quieto el aparato se dormía del
// todo; la tecla siguiente reiniciaba el chip, releía la flash, cargaba las apps
// y barría la pantalla entera —1,3 s de inversión— para mover un cursor. Y al
// volver se había perdido la app abierta.
//
// En sueño ligero la RAM se conserva y el controlador del panel sigue sabiendo
// qué hay en el cristal: se vuelve en un par de milisegundos, a la misma línea,
// y lo siguiente es un refresco rápido. Gasta más que el profundo —del orden de
// un miliamperio en vez de microamperios—, así que tiene plazo: lo pone quien
// llama, y al cumplirse se duerme profundo como siempre. El invariante sigue en
// pie, porque esto TAMBIÉN es dormir.
static uint32_t g_cab_n, g_cab_boton, g_cab_fallos;

void sueno_cabezadas(uint32_t *n, uint32_t *por_boton, uint32_t *fallos) {
    *n = g_cab_n;
    *por_boton = g_cab_boton;
    *fallos = g_cab_fallos;
}

// Las patas que tienen que seguir como están mientras duerme. ESP-IDF aísla las
// demás para ahorrar, y aislar estas sería perder la resistencia de subida de
// las teclas —despertares sin nadie— o dejar flotando el reset del panel, que
// borraría lo que el controlador sabe del cristal.
#define PATAS_QUE_AGUANTAN                                                        \
    (MASCARA_DESPERTAR | (1ULL << PATA_PANEL_SCK) | (1ULL << PATA_PANEL_MOSI) |   \
     (1ULL << PATA_PANEL_CS) | (1ULL << PATA_PANEL_DC) | (1ULL << PATA_PANEL_RST) | \
     (1ULL << PATA_PANEL_OCUPADO) | (1ULL << PATA_I2C_SDA) | (1ULL << PATA_I2C_SCL) | \
     (1ULL << PATA_SD_CLK) | (1ULL << PATA_SD_CMD) | (1ULL << PATA_SD_D0) |       \
     (1ULL << PATA_SD_ENCENDIDO) | (1ULL << PATA_CARGA))

sueno_cabezada_t sueno_cabezada(uint32_t ms) {
    if (ms < 10) ms = 10;
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    for (int p = 0; p < 49; p++)
        if (PATAS_QUE_AGUANTAN & (1ULL << p)) gpio_sleep_sel_dis((gpio_num_t)p);

    uint64_t armadas = 0;
    for (int p = 0; p < 32; p++) {
        if (!(MASCARA_DESPERTAR & (1ULL << p))) continue;
        // Una pata que ya está baja despertaría en el acto. Quien llama ha
        // mirado que no haya dedos, así que será una tecla atascada.
        if (gpio_get_level((gpio_num_t)p) == 0) continue;
        if (gpio_wakeup_enable((gpio_num_t)p, GPIO_INTR_LOW_LEVEL) == ESP_OK)
            armadas |= 1ULL << p;
    }
    bool listo = armadas != 0 && esp_sleep_enable_gpio_wakeup() == ESP_OK &&
                 esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000u) == ESP_OK;
    int64_t t0 = esp_timer_get_time();
    esp_err_t e = listo ? esp_light_sleep_start() : ESP_FAIL;
    int64_t dormido_ms = (esp_timer_get_time() - t0) / 1000;

    // ¿Botón o plazo? Se mira el tiempo y no la causa: si volvió antes de que
    // tocara, algo lo despertó, y aquí solo pueden ser las teclas.
    for (int p = 0; p < 32; p++)
        if (armadas & (1ULL << p)) gpio_wakeup_disable((gpio_num_t)p);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

    if (e != ESP_OK) {
        g_cab_fallos++;
        ESP_LOGW(ETQ, "la cabezada no entró");
        return SUENO_CABEZADA_NO;
    }
    g_cab_n++;
    if (dormido_ms + 5 < (int64_t)ms) {
        g_cab_boton++;
        return SUENO_CABEZADA_BOTON;
    }
    return SUENO_CABEZADA_PLAZO;
}

// --- Apagar ------------------------------------------------------------------
//
// Ver sueno.h para qué significa apagar aquí y por qué no puede significar
// otra cosa en esta placa.

// Solo el botón de encendido. Las demás teclas NO despiertan de un apagado, y
// esa es la diferencia entera entre apagado y dormido: en el bolsillo, un
// aparato dormido se despierta con cualquier roce y uno apagado no.
static void armar_solo_encendido(void) {
    // Misma historia que en armar_botones(): sin sujetar la pata, un aparato
    // apagado se enciende solo en el bolsillo. Aquí es peor todavía, porque
    // apagado se supone que es apagado.
    sujetar_patas(1ULL << PATA_BOTON_ENCENDIDO);
    g_faro.teclas = 1ULL << PATA_BOTON_ENCENDIDO;
    g_faro.carga = false;
    if (esp_sleep_enable_ext1_wakeup_io(1ULL << PATA_BOTON_ENCENDIDO,
                                        ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK)
        ESP_LOGE(ETQ, "no pude armar el despertar por el botón de encendido: "
                      "el aparato se va a apagar y habrá que darle al reset");
}

void sueno_apagar(void) {
    g_apagado = APAGADO_SI;
    ESP_LOGI(ETQ, "apagando: solo el botón de encendido despierta");
    // El temporizador se desarma explícitamente. Si quedara armado de un
    // sueño anterior, el aparato se encendería solo al cabo de un rato, que
    // es exactamente lo que un apagado no puede hacer. El del localizador se arma
    // abajo, y ese no enciende: emite y sigue apagado.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);

    // SE ESPERA A QUE SUELTE EL BOTÓN. Quien apaga mantiene hasta que ve
    // «APAGADO», y eso son un par de segundos: durmiéndose con el dedo puesto, la
    // pata baja despertaba el chip en el acto, el arranque comprobaba que el
    // botón seguía mantenido y ENCENDÍA. Apagar y volver solo. Con tope, para que
    // una tecla atascada no deje el aparato encendido toda la noche.
    int altas = 0;
    for (int i = 0; i < 1500 && altas < 5; i++) {
        altas = gpio_get_level(PATA_BOTON_ENCENDIDO) ? altas + 1 : 0;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    armar_solo_encendido();
    armar_reloj(-1);
    esp_deep_sleep_start();
}

void sueno_seguir_apagado(void) {
    // g_apagado ya vale APAGADO_SI: no se toca, porque el siguiente despertar
    // tiene que volver a pasar por la misma puerta.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    armar_solo_encendido();
    armar_reloj(-1);
    esp_deep_sleep_start();
}

// --- El localizador --------------------------------------------------------------

void sueno_faro(uint32_t cada_s) { g_faro.cada_s = cada_s; }

void sueno_faro_cupo(uint32_t veces) { g_faro.cupo = veces; }

static void harto(void *nada) {
    (void)nada;
    sueno_faro_seguir(false);
}

bool sueno_faro_toca(void) {
    if (!g_faro.turno || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) return false;
    const uint64_t ahora = esp_rtc_get_time_us();
    if (ahora > g_faro.hora_us) g_faro.arranque_ms += (ahora - g_faro.hora_us) / 1000;
    const esp_timer_create_args_t t = {.callback = harto, .name = "faro"};
    esp_timer_handle_t h;
    if (esp_timer_create(&t, &h) == ESP_OK) esp_timer_start_once(h, 6000000);
    return true;
}

bool sueno_faro_tecla(void) {
    for (int p = 0; p < 22; p++)
        if ((g_faro.teclas & (1ULL << p)) && rtc_gpio_get_level((gpio_num_t)p) == 0) {
            g_faro.cortados++;
            return true;
        }
    return false;
}

void sueno_faro_seguir(bool emitido) {
    g_faro.n++;
    if (g_faro.cupo > 0) g_faro.cupo--;
    if (!emitido) g_faro.fallos++;
    const uint64_t ahora = esp_rtc_get_time_us();
    g_faro.despierto_ms += (uint64_t)esp_timer_get_time() / 1000;
    int64_t resta = g_faro.resta_ms;
    if (resta >= 0) {
        resta -= (int64_t)g_faro.cada_s * 1000;
        if (ahora > g_faro.hora_us) resta -= (int64_t)((ahora - g_faro.hora_us) / 1000);
        if (resta < 1000) resta = 1000;
    }
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    sujetar_patas(g_faro.teclas);
    esp_sleep_enable_ext1_wakeup_io(g_faro.teclas, ESP_EXT1_WAKEUP_ANY_LOW);
    if (g_faro.carga) esp_sleep_enable_ext0_wakeup(PATA_CARGA, 1);
    armar_reloj(resta);
    esp_deep_sleep_start();
}

sueno_faro_t sueno_faro_cuenta(void) {
    const uint32_t n = g_faro.n ? g_faro.n : 1;
    return (sueno_faro_t){g_faro.n, g_faro.fallos, g_faro.cortados,
                          (uint32_t)(g_faro.arranque_ms / n), (uint32_t)(g_faro.despierto_ms / n)};
}

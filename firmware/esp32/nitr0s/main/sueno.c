// sueno — el árbitro decide, esp_sleep obedece.
#include "sueno.h"

#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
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

bool sueno_vengo_de_apagado(void) { return g_apagado == APAGADO_SI; }

n0_contabilidad_t *sueno_contabilidad(void) {
    if (g_firma != FIRMA) {
        memset(&g_cont, 0, sizeof(g_cont));
        g_firma = FIRMA;
    }
    return &g_cont;
}

n0_causa_t sueno_causa(void) {
    switch (esp_sleep_get_wakeup_cause()) {
        case ESP_SLEEP_WAKEUP_TIMER: return N0_DESPERTAR_TEMPORIZADOR;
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

static void armar_botones(void) {
    // ANY_LOW: en reposo la resistencia de subida las deja altas, así que
    // pulsar BAJA la pata.
    if (esp_sleep_enable_ext1_wakeup_io(MASCARA_DESPERTAR, ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK)
        ESP_LOGW(ETQ, "no se pudo armar el despertar por botón");
}

void sueno_ejecutar(n0_arbitro_t *a, n0_decision_t d) {
    // La contabilidad se cierra ANTES de dormir, no después: después no hay
    // después.
    n0_arbitro_dormir(a, d);

    // Un sueño normal BORRA la marca de apagado. Sin esto, el primer sueño
    // después de encender dejaría al aparato creyéndose apagado, y entonces
    // despertar con una tecla cualquiera lo mandaría otra vez a dormir sin
    // pintar: el aparato parecería muerto y lo que estaría es confundido.
    g_apagado = 0;

    if (d == N0_SEGUIR) return;

    uint32_t espera = n0_arbitro_espera_ms(a);
    ESP_LOGI(ETQ, "%s, %u ms despierto, %u forzados, culpable «%s»",
             n0_decision_str(d), (unsigned)g_cont.ms_despierto_total,
             (unsigned)g_cont.suenos_forzados,
             g_cont.ultimo_culpable[0] ? g_cont.ultimo_culpable : "nadie");

    armar_botones();
    if (espera > 0) esp_sleep_enable_timer_wakeup((uint64_t)espera * 1000u);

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

// --- Apagar ------------------------------------------------------------------
//
// Ver sueno.h para qué significa apagar aquí y por qué no puede significar
// otra cosa en esta placa.

// Solo el botón de encendido. Las demás teclas NO despiertan de un apagado, y
// esa es la diferencia entera entre apagado y dormido: en el bolsillo, un
// aparato dormido se despierta con cualquier roce y uno apagado no.
static void armar_solo_encendido(void) {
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
    // es exactamente lo que un apagado no puede hacer.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    armar_solo_encendido();
    esp_deep_sleep_start();
}

void sueno_seguir_apagado(void) {
    // g_apagado ya vale APAGADO_SI: no se toca, porque el siguiente despertar
    // tiene que volver a pasar por la misma puerta.
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    armar_solo_encendido();
    esp_deep_sleep_start();
}

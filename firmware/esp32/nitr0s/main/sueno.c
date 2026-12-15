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
// Los cuatro botones son UNA pata con una escalera de resistencias, y eso tiene
// una consecuencia que conviene tener escrita antes de que parezca un fallo:
//
// Con 12 dB de atenuación la escala llega a unos 3,1 V, así que los valores
// medidos en el aparato salen a:
//
//     abajo  0     → 0,00 V     arriba 1514 → 1,15 V
//     ok     2728  → 2,07 V     atrás  3580 → 2,71 V     suelto 4095 → 3,10 V
//
// El umbral de «uno» de una entrada digital del S3 está en 0,75·VDD ≈ 2,48 V.
// O sea: pulsar abajo, arriba u ok mete la pata POR DEBAJO del umbral y se ve
// como un cero; pulsar ATRÁS la deja en 2,71 V, que sigue siendo un UNO.
//
// CONSECUENCIA ACEPTADA: del sueño profundo despiertan tres botones de cuatro.
// «Atrás» no. Y está bien que no: con el aparato dormido no hay ninguna
// pantalla de la que volver, así que «atrás» no significa nada. Las tres que
// sí despiertan son justo las que quieren decir «enséñame algo».
//
// La alternativa sería dejar el ULP vigilando el ADC mientras se duerme, y eso
// es gastar corriente permanentemente para atender un botón que no hace falta.
#define MASCARA_DESPERTAR (1ULL << PATA_BOTONES)

static void armar_botones(void) {
    // ANY_LOW: la escalera descansa arriba, así que pulsar BAJA la pata.
    if (esp_sleep_enable_ext1_wakeup_io(MASCARA_DESPERTAR, ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK)
        ESP_LOGW(ETQ, "no se pudo armar el despertar por botón");
}

void sueno_ejecutar(n0_arbitro_t *a, n0_decision_t d) {
    // La contabilidad se cierra ANTES de dormir, no después: después no hay
    // después.
    n0_arbitro_dormir(a, d);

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

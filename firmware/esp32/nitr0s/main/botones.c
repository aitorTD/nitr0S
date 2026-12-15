// botones — la escalera del ADC convertida en eventos del núcleo.
#include "botones.h"

#include <string.h>

#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "patas.h"

static const char *ETQ = "botones";

// Cuántos eventos caben sin que nadie los recoja. Ocho es más de lo que una
// persona puede pulsar mientras la tinta refresca; si se llenara, se pierde lo
// MÁS VIEJO y no lo más nuevo, porque lo último que pulsó es lo que espera ver.
#define COLA 8

static adc_oneshot_unit_handle_t g_adc;
static bool g_abierto;

// Umbrales, calculados una vez desde los valores medidos de patas.h.
static int g_umbral[BOTON__MAX];  // mínimo crudo que todavía cuenta como ese botón
static int g_umbral_suelto;

static struct {
    boton_t actual;      // el botón ya estabilizado
    boton_t candidato;   // lo que dice la última muestra
    uint64_t desde_us;   // desde cuándo lo dice
    uint64_t pulsado_us; // cuándo empezó la pulsación estabilizada
    bool larga_emitida;

    n0_evento_t cola[COLA];
    int cabeza, n;

    uint8_t ultima_accion;
    uint64_t ultima_us;
} E;

const char *boton_str(boton_t b) {
    switch (b) {
        case BOTON_ABAJO: return "abajo";
        case BOTON_ARRIBA: return "arriba";
        case BOTON_OK: return "ok";
        case BOTON_ATRAS: return "atras";
        default: return "ninguno";
    }
}

// Los umbrales son el punto medio entre dos valores medidos vecinos. Escribir
// los umbrales a mano obliga a recalcularlos de cabeza cada vez que se mide
// otra vez la escalera, y es justo el sitio donde se cuela un número viejo.
static void calcular_umbrales(void) {
    g_umbral[BOTON_ATRAS] = (ADC_ATRAS + ADC_OK) / 2;
    g_umbral[BOTON_OK] = (ADC_OK + ADC_ARRIBA) / 2;
    g_umbral[BOTON_ARRIBA] = (ADC_ARRIBA + ADC_ABAJO) / 2;
    g_umbral[BOTON_ABAJO] = 0;
    g_umbral_suelto = (ADC_SUELTO + ADC_ATRAS) / 2;
}

bool botones_init(void) {
    memset(&E, 0, sizeof(E));
    E.actual = BOTON_NINGUNO;
    E.candidato = BOTON_NINGUNO;
    calcular_umbrales();

    adc_oneshot_unit_init_cfg_t uni = {0};
    uni.unit_id = ADC_UNIT_1;
    if (adc_oneshot_new_unit(&uni, &g_adc) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo abrir ADC1: el aparato se queda SIN ENTRADA");
        return false;
    }
    adc_oneshot_chan_cfg_t can = {0};
    // 12 dB para llegar a los 3,1 V de arriba de la escalera. Con menos
    // atenuación, «atrás» y «suelto» se funden en el techo del convertidor y
    // los dos se leen como 4095.
    can.atten = ADC_ATTEN_DB_12;
    can.bitwidth = ADC_BITWIDTH_DEFAULT;
    if (adc_oneshot_config_channel(g_adc, BOTONES_CANAL_ADC, &can) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo configurar el canal %d", BOTONES_CANAL_ADC);
        return false;
    }
    g_abierto = true;
    ESP_LOGI(ETQ, "GPIO%d por ADC1 canal %d; umbrales %d/%d/%d/%d suelto>%d",
             PATA_BOTONES, BOTONES_CANAL_ADC, g_umbral[BOTON_ATRAS],
             g_umbral[BOTON_OK], g_umbral[BOTON_ARRIBA], g_umbral[BOTON_ABAJO],
             g_umbral_suelto);
    return true;
}

void botones_cerrar(void) { g_abierto = false; }

int botones_crudo(void) {
    if (!g_abierto) return -1;
    int v = 0;
    if (adc_oneshot_read(g_adc, BOTONES_CANAL_ADC, &v) != ESP_OK) return -1;
    return v;
}

boton_t botones_clasificar(int crudo) {
    if (crudo < 0) return BOTON_NINGUNO;
    if (crudo >= g_umbral_suelto) return BOTON_NINGUNO;
    if (crudo >= g_umbral[BOTON_ATRAS]) return BOTON_ATRAS;
    if (crudo >= g_umbral[BOTON_OK]) return BOTON_OK;
    if (crudo >= g_umbral[BOTON_ARRIBA]) return BOTON_ARRIBA;
    return BOTON_ABAJO;
}

// La acción semántica de cada botón. Es lo ÚNICO que ve el núcleo: él no sabe
// que hay cuatro botones ni que cuelgan de una resistencia.
static uint8_t accion_de(boton_t b, bool larga) {
    switch (b) {
        case BOTON_ABAJO: return N0_ACT_SIGUIENTE;
        case BOTON_ARRIBA: return N0_ACT_ANTERIOR;
        case BOTON_OK: return larga ? N0_ACT_ELEGIR_LARGO : N0_ACT_ELEGIR;
        case BOTON_ATRAS: return larga ? N0_ACT_ATRAS_LARGO : N0_ACT_ATRAS;
        default: return N0_ACT__MAX;
    }
}

static void encolar(uint8_t accion, uint64_t ahora_us) {
    if (accion >= N0_ACT__MAX) return;

    // Agrupar: si es la misma acción, dentro de la ventana, y sigue siendo la
    // última de la cola, sube su contador en vez de ocupar otro hueco.
    if (E.n > 0 && accion == E.ultima_accion &&
        ahora_us - E.ultima_us < (uint64_t)BOTONES_AGRUPAR_MS * 1000u) {
        n0_evento_t *ult = &E.cola[(E.cabeza + E.n - 1) % COLA];
        if (ult->accion == accion && ult->repeat < 255) {
            ult->repeat++;
            E.ultima_us = ahora_us;
            return;
        }
    }

    if (E.n == COLA) {
        // Llena: se tira la MÁS VIEJA. Lo último que pulsó es lo que espera ver.
        E.cabeza = (E.cabeza + 1) % COLA;
        E.n--;
        ESP_LOGW(ETQ, "cola llena: se descarta la pulsación más vieja");
    }
    n0_evento_t *ev = &E.cola[(E.cabeza + E.n) % COLA];
    ev->tipo = N0_EV_ACCION;
    ev->accion = accion;
    ev->repeat = 1;
    ev->arg = 0;
    E.n++;
    E.ultima_accion = accion;
    E.ultima_us = ahora_us;
}

void botones_tic(uint64_t ahora_us) {
    if (!g_abierto) return;
    boton_t visto = botones_clasificar(botones_crudo());

    if (visto != E.candidato) {
        E.candidato = visto;
        E.desde_us = ahora_us;
        return;  // todavía no cuenta: falta el antirrebote
    }
    if (ahora_us - E.desde_us < (uint64_t)BOTONES_ANTIRREBOTE_MS * 1000u) return;

    if (E.candidato != E.actual) {
        boton_t antes = E.actual;
        E.actual = E.candidato;
        if (E.actual != BOTON_NINGUNO) {
            // Empieza una pulsación.
            E.pulsado_us = ahora_us;
            E.larga_emitida = false;
        } else if (!E.larga_emitida) {
            // Se soltó sin llegar a larga: es una pulsación corta, y es AHORA
            // cuando se emite. Emitirla al pulsar haría imposible la larga.
            encolar(accion_de(antes, false), ahora_us);
        }
        return;
    }

    // Sigue pulsado el mismo. ¿Ya es larga?
    if (E.actual != BOTON_NINGUNO && !E.larga_emitida &&
        ahora_us - E.pulsado_us >= (uint64_t)BOTONES_LARGA_MS * 1000u) {
        uint8_t a = accion_de(E.actual, true);
        // «Abajo» y «arriba» no tienen versión larga: mantenerlos repite, que
        // es lo que espera quien baja por una lista larga.
        if (a == accion_de(E.actual, false)) {
            encolar(a, ahora_us);
            E.pulsado_us = ahora_us;  // y vuelve a contar, para repetir
        } else {
            encolar(a, ahora_us);
            E.larga_emitida = true;
        }
    }
}

bool botones_siguiente(n0_evento_t *ev) {
    if (E.n == 0) return false;
    *ev = E.cola[E.cabeza];
    E.cabeza = (E.cabeza + 1) % COLA;
    E.n--;
    return true;
}

bool botones_alguno_pulsado(void) { return E.actual != BOTON_NINGUNO; }

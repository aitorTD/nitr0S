// botones — la escalera del ADC convertida en eventos del núcleo.
#include "botones.h"

#include <string.h>

#include <stdio.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "botones";

// Cuántos eventos caben sin que nadie los recoja. Ocho es más de lo que una
// persona puede pulsar mientras la tinta refresca; si se llenara, se pierde lo
// MÁS VIEJO y no lo más nuevo, porque lo último que pulsó es lo que espera ver.
#define COLA 8

static bool g_abierto;

// Umbrales, calculados una vez desde los valores medidos de patas.h.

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

// CUATRO PATAS DIGITALES, no una escalera. Esto se reescribió entero.
//
// Lo medido decía escalera de resistencias en GPIO5 por ADC. Lo de fuera —el
// perfil del X4 Classic del SDK FreeInk, sacado del firmware de fábrica de
// esta placa y confirmado en hardware— decía ocho patas digitales sueltas,
// activas a nivel bajo. El conflicto quedó escrito en patas.h sin elegir
// bando, a la espera de una prueba.
//
// La prueba llegó: con el firmware puesto en el aparato, NINGÚN botón
// respondía. Si hubiera escalera en GPIO5, al menos uno habría funcionado —el
// que la lleva a masa—. Que no funcione ninguno solo encaja con que la
// escalera no exista.
//
// Qué era entonces lo que medimos. Los extremos eran reales: 4095 en reposo es
// GPIO5 en alto por su resistencia de subida, y 0 es GPIO5 pulsado contra
// masa. Los tres valores intermedios no tienen explicación en un pin digital
// suelto, y lo más probable es que fueran lecturas a medio rebote que el
// diagnóstico tomó por escalones de una escalera que fue a buscar.
//
// La lección, que es la de todo este fichero: medir con una hipótesis delante
// encuentra la hipótesis. El diagnóstico preguntaba «¿qué escalón es este?» y
// siempre obtenía un escalón.
static const struct {
    boton_t cual;
    int pata;
} MAPA[] = {
    {BOTON_ARRIBA, PATA_BOTON_ARRIBA},  // lateral izquierda
    {BOTON_ABAJO, PATA_BOTON_ABAJO},    // lateral derecha
    {BOTON_OK, PATA_BOTON_OK},          // inferior «confirmar»
    {BOTON_ATRAS, PATA_BOTON_ATRAS},    // inferior «atrás»
};
#define MAPA_N ((int)(sizeof(MAPA) / sizeof(MAPA[0])))

// Quedan dos teclas físicas sin uso: las inferiores izquierda y derecha
// (PATA_BOTON_IZQUIERDA y PATA_BOTON_DERECHA). No se mapean a nada todavía
// porque el núcleo solo tiene cuatro acciones y inventarles un significado
// aquí sería decidir diseño desde el driver. Están declaradas en patas.h para
// cuando haya qué hacer con ellas.

// --- Vigilancia de TODAS las patas -------------------------------------------
//
// Las cuatro de arriba son las que el núcleo usa. Estas siete son las que la
// placa tiene, y se vigilan para poder MEDIR cuál es cuál en ESTA unidad en
// vez de heredarlo. El mapa que usamos viene del firmware de fábrica de esta
// placa, confirmado en otras unidades, y ya ha demostrado una vez que lo
// heredado puede no cuadrar.
//
// Cada vez que cambia el estado de cualquiera, se escribe una línea. Pulsas
// una tecla, miras la consola, y sabes qué pata es. Sin fotos y sin deducir.
//
// Solo registra CAMBIOS, así que no ensucia nada mientras no se toca el
// aparato.
static const struct {
    const char *nombre;
    int pata;
} TODAS[] = {
    {"lateral-izq?", PATA_BOTON_ARRIBA},      // GPIO0
    {"lateral-der?", PATA_BOTON_ABAJO},       // GPIO7
    {"inferior-1?", PATA_BOTON_IZQUIERDA},    // GPIO5
    {"inferior-2?", PATA_BOTON_DERECHA},      // GPIO2
    {"inferior-3?", PATA_BOTON_OK},           // GPIO8
    {"inferior-4?", PATA_BOTON_ATRAS},        // GPIO9
    {"encendido?", PATA_BOTON_ENCENDIDO},     // GPIO3
};
#define TODAS_N ((int)(sizeof(TODAS) / sizeof(TODAS[0])))

static int g_ultimo_estado = -1;

// Abre las siete como entrada y devuelve si pudo. Las cuatro del mapa se
// quedan igualmente abiertas por botones_init; abrirlas dos veces no molesta.
static bool vigilancia_abrir(void) {
    uint64_t mascara = 0;
    for (int i = 0; i < TODAS_N; i++) mascara |= 1ULL << TODAS[i].pata;
    gpio_config_t c = {0};
    c.pin_bit_mask = mascara;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    return gpio_config(&c) == ESP_OK;
}

void botones_vigilar(void) {
    if (!g_abierto) return;
    int estado = 0;
    for (int i = 0; i < TODAS_N; i++)
        if (gpio_get_level(TODAS[i].pata) == 0) estado |= 1 << i;
    if (estado == g_ultimo_estado) return;
    g_ultimo_estado = estado;

    if (estado == 0) {
        ESP_LOGI(ETQ, "patas: nada pulsado");
        return;
    }
    char linea[160];
    int n = 0;
    for (int i = 0; i < TODAS_N && n < (int)sizeof(linea) - 24; i++)
        if (estado & (1 << i))
            n += snprintf(linea + n, sizeof(linea) - n, "%sGPIO%d(%s)", n ? " + " : "",
                          TODAS[i].pata, TODAS[i].nombre);
    ESP_LOGI(ETQ, "patas: %s", linea);
}

#define MUESTREO_US 5000

static portMUX_TYPE g_cerrojo = portMUX_INITIALIZER_UNLOCKED;
static esp_timer_handle_t g_reloj;
static void muestrear(void *arg);

bool botones_init(void) {
    memset(&E, 0, sizeof(E));
    E.actual = BOTON_NINGUNO;
    E.candidato = BOTON_NINGUNO;

    uint64_t mascara = 0;
    for (int i = 0; i < MAPA_N; i++) mascara |= 1ULL << MAPA[i].pata;

    // Entradas con resistencia de subida. Activos a nivel bajo: en reposo se
    // lee 1 y pulsado 0.
    //
    // GPIO0 está en PATA_PROHIBIDA y aun así se usa, a propósito: lo prohibido
    // es ESCRIBIRLO o tenerlo a masa en el instante del reinicio, porque es el
    // botón BOOT. Leerlo como entrada es lo que hace el firmware de fábrica y
    // no tiene ningún efecto sobre el arranque.
    gpio_config_t c = {0};
    c.pin_bit_mask = mascara;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&c) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudieron abrir las patas de los botones: "
                      "el aparato se queda SIN ENTRADA");
        return false;
    }

    if (!vigilancia_abrir())
        ESP_LOGW(ETQ, "no pude abrir las siete patas para vigilarlas");

    g_abierto = true;

    const esp_timer_create_args_t ta = {.callback = muestrear, .name = "botones"};
    if (esp_timer_create(&ta, &g_reloj) != ESP_OK ||
        esp_timer_start_periodic(g_reloj, MUESTREO_US) != ESP_OK) {
        // Sin temporizador no se queda sin entrada, se queda con la de antes:
        // hay que decirlo, porque el síntoma sería «a veces no responde» y eso
        // ya nos costó una sesión entera de suposiciones.
        ESP_LOGE(ETQ, "no arrancó el muestreo de 5 ms: se perderán pulsaciones "
                      "cortas mientras el panel pinta");
        g_reloj = NULL;
    }

    ESP_LOGI(ETQ, "botones digitales: arriba=GPIO%d abajo=GPIO%d ok=GPIO%d atras=GPIO%d "
                  "(activos a nivel bajo)",
             PATA_BOTON_ARRIBA, PATA_BOTON_ABAJO, PATA_BOTON_OK, PATA_BOTON_ATRAS);
    return true;
}

void botones_cerrar(void) { g_abierto = false; }

// La «lectura cruda» ya no es un valor de ADC: es un mapa de bits con una
// posición por botón, 1 = pulsado. Se conserva el nombre y la firma porque es
// lo que enseña el diagnóstico, y lo que hay que mirar cuando algo no
// responde. -1 sigue queriendo decir «no está abierto».
int botones_crudo(void) {
    if (!g_abierto) return -1;
    int bits = 0;
    for (int i = 0; i < MAPA_N; i++)
        if (gpio_get_level(MAPA[i].pata) == 0) bits |= 1 << MAPA[i].cual;
    return bits;
}

// Con varios pulsados a la vez gana el primero del mapa. Es arbitrario y da
// igual: dos dedos a la vez no es una intención, es un accidente, y lo que
// importa es que el resultado sea estable y no parpadee entre los dos.
boton_t botones_clasificar(int crudo) {
    if (crudo <= 0) return BOTON_NINGUNO;
    for (int i = 0; i < MAPA_N; i++)
        if (crudo & (1 << MAPA[i].cual)) return MAPA[i].cual;
    return BOTON_NINGUNO;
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

static void paso(uint64_t ahora_us) {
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
            // AL PULSAR, no al soltar, para las teclas que no tienen acción
            // larga propia: arriba y abajo. Mantenerlas repite, así que no hay
            // nada que esperar a ver. Esperar al soltar regalaba los 150-200 ms
            // que dura la pulsación, en CADA movimiento del menú, encima de los
            // 685 ms que tarda el refresco. Se notaba, y con razón.
            if (accion_de(E.actual, true) == accion_de(E.actual, false))
                encolar(accion_de(E.actual, false), ahora_us);
        } else if (!E.larga_emitida) {
            // Se soltó sin llegar a larga: pulsación corta, y es AHORA cuando
            // se emite... pero SOLO si no se emitió ya al pulsar. Para OK y
            // Atrás hay que esperar al soltar de verdad: emitir al pulsar
            // haría imposible distinguir la larga.
            if (accion_de(antes, true) != accion_de(antes, false))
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

// EL MUESTREO VA EN SU PROPIO TEMPORIZADOR, y esto es un arreglo medido.
//
// Antes el bucle principal llamaba al paso una vez por vuelta. El problema: una
// vuelta que pinta tarda 717 ms, y la máquina necesita DOS muestras seguidas
// con la tecla abajo (una la pone a prueba, la siguiente la confirma pasado el
// antirrebote). Medido en el aparato el 2026-12-16: las pulsaciones de 150-200
// ms entraban todas y las de 100 ms se perdían todas, porque solo caía UNA
// muestra dentro de la pulsación.
//
// O sea que «los botones van mal» y «el refresco es lento» no eran dos
// problemas: eran el mismo. Cuanto más tardaba en pintar, más teclas se comía.
//
// Con el temporizador el muestreo es de 5 ms pase lo que pase en el bucle, así
// que una pulsación de 20 ms ya entra. El cerrojo hace falta porque la cola la
// llena el temporizador y la vacía el bucle.
static void muestrear(void *arg) {
    (void)arg;
    uint64_t ahora = (uint64_t)esp_timer_get_time();
    portENTER_CRITICAL(&g_cerrojo);
    paso(ahora);
    portEXIT_CRITICAL(&g_cerrojo);
    // FUERA del cerrojo: esto escribe por consola, y escribir dentro de una
    // sección crítica no se hace. Va aquí y no en el bucle para que el
    // diagnóstico vea exactamente lo mismo que la máquina de estados: con el
    // vigilante en el bucle, una pulsación corta se perdía en los dos sitios y
    // el log decía «no la pulsaste» cuando la verdad era «no la miré».
    botones_vigilar();
}

// Se queda por compatibilidad: ya no muestrea nadie desde el bucle. Dejarla
// vacía en vez de borrarla evita que quien la llame crea que hace falta.
void botones_tic(uint64_t ahora_us) { (void)ahora_us; }

bool botones_siguiente(n0_evento_t *ev) {
    bool hay = false;
    portENTER_CRITICAL(&g_cerrojo);
    if (E.n > 0) {
        *ev = E.cola[E.cabeza];
        E.cabeza = (E.cabeza + 1) % COLA;
        E.n--;
        hay = true;
    }
    portEXIT_CRITICAL(&g_cerrojo);
    return hay;
}

bool botones_alguno_pulsado(void) { return E.actual != BOTON_NINGUNO; }

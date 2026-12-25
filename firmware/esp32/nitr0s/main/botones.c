// botones — las teclas del aparato convertidas en acciones del núcleo.
#include "botones.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "botones";

// Cuántos eventos caben sin que nadie los recoja. Escribiendo se pulsa
// una letra tras otra sin mirar, así que caben las de varios refrescos; si se
// llenara, se pierde lo MÁS VIEJO y no lo más nuevo, porque lo último que pulsó es
// lo que espera ver.
#define COLA 32

static bool g_abierto;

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
// La lección, que es la de todo este fichero: medir con una hipótesis delante
// encuentra la hipótesis. El diagnóstico preguntaba «¿qué escalón es este?» y
// siempre obtenía un escalón.
//
// QUÉ PATA ES CADA POSICIÓN. El orden es el de n0_tecla_t, que nombra las
// teclas por dónde están y no por lo que hacen. Las dos inferiores de la
// izquierda se abren y se vigilan como las demás aunque de fábrica no hagan
// nada: ahora se les puede dar una acción desde Ajustes, y una tecla que no
// se puede ni leer no se puede mapear. Que existan de verdad en esta unidad
// sigue sin estar comprobado (diseno/botones-del-aparato.md).
static const int PATA_DE[N0_TECLA__MAX] = {
    [N0_TECLA_LAT_IZQ] = PATA_LAT_IZQ,  // GPIO0
    [N0_TECLA_LAT_DER] = PATA_LAT_DER,  // GPIO7
    [N0_TECLA_INF_1] = PATA_INF_1,      // GPIO9, la más a la izquierda
    [N0_TECLA_INF_2] = PATA_INF_2,      // GPIO8
    [N0_TECLA_INF_3] = PATA_INF_3,      // GPIO5
    [N0_TECLA_INF_4] = PATA_INF_4,      // GPIO2, la más a la derecha
};

static n0_teclas_t g_mapa;

static struct {
    uint8_t teclas;       // mapa de bits de lo pulsado, ya estabilizado
    uint8_t candidato;    // lo que dice la última muestra
    uint8_t pico;         // todo lo que se llegó a pulsar en esta pulsación
    uint64_t desde_us;    // desde cuándo lo dice el candidato
    uint64_t pulsado_us;  // cuándo empezó la pulsación estabilizada
    bool larga_emitida;
    bool repitiendo;  // ya está repitiendo: a partir de aquí va más rápido
    bool tragado;         // una combinación ya respondió: nadie más responde
    uint8_t atendidas;    // de las que siguen pulsadas, las que ya respondieron

    n0_evento_t cola[COLA];
    int cabeza, n;

    uint8_t ultima_accion;
    uint64_t ultima_us;
} E;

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
    // Sin interrogaciones: esto está medido con el aparato delante.
    {"lateral-izq", PATA_LAT_IZQ},        // GPIO0
    {"lateral-der", PATA_LAT_DER},        // GPIO7
    {"inferior-1", PATA_INF_1},           // GPIO9
    {"inferior-2", PATA_INF_2},           // GPIO8
    {"inferior-3", PATA_INF_3},           // GPIO5
    {"inferior-4", PATA_INF_4},           // GPIO2
    {"encendido", PATA_BOTON_ENCENDIDO},  // GPIO3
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
static TaskHandle_t g_espera;  // quien está esperando una tecla

bool botones_init(void) {
    memset(&E, 0, sizeof(E));
    n0_teclas_defecto(&g_mapa);

    uint64_t mascara = 0;
    for (int i = 0; i < N0_TECLA__MAX; i++) mascara |= 1ULL << PATA_DE[i];

    // Entradas con resistencia de subida. Activas a nivel bajo: en reposo se
    // lee 1 y pulsada 0.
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

    // El botón de encendido, aparte del mapa. vigilancia_abrir() ya lo abre,
    // pero se pide aquí también para no depender de ella: si algún día la
    // vigilancia se apaga para ahorrar, apagar el aparato tiene que seguir
    // funcionando.
    {
        gpio_config_t ce = {0};
        ce.pin_bit_mask = 1ULL << PATA_BOTON_ENCENDIDO;
        ce.mode = GPIO_MODE_INPUT;
        ce.pull_up_en = GPIO_PULLUP_ENABLE;
        if (gpio_config(&ce) != ESP_OK)
            ESP_LOGW(ETQ, "no pude abrir GPIO%d: no se podrá apagar con el botón "
                          "de encendido (queda la combinación del mapa)",
                     PATA_BOTON_ENCENDIDO);
    }

    g_abierto = true;

    const esp_timer_create_args_t ta = {.callback = muestrear, .name = "botones",
                                        // Al volver del sueño ligero NO se recuperan los pasos
                                        // perdidos: media hora dormido serían 360 000 seguidos.
                                        .skip_unhandled_events = true};
    if (esp_timer_create(&ta, &g_reloj) != ESP_OK ||
        esp_timer_start_periodic(g_reloj, MUESTREO_US) != ESP_OK) {
        // Sin temporizador no se queda sin entrada, se queda con la de antes:
        // hay que decirlo, porque el síntoma sería «a veces no responde» y eso
        // ya nos costó una sesión entera de suposiciones.
        ESP_LOGE(ETQ, "no arrancó el muestreo de 5 ms: se perderán pulsaciones "
                      "cortas mientras el panel pinta");
        g_reloj = NULL;
    }

    ESP_LOGI(ETQ, "teclas digitales en GPIO %d %d %d %d %d %d (activas a nivel bajo)",
             PATA_DE[0], PATA_DE[1], PATA_DE[2], PATA_DE[3], PATA_DE[4], PATA_DE[5]);
    return true;
}

void botones_mapa(n0_teclas_t *out) {
    portENTER_CRITICAL(&g_cerrojo);
    *out = g_mapa;
    portEXIT_CRITICAL(&g_cerrojo);
}

void botones_fijar_mapa(const n0_teclas_t *m) {
    portENTER_CRITICAL(&g_cerrojo);
    g_mapa = *m;
    portEXIT_CRITICAL(&g_cerrojo);
}

// La «lectura cruda» es un mapa de bits con una posición por tecla, 1 =
// pulsada. Se conserva el nombre y la firma porque es lo que enseña el
// diagnóstico, y lo que hay que mirar cuando algo no responde. -1 sigue
// queriendo decir «no está abierto».
int botones_crudo(void) {
    if (!g_abierto) return -1;
    int bits = 0;
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (gpio_get_level(PATA_DE[i]) == 0) bits |= 1 << i;
    return bits;
}

static int cuantas(uint8_t m) {
    int n = 0;
    while (m) { n += m & 1; m >>= 1; }
    return n;
}

static int sola(uint8_t m) {
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (m == (uint8_t)(1u << i)) return i;
    return -1;
}

// La acción de una combinación, o N0_ACT__MAX si estas teclas no son ninguna.
static uint8_t combo_de(uint8_t m) {
    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        const n0_combo_t *k = &g_mapa.combo[i];
        if (k->a == k->b) continue;  // hueco vacío
        if (k->accion >= N0_ACT__MAX) continue;
        uint8_t suya = (uint8_t)((1u << k->a) | (1u << k->b));
        if (suya == m) return k->accion;
    }
    return N0_ACT__MAX;
}

// ¿Esta tecla participa en alguna combinación? No la descalifica para
// responder al pulsar —eso costaba los 200 ms de esperar a soltarla, en las
// dos teclas que más se usan—, pero sí le alarga el antirrebote.
static bool en_combinacion(int t) {
    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        const n0_combo_t *k = &g_mapa.combo[i];
        if (k->a == k->b || k->accion >= N0_ACT__MAX) continue;
        if (k->a == (uint8_t)t || k->b == (uint8_t)t) return true;
    }
    return false;
}

// ¿Se responde a esta tecla AL PULSAR o hay que esperar a soltarla?
//
// Al pulsar solo si no hay nada que esperar a ver: ni acción larga distinta,
// ni una segunda tecla que pueda convertirla en combinación. Esperar cuesta
// los 150-200 ms que dura la pulsación, y eso encima de los 600 del refresco
// se nota, así que no se paga si no hace falta.
static bool responde_al_pulsar(int t) {
    if (g_mapa.corta[t] != g_mapa.larga[t]) return false;
    return g_mapa.corta[t] < N0_ACT__MAX;
}

// MODO ESCUCHA: una sola pulsación en crudo, para el editor de teclas.
//
// Mientras está armado las teclas no hacen nada de lo suyo. Eso es peligroso y
// por eso se agota SOLO: si quien lo pidió se fue, o se murió, o simplemente
// nadie pulsa, a los diez segundos el aparato vuelve a responder sin que nadie
// tenga que acordarse de desarmarlo. No hay forma de dejar el aparato mudo
// desde aquí, y esa es la propiedad que había que conservar.
static bool g_escucha;
static uint64_t g_escucha_us;

static void encolar_tecla(uint8_t mascara) {
    if (E.n == COLA) {
        E.cabeza = (E.cabeza + 1) % COLA;
        E.n--;
    }
    n0_evento_t *ev = &E.cola[(E.cabeza + E.n) % COLA];
    ev->tipo = N0_EV_TECLA;
    ev->accion = 0;
    ev->repeat = 1;
    ev->arg = mascara;
    E.n++;
    // No se toca ultima_accion: esto no es una acción y no debe agruparse con
    // la siguiente.
}

void botones_escuchar(void) {
    portENTER_CRITICAL(&g_cerrojo);
    g_escucha = true;
    g_escucha_us = esp_timer_get_time();
    portEXIT_CRITICAL(&g_cerrojo);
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
    int crudo = botones_crudo();
    uint8_t visto = (uint8_t)(crudo < 0 ? 0 : crudo);

    if (visto != E.candidato) {
        // UN TOQUE MÁS CORTO QUE LA ESPERA DE COMBINACIÓN TAMBIÉN ES UN TOQUE.
        // Las laterales esperan 80 ms por si llega la otra; quien pulsaba
        // y soltaba en 60 no conseguía nada, ni al pulsar ni al soltar, y desde
        // fuera eso es un botón que falla a veces.
        int corto = sola(E.candidato);
        if (E.teclas == 0 && visto == 0 && corto >= 0 && !g_escucha &&
            en_combinacion(corto) &&
            ahora_us - E.desde_us >= (uint64_t)BOTONES_ANTIRREBOTE_MS * 1000u)
            encolar(g_mapa.corta[corto], ahora_us);
        E.candidato = visto;
        E.desde_us = ahora_us;
        return;  // todavía no cuenta: falta el antirrebote
    }

    // CUÁNTO HAY QUE ESPERAR ANTES DE CREÉRSELO.
    //
    // Normalmente 30 ms, que es rebote de contacto y nada más. Pero una tecla
    // SOLA que participa en una combinación plantea otra pregunta: ¿viene sola
    // o viene la otra detrás? Dos pulgares no caen a la vez; caen con unas
    // decenas de milisegundos de diferencia.
    //
    // La alternativa era no responder a esa tecla hasta soltarla, y eso cuesta
    // los 150-200 ms que dura una pulsación. Esperar 80 cuesta 50 más que el
    // antirrebote normal y resuelve lo mismo: si la segunda tecla llega dentro
    // de esa ventana, la máscara cambia, el contador se reinicia y lo único
    // que llega a asentarse es el par.
    //
    // Si llega más tarde salen las dos cosas: el movimiento suelto y la
    // combinación. Es el precio de responder rápido, y 80 ms es holgado para
    // dos dedos que van a lo mismo.
    uint32_t espera = BOTONES_ANTIRREBOTE_MS;
    if (E.teclas == 0) {
        int sl = sola(E.candidato);
        if (sl >= 0 && en_combinacion(sl)) espera = BOTONES_COMBO_MS;
    }
    if (ahora_us - E.desde_us < (uint64_t)espera * 1000u) return;

    if (E.candidato != E.teclas) {
        uint8_t antes = E.teclas;
        E.teclas = E.candidato;

        if (antes == 0) {
            E.pulsado_us = ahora_us;
            E.larga_emitida = false;
            E.repitiendo = false;
            E.tragado = false;
            E.pico = 0;
        }
        E.pico |= E.teclas;

        // En escucha no hay ni combinaciones ni acciones: se espera a que
        // suelte TODO y se cuenta qué llegó a estar pulsado a la vez. Esperar
        // a soltar es lo que permite que «las dos juntas» y «esta sola» sean
        // la misma pregunta.
        if (g_escucha) {
            if (E.teclas == 0) {
                encolar_tecla(E.pico);
                g_escucha = false;
                E.pico = 0;
                E.atendidas = 0;
                E.tragado = false;
                E.larga_emitida = false;
                E.repitiendo = false;
            }
            return;
        }

        // LAS QUE SE HAN SOLTADO sin haber respondido, responden ahora: una
        // tecla que no responde al pulsar está esperando justo a esto. Una a
        // una, y no solo cuando se suelta todo: ver «rodar» más abajo.
        const uint8_t sueltas = (uint8_t)(antes & ~E.teclas);
        for (int t = 0; t < N0_TECLA__MAX; t++)
            if ((sueltas & (1u << t)) && !(E.atendidas & (1u << t)) && !E.tragado)
                encolar(g_mapa.corta[t], ahora_us);
        E.atendidas &= E.teclas;

        if (E.teclas == 0) {
            E.pico = 0;
            E.tragado = false;
            E.larga_emitida = false;
            E.repitiendo = false;
            return;
        }

        // ¿Es una combinación? Se mira ANTES que la tecla suelta, y responde
        // una sola vez: a partir de ahí las teclas que la forman no responden
        // por su cuenta hasta que se sueltan todas.
        if (E.tragado) return;
        if (cuantas(E.teclas) >= 2) {
            uint8_t acc = combo_de(E.teclas);
            if (acc < N0_ACT__MAX) {
                encolar(acc, ahora_us);
                E.tragado = true;
                return;
            }
        }

        // RODAR DE UNA TECLA A OTRA. Escribiendo deprisa, la segunda baja antes
        // de que suba la primera. Si las dos no son ninguna combinación son dos
        // pulsaciones, en su orden: antes no era ninguna, y se perdían las dos.
        const uint8_t nuevas = (uint8_t)(E.teclas & ~antes);
        if (!nuevas) return;
        for (int t = 0; t < N0_TECLA__MAX; t++)
            if ((antes & E.teclas & (1u << t)) && !(E.atendidas & (1u << t))) {
                encolar(g_mapa.corta[t], ahora_us);
                E.atendidas |= (uint8_t)(1u << t);
            }
        for (int t = 0; t < N0_TECLA__MAX; t++)
            if ((nuevas & (1u << t)) && responde_al_pulsar(t)) {
                encolar(g_mapa.corta[t], ahora_us);
                E.atendidas |= (uint8_t)(1u << t);
            }
        // Lo de mantener cuenta desde la última.
        E.pulsado_us = ahora_us;
        E.larga_emitida = false;
        E.repitiendo = false;
        return;
    }

    // No ha cambiado nada. ¿Se ha agotado la escucha sin que nadie pulse?
    if (g_escucha) {
        if (E.teclas == 0 &&
            ahora_us - g_escucha_us > (uint64_t)BOTONES_ESCUCHA_MS * 1000u) {
            encolar_tecla(0);
            g_escucha = false;
        }
        return;
    }

    // ¿Lleva pulsado lo bastante para ser larga?
    int t = sola(E.teclas);
    if (t < 0 || E.tragado || E.larga_emitida) return;
    // La PRIMERA repetición tarda 600 ms —«a propósito» sin llegar a «se me
    // ha quedado pillado»— y las siguientes van a 180, que es la curva de
    // repetición de cualquier teclado. Sin esto, recorrer una fila de diez
    // teclas del teclado costaba seis segundos.
    uint32_t umbral = E.repitiendo ? BOTONES_REPETIR_MS : BOTONES_LARGA_MS;
    if (ahora_us - E.pulsado_us < (uint64_t)umbral * 1000u) return;

    if (g_mapa.larga[t] == g_mapa.corta[t]) {
        // Sin acción larga propia: mantener REPITE, que es lo que espera quien
        // baja por una lista larga.
        encolar(g_mapa.larga[t], ahora_us);
        E.pulsado_us = ahora_us;
        E.repitiendo = true;
    } else {
        encolar(g_mapa.larga[t], ahora_us);
        E.larga_emitida = true;
        E.atendidas |= (uint8_t)(1u << t);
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
// --- El botón de encendido ---------------------------------------------------
//
// Su propia máquina de estados, de tres variables, y no pasa por la cola de
// eventos ni por el mapa: ver botones.h para el porqué.
//
// No lleva antirrebote propio y no le hace falta: el umbral son 1200 ms, y un
// rebote de contacto dura microsegundos. Lo que sí lleva es el pestillo
// `g_apagar_servido`, para que mantener el dedo cinco segundos pida apagar
// una vez y no mil.
static uint64_t g_enc_desde_us;
static bool g_apagar_pedido;
static bool g_apagar_servido;
static bool g_enc_perdonado;  // hay que soltarlo antes de que vuelva a contar

static bool enc_pulsado(void) {
    // Activo a nivel bajo, como todas las de esta placa.
    return gpio_get_level(PATA_BOTON_ENCENDIDO) == 0;
}

static void paso_encendido(uint64_t ahora_us) {
    if (!enc_pulsado()) {
        g_enc_perdonado = false;
        g_enc_desde_us = 0;
        g_apagar_servido = false;
        return;
    }
    if (g_enc_perdonado) return;
    if (g_enc_desde_us == 0) g_enc_desde_us = ahora_us;
    if (!g_apagar_servido &&
        ahora_us - g_enc_desde_us >= (uint64_t)BOTONES_APAGAR_MS * 1000u) {
        g_apagar_pedido = true;
        g_apagar_servido = true;
    }
}

bool botones_apagado_pedido(void) {
    portENTER_CRITICAL(&g_cerrojo);
    bool p = g_apagar_pedido;
    g_apagar_pedido = false;
    portEXIT_CRITICAL(&g_cerrojo);
    return p;
}

void botones_encendido_perdonar(void) { g_enc_perdonado = true; }

bool botones_encendido_mantenido(uint32_t ms) {
    // Se abre la pata aquí mismo: esto corre antes de botones_init.
    gpio_config_t c = {0};
    c.pin_bit_mask = 1ULL << PATA_BOTON_ENCENDIDO;
    c.mode = GPIO_MODE_INPUT;
    c.pull_up_en = GPIO_PULLUP_ENABLE;
    if (gpio_config(&c) != ESP_OK) {
        // Si no se puede ni leer la pata, lo seguro es ENCENDER. Quedarse
        // apagado sin poder comprobar nada dejaría un aparato que no
        // responde a su propio botón y sin forma de decirlo.
        ESP_LOGW(ETQ, "no pude leer GPIO%d: doy el encendido por bueno",
                 PATA_BOTON_ENCENDIDO);
        return true;
    }
    // Se muestrea cada 20 ms y se sale en cuanto se suelta. Hacen falta DOS
    // muestras sueltas seguidas: con una sola, un mal contacto de un instante
    // devolvía el aparato a dormir con el dedo puesto.
    int sueltas = 0;
    for (uint32_t t = 0; t < ms; t += 20) {
        sueltas = enc_pulsado() ? 0 : sueltas + 1;
        if (sueltas >= 2) return false;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return true;
}

static void muestrear(void *arg) {
    (void)arg;
    uint64_t ahora = (uint64_t)esp_timer_get_time();
    portENTER_CRITICAL(&g_cerrojo);
    paso(ahora);
    paso_encendido(ahora);
    portEXIT_CRITICAL(&g_cerrojo);
    // FUERA del cerrojo: esto escribe por consola, y escribir dentro de una
    // sección crítica no se hace. Va aquí y no en el bucle para que el
    // diagnóstico vea exactamente lo mismo que la máquina de estados: con el
    // vigilante en el bucle, una pulsación corta se perdía en los dos sitios y
    // el log decía «no la pulsaste» cuando la verdad era «no la miré».
    botones_vigilar();
    const TaskHandle_t espera = g_espera;
    if (espera && botones_en_cola()) xTaskNotifyGive(espera);
}

// Se queda por compatibilidad: ya no muestrea nadie desde el bucle. Dejarla
// vacía en vez de borrarla evita que quien la llame crea que hace falta.
// LA PULSACIÓN QUE DESPERTÓ AL APARATO, ENTREGADA COMO PULSACIÓN.
//
// Del sueño profundo se vuelve reiniciando, y arrancar lleva más de un
// segundo. Para cuando el muestreo empieza a mirar, la tecla ya está suelta:
// esa pulsación se gastaba entera en encender y no llegaba a ninguna app. El
// informe lo contaba así: «al darle a algún botón no reacciona, tengo que
// darle otra vez».
//
// Se entrega la acción CORTA, nunca la larga: lo único que se sabe es qué pata
// causó el despertar, no cuánto se mantuvo. Inventar una pulsación larga sería
// inventarse una intención, y las largas de este aparato borran y guardan.
//
// La pata del botón de encendido no está en PATA_DE y por eso no entra sola:
// encender no es una orden para la app que haya debajo.
void botones_encolar_despertar(uint64_t patas) {
    if (!patas) return;
    uint8_t m = 0;
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (patas & (1ULL << PATA_DE[i])) m |= (uint8_t)(1u << i);
    if (!m) return;

    // Si el dedo sigue puesto no hay nada que contar: el muestreo ya lo está
    // viendo y entregará él la pulsación, corta, larga o repetida.
    if (E.teclas != 0 || E.candidato != 0 || botones_crudo() > 0) return;

    uint64_t ahora_us = esp_timer_get_time();
    if (cuantas(m) > 1) {
        // Dos a la vez sí se respetan: el combo de los pulgares es sincronizar
        // y calibrar, y despertar con los dos es pedir justo eso.
        uint8_t acc = combo_de(m);
        if (acc < N0_ACT__MAX) encolar(acc, ahora_us);
        return;
    }
    int t = sola(m);
    if (t >= 0) encolar(g_mapa.corta[t], ahora_us);
}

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

void botones_esperar(uint32_t ms) {
    g_espera = xTaskGetCurrentTaskHandle();
    if (!botones_en_cola()) ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(ms));
    g_espera = NULL;
}

bool botones_en_cola(void) {
    portENTER_CRITICAL(&g_cerrojo);
    bool hay = E.n > 0;
    portEXIT_CRITICAL(&g_cerrojo);
    return hay;
}

// EL DE ENCENDIDO CUENTA. No contaba, y era el «a veces no funciona»: dormido,
// mantenerlo despertaba el aparato, el bucle no veía ninguna tecla, lo volvía a
// dormir con el dedo encima, y como esa pata estaba baja se quedaba fuera de las
// que despiertan. A partir de ahí el botón de encendido no hacía nada.
bool botones_alguno_pulsado(void) {
    return E.teclas != 0 || E.candidato != 0 || botones_encendido_pulsado();
}

bool botones_encendido_pulsado(void) { return g_abierto && enc_pulsado(); }

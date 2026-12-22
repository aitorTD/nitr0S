// panel — UC8279 por SPI, refresco completo con la tabla del propio panel.
#include "panel.h"
#include "panel_transponer.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "patas.h"

static const char *ETQ = "panel";

static spi_device_handle_t g_spi;
static bool g_listo;

const char *panel_err_str(panel_err_t e) {
    switch (e) {
        case PANEL_OK: return "PAN-00";
        case PANEL_SIN_MAPA: return "PAN-01";
        case PANEL_SIN_BUS: return "PAN-02";
        case PANEL_COLGADO: return "PAN-03";
        default: return "PAN-??";
    }
}

bool panel_listo(void) { return g_listo; }

// --- Órdenes del UC8279 ------------------------------------------------------
//
// SIN CONFIRMAR CONTRA ESTE APARATO. Salen de la hoja de la familia UC82xx, y
// el firmware de fábrica dice en su propia cabecera que sus secuencias vienen
// de la «Xteink X4 Pro 480x800 display hardware reference» (dossier §14), que
// es la misma familia. Cuadran entre sí, pero cuadrar no es haberlo visto
// funcionar: lo primero que hay que comprobar en cuanto haya mapa de patas es
// que PSR y TRES dejan el panel en 480×800 y no girado.
#define CMD_PSR 0x00   // panel setting
#define CMD_POF 0x02   // power off
#define CMD_PON 0x04   // power on
#define CMD_DSLP 0x07  // deep sleep
#define CMD_DRF 0x12   // refrescar
#define CMD_DTM2 0x13  // datos, plano nuevo
#define CMD_TRES 0x61  // resolución
#define CMD_CDI 0x50       // intervalo de borde
#define CMD_GSST 0x65      // comienzo de puerta y fuente
#define CMD_PFS 0x03       // secuencia de apagado
#define CMD_GATE_SCAN 0xE1 // selección de barrido de puerta
#define CMD_DTM1 0x10      // datos, plano VIEJO
#define CMD_CCSET 0xE0     // cascada / salida
#define CMD_TSSET 0xE5     // temperatura forzada
#define CMD_PTL 0x90       // ventana parcial
#define CMD_PTIN 0x91      // entrar en parcial
#define CMD_PTOUT 0x92     // salir de parcial

// PSR0. OJO AL BIT 5 (0x20): 1 = la tabla de forma de onda viene del REGISTRO,
// 0 = de la OTP del panel. El perfil de FreeInk lleva 0x37 porque su driver
// sabe cargar LUTs externas; nosotros no mandamos ninguna, a propósito, para
// no meter tablas de terceros que nadie ha medido en esta unidad.
//
// Poner 0x37 sin mandar LUT dejó al panel esperando una tabla que no llegaba
// nunca: el refresco no terminaba y BUSY se quedaba puesto hasta agotar los
// 5000 ms de espera. «PAN-03» en el primer arranque con la geometría buena.
//
// El valor para refresco con LUT de OTP es psr0 & 0xDF = 0x17, y lo dice el
// propio comentario del SDK, que leí por encima.
#define PSR0 0x17
#define PSR1 0x4D
#define PFS_VAL 0x20
#define GATE_SCAN 0x02
#define CDI_COMPLETO 0x97
#define CCSET_VAL 0x02
#define TSSET_COMPLETO 0x1E
// Los valores del refresco RÁPIDO. Otra forma de onda, no la misma más corta:
// el barrido completo lleva cada píxel a negro y a blanco varias veces para
// dejarlo limpio, y el rápido va directo. Por eso el rápido deja fantasmas y
// hay que intercalar un completo de vez en cuando.
#define CDI_RAPIDO 0xD7
#define TSSET_RAPIDO 0x5A

static bool ocupado_esperar(void) {
    // El UC8279 deja OCUPADO en bajo mientras trabaja.
    int64_t limite = esp_timer_get_time() + (int64_t)PANEL_ESPERA_MS * 1000;
    while (gpio_get_level(PATA_PANEL_OCUPADO) == 0) {
        if (esp_timer_get_time() > limite) {
            ESP_LOGE(ETQ, "el panel no soltó la línea de ocupado en %d ms", PANEL_ESPERA_MS);
            return false;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return true;
}

// Espera a que el panel COJA la línea de ocupado, o sea a que confirme que ha
// empezado. Devuelve false si no la coge en `tope_ms`.
//
// POR QUÉ HACE FALTA, y es el fallo que dejaba la pantalla en negro. Antes del
// refresco se esperaba un plazo fijo de 100 ms y después se comprobaba si la
// línea estaba suelta. Si el panel tardaba más de esos 100 ms en cogerla, la
// veíamos suelta, dábamos el barrido por terminado y mandábamos POF A MITAD.
//
// Un barrido completo de tinta pasa por estados intermedios invertidos —es
// como funciona la forma de onda, lleva el píxel a negro antes de dejarlo
// donde toca—. Cortar la corriente ahí congela ese intermedio, y lo que queda
// en el cristal es la imagen en negativo. Exactamente lo que se veía.
//
// La espera por plazo fijo es una apuesta sobre el tiempo de respuesta de un
// chip; esperar a la señal es preguntárselo. Es lo que hace el driver de
// referencia y no hay razón para hacerlo de otra manera.
static bool ocupado_empezar(int tope_ms) {
    int64_t limite = esp_timer_get_time() + (int64_t)tope_ms * 1000;
    while (gpio_get_level(PATA_PANEL_OCUPADO) != 0) {
        if (esp_timer_get_time() > limite) return false;
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return true;
}

static bool enviar(bool es_orden, const uint8_t *datos, size_t n) {
    gpio_set_level(PATA_PANEL_DC, es_orden ? 0 : 1);
    spi_transaction_t t = {0};
    t.length = n * 8;
    t.tx_buffer = datos;
    return spi_device_polling_transmit(g_spi, &t) == ESP_OK;
}

static bool orden(uint8_t c) { return enviar(true, &c, 1); }

static bool orden_con(uint8_t c, const uint8_t *datos, size_t n) {
    return orden(c) && enviar(false, datos, n);
}

// EL PLANO YA TRASPUESTO, GUARDADO, Y POR QUÉ EXISTE.
//
// Cada refresco manda la MISMA imagen dos veces: una al plano nuevo (DTM2),
// que es lo que se va a ver, y otra al plano viejo (DTM1) al terminar, que es
// contra lo que comparará el refresco siguiente (ver plano_viejo_al_dia). Son
// los mismos 60 000 bytes, y hasta ahora se calculaban dos veces: se traspasaba
// el lienzo entero, se mandaba, y luego se volvía a traspasar el mismo lienzo
// entero para volver a mandar exactamente lo mismo.
//
// Traspasar no es gratis. El lienzo son 48 KB en la PSRAM y la transposición
// lo recorre una vez por cada bloque de ocho puertas, o sea sesenta veces,
// leyendo un byte de cada sesenta. Hacerlo dos veces por pulsación era la
// mitad de ese trabajo tirada a la basura.
//
// Son 60 000 bytes más de memoria. Van a la PSRAM, que sobra —hay 8 MB— y que
// aquí se lee y se escribe de corrido, que es como no duele. Si no hubiera
// sitio, g_plano se queda nulo y todo sigue funcionando: se traspone dos veces,
// como antes.
#define PANEL_PLANO_BYTES ((size_t)PANEL_PUERTAS_DIR * PANEL_FILA_BYTES)

#if PANEL_MAPEADO

static uint8_t *g_plano;
static size_t g_plano_n;
static bool g_plano_vale;
#endif

panel_err_t panel_init(void) {
    g_listo = false;

#if !PANEL_MAPEADO
    // NO SE TOCA NADA. Ni el bus, ni una pata, ni el reset.
    ESP_LOGE(ETQ, "sin mapa de patas: el panel no se toca. "
                  "Falta rellenar PATA_PANEL_* en patas.h.");
    return PANEL_SIN_MAPA;
#else
    // CS NO va aquí, y eso costó un aviso en el primer arranque con el panel
    // vivo: «GPIO 13 is conflict with others and be overwritten». Se le estaba
    // dando la pata al driver SPI por spics_io_num Y configurándola a mano
    // además, así que el driver la reclamaba y pisaba lo nuestro.
    //
    // El dueño es el driver. CS tiene que bajar y subir por transacción, con el
    // tiempo de preparación y de cierre que pide el chip, y eso lo sabe hacer
    // él. Nosotros no la tocamos en ningún sitio —gpio_set_level solo aparece
    // para DC y RST— así que no se pierde nada quitándola.
    gpio_config_t salidas = {0};
    salidas.pin_bit_mask = (1ULL << PATA_PANEL_DC) | (1ULL << PATA_PANEL_RST);
    salidas.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&salidas) != ESP_OK) return PANEL_SIN_BUS;

    gpio_config_t entradas = {0};
    entradas.pin_bit_mask = (1ULL << PATA_PANEL_OCUPADO);
    entradas.mode = GPIO_MODE_INPUT;
    if (gpio_config(&entradas) != ESP_OK) return PANEL_SIN_BUS;

    spi_bus_config_t bus = {0};
    bus.mosi_io_num = PATA_PANEL_MOSI;
    bus.miso_io_num = -1;  // el panel no contesta por SPI, solo por OCUPADO
    bus.sclk_io_num = PATA_PANEL_SCK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = PANEL_BYTES + 16;
    // El bus, una sola vez: reabrir el panel tras dormirlo no lo repite, y pedirlo
    // dos veces falla.
    if (!g_spi && spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK)
        return PANEL_SIN_BUS;

    spi_device_interface_config_t dev = {0};
    // 10 MHz. La hoja admite más, pero el reloj rápido en un cable plano largo
    // es ruido, y aquí lo que manda es el refresco de la tinta —segundos—, no
    // los milisegundos del volcado.
    dev.clock_speed_hz = PANEL_SPI_HZ;
    dev.mode = 0;
    dev.spics_io_num = PATA_PANEL_CS;
    dev.queue_size = 1;
    if (!g_spi && spi_bus_add_device(SPI2_HOST, &dev, &g_spi) != ESP_OK) return PANEL_SIN_BUS;

    // Reset por hardware: bajo 10 ms, alto, y a esperar.
    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(PATA_PANEL_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (!ocupado_esperar()) return PANEL_COLGADO;

    // LA SECUENCIA DEL FABRICANTE, no una inventada.
    //
    // La primera versión de esto puso TRES a 480x800 —las medidas del cristal
    // tal y como se mira— y la foto del primer arranque enseñó el error:
    // salía el 60% de arriba y el 40% de abajo seguía con el menú de fábrica.
    // La cuenta: se direccionaron 800 puertas y el cristal solo tiene 480, así
    // que las 320 sobrantes no existen y nunca se pintaron.
    //
    // El panel NO se direcciona como se mira. Son 800 fuentes por 600 puertas
    // DIRECCIONADAS, de las que solo 480 son visibles, y las visibles empiezan
    // en la puerta 120. Los valores salen del perfil del X4 Classic del SDK
    // FreeInk, sacados del firmware de fábrica de esta placa.
    const uint8_t psr[] = {PSR0, PSR1};
    if (!orden_con(CMD_PSR, psr, sizeof(psr))) return PANEL_SIN_BUS;

    const uint8_t tres[] = {
        (uint8_t)(PANEL_FUENTES >> 8), (uint8_t)(PANEL_FUENTES & 0xFF),
        (uint8_t)(PANEL_PUERTAS_DIR >> 8), (uint8_t)(PANEL_PUERTAS_DIR & 0xFF)};
    if (!orden_con(CMD_TRES, tres, sizeof(tres))) return PANEL_SIN_BUS;

    // GSST a cero: el desplazamiento de las puertas visibles NO se hace aquí,
    // se hace mandando 120 filas en blanco antes de la imagen. Así lo hace el
    // firmware de fábrica y así se queda, que es el camino probado.
    const uint8_t gsst[] = {0x00, 0x00, 0x00, 0x00};
    if (!orden_con(CMD_GSST, gsst, sizeof(gsst))) return PANEL_SIN_BUS;

    const uint8_t pfs[] = {PFS_VAL};
    if (!orden_con(CMD_PFS, pfs, sizeof(pfs))) return PANEL_SIN_BUS;

    // El PLL (0x30) NO se manda. El X4 Pro lo programa; en el X4 Classic el
    // gancho del firmware de fábrica no hace nada. Mandarlo sería programar
    // una frecuencia de cuadro que nadie ha medido en esta variante.

    const uint8_t gs[] = {GATE_SCAN};
    if (!orden_con(CMD_GATE_SCAN, gs, sizeof(gs))) return PANEL_SIN_BUS;

    const uint8_t cdi[] = {CDI_COMPLETO};
    orden_con(CMD_CDI, cdi, sizeof(cdi));

    // El sitio para el plano traspuesto. PSRAM primero: son 60 KB y en la
    // interna no sobran. Si no hay, se trabaja sin él (ver volcar_imagen).
    if (!g_plano) {
        g_plano = heap_caps_malloc(PANEL_PLANO_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
        if (!g_plano)
            g_plano = heap_caps_malloc(PANEL_PLANO_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
        if (!g_plano)
            ESP_LOGW(ETQ, "sin sitio para el plano traspuesto (%u B): se traspondrá dos veces "
                          "por refresco",
                     (unsigned)PANEL_PLANO_BYTES);
    }

    g_listo = true;
    ESP_LOGI(ETQ, "UC8279 abierto: lienzo %dx%d -> panel %dx%d visibles "
                  "(%d puertas direccionadas, visibles desde %d), %d bytes",
             N0_PANEL_ANCHO, N0_PANEL_ALTO, PANEL_FUENTES, PANEL_PUERTAS_VIS,
             PANEL_PUERTAS_DIR, PANEL_PUERTA_PRIMERA, PANEL_BYTES);
    return PANEL_OK;
#endif
}

#if PANEL_MAPEADO
// Vuelca el lienzo al plano que esté seleccionado, TRASPUESTO.
//
// El lienzo es 480 de ancho por 800 de alto porque es como se mira el
// aparato. El panel quiere 600 filas de 100 bytes: las 120 primeras en blanco
// —así desplaza el firmware de fábrica las puertas visibles, en vez de tocar
// GSST—, luego las 480 visibles, y el resto en blanco.
//
// Para cada puerta se recorre una COLUMNA del lienzo, no una fila. Ahí está la
// transposición, y es el único sitio del proyecto que sabe que el cristal está
// montado girado: el núcleo, el simulador y el navegador siguen en 480x800.
// invertir: manda el COMPLEMENTO de la imagen en las filas visibles. Es para
// el barrido de limpieza (ver panel_pintar_limpiando). Las puertas que no se
// ven se quedan en blanco en los dos casos: invertirlas sería intentar llevar
// a negro un trozo de cristal que nadie mira.
// MANDAR EN TANDAS, no fila a fila. Esto sale de una medida, no de una
// intuición: el refresco rápido decía «114 ms» por plano cuando 60 000 bytes a
// 10 MHz son 48 ms. Los 66 ms de diferencia eran coste POR TRANSACCIÓN, 600 de
// ellas, una por línea del panel. Agrupando de 20 en 20 quedan 30.
//
// No se puede mandar el plano entero de una: son 60 000 bytes y el bus está
// abierto con max_transfer_sz de 48 KB, el tamaño del lienzo.
#define LOTE_FILAS 20

static uint8_t g_lote[LOTE_FILAS * PANEL_FILA_BYTES];
static size_t g_lote_n;

// Cuánto de un volcado se fue en el bus. Lo cuenta lote_vaciar y lo lee el
// desglose del refresco rápido, que es la medida que faltaba: un «plano» son
// dos cosas muy distintas —traspasar el lienzo y mandarlo— y mientras se
// midieran juntas elegir qué arreglar era adivinar.
static int64_t g_us_spi;

static bool lote_vaciar(void) {
    if (g_lote_n == 0) return true;
    size_t n = g_lote_n;
    g_lote_n = 0;  // antes de mandar: si falla, no se reintenta a medias
    int64_t t = esp_timer_get_time();
    bool ok = enviar(false, g_lote, n);
    g_us_spi += esp_timer_get_time() - t;
    return ok;
}

static bool lote_fila(void *ctx, const uint8_t *fila) {
    (void)ctx;
    memcpy(g_lote + g_lote_n, fila, PANEL_FILA_BYTES);
    g_lote_n += PANEL_FILA_BYTES;
    if (g_lote_n == sizeof(g_lote)) return lote_vaciar();
    return true;
}

// La transposición vive en panel_transponer.c, que no sabe nada del bus y por
// eso se puede probar en el ordenador: pruebas/test_transponer.c la compara
// con la versión obvia en las cuatro orientaciones.
static bool volcar_plano(const uint8_t *bits, bool invertir) {
    g_lote_n = 0;  // por si una llamada anterior se quedó a medias
    g_plano_vale = false;  // lo que va a ir al bus no es la imagen tal cual
    if (!panel_transponer(bits, invertir, lote_fila, NULL)) return false;
    return lote_vaciar();
}

// Igual que volcar_plano(bits, false) pero dejando copia de lo traspuesto.
static bool guardar_fila(void *ctx, const uint8_t *fila) {
    if (g_plano_n + PANEL_FILA_BYTES <= PANEL_PLANO_BYTES) {
        memcpy(g_plano + g_plano_n, fila, PANEL_FILA_BYTES);
        g_plano_n += PANEL_FILA_BYTES;
    }
    return lote_fila(ctx, fila);
}

static bool volcar_imagen(const uint8_t *bits) {
    if (!g_plano) return volcar_plano(bits, false);
    g_lote_n = 0;
    g_plano_n = 0;
    g_plano_vale = false;
    if (!panel_transponer(bits, false, guardar_fila, NULL)) return false;
    if (!lote_vaciar()) return false;
    g_plano_vale = (g_plano_n == PANEL_PLANO_BYTES);
    return true;
}

// Mandar otra vez lo último que traspuso volcar_imagen, sin volver a traspasar.
static bool volcar_guardado(void) {
    if (!g_plano_vale) return false;
    g_lote_n = 0;
    for (size_t o = 0; o < PANEL_PLANO_BYTES; o += PANEL_FILA_BYTES)
        if (!lote_fila(NULL, g_plano + o)) return false;
    return lote_vaciar();
}
#endif

// Dejar el plano VIEJO igual a lo que se acaba de mostrar.
//
// ESTO NO ES OPCIONAL Y NO SE VE HASTA EL SEGUNDO REFRESCO. Este cristal no
// promociona solo el plano nuevo a viejo cuando acaba el barrido: hay que
// reescribirlo. El driver de fábrica hace exactamente esto al terminar, en los
// dos caminos, y por eso las dos subidas de plano por SPI son el suelo fijo
// del coste; lo que ahorra el refresco rápido es la FORMA DE ONDA, no el SPI.
//
// Si falta: después de un completo el plano viejo se queda en blanco entero,
// así que el siguiente rápido ve «blanco → blanco» en los píxeles que eran
// negros, no los mueve, y deja negro rancio pegado al cristal. Y a partir de
// ahí cada rápido compara contra algo que no es lo que hay.
#if PANEL_MAPEADO
static bool plano_viejo_al_dia(const uint8_t *bits) {
    if (!orden(CMD_DTM1)) return false;
    // Lo que va aquí es, byte a byte, lo que acaba de ir al plano nuevo. Si
    // está guardado se reenvía y no se traspone nada.
    if (volcar_guardado()) return true;
    return volcar_imagen(bits);
}
#endif

static panel_err_t pintar_completo(const uint8_t *bits, bool fregando) {
    if (!g_listo) return PANEL_MAPEADO ? PANEL_SIN_BUS : PANEL_SIN_MAPA;
    if (!bits) return PANEL_SIN_BUS;
#if PANEL_MAPEADO
    // EL ORDEN ES EL DEL FIRMWARE DE FÁBRICA, no uno razonable.
    //
    // El intento anterior hacía PON, luego PSR, luego los datos, luego DRF.
    // Pintaba, pero cada refresco salía invertido respecto al anterior. La
    // causa: solo se mandaba el plano NUEVO. Este panel trabaja en modo KW con
    // dos planos, viejo y nuevo, y la forma de onda decide el color de cada
    // píxel a partir de la PAREJA. Sin escribir el viejo, lo que haya quedado
    // ahí decide la mitad del resultado, y de ahí la inversión alterna.
    //
    // LA SEMILLA DEL PLANO VIEJO, que son dos y no la misma:
    //
    //   fregando=false — blanco entero sobre las 600 puertas. Es la forma de
    //     onda «absoluta desde blanco», el destello limpio conocido. Para el
    //     PRIMER pintado, cuando no se sabe qué hay en el cristal.
    //
    //   fregando=true — el COMPLEMENTO de la imagen. Así cada píxel pasa por
    //     una transición, el fondo blanco incluido. Para la limpieza
    //     periódica, y esto está medido por otros y documentado como el
    //     detalle que aguanta: con semilla blanca, un barrido completo solo
    //     redibuja los píxeles que van a NEGRO y deja el fondo aparcado con su
    //     carga vieja, o sea con el fantasma puesto. Era justo lo que se
    //     pretendía limpiar.
    //
    // Y faltaban dos órdenes enteras, CCSET y TSSET. El orden completo, sacado
    // de la ingeniería inversa del firmware original, es: planos, CDI, CCSET,
    // TSSET, PON, PSR, DRF. Los datos van ANTES de encender.

    // 1. Plano NUEVO: la imagen, traspuesta.
    if (!orden(CMD_DTM2)) return PANEL_SIN_BUS;
    if (!volcar_imagen(bits)) return PANEL_SIN_BUS;

    // 2. Plano VIEJO: la semilla.
    if (!orden(CMD_DTM1)) return PANEL_SIN_BUS;
    if (fregando) {
        if (!volcar_plano(bits, true)) return PANEL_SIN_BUS;
    } else {
        uint8_t blanca[PANEL_FILA_BYTES];
        memset(blanca, 0xFF, sizeof(blanca));
        g_lote_n = 0;
        for (int g = 0; g < PANEL_PUERTAS_DIR; g++)
            if (!lote_fila(NULL, blanca)) return PANEL_SIN_BUS;
        if (!lote_vaciar()) return PANEL_SIN_BUS;
    }

    // 3. Los tres ajustes del refresco. El firmware de fábrica los escribe en
    //    CADA refresco, no una vez al abrir.
    const uint8_t cdi[] = {CDI_COMPLETO};
    if (!orden_con(CMD_CDI, cdi, sizeof(cdi))) return PANEL_SIN_BUS;
    const uint8_t cc[] = {CCSET_VAL};
    if (!orden_con(CMD_CCSET, cc, sizeof(cc))) return PANEL_SIN_BUS;
    const uint8_t ts[] = {TSSET_COMPLETO};
    if (!orden_con(CMD_TSSET, ts, sizeof(ts))) return PANEL_SIN_BUS;

    // 4. Encender. No se manda PWR: con la LUT desde OTP el panel trae sus
    //    propios voltajes y mandarle otros es pedirle que use unos que nadie
    //    ha medido en esta unidad.
    if (!orden(CMD_PON)) return PANEL_SIN_BUS;
    if (!ocupado_esperar()) return PANEL_COLGADO;

    // 5. PSR DESPUÉS de PON: PON recarga los ajustes desde la MTP del panel,
    //    así que solo quedan en pie los PSR escritos después de encender.
    const uint8_t psr_ref[] = {PSR0, PSR1};
    if (!orden_con(CMD_PSR, psr_ref, sizeof(psr_ref))) return PANEL_SIN_BUS;

    // 6. Y a refrescar.
    int64_t t0 = esp_timer_get_time();
    if (!orden(CMD_DRF)) return PANEL_SIN_BUS;
    // Primero que confirme que ha empezado, y solo entonces esperar a que
    // acabe. Si no llegara a empezar en 500 ms se sigue igualmente a esperar
    // el final: más vale agotar la espera larga y decirlo que cortar pronto.
    if (!ocupado_empezar(500))
        ESP_LOGW(ETQ, "el panel no cogió la línea de ocupado tras refrescar");
    if (!ocupado_esperar()) return PANEL_COLGADO;
    // Cuánto duró. Un barrido completo de este panel son del orden de
    // segundos; si esto saliera en decenas de milisegundos, el refresco se
    // estaría cortando y lo que quede en el cristal no es la imagen.
    ESP_LOGI(ETQ, "refresco completo%s en %d ms", fregando ? " (fregando)" : "",
             (int)((esp_timer_get_time() - t0) / 1000));

    // El plano viejo pasa de «blanco entero» a ser la imagen que hay puesta,
    // que es contra lo que tiene que comparar el próximo refresco rápido.
    if (!plano_viejo_al_dia(bits)) return PANEL_SIN_BUS;

    if (!orden(CMD_POF)) return PANEL_SIN_BUS;
    ocupado_esperar();
    return PANEL_OK;
#else
    (void)fregando;
    return PANEL_SIN_MAPA;
#endif
}

// --- Calibrar ----------------------------------------------------------------
//
// Lo que el firmware de fábrica llama calibrar la pantalla. No es un ajuste de
// nada: es llevar CADA píxel a negro y a blanco varias veces seguidas para
// descargar la tinta que se ha quedado medio girada. Es el único remedio para
// el «resquicio de pantallas anteriores», que no es quemado como en un móvil
// —no hay nada roto— sino carga residual que una forma de onda normal no mueve
// porque solo toca los píxeles que cambian.
//
// Tarda varios segundos y parpadea en blanco y negro. Es lo esperado: si no
// parpadeara no estaría limpiando.

#if PANEL_MAPEADO
static bool plano_constante(uint8_t orden_plano, uint8_t valor) {
    if (!orden(orden_plano)) return false;
    g_plano_vale = false;  // lo guardado ya no es lo que tiene el controlador
    uint8_t f[PANEL_FILA_BYTES];
    memset(f, valor, sizeof(f));
    g_lote_n = 0;
    for (int g = 0; g < PANEL_PUERTAS_DIR; g++)
        if (!lote_fila(NULL, f)) return false;
    return lote_vaciar();
}

// Un barrido con los dos planos a un valor fijo. nuevo/viejo en el convenio del
// panel: 0xFF es blanco, 0x00 es tinta.
static bool barrido_plano(uint8_t nuevo, uint8_t viejo) {
    if (!plano_constante(CMD_DTM2, nuevo)) return false;
    if (!plano_constante(CMD_DTM1, viejo)) return false;

    const uint8_t cdi[] = {CDI_COMPLETO};
    if (!orden_con(CMD_CDI, cdi, sizeof(cdi))) return false;
    const uint8_t cc[] = {CCSET_VAL};
    if (!orden_con(CMD_CCSET, cc, sizeof(cc))) return false;
    const uint8_t ts[] = {TSSET_COMPLETO};
    if (!orden_con(CMD_TSSET, ts, sizeof(ts))) return false;

    if (!orden(CMD_PON)) return false;
    if (!ocupado_esperar()) return false;
    const uint8_t psr[] = {PSR0, PSR1};
    if (!orden_con(CMD_PSR, psr, sizeof(psr))) return false;

    if (!orden(CMD_DRF)) return false;
    if (!ocupado_empezar(500))
        ESP_LOGW(ETQ, "el panel no cogió la línea de ocupado al calibrar");
    if (!ocupado_esperar()) return false;
    if (!orden(CMD_POF)) return false;
    ocupado_esperar();
    return true;
}
#endif

panel_err_t panel_calibrar(int pasadas) {
    if (!g_listo) return PANEL_MAPEADO ? PANEL_SIN_BUS : PANEL_SIN_MAPA;
    if (pasadas < 1) pasadas = 1;
    if (pasadas > 8) pasadas = 8;  // más no limpia más y gasta batería de balde
#if PANEL_MAPEADO
    int64_t t0 = esp_timer_get_time();
    ESP_LOGI(ETQ, "calibrando la pantalla: %d pasadas", pasadas);
    for (int i = 0; i < pasadas; i++) {
        // Negro entero desde blanco, y blanco entero desde negro. El orden
        // importa poco; lo que importa es ACABAR EN BLANCO, porque lo que se
        // pinte después compara contra el plano viejo que deje esto.
        if (!barrido_plano(0x00, 0xFF)) return PANEL_COLGADO;
        if (!barrido_plano(0xFF, 0x00)) return PANEL_COLGADO;
    }
    ESP_LOGI(ETQ, "calibrada en %d ms", (int)((esp_timer_get_time() - t0) / 1000));
    return PANEL_OK;
#else
    return PANEL_SIN_MAPA;
#endif
}

panel_err_t panel_pintar(const uint8_t *bits) { return pintar_completo(bits, false); }
panel_err_t panel_pintar_limpiando(const uint8_t *bits) { return pintar_completo(bits, true); }

// EL REFRESCO RÁPIDO, con la ventana como parámetro.
//
// La ventana va en coordenadas DEL LIENZO —lo que se ve mirando el aparato— y
// aquí se traduce a las del panel, que es donde está el lío: el cristal está
// montado girado y en espejo, así que una COLUMNA del lienzo es una PUERTA del
// panel, y una fila del lienzo es una fuente.
//
// Eso tiene una consecuencia que no es de software: el barrido recorre
// PUERTAS, o sea que lo que abarata el refresco es estrechar la ventana en X,
// no en Y. Una franja horizontal fina no ahorra nada; una vertical sí. Está
// medido en «mediciones» más abajo y por eso la función deja pasar cualquier
// rectángulo: para poder medirlo en vez de creérselo.
static panel_err_t rapido_en(const uint8_t *bits, int16_t rx, int16_t ry,
                             int16_t rw, int16_t rh, int *ms_onda_out) {
    if (!g_listo) return PANEL_MAPEADO ? PANEL_SIN_BUS : PANEL_SIN_MAPA;
    if (!bits) return PANEL_SIN_BUS;
#if PANEL_MAPEADO
    // Recortar a lo que existe. Una ventana que se sale no es un error del
    // que haya que volver: es una ventana más pequeña.
    if (rx < 0) { rw = (int16_t)(rw + rx); rx = 0; }
    if (ry < 0) { rh = (int16_t)(rh + ry); ry = 0; }
    if (rx > N0_PANEL_ANCHO - 1) rx = N0_PANEL_ANCHO - 1;
    if (ry > N0_PANEL_ALTO - 1) ry = N0_PANEL_ALTO - 1;
    if (rw < 1) rw = 1;
    if (rh < 1) rh = 1;
    if (rx + rw > N0_PANEL_ANCHO) rw = (int16_t)(N0_PANEL_ANCHO - rx);
    if (ry + rh > N0_PANEL_ALTO) rh = (int16_t)(N0_PANEL_ALTO - ry);
    // EL REFRESCO RÁPIDO. Es lo que hace que el firmware de fábrica se sienta
    // fluido y el nuestro no: ellos solo usan el barrido completo para
    // limpiar, y para navegar usan este.
    //
    // No manda el plano viejo AQUÍ, porque ya lo dejó al día el refresco
    // anterior al terminar (ver plano_viejo_al_dia). El controlador necesita
    // ese plano para saber qué píxeles cambian, así que el primer pintado
    // TIENE que ser completo y esta función no sirve para el primero.
    int64_t t_spi = esp_timer_get_time();
    g_us_spi = 0;
    if (!orden(CMD_DTM2)) return PANEL_SIN_BUS;
    if (!volcar_imagen(bits)) return PANEL_SIN_BUS;
    int64_t ms_plano_nuevo = (esp_timer_get_time() - t_spi) / 1000;
    int64_t ms_bus_nuevo = g_us_spi / 1000;

    const uint8_t cdi[] = {CDI_RAPIDO};
    if (!orden_con(CMD_CDI, cdi, sizeof(cdi))) return PANEL_SIN_BUS;
    const uint8_t cc[] = {CCSET_VAL};
    if (!orden_con(CMD_CCSET, cc, sizeof(cc))) return PANEL_SIN_BUS;
    const uint8_t ts[] = {TSSET_RAPIDO};
    if (!orden_con(CMD_TSSET, ts, sizeof(ts))) return PANEL_SIN_BUS;
    const uint8_t pfs[] = {PFS_VAL};
    if (!orden_con(CMD_PFS, pfs, sizeof(pfs))) return PANEL_SIN_BUS;
    const uint8_t gs[] = {GATE_SCAN};
    if (!orden_con(CMD_GATE_SCAN, gs, sizeof(gs))) return PANEL_SIN_BUS;

    int64_t t_pon = esp_timer_get_time();
    if (!orden(CMD_PON)) return PANEL_SIN_BUS;
    if (!ocupado_esperar()) return PANEL_COLGADO;
    int64_t ms_pon = (esp_timer_get_time() - t_pon) / 1000;

    // LA VENTANA ES OBLIGATORIA. El firmware de fábrica NUNCA manda PTIN sin
    // un PTL detrás, y hay una razón medida: sin ventana el barrido rápido
    // corre entero y no revela nada. Pantalla en blanco, sin error, sin pista.
    //
    // Las coordenadas van en el espacio del PANEL, no en el del lienzo: el eje
    // de fuentes entero, y el de puertas desplazado por las 120 que no se ven.
    // Fuentes = filas del lienzo, directo. Puertas = columnas del lienzo PERO
    // EN ESPEJO (PANEL_ESPEJO_PUERTA), así que la columna 0 del lienzo es la
    // última puerta visible y no la primera. Equivocarse aquí no da error: da
    // una franja refrescada en el lado contrario de la pantalla.
    const uint16_t x0 = (uint16_t)ry;
    const uint16_t x1 = (uint16_t)(ry + rh - 1);
    const uint16_t y0 = (uint16_t)(PANEL_PUERTA_PRIMERA + PANEL_PUERTAS_VIS - rx - rw);
    const uint16_t y1 = (uint16_t)(PANEL_PUERTA_PRIMERA + PANEL_PUERTAS_VIS - 1 - rx);
    const uint8_t ptl[] = {
        (uint8_t)(x0 >> 8), (uint8_t)(x0 & 0xF8),  // inicio alineado a byte
        (uint8_t)(x1 >> 8), (uint8_t)(x1 | 0x07),  // fin, hasta el fin del byte
        (uint8_t)(y0 >> 8), (uint8_t)(y0 & 0xFF),
        (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF),
        0x01,
    };
    if (!orden(CMD_PTIN)) return PANEL_SIN_BUS;
    if (!orden_con(CMD_PTL, ptl, sizeof(ptl))) return PANEL_SIN_BUS;

    // PSR después de PON, igual que en el completo: PON recarga desde la MTP.
    const uint8_t psr_ref[] = {PSR0, PSR1};
    if (!orden_con(CMD_PSR, psr_ref, sizeof(psr_ref))) return PANEL_SIN_BUS;

    int64_t t0 = esp_timer_get_time();
    if (!orden(CMD_DRF)) return PANEL_SIN_BUS;
    if (!ocupado_empezar(500))
        ESP_LOGW(ETQ, "el panel no cogió la línea de ocupado tras el refresco rápido");
    if (!ocupado_esperar()) return PANEL_COLGADO;
    int64_t ms_onda = (esp_timer_get_time() - t0) / 1000;

    orden(CMD_PTOUT);

    // Igual que en el completo, y por la misma razón: el próximo rápido
    // compara contra esto.
    int64_t t_viejo = esp_timer_get_time();
    g_us_spi = 0;
    if (!plano_viejo_al_dia(bits)) return PANEL_SIN_BUS;
    int64_t ms_plano_viejo = (esp_timer_get_time() - t_viejo) / 1000;
    int64_t ms_bus_viejo = g_us_spi / 1000;

    // EL DESGLOSE, y está aquí para contestar una pregunta concreta: si lo que
    // queda por arreglar es la FORMA DE ONDA o el SPI. Son dos arreglos
    // distintos y opuestos, y ahora mismo elegir sería adivinar.
    //
    //   onda alta, planos bajos  -> atacar la forma de onda (ventana parcial,
    //       y en este panel eso solo sirve para franjas VERTICALES estrechas,
    //       porque un gate es una columna del lienzo, no una fila)
    //   planos altos, onda baja  -> atacar el SPI: subir el reloj de los
    //       10 MHz de fábrica, o mandar solo lo que cambia
    //
    // Y DENTRO DE CADA PLANO, otro desglose que faltaba y sin el cual lo de
    // arriba no se puede usar: un plano son 60 000 bytes que hay que CALCULAR
    // —traspasar el lienzo, que es CPU y memoria externa— y luego MANDAR. Si
    // el plano tarda 200 ms y el bus solo 50, subir el reloj del SPI no
    // arreglaría casi nada. Por eso ahora se dice cuánto de cada plano se fue
    // en el bus: el resto es transposición.
    //
    // A 10 MHz, 60 000 bytes son 48 ms de bus. Ese es el suelo.
    if (ms_onda_out) *ms_onda_out = (int)ms_onda;
    if (rw == N0_PANEL_ANCHO && rh == N0_PANEL_ALTO)
        ESP_LOGI(ETQ, "refresco rápido: %d ms onda + %d+%d ms planos (%d+%d en el bus) = %d ms",
                 (int)ms_onda, (int)ms_plano_nuevo, (int)ms_plano_viejo, (int)ms_bus_nuevo,
                 (int)ms_bus_viejo, (int)(ms_onda + ms_plano_nuevo + ms_plano_viejo));
    else
        ESP_LOGI(ETQ,
                 "refresco parcial %dx%d en (%d,%d): %d ms onda + %d+%d ms planos "
                 "(%d+%d en el bus) = %d ms",
                 rw, rh, rx, ry, (int)ms_onda, (int)ms_plano_nuevo, (int)ms_plano_viejo,
                 (int)ms_bus_nuevo, (int)ms_bus_viejo,
                 (int)(ms_onda + ms_plano_nuevo + ms_plano_viejo));

    int64_t t_pof = esp_timer_get_time();
    if (!orden(CMD_POF)) return PANEL_SIN_BUS;
    ocupado_esperar();
    ESP_LOGI(ETQ, "  y además: encender %d ms, apagar %d ms", (int)ms_pon,
             (int)((esp_timer_get_time() - t_pof) / 1000));
    return PANEL_OK;
#else
    (void)rx; (void)ry; (void)rw; (void)rh; (void)ms_onda_out;
    return PANEL_SIN_MAPA;
#endif
}

panel_err_t panel_sembrar(const uint8_t *bits) {
    if (!g_listo) return PANEL_MAPEADO ? PANEL_SIN_BUS : PANEL_SIN_MAPA;
#if PANEL_MAPEADO
    if (!orden(CMD_DTM1)) return PANEL_SIN_BUS;
    return volcar_imagen(bits) ? PANEL_OK : PANEL_SIN_BUS;
#else
    (void)bits;
    return PANEL_SIN_MAPA;
#endif
}

panel_err_t panel_pintar_rapido(const uint8_t *bits) {
    return rapido_en(bits, 0, 0, N0_PANEL_ANCHO, N0_PANEL_ALTO, NULL);
}

panel_err_t panel_pintar_parcial(const uint8_t *bits, int16_t x, int16_t y,
                                 int16_t w, int16_t h, int *ms_onda) {
    return rapido_en(bits, x, y, w, h, ms_onda);
}

void panel_dormir(void) {
    if (!g_listo) return;
#if PANEL_MAPEADO
    const uint8_t a5[] = {0xA5};  // la hoja exige este byte tras DSLP
    orden_con(CMD_DSLP, a5, sizeof(a5));
    g_listo = false;
    ESP_LOGI(ETQ, "panel dormido; la tinta retiene lo último que se pintó");
#endif
}

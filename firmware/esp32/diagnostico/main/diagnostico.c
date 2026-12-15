// ROM de diagnóstico: el PRIMER firmware propio que corre en el aparato.
//
// No es nitr0S. El brief (§15, paso 14) lo dice en una línea: «el primer
// firmware propio es una ROM de diagnóstico, no nitr0S», y la razón es que
// nitr0S no se puede escribir sin saber a qué pata va cada cosa, y eso no está
// escrito en ningún sitio. El volcado de fábrica no lo dice: los números de
// pata se compilan como enteros, no como cadenas.
//
// Lo que descubre, por orden de lo que bloquea:
//
//   1. El mapa de GPIO EN VIVO. Imprime qué patas cambian de nivel mientras se
//      pulsa cada botón por separado. De ahí sale el mapa real de botones y,
//      de paso, qué líneas tienen capacidad RTC (<= GPIO21), que es lo que
//      decide qué puede despertar al aparato.
//   1b. QUIÉN SUJETA CADA PATA: una resistencia o un transistor. Es lo que
//      decide si se puede poner como salida sin provocar un driver contra
//      driver, y sin eso no se puede salir a buscar el panel.
//   2. Los canales ADC. Sabemos por el fichero de ajustes de fábrica que los
//      botones van por ESCALERA DE RESISTENCIAS —adcBACK 3580, adcOK 2728,
//      adcUP 1514, adcDOWN 0— así que probablemente NO haya un GPIO por botón
//      y lo que hay que encontrar es el canal.
//   3. Qué hay en el bus I2C. El brief espera un BM8563 en 0x51, un CW2017
//      hacia 0x62 y un QMI8658 en 0x6A o 0x6B, pero ninguno de los tres
//      aparece en las cadenas del firmware de fábrica, así que son hipótesis.
//   4. Los tamaños de verdad: chip, flash y PSRAM.
//
// Todo por la CONSOLA SERIE. El brief decía «puede que no haya consola» y por
// eso pedía escribir los hallazgos en la tarjeta; resulta que el aparato habla
// USB-Serial/JTAG por los pines pogo, así que hay consola y este programa
// puede ser diez veces más simple. Escribir en la SD exige antes saber a qué
// patas va la SD, que es justo una de las cosas que venimos a averiguar.

#include <stdio.h>
#include <string.h>
#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_log.h"

// --- Qué patas NO se tocan ---------------------------------------------------
//
// Esta lista es la diferencia entre un diagnóstico y un reinicio en bucle.
//
//   26..32  SPI de la flash. Tocarlas cuelga el chip al instante, porque el
//           código se está ejecutando DESDE ahí.
//   33..37  las usa la PSRAM, y este aparato lleva 8 MB (eFuse PSRAM_CAP=8M).
//           Además el eFuse PIN_POWER_SELECTION las deja en VDD_SPI.
//   19,20   D- y D+ del USB. Son por donde está saliendo esta consola.
static bool pata_prohibida(int g) {
    if (g >= 26 && g <= 37) return true;
    if (g == 19 || g == 20) return true;
    // GPIO22..25 NO EXISTEN en el ESP32-S3. Configurarlas imprime
    // «GPIO_PIN mask error» —cuatro veces, que son justo estas cuatro— y
    // ensucia la salida de algo que viene a leerse con cuidado.
    if (g >= 22 && g <= 25) return true;
    return false;
}

#define N_GPIO 46  // el ESP32-S3 llega a GPIO45, más GPIO46 de solo entrada

static int nivel_de[N_GPIO];

static void leer_todas(int *dst) {
    for (int g = 0; g < N_GPIO; g++) {
        dst[g] = pata_prohibida(g) ? -1 : gpio_get_level(g);
    }
}

// --- El mapa de reposo: qué nivel tiene cada pata sin tocar nada -------------
//
// Esto faltaba, y es lo que más estrecha la búsqueda. Una línea de I2C con su
// resistencia externa se queda ALTA y viene en pareja; una pata a masa se
// queda BAJA; y una que flota da niveles distintos en lecturas seguidas.
//
// Se mide tres veces para separar lo estable de lo que flota, porque una sola
// lectura de una pata al aire da un valor cualquiera y parece un dato.
static void mapa_en_reposo(void) {
    printf("\n=== NIVEL EN REPOSO DE CADA PATA (sin tocar nada) ===\n");
    printf("alta = 1 estable (¿resistencia externa? candidata a I2C)\n");
    printf("baja = 0 estable (¿a masa, o algo tirando de ella?)\n");
    printf("flota = cambia entre lecturas: no hay nada conectado\n\n");

    char altas[128] = {0}, bajas[128] = {0}, flotan[128] = {0};
    int na = 0, nb = 0, nf = 0;
    for (int g = 0; g < N_GPIO; g++) {
        if (pata_prohibida(g)) continue;
        int a = gpio_get_level(g);
        vTaskDelay(pdMS_TO_TICKS(2));
        int b = gpio_get_level(g);
        vTaskDelay(pdMS_TO_TICKS(2));
        int c = gpio_get_level(g);
        char *dst; int *n;
        if (a != b || b != c)      { dst = flotan; n = &nf; }
        else if (a)                { dst = altas;  n = &na; }
        else                       { dst = bajas;  n = &nb; }
        int usado = 0;
        while (dst[usado]) usado++;
        snprintf(dst + usado, 128 - usado, "%s%d", *n ? "," : "", g);
        (*n)++;
    }
    printf("  altas (%d): %s\n", na, altas);
    printf("  bajas (%d): %s\n", nb, bajas);
    printf("  flotan (%d): %s\n", nf, flotan);
    printf("\n  Las ALTAS son las interesantes: ahí hay algo conectado con su\n");
    printf("  resistencia. El I2C son dos de ellas.\n");
}

// --- ¿Se puede tocar esta pata? ---------------------------------------------
//
// Esta es la prueba que faltaba para poder seguir, y la razón de que exista
// merece decirse entera.
//
// El mapa de reposo dejó ocho patas candidatas: altas, con algo colgando. Pero
// «alta» tapa dos cosas MUY distintas:
//
//   a) Una resistencia de subida de 10 k a 3,3 V. Ponerla como salida y
//      llevarla a cero cuesta 0,33 mA y no le pasa nada a nadie.
//   b) Otro chip EMPUJÁNDOLA a 3,3 V con su transistor. Ponerla como salida y
//      llevarla a cero es un cortocircuito entre dos drivers: decenas de
//      miliamperios por dos pastillas que no están para eso, y es la forma
//      realista de romper esta unidad, que es la única que hay.
//
// Y hace falta distinguirlas porque lo siguiente que bloquea el proyecto es el
// panel, y encontrar el panel exige ESCRIBIR en patas: pulsar su reset y
// hablarle por SPI. Hacerlo a ciegas sobre ocho candidatas es tirar una moneda
// ocho veces con el aparato de por medio.
//
// La prueba las separa y NO ESCRIBE NADA. Se enciende la resistencia interna
// del ESP32 —45 k, que a 3,3 V son 73 microamperios— y se mira quién gana:
//
//   · Con la de BAJADA puesta, si la pata cae a cero, lo que la sujetaba era
//     una resistencia. Es de la clase (a): se puede usar.
//   · Si con la de bajada puesta SIGUE ALTA, hay un transistor empujando.
//     Clase (b): no se toca.
//
// 73 microamperios no estropean nada ni en el peor caso, así que esta prueba
// es gratis en riesgo y decide lo caro.
static void prueba_de_tirones(void) {
    printf("\n=== ¿QUIÉN SUJETA CADA PATA? (resistencia o transistor) ===\n");
    printf("Se enciende la resistencia interna del ESP32 (45 k = 73 uA) y se\n");
    printf("mira quién gana. No se escribe en ninguna pata.\n\n");
    printf("  (GPIO1..10 se saltan: son el ADC1, y una resistencia interna\n");
    printf("   cambiaria la tension que mide el mapa de botones de despues.)\n\n");
    printf("  LIBRE    la interna manda: no hay nada, o solo una resistencia.\n");
    printf("  SUJETA   algo gana a 45 k: resistencia fuerte o alguien empujando.\n");
    printf("  NO TOCAR sigue alta con la de bajada puesta, o baja con la de\n");
    printf("           subida: eso es un transistor, y ponerla como salida\n");
    printf("           sería driver contra driver.\n\n");

    for (int g = 0; g < N_GPIO; g++) {
        if (pata_prohibida(g)) continue;
        // GPIO1..GPIO10 son el ADC1, y GPIO5 es el de los botones. Una
        // resistencia interna puesta en una pata analógica CAMBIA la tensión
        // que se mide, y el mapa de botones viene justo después: la prueba se
        // habría estropeado a sí misma el resultado siguiente. Además no hace
        // falta, porque las ocho candidatas a panel —11, 12, 13, 17, 18, 21,
        // 38, 39— no están entre ellas.
        if (g >= 1 && g <= 10) continue;

        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << g,
            .mode = GPIO_MODE_INPUT,
            .intr_type = GPIO_INTR_DISABLE,
        };

        cfg.pull_up_en = GPIO_PULLUP_ENABLE;
        cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        if (gpio_config(&cfg) != ESP_OK) continue;
        vTaskDelay(pdMS_TO_TICKS(5));
        int con_subida = gpio_get_level(g);

        cfg.pull_up_en = GPIO_PULLUP_DISABLE;
        cfg.pull_down_en = GPIO_PULLDOWN_ENABLE;
        if (gpio_config(&cfg) != ESP_OK) continue;
        vTaskDelay(pdMS_TO_TICKS(5));
        int con_bajada = gpio_get_level(g);

        // Y se deja como estaba: sin resistencias, entrada a secas. Una
        // resistencia interna olvidada falsearía el mapa de reposo de la
        // vuelta siguiente, y el mapa de reposo es la base de todo esto.
        cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        gpio_config(&cfg);

        const char *veredicto, *porque;
        if (con_subida == 1 && con_bajada == 0) {
            veredicto = "LIBRE   ";
            porque = "la interna manda en los dos sentidos";
        } else if (con_subida == 1 && con_bajada == 1) {
            veredicto = "NO TOCAR";
            porque = "sigue ALTA contra la de bajada: la empujan a 3,3 V";
        } else if (con_subida == 0 && con_bajada == 0) {
            veredicto = "NO TOCAR";
            porque = "sigue BAJA contra la de subida: la empujan a masa";
        } else {
            // Alta con la de bajada y baja con la de subida a la vez no tiene
            // explicación sencilla; casi siempre es que cambió mientras se
            // medía. Se dice tal cual en vez de inventarle una clase.
            veredicto = "RARO    ";
            porque = "cambió entre las dos medidas; repítelo";
        }
        printf("  GPIO%-2d  %s  subida=%d bajada=%d   %s\n",
               g, veredicto, con_subida, con_bajada, porque);
    }

    printf("\n  Lo que hay que mirar son las OCHO candidatas: 11, 12, 13, 17,\n");
    printf("  18, 21, 38, 39. Las que salgan LIBRE se pueden usar como salida\n");
    printf("  para buscar el panel. Las que salgan NO TOCAR quedan descartadas\n");
    printf("  como salida, y de paso dicen algo: una pata que alguien empuja\n");
    printf("  es una SALIDA de otro chip, o sea una entrada para nosotros.\n");
}

// --- 1 y 2: los botones ------------------------------------------------------

static void mapa_de_botones(adc_oneshot_unit_handle_t adc) {
    printf("\n=== BOTONES: pulsa UNO y suéltalo. 30 segundos. ===\n");
    printf("Se imprime cualquier pata o canal que cambie.\n\n");

    leer_todas(nivel_de);

    // Línea base de los canales ADC. En el S3, ADC1 son GPIO1..GPIO10.
    // El reposo se mide PROMEDIANDO, y después de dejar asentar.
    //
    // La primera versión tomaba una sola muestra nada más arrancar: salió 3759
    // en el canal de los botones y luego el valor derivó solo hasta 3460, así
    // que TODO parecía una pulsación y la consola escupió trescientas líneas
    // de una deriva. Un reposo mal medido convierte el instrumento en ruido.
    vTaskDelay(pdMS_TO_TICKS(300));
    int base_adc[11], ultimo_adc[11];
    for (int c = 0; c <= 9; c++) {
        long suma = 0;
        int n = 0;
        for (int i = 0; i < 32; i++) {
            int v = -1;
            if (adc_oneshot_read(adc, c, &v) == ESP_OK) { suma += v; n++; }
            vTaskDelay(pdMS_TO_TICKS(5));
        }
        base_adc[c] = n ? (int)(suma / n) : -1;
        ultimo_adc[c] = -1;
    }
    printf("Reposo de los canales ADC1:");
    for (int c = 0; c <= 9; c++) printf(" c%d=%d", c, base_adc[c]);
    printf("\n\n");

    int64_t fin = esp_timer_get_time() + 30LL * 1000 * 1000;
    while (esp_timer_get_time() < fin) {
        int ahora[N_GPIO];
        leer_todas(ahora);
        for (int g = 0; g < N_GPIO; g++) {
            if (ahora[g] >= 0 && ahora[g] != nivel_de[g]) {
                printf("  GPIO%-2d  %d -> %d   %s\n", g, nivel_de[g], ahora[g],
                       g <= 21 ? "(capaz de RTC: puede despertar)" : "");
                nivel_de[g] = ahora[g];
            }
        }
        for (int c = 0; c <= 9; c++) {
            int v = -1;
            if (adc_oneshot_read(adc, c, &v) != ESP_OK) continue;
            if (base_adc[c] < 0) continue;
            // Se compara SIEMPRE contra el reposo original, nunca contra la
            // última lectura. La primera versión movía la referencia a cada
            // cambio, así que el segundo botón se medía desde donde dejó el
            // primero y los escalones salían relativos entre sí en vez de
            // absolutos. Lo que hace falta es el valor de CADA botón.
            int d = v - base_adc[c];
            if (d < 0) d = -d;
            // 400 cuentas. Los escalones de fábrica —3580, 2728, 1514, 0—
            // distan más de 800 entre sí, así que un umbral así no se pierde
            // ninguno y es inmune a la deriva de unas decenas que trae el
            // canal en reposo.
            if (d > 400) {
                int dd = v - ultimo_adc[c];
                if (dd < 0) dd = -dd;
                // Y solo se imprime cuando se ESTABILIZA en un valor nuevo:
                // si no, una pulsación mantenida escribe una línea cada 20 ms
                // mientras el valor tiembla un par de cuentas.
                if (ultimo_adc[c] < 0 || dd > 150) {
                    printf("  >>> BOTÓN: ADC1 canal %d (GPIO%d) = %d   (reposo %d)\n",
                           c, c + 1, v, base_adc[c]);
                    ultimo_adc[c] = v;
                }
            } else {
                ultimo_adc[c] = -1;  // soltó: la siguiente pulsación se imprime
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    printf("\nFin de los 30 segundos.\n");
}

// --- 3: el bus I2C -----------------------------------------------------------
//
// No se sabe por qué patas va, así que se prueban parejas. Se empieza por las
// que ESP-IDF usa de ejemplo y las que suelen traer estas placas.
static void buscar_i2c(int sda, int scl) {
    i2c_master_bus_config_t cfg = {
        .i2c_port = -1,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    if (i2c_new_master_bus(&cfg, &bus) != ESP_OK) return;

    // Se cuenta ANTES de imprimir. Un bus donde SDA está pegado a masa
    // contesta que sí a las 112 direcciones, y la primera versión de esto se
    // las creyó todas: doce falsos positivos de trece parejas probadas. Un
    // escáner que encuentra de todo no ha encontrado nada.
    uint8_t vistas[112];
    int encontrados = 0;
    for (uint8_t dir = 0x08; dir < 0x78; dir++) {
        if (i2c_master_probe(bus, dir, 20) == ESP_OK) {
            if (encontrados < (int)sizeof(vistas)) vistas[encontrados] = dir;
            encontrados++;
        }
    }
    i2c_del_master_bus(bus);

    if (encontrados > 16) {
        printf("  SDA=%d SCL=%d: contestan %d direcciones -> BUS PEGADO, no es\n",
               sda, scl, encontrados);
        printf("               un resultado. Esas patas no son el I2C, o SDA\n");
        printf("               está a masa.\n");
        return;
    }
    if (encontrados == 0) return;

    printf("  SDA=%d SCL=%d: %d dirección(es) ->", sda, scl, encontrados);
    for (int i = 0; i < encontrados; i++) {
        const char *pista = "";
        if (vistas[i] == 0x51) pista = " (¿BM8563, reloj?)";
        if (vistas[i] == 0x62) pista = " (¿CW2017, batería?)";
        if (vistas[i] == 0x6a || vistas[i] == 0x6b) pista = " (¿QMI8658, IMU?)";
        printf(" 0x%02x%s", vistas[i], pista);
    }
    printf("\n");
}

// --- 4: lo que el chip dice de sí mismo --------------------------------------

static void quien_soy(void) {
    esp_chip_info_t info;
    esp_chip_info(&info);
    printf("\n=== EL CHIP ===\n");
    printf("  núcleos: %d   revisión: v%d.%d\n",
           info.cores, info.revision / 100, info.revision % 100);
    printf("  WiFi:%s%s%s\n",
           (info.features & CHIP_FEATURE_WIFI_BGN) ? " 802.11bgn" : "",
           (info.features & CHIP_FEATURE_BLE) ? " BLE" : "",
           (info.features & CHIP_FEATURE_BT) ? " BT" : "");

    uint32_t flash = 0;
    if (esp_flash_get_size(NULL, &flash) == ESP_OK) {
        printf("  flash: %" PRIu32 " bytes (%" PRIu32 " MB)\n", flash, flash / (1024 * 1024));
    }
#if CONFIG_SPIRAM
    printf("  PSRAM: %u bytes (%u MB)\n",
           (unsigned)esp_psram_get_size(), (unsigned)(esp_psram_get_size() / (1024 * 1024)));
#else
    printf("  PSRAM: no compilada en esta imagen\n");
#endif
    printf("  motivo del arranque: %d\n", (int)esp_reset_reason());
}

void app_main(void) {
    // Un respiro para que dé tiempo a abrir el monitor y no perderse la salida.
    vTaskDelay(pdMS_TO_TICKS(1500));

    printf("\n\n");
    printf("========================================\n");
    printf(" nitr0S - ROM de diagnóstico\n");
    printf(" NO escribe nada. Solo mira y cuenta.\n");
    printf("========================================\n");

    quien_soy();

    // Los botones ANTES que el I2C. Son el objetivo de esta ROM —sin el mapa
    // de patas no hay firmware— y en el primer intento el escáner de I2C, con
    // sus miles de líneas de tiempo agotado, se comió la fase de botones
    // entera antes de que nadie pudiera leerla. Lo que se busca va primero.
    for (int g = 0; g < N_GPIO; g++) {
        if (pata_prohibida(g)) continue;
        gpio_config_t c = {
            .pin_bit_mask = 1ULL << g,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&c);
    }
    adc_oneshot_unit_handle_t adc = NULL;
    adc_oneshot_unit_init_cfg_t acfg = { .unit_id = ADC_UNIT_1 };
    if (adc_oneshot_new_unit(&acfg, &adc) == ESP_OK) {
        adc_oneshot_chan_cfg_t ccfg = { .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT };
        for (int c = 0; c <= 9; c++) adc_oneshot_config_channel(adc, c, &ccfg);
    }
    mapa_en_reposo();
    prueba_de_tirones();
    mapa_de_botones(adc);

    printf("\n=== I2C: buscando en parejas de patas plausibles ===\n");
    // El driver escribe un error por CADA sondeo que no contesta: con doce
    // parejas por 112 direcciones son miles de líneas, y ahogan la consola
    // justo cuando hay que leerla. El resultado de un sondeo lo da su valor
    // de retorno, no su registro.
    esp_log_level_set("i2c.master", ESP_LOG_NONE);
    // Las parejas salen del MAPA DE REPOSO, no de lo que a uno le parece
    // plausible. Midiéndolo en el aparato salieron altas —o sea, con algo
    // conectado y su resistencia— estas once: 0, 11, 12, 13, 17, 18, 21, 38,
    // 39, 43, 44. El I2C son dos de ellas, y las bajas quedan descartadas sin
    // probarlas: una línea de I2C en reposo no está a cero.
    //
    // Fuera quedan 0 (arranque), 43 y 44 (UART0), que tienen otro dueño.
    //
    // Y se prueban TODAS las parejas de las ocho, en los dos sentidos: 28
    // parejas, 56 pruebas. Antes había siete escritas a mano —las que
    // «pegaban» por cercanía— y eso deja veintiuna sin mirar por una corazonada
    // sobre el trazado de una placa que nadie ha visto. Generarlas quita
    // además la posibilidad de una errata en la tabla.
    static const int cand[] = {11, 12, 13, 17, 18, 21, 38, 39};
    const int nc = (int)(sizeof(cand) / sizeof(cand[0]));
    for (int a = 0; a < nc; a++) {
        for (int b = 0; b < nc; b++) {
            if (a == b) continue;
            buscar_i2c(cand[a], cand[b]);
        }
    }
    printf("(si no ha salido nada, el bus va por otras patas o está sin alimentar)\n");

    printf("\n=== Listo. Copia TODO lo de arriba. ===\n");
    printf("Para volver al firmware de fábrica:\n");
    printf("  esptool --port <puerto> write-flash 0xe000 otadata.bin\n");

    while (1) vTaskDelay(pdMS_TO_TICKS(1000));
}

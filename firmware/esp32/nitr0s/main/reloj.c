// reloj — monótono del esp_timer, de pared de la cabecera Date del servidor.
#include "reloj.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_log.h"
#include "esp_attr.h"
#include "esp_netif_sntp.h"
#include "esp_rtc_time.h"
#include "esp_timer.h"

#include "bm8563.h"
#include "energia.h"
#include "patas.h"

static const char *ETQ = "reloj";

// Sobrevive al sueño profundo: el temporizador RTC sigue contando, así que una
// vez puesta la hora, dormir no la pierde. Un corte de corriente sí, y
// entonces vuelve a ser DUDOSA, que es lo correcto.
static bool g_puesta;

// LA DERIVA, MEDIDA CONTRA LA ÚNICA REFERENCIA QUE HAY.
//
// El aparato no tiene con qué comprobarse a sí mismo: dormido lleva la hora con
// el oscilador RC interno, y un reloj no puede medir su propio error. La única
// hora de verdad que entra aquí es la cabecera Date del servidor, o sea que la
// medida tiene que tomarse AHÍ: cuánto había que corregirle, y cuánto tiempo
// llevaba sin corregir.
//
// Se guarda en memoria RTC porque sobrevive al sueño, que es justo el rato en
// el que se desvía. Y se guarda en vez de solo escribirlo en el registro porque
// el registro no se puede leer: con el cable puesto el aparato no duerme, así
// que un log sobre el sueño es un log que nunca se imprime con nadie mirando.
static RTC_DATA_ATTR int64_t g_puesta_en_s;  // cuándo se puso por última vez
static RTC_DATA_ATTR uint32_t g_deriva_firma;
#define DERIVA_FIRMA 0x44455231u  // «DER1»

// LA DERIVA, APUNTADA DONDE SEA QUE ENTRE LA HORA BUENA.
//
// `creia_s` es lo que el aparato tenía puesto y `era_s` lo que resultó ser. La
// resta de las dos, dividida por el tiempo que llevaba sin corregirse, es la
// deriva, y es lo único que distingue «el oscilador va lento» de «hay una
// cuenta mal hecha en alguna parte».
//
// Vale igual para la cabecera Date y para SNTP, y por eso dice de dónde viene:
// si las dos fuentes dieran derivas distintas, el problema no sería el reloj.
static void anotar_deriva(int64_t creia_s, int64_t era_s, const char *de_donde) {
    if (!g_puesta || g_deriva_firma != DERIVA_FIRMA || g_puesta_en_s <= 0) return;
    int64_t sobra = creia_s - era_s;
    int64_t lapso = era_s - g_puesta_en_s;
    if (lapso <= 0) return;
    ESP_LOGI(ETQ, "el reloj %s %lld s en %lld s (%lld ppm), según %s",
             sobra >= 0 ? "adelantaba" : "atrasaba",
             (long long)(sobra < 0 ? -sobra : sobra), (long long)lapso,
             (long long)(sobra * 1000000 / lapso), de_donde);
}

// EL ANCLA PROPIA, Y POR QUÉ NO VALE LA DE ESP-IDF.
//
// Medido el 20-12-2026 y luego confirmado en el código de ESP-IDF
// (esp_timer/src/system_time.c):
//
//     s_correction_us = esp_rtc_get_time_us() - g_startup_time - esp_timer_impl_get_time();
//
// En CADA arranque la hora de pared se vuelve a anclar a `esp_rtc_get_time_us()`,
// que es el tiempo acumulado desde el PRIMER encendido contado con el oscilador
// RC interno. O sea que las horas que el aparato pasa despierto —contadas bien,
// con el cristal de 40 MHz -- se tiran a la basura en el siguiente arranque y se
// sustituyen por lo que el RC cree que duraron. El error no es una deriva que
// crece despacio: es un salto, del tamaño del error del RC sobre TODO el tiempo
// transcurrido, y se aplica de golpe al encender. Por eso iba hacia atrás en una
// de las medidas, y por eso «un clic al botón de apagar adelanta o retrasa un
// minuto».
//
// No es un fallo de ESP-IDF: es una decisión suya razonable, porque el RTC es lo
// único que cuenta mientras el chip está apagado. Lo que no vale es que mida
// también lo que el cristal ya había medido mejor.
//
// Así que la hora se ancla aparte: se guarda en memoria RTC la pareja (hora de
// pared, contador del RTC en ese instante) y al arrancar se repone sumando SOLO
// el hueco entre la última ancla y ahora. El RC pasa de medir días a medir el
// rato que el aparato estuvo sin poder contar: unos segundos en un reinicio, lo
// que dure un sueño en el otro caso. Su error deja de acumularse, que es lo que
// lo hacía intolerable.
//
// Esto NO necesita red. La red sigue sirviendo para poner la hora la primera vez
// y para corregirla si se fue; para mantenerla, no hace falta nadie.
static RTC_DATA_ATTR int64_t g_ancla_pared_us;
static RTC_DATA_ATTR uint64_t g_ancla_rtc_us;
static RTC_DATA_ATTR uint32_t g_ancla_firma;
#define ANCLA_FIRMA 0x414e4331u  // «ANC1»

// Cada cinco segundos de vigilia. Anclar más a menudo no mejora nada —el hueco
// que el RC tiene que medir ya es despreciable— y `esp_rtc_get_time_us()` entra
// en sección crítica, así que no conviene llamarlo en cada vuelta del bucle.
#define ANCLA_CADA_US (5ll * 1000000)
static int64_t g_ancla_ultima_us;
static bool g_ancla_de_este_despertar;

static void anclar_ahora(void) {
    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) return;
    g_ancla_pared_us = (int64_t)tv.tv_sec * 1000000 + (int64_t)tv.tv_usec;
    g_ancla_rtc_us = esp_rtc_get_time_us();
    g_ancla_firma = ANCLA_FIRMA;
    g_ancla_ultima_us = esp_timer_get_time();
    g_ancla_de_este_despertar = true;
}

void reloj_anclar(void) {
    if (!g_puesta) return;
    if (g_ancla_de_este_despertar &&
        esp_timer_get_time() - g_ancla_ultima_us < ANCLA_CADA_US)
        return;
    anclar_ahora();
}

// EL CHIP DE RELOJ, Y POR QUÉ TODO LO DE ARRIBA ERA PELEAR CON EL RELOJ MALO.
//
// La placa lleva un BM8563 con su propio cristal (dossier F-34), que sigue
// contando con el aparato apagado y se va del orden de unos segundos a la semana.
// Este firmware no lo usó hasta el 22-12-2026: contaba el tiempo apagado con el
// oscilador RC del ESP32, que falla varios por ciento —decenas de minutos en una
// noche— y luego se corregía por la red. El ancla propia acortó el hueco que el
// RC tenía que medir, pero en un apagón de verdad el hueco es la noche entera.
//
// Ahora el chip es quien sabe la hora y el resto son respaldos, por este orden:
// el chip, el ancla en memoria RTC, y lo que traiga ESP-IDF.
static i2c_master_dev_handle_t g_chip;

static bool chip_abrir(void) {
    if (g_chip) return true;
    i2c_master_bus_handle_t bus = energia_bus();
    if (!bus) return false;
    i2c_device_config_t dc = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = I2C_RELOJ,
        .scl_speed_hz = I2C_HZ,
    };
    if (i2c_master_probe(bus, I2C_RELOJ, 50) != ESP_OK ||
        i2c_master_bus_add_device(bus, &dc, &g_chip) != ESP_OK) {
        g_chip = NULL;
        ESP_LOGW(ETQ, "el chip de reloj no contesta en 0x%02x", I2C_RELOJ);
        return false;
    }
    return true;
}

static bool chip_leer(int64_t *s, bm8563_estado_t *estado) {
    uint8_t reg = BM8563_REG, r[BM8563_N];
    if (!chip_abrir()) return false;
    if (i2c_master_transmit_receive(g_chip, &reg, 1, r, sizeof(r), 50) != ESP_OK) return false;
    *estado = bm8563_descifrar(r, s);
    return true;
}

static void chip_escribir(void) {
    struct timeval tv;
    if (!chip_abrir() || gettimeofday(&tv, NULL) != 0) return;
    // Los dos registros de control a cero (en marcha, sin interrupciones) y, en
    // la misma ráfaga, la hora. El chip congela el contador mientras dura.
    uint8_t b[3 + BM8563_N] = {0x00, 0x00, 0x00};
    int64_t s = (int64_t)tv.tv_sec + (tv.tv_usec >= 500000 ? 1 : 0);
    if (!bm8563_codificar(s, &b[3])) return;
    if (i2c_master_transmit(g_chip, b, sizeof(b), 50) != ESP_OK) {
        ESP_LOGW(ETQ, "no se pudo escribir el chip de reloj");
        return;
    }
    // SE RELEE. Un chip que dice que sí y no guarda dejaría el aparato sin hora
    // en el siguiente apagón, y entonces ya no hay a quién preguntar por qué.
    int64_t leido = 0;
    bm8563_estado_t e = BM8563_ILEGIBLE;
    bool ok = chip_leer(&leido, &e) && e == BM8563_BIEN && llabs((long long)(leido - s)) <= 1;
    if (ok) ESP_LOGI(ETQ, "hora guardada en el chip de reloj: %lld", (long long)s);
    else ESP_LOGE(ETQ, "el chip de reloj no guardó la hora (estado %d, leo %lld)", (int)e,
                  (long long)leido);
}

// Solo si hace falta: sincronizar trae una cabecera Date por viaje, y son hasta
// veinticuatro viajes.
static void chip_al_dia(int64_t era_s) {
    int64_t suyo = 0;
    bm8563_estado_t e = BM8563_ILEGIBLE;
    if (!chip_leer(&suyo, &e)) return;
    if (e == BM8563_BIEN && llabs((long long)(suyo - era_s)) < 2) return;
    if (e == BM8563_BIEN)
        ESP_LOGI(ETQ, "el chip de reloj se iba %lld s", (long long)(suyo - era_s));
    chip_escribir();
}

// La hora del sistema, desde el chip. Devuelve false si el chip no tiene una
// hora de la que fiarse.
static bool poner_desde_chip(void) {
    int64_t s = 0;
    bm8563_estado_t e = BM8563_ILEGIBLE;
    if (!chip_leer(&s, &e)) return false;
    if (e != BM8563_BIEN || s < RELOJ_SUELO) {
        ESP_LOGW(ETQ, "el chip de reloj no vale todavía (estado %d, dice %lld)", (int)e,
                 (long long)s);
        return false;
    }
    struct timeval tv;
    int64_t traia = gettimeofday(&tv, NULL) == 0 ? (int64_t)tv.tv_sec : 0;
    // Con menos de dos segundos no se toca: el chip solo da segundos enteros, y
    // corregir por debajo de eso sería meter un temblor, no quitarlo.
    if (llabs((long long)(traia - s)) >= 2) {
        struct timeval nueva = {.tv_sec = (time_t)s, .tv_usec = 500000};
        if (settimeofday(&nueva, NULL) != 0) return false;
        ESP_LOGI(ETQ, "hora del chip: %lld (el sistema iba %lld s desviado)", (long long)s,
                 (long long)(traia - s));
    }
    g_puesta = true;
    anclar_ahora();
    return true;
}

void reloj_tras_dormir(void) { (void)poner_desde_chip(); }

static void apuntar_puesta(int64_t segundos) {
    g_puesta = true;
    g_puesta_en_s = segundos;
    g_deriva_firma = DERIVA_FIRMA;
    // Hora nueva, ancla nueva, y sin esperar a los cinco segundos: la vieja
    // apunta a una hora que acabamos de declarar equivocada.
    anclar_ahora();
    chip_al_dia(segundos);
}

// SNTP, Y POR QUÉ ESTÁ AQUÍ DESPUÉS DE HABERSE DESCARTADO.
//
// reloj.h decía que no hacía falta: el servidor del proyecto manda la hora en
// cada sincronización, así que sale gratis. El argumento era bueno y la
// premisa era falsa. El aparato no sincroniza solo, y con la Pi en casa y la
// persona en Jaén puede pasar días sin ver una cabecera Date: el 20-12-2026 el
// reloj iba dieciséis minutos adelantado y no había forma de corregirlo desde
// otra red, porque la Pi vive en una dirección local y su certificado solo
// cubre los nombres de casa.
//
// Así que la hora deja de depender de la Pi. Con cualquier red que tenga
// internet, el reloj se pone solo.
//
// LO QUE ESTO CUESTA, dicho sin adornos: el aparato habla con un servidor de
// hora público, o sea un sitio más al que se conecta. Lo pidió el autor
// sabiéndolo. No va firmado —SNTP no lo va— y lo peor que puede hacer quien lo
// falsifique es enseñar una hora equivocada, que es el mismo riesgo que ya se
// aceptaba con la cabecera Date.
//
// SE ESPERA POCO Y NO SE FALLA POR ESTO. Son cuatro segundos de tope: si no
// contesta, la hora de antes se queda y la sincronización sigue su camino. Una
// hora es una comodidad, no un requisito, y bloquear la pantalla por ella sería
// pagarla con lo único que de verdad se nota.
#define RELOJ_SNTP_ESPERA_MS 4000
#define RELOJ_SNTP_SERVIDOR "pool.ntp.org"

// CADA MEDIA HORA DE VIGILIA, Y NO «UNA VEZ POR DESPERTAR».
//
// Lo primero que se escribió aquí fue una vez por despertar, con el argumento
// de que repetirla en cada reconexión serían cuatro segundos de radio para
// corregir unos milisegundos. El argumento daba por hecho que entre una
// corrección y la siguiente el reloj se mueve poco, y el 20-12-2026 se midió
// que no: con el cable puesto, el aparato estuvo horas despierto y el reloj se
// fue SEIS MINUTOS sin que nada pudiera corregirlo, porque SNTP ya había
// corrido en ese despertar y no volvía a correr.
//
// Media hora es un techo al error, no una cura: lo que lo produce está en el
// arranque (ver el comentario de reloj_init) y hay que arreglarlo aparte. Pero
// un techo de media hora de desvío es la diferencia entre una hora que sirve
// para mirarla y una que no.
//
// Se cuenta con el monótono del esp_timer y NO con la hora de pared, que es
// justo lo que está en duda: preguntar «¿cuánto hace que puse la hora?» a un
// reloj que no sabe la hora es circular. El contador se reinicia en cada
// arranque, y eso es lo que se quiere: el arranque es donde entra el error, así
// que la primera sincronización tras arrancar siempre pregunta.
#define RELOJ_SNTP_REPETIR_US (30ll * 60 * 1000000)
static int64_t g_sntp_ultima_us;
static bool g_sntp_alguna;

bool reloj_poner_en_hora_por_red(void) {
    int64_t vigilia_us = esp_timer_get_time();
    if (g_sntp_alguna && vigilia_us - g_sntp_ultima_us < RELOJ_SNTP_REPETIR_US) return false;
    // Se apunta ANTES de preguntar y no después: si el servidor de hora no
    // contesta, lo que no se quiere es reintentarlo en cada sincronización.
    g_sntp_alguna = true;
    g_sntp_ultima_us = vigilia_us;

    int64_t creia = 0;
    struct timeval antes;
    if (g_puesta && gettimeofday(&antes, NULL) == 0) creia = (int64_t)antes.tv_sec;

    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG(RELOJ_SNTP_SERVIDOR);
    if (esp_netif_sntp_init(&cfg) != ESP_OK) {
        ESP_LOGW(ETQ, "no se pudo arrancar SNTP: la hora se queda como estaba");
        return false;
    }
    esp_err_t e = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(RELOJ_SNTP_ESPERA_MS));
    esp_netif_sntp_deinit();
    if (e != ESP_OK) {
        ESP_LOGW(ETQ, "SNTP no contestó en %d ms: la hora se queda como estaba",
                 RELOJ_SNTP_ESPERA_MS);
        return false;
    }

    struct timeval ahora;
    if (gettimeofday(&ahora, NULL) != 0 || (int64_t)ahora.tv_sec < RELOJ_SUELO) {
        ESP_LOGW(ETQ, "SNTP dio una hora que no vale: la hora se queda como estaba");
        return false;
    }
    if (creia > 0) anotar_deriva(creia, (int64_t)ahora.tv_sec, "SNTP");
    bool primera = !g_puesta;
    apuntar_puesta((int64_t)ahora.tv_sec);
    ESP_LOGI(ETQ, "hora puesta por SNTP: %lld%s", (long long)ahora.tv_sec,
             primera ? " (no había ninguna)" : "");
    return true;
}

// QUE LA HORA «SOBREVIVA» NO QUIERE DECIR QUE SOBREVIVA INTACTA.
//
// Medido el 20-12-2026 con el aparato enchufado, o sea sin dormir ni una vez:
// se reinició cuatro veces con siete segundos entre reinicio y reinicio y la
// hora de pared salió +366 s, +387 s, +374 s y +398 s respecto a la real. No
// crece con el tiempo —en uno de los pasos fue hacia ATRÁS trece segundos—:
// salta en cada arranque. Y un arranque anterior, él solo, había metido unos
// trescientos segundos de golpe.
//
// Eso descarta la explicación fácil, que era la deriva del oscilador: ninguna
// deriva va hacia atrás, y ganar seis minutos en seis no es un oscilador, es un
// error del cien por cien. Lo que encaja es cómo se reconstruye la hora al
// arrancar: con CONFIG_RTC_CLK_SRC_INT_RC la hora de pared sale del contador
// del RTC multiplicado por un factor que se MIDE EN CADA ARRANQUE
// (CONFIG_RTC_CLK_CAL_CYCLES=1024). El contador no se reinicia, así que un
// factor que cambia medio por ciento entre dos arranques mueve la hora
// reconstruida decenas de segundos, en cualquiera de los dos sentidos, y cada
// encendido vuelve a tirar el dado. De ahí los dieciséis minutos de un día de
// uso con muchos encendidos, y de ahí que «un solo clic al botón de apagar
// adelanta o retrasa un minuto», que es la misma cosa vista de cerca.
//
// ARREGLADO EL 22-12-2026 por el camino que aquí no se vio: la placa tiene un
// chip de reloj y ahora se usa (ver el comentario del BM8563). Lo que sigue se
// conserva porque explica por qué los respaldos fallan como fallan.
//
// NO ESTÁ ARREGLADO. El arreglo pasa por que el factor deje de remedirse en
// cada arranque —guardarlo en memoria RTC la primera vez y reponerlo— o por
// dejar de confiar la hora a esa reconstrucción. Las dos cosas tocan el reloj
// por debajo y piden medirse en varios ciclos de apagado, no a las once de la
// noche. Mientras tanto, el techo de media hora de ahí arriba.
static void reponer_sin_chip(void);

void reloj_init(void) {
    setenv("TZ", RELOJ_HUSO, 1);
    tzset();
    if (poner_desde_chip()) return;
    reponer_sin_chip();
    // La primera vez el chip no tiene hora nuestra. Se le da la que haya, aunque
    // venga del ancla: a partir de aquí deja de irse, y la red la afinará.
    if (g_puesta) chip_escribir();
}

static void reponer_sin_chip(void) {
    // Si el RTC ya trae algo posterior al suelo, es que venimos de dormir y no
    // de un corte: la hora sigue valiendo. Vale, pero puede no ser exacta.
    struct timeval tv;

    // Primero el ancla propia, que es la buena. Ver su comentario largo.
    if (g_ancla_firma == ANCLA_FIRMA && g_ancla_pared_us > 0) {
        uint64_t rtc = esp_rtc_get_time_us();
        if (rtc < g_ancla_rtc_us) {
            // Puede pasar: ESP-IDF pone a cero su memoria de retención si la
            // encuentra inválida, y una actualización OTA la mueve de sitio.
            ESP_LOGW(ETQ, "el contador del RTC ha ido hacia atrás: el ancla no sirve");
            g_ancla_firma = 0;
        } else {
            uint64_t hueco_us = rtc - g_ancla_rtc_us;
            int64_t pared_us = g_ancla_pared_us + (int64_t)hueco_us;
            if (pared_us / 1000000 >= RELOJ_SUELO) {
                int64_t traia = 0;
                if (gettimeofday(&tv, NULL) == 0) traia = (int64_t)tv.tv_sec;
                struct timeval nueva = {.tv_sec = (time_t)(pared_us / 1000000),
                                        .tv_usec = (suseconds_t)(pared_us % 1000000)};
                if (settimeofday(&nueva, NULL) == 0) {
                    g_puesta = true;
                    g_ancla_de_este_despertar = false;
                    ESP_LOGI(ETQ,
                             "hora repuesta del ancla: %lld (ESP-IDF traía %lld, "
                             "o sea %lld s de salto); hueco de %llu s medido con el RC",
                             (long long)nueva.tv_sec, (long long)traia,
                             (long long)(traia - (int64_t)nueva.tv_sec),
                             (unsigned long long)(hueco_us / 1000000));
                    return;
                }
                ESP_LOGW(ETQ, "no se pudo reponer la hora del ancla");
            }
        }
    }

    // Y si no hay ancla, lo de siempre: si el RTC trae algo posterior al suelo,
    // venimos de dormir y no de un corte, así que la hora sigue valiendo. Vale,
    // pero puede traer el salto del arranque.
    if (gettimeofday(&tv, NULL) == 0 && (int64_t)tv.tv_sec >= RELOJ_SUELO) {
        g_puesta = true;
        ESP_LOGI(ETQ, "la hora sobrevivió al sueño: %lld (sin ancla)", (long long)tv.tv_sec);
    } else {
        ESP_LOGW(ETQ, "sin hora de pared: los recordatorios se pintarán sin hora");
    }
}

uint64_t reloj_ahora_us(void) { return (uint64_t)esp_timer_get_time(); }

int64_t reloj_ahora_s(void) {
    if (!g_puesta) return 0;
    struct timeval tv;
    if (gettimeofday(&tv, NULL) != 0) return 0;
    return (int64_t)tv.tv_sec;
}

int32_t reloj_desfase_s(int64_t s) {
    time_t t = (time_t)s;
    struct tm l;
    if (s <= 0 || !localtime_r(&t, &l)) return 0;
    return (int32_t)(timegm(&l) - t);
}

bool reloj_fiable(void) { return g_puesta; }

n0_err_t reloj_servicio_estado(n0_ctx_t *c, n0_reloj_estado_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    *out = g_puesta ? N0_RELOJ_FIABLE : N0_RELOJ_DUDOSO;
    return N0_OK;
}

// --- La cabecera Date --------------------------------------------------------
//
// Formato de HTTP: «Sun, 15 Dec 2026 20:32:18 GMT». Siempre GMT y siempre en
// inglés, lo dice la norma, así que se parte a mano en vez de con strptime:
// strptime depende de la localización y en un firmware eso es una dependencia
// de más para leer siete campos.

static const char *MESES[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

bool reloj_fijar_desde_http(const char *cabecera_date) {
    if (!cabecera_date) return false;
    const char *p = strchr(cabecera_date, ',');
    p = p ? p + 1 : cabecera_date;
    while (*p == ' ') p++;

    int dia = 0, ano = 0, h = 0, m = 0, s = 0;
    char mes[4] = {0};
    if (sscanf(p, "%d %3s %d %d:%d:%d", &dia, mes, &ano, &h, &m, &s) != 6) {
        ESP_LOGW(ETQ, "no entiendo la fecha del servidor: %s", cabecera_date);
        return false;
    }
    int im = -1;
    for (int i = 0; i < 12; i++) {
        if (strcmp(mes, MESES[i]) == 0) { im = i; break; }
    }
    if (im < 0 || dia < 1 || dia > 31 || ano < 2025 || h > 23 || m > 59 || s > 60) {
        ESP_LOGW(ETQ, "fecha fuera de rango: %s", cabecera_date);
        return false;
    }

    struct tm t = {0};
    t.tm_mday = dia;
    t.tm_mon = im;
    t.tm_year = ano - 1900;
    t.tm_hour = h;
    t.tm_min = m;
    t.tm_sec = s;
    // La cabecera va en GMT, así que se convierte con timegm y NO con mktime:
    // mktime la interpretaría en el huso local y la correría una o dos horas.
    // `unix` NO sirve como nombre: gcc lo trae predefinido a 1 en cualquier
    // Unix, así que `time_t unix = ...` no compila y el error que da no se
    // parece en nada a la causa.
    time_t segundos = timegm(&t);
    if ((int64_t)segundos < RELOJ_SUELO) return false;

    // ANTES DE PISARLA, SE MIDE. Lo que el aparato creía menos lo que es, y
    // sobre cuánto tiempo: eso es la deriva, y es lo único que distingue «el
    // oscilador va lento» de «hay una cuenta mal hecha en alguna parte».
    struct timeval antes;
    if (g_puesta && gettimeofday(&antes, NULL) == 0)
        anotar_deriva((int64_t)antes.tv_sec, (int64_t)segundos, "la cabecera Date");

    struct timeval tv = {.tv_sec = segundos, .tv_usec = 0};
    if (settimeofday(&tv, NULL) != 0) return false;
    if (!g_puesta) ESP_LOGI(ETQ, "hora de pared puesta: %lld", (long long)segundos);
    apuntar_puesta((int64_t)segundos);
    return true;
}

// --- El formateador ----------------------------------------------------------
//
// Es el mismo criterio que el del simulador, a propósito: lo que se ve en la
// pantalla del aparato y lo que se ve en el navegador tienen que decir lo
// mismo, y si el criterio estuviera escrito dos veces acabarían divergiendo.
//
// La diferencia de días se cuenta POR FECHA DE CALENDARIO y no por horas:
// «mañana a las 09:00» a las 23:00 de hoy son diez horas, no veinticuatro, y
// contar en horas lo llamaría «hoy».
void reloj_formato_instante(int64_t s, char *buf, int cap) {
    if (!buf || cap <= 0) return;
    buf[0] = 0;
    // Sin hora de pared NO SE ESCRIBE NADA. Una hora corrida de huso en un
    // recordatorio es peor que ninguna hora: la de más es una cita perdida.
    if (!g_puesta || s <= 0) return;

    time_t cuando = (time_t)s;
    time_t ahora = (time_t)reloj_ahora_s();
    struct tm tc, ta;
    if (!localtime_r(&cuando, &tc) || !localtime_r(&ahora, &ta)) return;

    // Días enteros entre las dos FECHAS, con las horas a cero.
    struct tm dc = tc, da = ta;
    dc.tm_hour = dc.tm_min = dc.tm_sec = 0;
    da.tm_hour = da.tm_min = da.tm_sec = 0;
    dc.tm_isdst = da.tm_isdst = -1;
    double seg = difftime(mktime(&dc), mktime(&da));
    long dias = (long)(seg / 86400.0);

    const char *etiqueta = NULL;
    if (dias == 0) etiqueta = "hoy";
    else if (dias == 1) etiqueta = "mañana";
    else if (dias == -1) etiqueta = "ayer";

    if (etiqueta) {
        snprintf(buf, (size_t)cap, "%s %02d:%02d", etiqueta, tc.tm_hour, tc.tm_min);
    } else {
        snprintf(buf, (size_t)cap, "%d/%d %02d:%02d", tc.tm_mday, tc.tm_mon + 1,
                 tc.tm_hour, tc.tm_min);
    }
}

// --- La hora del tablero -----------------------------------------------------

static const char *DIAS[7] = {"Domingo", "Lunes",   "Martes", "Miércoles",
                              "Jueves",  "Viernes", "Sábado"};
static const char *MESES_ES[12] = {"ene", "feb", "mar", "abr", "may", "jun",
                                   "jul", "ago", "sep", "oct", "nov", "dic"};

void reloj_texto_tablero(char *hora, int n_hora, char *fecha, int n_fecha) {
    if (hora && n_hora > 0) hora[0] = 0;
    if (fecha && n_fecha > 0) fecha[0] = 0;
    // VACÍO Y NO "--:--". Quien dibuja la ausencia de un dato es el
    // renderizador, que ya tiene su hueco marcado; si lo rellenáramos aquí, el
    // día que se quiera cambiar ese dibujo habría que cambiarlo en dos sitios.
    if (!g_puesta) return;

    time_t ahora = (time_t)reloj_ahora_s();
    if (ahora <= 0) return;
    struct tm t;
    if (!localtime_r(&ahora, &t)) return;
    if (t.tm_wday < 0 || t.tm_wday > 6 || t.tm_mon < 0 || t.tm_mon > 11) return;

    if (hora && n_hora > 0) snprintf(hora, (size_t)n_hora, "%02d:%02d", t.tm_hour, t.tm_min);
    if (fecha && n_fecha > 0)
        snprintf(fecha, (size_t)n_fecha, "%s, %d %s %d", DIAS[t.tm_wday], t.tm_mday,
                 MESES_ES[t.tm_mon], t.tm_year + 1900);
}

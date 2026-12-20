// reloj — monótono del esp_timer, de pared de la cabecera Date del servidor.
#include "reloj.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_log.h"
#include "esp_attr.h"
#include "esp_timer.h"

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

void reloj_init(void) {
    setenv("TZ", RELOJ_HUSO, 1);
    tzset();
    // Si el RTC ya trae algo posterior al suelo, es que venimos de dormir y no
    // de un corte: la hora sigue valiendo.
    struct timeval tv;
    if (gettimeofday(&tv, NULL) == 0 && (int64_t)tv.tv_sec >= RELOJ_SUELO) {
        g_puesta = true;
        ESP_LOGI(ETQ, "la hora sobrevivió al sueño: %lld", (long long)tv.tv_sec);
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
    if (g_puesta && g_deriva_firma == DERIVA_FIRMA && g_puesta_en_s > 0) {
        struct timeval antes;
        if (gettimeofday(&antes, NULL) == 0) {
            int64_t sobra = (int64_t)antes.tv_sec - (int64_t)segundos;
            int64_t lapso = (int64_t)segundos - g_puesta_en_s;
            if (lapso > 0)
                ESP_LOGI(ETQ, "el reloj %s %lld s en %lld s (%lld ppm)",
                         sobra >= 0 ? "adelantaba" : "atrasaba",
                         (long long)(sobra < 0 ? -sobra : sobra), (long long)lapso,
                         (long long)(sobra * 1000000 / lapso));
        }
    }

    struct timeval tv = {.tv_sec = segundos, .tv_usec = 0};
    if (settimeofday(&tv, NULL) != 0) return false;
    if (!g_puesta) ESP_LOGI(ETQ, "hora de pared puesta: %lld", (long long)segundos);
    g_puesta = true;
    g_puesta_en_s = segundos;
    g_deriva_firma = DERIVA_FIRMA;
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

// Pruebas del árbitro de sueño.
//
// La Puerta 1 del brief pide «las pruebas exhaustivas de la máquina de estados
// del árbitro de sueño pasando». Exhaustivas quiere decir esto: no una lista
// de casos bonitos, sino miles de secuencias aleatorias de eventos en las que
// se comprueba que el invariante SIEMPRE se cumple.
//
// El invariante: pase lo que pase, el aparato acaba durmiendo dentro del
// techo. Ni un cerrojo colgado, ni una app que no suelta, ni una ráfaga del
// IMU pueden impedirlo.
#include <stdio.h>
#include <string.h>

#include "../nucleo/agenda.h"
#include "../nucleo/arbitro.h"

static int fallos = 0;
static int hechas = 0;

#define COMPRUEBA(cond, ...)                               \
    do {                                                   \
        hechas++;                                          \
        if (!(cond)) {                                     \
            fallos++;                                      \
            printf("  FALLO %s:%d: ", __FILE__, __LINE__); \
            printf(__VA_ARGS__);                           \
            printf("\n");                                  \
        }                                                  \
    } while (0)

// Reloj falso: avanza solo cuando la prueba lo dice, así que no hay carreras
// ni pruebas que fallan un día de cada cien.
static uint64_t g_us;
static uint64_t reloj(void) { return g_us; }
static void avanzar_ms(uint32_t ms) { g_us += (uint64_t)ms * 1000u; }

// PRNG determinista: una prueba aleatoria que no se puede repetir no sirve.
static uint32_t g_sem = 12345;
static uint32_t azar(uint32_t n) {
    g_sem = g_sem * 1664525u + 1013904223u;
    return (g_sem >> 16) % n;
}

static void test_cerrojo_no_impide_dormir(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);

    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    int h = n0_cerrojo_pedir(&a, "listas", 60000);  // pide más que el techo
    COMPRUEBA(h >= 0, "el cerrojo se concede");
    COMPRUEBA(n0_arbitro_evaluar(&a) == N0_SEGUIR, "con cerrojo vivo se sigue despierto");

    // Y aquí está el invariante: pasado el techo, se duerme IGUAL.
    avanzar_ms(N0_TECHO_DESPERTAR_MS + 1);
    n0_decision_t d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA, "pasado el techo se duerme a la fuerza, salió %s",
              n0_decision_str(d));
    n0_arbitro_dormir(&a, d);
    COMPRUEBA(c.suenos_forzados == 1, "y queda contado");
    COMPRUEBA(strcmp(c.ultimo_culpable, "listas") == 0,
              "con el culpable CON NOMBRE, salió \"%s\"", c.ultimo_culpable);
    COMPRUEBA(n0_cerrojos_vivos(&a) == 0, "al dormir no queda ningún cerrojo");
}

static void test_caducidad(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);

    n0_cerrojo_pedir(&a, "sinc", 500);
    COMPRUEBA(n0_cerrojos_vivos(&a) == 1, "vivo mientras no caduca");
    avanzar_ms(600);
    COMPRUEBA(n0_cerrojos_vivos(&a) == 0, "un cerrojo caducado se suelta solo");
    COMPRUEBA(n0_arbitro_evaluar(&a) == N0_DORMIR_PROFUNDO,
              "y entonces se puede dormir sin forzar nada");
}

static void test_soltar_por_dueno(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);

    n0_cerrojo_pedir(&a, "listas", 5000);
    n0_cerrojo_pedir(&a, "listas", 5000);
    n0_cerrojo_pedir(&a, "sinc", 5000);
    COMPRUEBA(n0_cerrojos_vivos(&a) == 3, "tres cerrojos");

    // Esto es lo que hace el lanzador al abandonar una app: los cerrojos
    // pedidos en su nombre son del SISTEMA, no de la app.
    n0_cerrojos_soltar_de(&a, "listas");
    COMPRUEBA(n0_cerrojos_vivos(&a) == 1, "se sueltan los de esa app y solo los de esa app");
}

static void test_movimiento_racionado(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);

    int atendidos = 0;
    for (int i = 0; i < N0_MOVIMIENTO_MAX * 3; i++) {
        if (n0_arbitro_despertar(&a, N0_DESPERTAR_MOVIMIENTO)) atendidos++;
        n0_arbitro_dormir(&a, N0_DORMIR_PROFUNDO);
        avanzar_ms(100);
    }
    COMPRUEBA(atendidos == N0_MOVIMIENTO_MAX,
              "el IMU está racionado: %d atendidos de %d, tope %d",
              atendidos, N0_MOVIMIENTO_MAX * 3, N0_MOVIMIENTO_MAX);

    // Pasada la ventana, vuelve a atenderse: no es un corte permanente.
    avanzar_ms(N0_MOVIMIENTO_VENTANA_MS + 1000);
    COMPRUEBA(n0_arbitro_despertar(&a, N0_DESPERTAR_MOVIMIENTO),
              "pasada la ventana se vuelve a atender");
    n0_arbitro_dormir(&a, N0_DORMIR_PROFUNDO);

    // Y un botón nunca se raciona: una pulsación ignorada es indistinguible de
    // un aparato muerto.
    for (int i = 0; i < 50; i++) {
        COMPRUEBA(n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON), "el botón nunca se raciona");
        n0_arbitro_dormir(&a, N0_DORMIR_PROFUNDO);
    }
}

static void test_suelo_de_bateria_y_espera(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_TEMPORIZADOR);

    a.bateria_pct = 50;
    COMPRUEBA(n0_arbitro_bateria_da(&a), "con batería de sobra, se sincroniza");
    a.bateria_pct = 15;
    COMPRUEBA(!n0_arbitro_bateria_da(&a),
              "por debajo del suelo no se enciende la radio: hay que reservar para "
              "pintar una pantalla y dormir");

    // Cargando el suelo baja: el riesgo de quedarse sin batería es otro.
    n0_arbitro_despertar(&a, N0_DESPERTAR_CARGA);
    COMPRUEBA(n0_arbitro_bateria_da(&a), "cargando, el suelo baja");

    a.bateria_pct = 100;
    n0_arbitro_despertar(&a, N0_DESPERTAR_TEMPORIZADOR);
    for (int i = 0; i < N0_FALLOS_ANTES_DE_ESPERA; i++) n0_arbitro_sinc_resultado(&a, false);
    COMPRUEBA(n0_arbitro_bateria_da(&a), "una racha de fallos no deja sin sincronizar para siempre");
    COMPRUEBA(c.fallos_sinc_seguidos == N0_FALLOS_ANTES_DE_ESPERA, "pero se cuenta");
    n0_arbitro_sinc_resultado(&a, true);
    COMPRUEBA(c.fallos_sinc_seguidos == 0, "un éxito borra la racha");
}

// --- La agenda ----------------------------------------------------------------

#define H 3600
#define DESF 3600

static uint32_t g_plan = N0_SINC_DE_FABRICA;

static bool toca(const n0_agenda_t *a, int64_t t, int64_t ultima, bool subir) {
    n0_agenda_ahora_t h = {t, DESF, ultima, subir, g_plan};
    return n0_agenda_toca(a, &h);
}
static int64_t faltan(const n0_agenda_t *a, int64_t t, int64_t ultima, bool subir) {
    n0_agenda_ahora_t h = {t, DESF, ultima, subir, g_plan};
    return n0_agenda_faltan_s(a, &h);
}

// Un día entero dormido, despertando solo cuando dice la agenda. Hay red en casa: hasta
// `sale` y desde `vuelve`. Devuelve los despertares, y en `al_volver` cuánto tarda en
// ponerse al día al llegar.
static int un_dia(n0_agenda_t *a, int64_t dia, int64_t *ultima, int sale, int vuelve,
                  int64_t *al_volver) {
    int veces = 0;
    *al_volver = -1;
    for (int64_t t = dia;;) {
        const int64_t f = faltan(a, t, *ultima, false);
        COMPRUEBA(f >= 0 && f <= 86400, "siempre hay una próxima, y no a más de un día: %lld", (long long)f);
        t += f;
        if (t >= dia + 86400) return veces;
        COMPRUEBA(toca(a, t, *ultima, false), "se despierta cuando toca, no antes");
        COMPRUEBA(t - dia >= 7 * H, "de madrugada, no");
        const bool casa = t - dia < sale || t - dia >= vuelve;
        n0_agenda_hecho(a, t, casa ? N0_INTENTO_BIEN : N0_INTENTO_SIN_RED, false);
        if (casa) {
            *ultima = t;
            if (t - dia >= vuelve && *al_volver < 0) *al_volver = t - dia - vuelve;
        }
        veces++;
        t += 5;
    }
}

static void test_agenda(void) {
    const int64_t dia = 20000ll * 86400 - DESF;  // medianoche de pared
    n0_agenda_t a;
    memset(&a, 0, sizeof(a));
    n0_agenda_hecho(&a, dia - 2 * H, N0_INTENTO_BIEN, false);
    int64_t ultima = dia - 2 * H, tarda = 0;

    COMPRUEBA(faltan(&a, dia, ultima, false) == 7 * H, "la primera, a las siete");
    int n = un_dia(&a, dia, &ultima, 24 * H, 24 * H, &tarda);
    COMPRUEBA(n >= 5 && n <= 7, "en casa todo el día, de tres en tres horas: %d", n);

    // Se sale a las ocho y se vuelve a cualquier hora: nunca más de media hora sin enterarse.
    for (int vuelve = 11 * H; vuelve < 23 * H; vuelve += 7 * 60) {
        n0_agenda_t b;
        memset(&b, 0, sizeof(b));
        n0_agenda_hecho(&b, dia - 2 * H, N0_INTENTO_BIEN, false);
        int64_t u = dia - 2 * H;
        n = un_dia(&b, dia, &u, 8 * H, vuelve, &tarda);
        COMPRUEBA(tarda >= 0 && tarda <= N0_ESPERA_SIN_RED_S + 60, "al volver tarda %lld s", (long long)tarda);
        COMPRUEBA(n <= 30, "y no se pasa el día despierto: %d", n);
    }

    // Una semana fuera, sin ninguna red conocida: cada media hora, de siete a doce.
    int64_t d = dia + 86400;
    for (int k = 0; k < 7; k++, d += 86400) {
        n = un_dia(&a, d, &ultima, 0, 24 * H, &tarda);
        COMPRUEBA(n <= 35, "fuera, %d búsquedas al día", n);
    }

    // Lo que se apunta estando en casa sube pronto; lo que ya está, no gasta radio.
    memset(&a, 0, sizeof(a));
    int64_t t = d + 12 * H;
    n0_agenda_hecho(&a, t, N0_INTENTO_BIEN, false);
    COMPRUEBA(!toca(&a, t + 20 * 60, t, false), "al día, no se repite");
    COMPRUEBA(toca(&a, t + 20 * 60, t, true), "con algo por subir, al cuarto de hora");
    COMPRUEBA(faltan(&a, t, t, true) == N0_ESPERA_POR_SUBIR_S, "y se despierta para eso");

    // Con alguien usándolo se busca más a menudo que dormido.
    n0_agenda_hecho(&a, t, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(toca(&a, t + N0_ESPERA_EN_USO_S, 0, false), "en uso, a los diez minutos");
    COMPRUEBA(faltan(&a, t, 0, false) == N0_ESPERA_SIN_RED_S, "dormido, a la media hora");
    n0_agenda_hecho(&a, t, N0_INTENTO_CORTADO, false);
    COMPRUEBA(!toca(&a, t + 30, 0, false) && toca(&a, t + 120, 0, false), "cortada por una tecla, enseguida");
    n0_agenda_hecho(&a, t, N0_INTENTO_FALLO, false);
    COMPRUEBA(!toca(&a, t + H - 1, 0, true) && toca(&a, t + H, 0, true), "si la Pi no contesta, una hora");

    // Sincronizar de madrugada no vale por la de la mañana; a las ocho, sí.
    n0_agenda_hecho(&a, d + 5 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(toca(&a, d + 7 * H, d + 5 * H, false), "la de las cinco no es la de la mañana");
    n0_agenda_hecho(&a, d + 8 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(!toca(&a, d + 9 * H, d + 8 * H, false), "ya se hizo a mano");

    // El cargador: una vez al enchufar, y no por seguir enchufado.
    memset(&a, 0, sizeof(a));
    n0_agenda_hecho(&a, t - H, N0_INTENTO_BIEN, false);
    n0_agenda_carga(&a, true);
    COMPRUEBA(toca(&a, t, t - H, false), "al enchufar");
    COMPRUEBA(toca(&a, 0, 0, false), "y sin hora también");
    n0_agenda_hecho(&a, t, N0_INTENTO_BIEN, false);
    n0_agenda_carga(&a, true);
    COMPRUEBA(!toca(&a, t + H, t, false), "no se repite enchufado");
    n0_agenda_carga(&a, false);
    n0_agenda_carga(&a, true);
    COMPRUEBA(!toca(&a, t + 60, t, false), "ni con un cargador que entra y sale");
    COMPRUEBA(toca(&a, t + N0_CARGA_HUECO_S, t, false), "pasado el cuarto de hora, sí");
    n0_agenda_carga(&a, false);
    COMPRUEBA(!toca(&a, t + N0_CARGA_HUECO_S, t, false), "y al desenchufar se olvida");

    // Sin hora no hay despertador, y un reloj que se corrige hacia atrás no lo deja mudo.
    COMPRUEBA(!toca(&a, 0, 0, true) && faltan(&a, 0, 0, true) == -1, "sin hora, solo el cargador");
    COMPRUEBA(toca(&a, t - 10 * 86400, 0, false), "el reloj iba adelantado");
}

static int64_t apagado(const n0_agenda_t *a, int64_t t, int64_t ultima) {
    n0_agenda_ahora_t h = {t, DESF, ultima, false, g_plan};
    return n0_agenda_apagado_s(a, &h);
}

// Lo que se elige en Ajustes.
static void test_agenda_elegida(void) {
    const int64_t d = 20000ll * 86400 - DESF, t = d + 12 * H;
    n0_agenda_t a;
    memset(&a, 0, sizeof(a));

    // En casa, más a menudo que fuera; y «casa» se acuerda hasta que sale bien en otro sitio.
    n0_agenda_hecho(&a, t, N0_INTENTO_BIEN, true);
    COMPRUEBA(faltan(&a, t, t, false) == H / 2, "en casa, a la media hora");
    COMPRUEBA(!toca(&a, t + 29 * 60, t, false) && toca(&a, t + 30 * 60, t, false), "y despierto igual");
    n0_agenda_hecho(&a, t, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(a.en_casa, "no encontrar red no dice dónde está");
    n0_agenda_hecho(&a, t, N0_INTENTO_BIEN, false);
    COMPRUEBA(faltan(&a, t, t, false) == 3 * H, "fuera, a las tres horas");
    g_plan = n0_sinc_con(n0_sinc_con(g_plan, N0_SINC_CASA, 0), N0_SINC_FUERA, 5);
    COMPRUEBA(faltan(&a, t, t, false) == 19 * H, "una vez al día, y la de la mañana llega antes");
    n0_agenda_hecho(&a, t, N0_INTENTO_BIEN, true);
    COMPRUEBA(faltan(&a, t, t, false) == H / 4, "cada cuarto de hora");
    n0_agenda_hecho(&a, d + 24 * H - 60, N0_INTENTO_BIEN, true);
    COMPRUEBA(faltan(&a, d + 24 * H - 60, d + 24 * H - 60, false) == 7 * H + 60, "ni en casa se despierta de madrugada");

    // La hora de la mañana, antes, después o ninguna.
    const int64_t n = d + 23 * H;
    n0_agenda_hecho(&a, n, N0_INTENTO_BIEN, false);
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 5);
    COMPRUEBA(faltan(&a, n, n, false) == 6 * H, "a las cinco");
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 9);
    COMPRUEBA(faltan(&a, n, n, false) == 8 * H, "a las nueve, y la de siempre a las siete");
    n0_agenda_hecho(&a, d + 7 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(faltan(&a, d + 7 * H, d + 7 * H, false) == 2 * H, "y a las nueve también");
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 0);
    n0_agenda_hecho(&a, d + 6 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(!toca(&a, d + 7 * H, d + 6 * H, false), "sin la de la mañana, a su ritmo");

    // Cualquier hora, con sus minutos. Una de la tarde llega antes que el ritmo de siempre.
    g_plan = n0_sinc_con(n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 22), N0_SINC_MINUTO, 35);
    n0_agenda_hecho(&a, d + 20 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(faltan(&a, d + 20 * H, d + 20 * H, false) == 2 * H + 35 * 60, "a las 22:35");
    COMPRUEBA(!toca(&a, d + 22 * H, d + 20 * H, false) && toca(&a, d + 22 * H + 35 * 60, d + 20 * H, false), "ni antes ni después");
    // De madrugada se despierta para esa, y hasta las siete no vuelve.
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 3);
    n0_agenda_hecho(&a, d + 23 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(faltan(&a, d + 23 * H, d + 23 * H, false) == 4 * H, "a las tres");
    n0_agenda_hecho(&a, d + 27 * H, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(faltan(&a, d + 27 * H, d + 23 * H, false) == 4 * H, "y sin red, a las siete");
    // Las doce de la noche son una hora como otra, y no que no haya.
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 24);
    n0_agenda_hecho(&a, d + 23 * H, N0_INTENTO_BIEN, false);
    COMPRUEBA(faltan(&a, d + 23 * H, d + 23 * H, false) == H, "a las doce de la noche");
    COMPRUEBA(apagado(&a, d + 23 * H, d + 23 * H) == H, "y apagado también");

    // Apagado con una hora de la noche: la insistencia pasa al día siguiente, y despertarse
    // para ella no es haberse adelantado.
    g_plan = n0_sinc_con(n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 23), N0_SINC_MINUTO, 50);
    n0_agenda_hecho(&a, d + 24 * H, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(apagado(&a, d + 24 * H, d + 12 * H) == N0_ESPERA_SIN_RED_S, "sin red a medianoche, se insiste");
    n0_agenda_ahora_t hn = {d + 24 * H + 30 * 60, DESF, d + 12 * H, false, g_plan};
    COMPRUEBA(n0_agenda_pronto_s(&hn) == 0, "y no se vuelve a dormir");
    hn.ahora_s = d + 23 * H + 45 * 60;
    COMPRUEBA(n0_agenda_pronto_s(&hn) == 300, "adelantado cinco minutos, sí");
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 24);
    hn.plan = g_plan;
    hn.ahora_s = d + 24 * H - 120;
    COMPRUEBA(n0_agenda_pronto_s(&hn) == 120, "aunque la hora sea ya del día siguiente");

    // Apagado: solo la de la mañana, insistiendo un rato si no hay red.
    g_plan = N0_SINC_DE_FABRICA;
    n0_agenda_hecho(&a, d - H, N0_INTENTO_BIEN, true);
    COMPRUEBA(apagado(&a, d - H, d - H) == 8 * H, "de noche, hasta las siete");
    COMPRUEBA(apagado(&a, d + 7 * H, d - H) == 24 * H, "apagado a las siete en punto sin haberlo intentado: mañana");
    n0_agenda_hecho(&a, d + 7 * H + 60, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(apagado(&a, d + 7 * H + 60, d - H) == N0_ESPERA_SIN_RED_S, "sin red, se insiste");
    n0_agenda_hecho(&a, d + 9 * H, N0_INTENTO_SIN_RED, false);
    COMPRUEBA(apagado(&a, d + 9 * H, d - H) == 22 * H, "pero no todo el día");
    n0_agenda_hecho(&a, d + 7 * H + 60, N0_INTENTO_BIEN, true);
    COMPRUEBA(apagado(&a, d + 7 * H + 60, d + 7 * H + 60) == 24 * H - 60, "hecha, hasta mañana");
    COMPRUEBA(apagado(&a, 0, 0) == -1, "sin hora no hay despertador");
    n0_agenda_ahora_t h = {d + 7 * H - 300, DESF, d - H, false, g_plan};
    COMPRUEBA(n0_agenda_pronto_s(&h) == 300, "cinco minutos antes, se sigue durmiendo");
    h.ahora_s = d + 7 * H + 1;
    COMPRUEBA(n0_agenda_pronto_s(&h) == 0, "y pasada la hora, no");
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_HORA, 0);
    COMPRUEBA(apagado(&a, d, 0) == -1, "si no se quiere, no se despierta");

    // Quitada, nada: ni al enchufar.
    g_plan = n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_SOLA, 0);
    memset(&a, 0, sizeof(a));
    n0_agenda_carga(&a, true);
    COMPRUEBA(!toca(&a, t, 0, true) && faltan(&a, t, 0, true) == -1 && apagado(&a, t, 0) == -1, "quitada, y sigue sola");
    g_plan = N0_SINC_DE_FABRICA;

    // Los valores dan la vuelta sin pasar por ninguno que no valga, y todos dicen algo.
    for (int k = 0; k < N0_SINC__N; k++) {
        const n0_sinc_campo_t c = (n0_sinc_campo_t)k;
        const uint8_t ini = n0_sinc_valor(N0_SINC_DE_FABRICA, c);
        uint8_t v = ini;
        int vueltas = 0;
        do {
            char s[20];
            n0_sinc_dice(s, sizeof(s), n0_sinc_con(g_plan, c, v), c);
            COMPRUEBA(n0_sinc_vale(c, v) && s[0] && n0_sinc_valor(n0_sinc_con(g_plan, c, v), c) == v, "%d no vale en %d", v, k);
            v = n0_sinc_otro(c, v);
        } while (v != ini && ++vueltas < 70);
        COMPRUEBA(v == ini && vueltas >= 1, "el %d no da la vuelta", k);
        COMPRUEBA(n0_sinc_valor(n0_sinc_con(g_plan, c, 200), c) == ini, "uno que no vale es el de fábrica");
    }
    COMPRUEBA(n0_sinc_valor(0x05020101u, N0_SINC_HORA) == 5 && n0_sinc_minuto(0x05020101u) == 300, "lo guardado por la 0.9.22 se lee");
    char s[20];
    g_plan = n0_sinc_con(n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_MINUTO, 5), N0_SINC_HORA, 1);
    n0_sinc_dice(s, sizeof(s), g_plan, N0_SINC_HORA);
    COMPRUEBA(!strcmp(s, "A la 1:05") && n0_sinc_valor(g_plan, N0_SINC_SOLA) == 1 && (int)g_plan > 0, "%s", s);
    g_plan = N0_SINC_DE_FABRICA;
}
#undef H
#undef DESF

// --- El techo de inactividad y el absoluto -----------------------------------
//
// El 20-12-2026 el techo pasó a ser DE INACTIVIDAD: lo reinicia cada pulsación.
// Eso arregla un aparato que se dormía a mitad de escribir una palabra, y abre
// la puerta a un aparato que no se duerme nunca, que es el fallo que este
// fichero existe para impedir. Lo que la cierra es el techo absoluto, y estas
// dos pruebas son las que dicen que sigue cerrada.
static void test_pulsar_aplaza_el_techo(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    n0_cerrojo_pedir(&a, "entrada", 10000);

    // Casi en el techo, se pulsa, y el reloj vuelve a empezar.
    avanzar_ms(N0_TECHO_DESPERTAR_MS - 1000);
    n0_arbitro_actividad(&a);
    n0_cerrojo_pedir(&a, "entrada", 10000);
    avanzar_ms(2000);
    n0_decision_t d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_SEGUIR, "pulsar aplaza el techo, salió %s", n0_decision_str(d));

    // Y sin pulsar más, se duerme igual.
    avanzar_ms(N0_TECHO_DESPERTAR_MS + 1);
    d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA, "sin pulsar se duerme a la fuerza, salió %s",
              n0_decision_str(d));
}

static void test_pulsar_sin_parar_no_hace_eterno_el_despertar(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    uint64_t desde = g_us;

    // Una tecla atascada en un bolso: señal de vida cada segundo, para siempre.
    // Tiene que dormirse igual, y antes del techo absoluto más un paso.
    n0_decision_t d = N0_SEGUIR;
    int vueltas = 0;
    while (vueltas++ < 2000) {
        n0_arbitro_actividad(&a);
        n0_cerrojo_pedir(&a, "entrada", 10000);
        avanzar_ms(1000);
        d = n0_arbitro_evaluar(&a);
        if (d != N0_SEGUIR) break;
    }
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA,
              "pulsando sin parar se acaba durmiendo a la fuerza, salió %s",
              n0_decision_str(d));
    uint32_t ms = (uint32_t)((g_us - desde) / 1000u);
    COMPRUEBA(ms <= N0_TECHO_ABSOLUTO_MS + 1000,
              "y dentro del techo absoluto: %u ms de %u", ms, (unsigned)N0_TECHO_ABSOLUTO_MS);

    // La contabilidad tiene que contar la VIGILIA, no lo que se llevaba quieto.
    n0_arbitro_dormir(&a, d);
    COMPRUEBA(c.ms_despierto_peor >= N0_TECHO_ABSOLUTO_MS - 2000,
              "la contabilidad apunta la vigilia entera: %u ms", c.ms_despierto_peor);
    COMPRUEBA(c.veces_sobre_techo == 1, "y una vez sobre el techo absoluto");
}

// Una sesión de uso normal NO es un fallo de nadie, y la contabilidad no debe
// contarla como si alguien se hubiera quedado un cerrojo.
static void test_una_sesion_normal_no_cuenta_como_sobre_el_techo(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);

    // Treinta pulsaciones a un segundo: treinta segundos de uso, el doble del
    // techo de inactividad viejo.
    for (int i = 0; i < 30; i++) {
        n0_arbitro_actividad(&a);
        n0_cerrojo_pedir(&a, "entrada", 10000);
        avanzar_ms(1000);
        COMPRUEBA(n0_arbitro_evaluar(&a) == N0_SEGUIR, "pulsación %d: sigue despierto", i);
    }
    avanzar_ms(N0_TECHO_DESPERTAR_MS + 1);
    n0_decision_t d = n0_arbitro_evaluar(&a);
    n0_arbitro_dormir(&a, d);
    COMPRUEBA(c.veces_sobre_techo == 0,
              "usar el aparato treinta segundos no es pasarse del techo");
}

// «No me interrumpas» aplaza el techo de inactividad y NO el absoluto. Si esto
// falla, un campo de texto abierto es un aparato que no se duerme nunca.
static void test_sin_interrumpir_no_vence_al_absoluto(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    uint64_t desde = g_us;
    n0_arbitro_sin_interrumpir(&a, true);

    // Nadie pulsa nada, nadie pide cerrojos: solo hay un campo abierto. Pasado
    // el techo de inactividad por mucho, tiene que seguir despierto.
    avanzar_ms(N0_TECHO_DESPERTAR_MS * 4);
    n0_decision_t d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_SEGUIR, "con un campo abierto no se duerme por inactividad, salió %s",
              n0_decision_str(d));

    // Y aun así, el absoluto manda.
    int vueltas = 0;
    while ((d = n0_arbitro_evaluar(&a)) == N0_SEGUIR && vueltas++ < 2000) avanzar_ms(1000);
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA,
              "el techo absoluto manda sobre el campo abierto, salió %s", n0_decision_str(d));
    uint32_t ms = (uint32_t)((g_us - desde) / 1000u);
    COMPRUEBA(ms <= N0_TECHO_ABSOLUTO_MS + 1000,
              "y dentro del absoluto: %u ms de %u", ms, (unsigned)N0_TECHO_ABSOLUTO_MS);

    // Al cerrarse el campo, el techo de inactividad vuelve a valer en el acto.
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    n0_arbitro_sin_interrumpir(&a, true);
    avanzar_ms(N0_TECHO_DESPERTAR_MS * 4);
    COMPRUEBA(n0_arbitro_evaluar(&a) == N0_SEGUIR, "sigue despierto con el campo abierto");
    n0_arbitro_sin_interrumpir(&a, false);
    d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA,
              "cerrado el campo se duerme ya, salió %s", n0_decision_str(d));
}

// Y no se hereda: un despertar nuevo empieza sin nadie pidiendo nada.
static void test_sin_interrumpir_no_se_hereda(void) {
    n0_contabilidad_t c;
    memset(&c, 0, sizeof(c));
    n0_arbitro_t a;
    n0_arbitro_init(&a, &c, reloj);
    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    n0_arbitro_sin_interrumpir(&a, true);
    n0_arbitro_dormir(&a, N0_DORMIR_PROFUNDO);

    n0_arbitro_despertar(&a, N0_DESPERTAR_BOTON);
    avanzar_ms(N0_TECHO_DESPERTAR_MS + 1);
    n0_decision_t d = n0_arbitro_evaluar(&a);
    COMPRUEBA(d == N0_DORMIR_A_LA_FUERZA,
              "el despertar nuevo no hereda «no me interrumpas», salió %s",
              n0_decision_str(d));
}

// --- La prueba exhaustiva ----------------------------------------------------
//
// Miles de secuencias aleatorias de eventos. El invariante tiene que
// cumplirse en TODAS: el aparato acaba durmiendo, y nunca despierto más del
// techo.
static void test_exhaustiva(void) {
    int secuencias = 0, forzados = 0, sobre_techo = 0;
    uint32_t peor_ms = 0;

    for (int it = 0; it < 4000; it++) {
        n0_contabilidad_t c;
        memset(&c, 0, sizeof(c));
        n0_arbitro_t a;
        n0_arbitro_init(&a, &c, reloj);
        a.bateria_pct = (int)azar(101);

        n0_causa_t causa = (n0_causa_t)azar(N0_DESPERTAR__MAX);
        if (!n0_arbitro_despertar(&a, causa)) {
            // Racionado: vuelve a dormir sin hacer nada, que también cuenta.
            n0_arbitro_dormir(&a, N0_DORMIR_PROFUNDO);
            COMPRUEBA(a.estado == N0_ENERGIA_PROFUNDO, "racionado: duerme igual");
            secuencias++;
            continue;
        }

        // Una secuencia aleatoria de peticiones, sueltas y pasos de tiempo.
        int pasos = (int)azar(30) + 1;
        for (int p = 0; p < pasos; p++) {
            switch (azar(5)) {
                case 0: n0_cerrojo_pedir(&a, "listas", azar(40000) + 1); break;
                case 1: n0_cerrojo_pedir(&a, "sinc", azar(40000) + 1); break;
                case 2: n0_cerrojo_soltar(&a, (int)azar(N0_MAX_CERROJOS)); break;
                case 3: n0_cerrojos_soltar_de(&a, azar(2) ? "listas" : "sinc"); break;
                default: avanzar_ms(azar(6000)); break;
            }
            n0_decision_t d = n0_arbitro_evaluar(&a);
            if (d != N0_SEGUIR) break;
        }

        // Pase lo que pase, se insiste hasta que duerma. Y tiene que dormir.
        int vueltas = 0;
        n0_decision_t d;
        while ((d = n0_arbitro_evaluar(&a)) == N0_SEGUIR) {
            avanzar_ms(1000);
            if (++vueltas > 100) break;
        }
        COMPRUEBA(d != N0_SEGUIR, "iteración %d: el árbitro no llegó a dormir nunca", it);

        uint32_t ms = (uint32_t)((g_us - a.vigilia_us) / 1000u);
        if (ms > peor_ms) peor_ms = ms;
        n0_arbitro_dormir(&a, d);

        COMPRUEBA(a.estado != N0_ENERGIA_ACTIVO, "iteración %d: quedó activo tras dormir", it);
        COMPRUEBA(n0_cerrojos_vivos(&a) == 0,
                  "iteración %d: quedaron cerrojos tras dormir", it);
        if (d == N0_DORMIR_A_LA_FUERZA) {
            forzados++;
            COMPRUEBA(c.ultimo_culpable[0] != 0,
                      "iteración %d: sueño forzado sin culpable con nombre", it);
        }
        if (ms >= N0_TECHO_DESPERTAR_MS) sobre_techo++;
        secuencias++;
        avanzar_ms(azar(1000));
    }

    printf("  exhaustiva: %d secuencias, %d sueños forzados, %d sobre el techo, peor %u ms\n",
           secuencias, forzados, sobre_techo, peor_ms);
    // El techo es un techo: nadie puede pasarse de él más de un paso de reloj.
    COMPRUEBA(peor_ms <= N0_TECHO_DESPERTAR_MS + 6000,
              "nadie se pasa del techo más de un paso de reloj: peor %u ms", peor_ms);
}

int main(void) {
    printf("pruebas del árbitro de sueño\n");
    test_cerrojo_no_impide_dormir();
    test_pulsar_aplaza_el_techo();
    test_pulsar_sin_parar_no_hace_eterno_el_despertar();
    test_una_sesion_normal_no_cuenta_como_sobre_el_techo();
    test_sin_interrumpir_no_vence_al_absoluto();
    test_sin_interrumpir_no_se_hereda();
    test_caducidad();
    test_soltar_por_dueno();
    test_movimiento_racionado();
    test_suelo_de_bateria_y_espera();
    test_agenda();
    test_agenda_elegida();
    test_exhaustiva();
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos == 0 ? 0 : 1;
}

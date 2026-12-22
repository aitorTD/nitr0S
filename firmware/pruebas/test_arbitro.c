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

static void test_agenda(void) {
    const int32_t H = 3600, DESF = 3600;
    const int64_t dia = 20000ll * 86400 - DESF;  // medianoche de pared
    n0_agenda_t a;
    memset(&a, 0, sizeof(a));
    int64_t ultima = dia - 5 * H;

    // Una semana con red, mirando cada minuto: una al día y a las siete.
    int veces = 0;
    for (int64_t t = dia; t < dia + 7 * 86400; t += 60) {
        COMPRUEBA(n0_agenda_faltan_s(&a, t, DESF, ultima) <= 86400, "nunca más de un día");
        if (!n0_agenda_toca(&a, t, DESF, ultima)) continue;
        COMPRUEBA((t - dia) % 86400 == 7 * H, "a las siete en punto");
        n0_agenda_hecho(&a, t, DESF);
        ultima = t;
        veces++;
    }
    COMPRUEBA(veces == 7, "siete días, %d veces", veces);

    // Sin red: tres intentos en el día, separados, y el despertador salta al día siguiente.
    int64_t d8 = dia + 7 * 86400, antes = 0;
    veces = 0;
    for (int64_t t = d8; t < d8 + 86400; t += 60) {
        if (!n0_agenda_toca(&a, t, DESF, ultima)) continue;
        COMPRUEBA(!antes || t - antes >= N0_MANANA_REINTENTO_S, "separados");
        n0_agenda_hecho(&a, t, DESF);
        antes = t;
        veces++;
    }
    COMPRUEBA(veces == N0_MANANA_INTENTOS, "tres intentos y no %d", veces);
    COMPRUEBA(n0_agenda_faltan_s(&a, d8 + 12 * H, DESF, ultima) == 19 * H, "hasta mañana a las siete");

    // Sincronizar a mano a las ocho ya vale por la de la mañana; a las seis, no.
    int64_t d9 = d8 + 86400;
    COMPRUEBA(!n0_agenda_toca(&a, d9 + 9 * H, DESF, d9 + 8 * H), "ya se hizo a mano");
    n0_agenda_hecho(&a, d9 + 6 * H, DESF);
    COMPRUEBA(n0_agenda_toca(&a, d9 + 7 * H, DESF, d9 + 6 * H), "la de las seis no es la de la mañana");

    // El cargador: una vez al enchufar, y no por seguir enchufado.
    memset(&a, 0, sizeof(a));
    int64_t t = d9 + 20 * H;
    n0_agenda_hecho(&a, t - H, DESF);
    n0_agenda_carga(&a, true);
    COMPRUEBA(n0_agenda_toca(&a, t, DESF, t - H), "al enchufar");
    COMPRUEBA(n0_agenda_toca(&a, 0, DESF, 0), "y sin hora también");
    n0_agenda_hecho(&a, t, DESF);
    n0_agenda_carga(&a, true);
    COMPRUEBA(!n0_agenda_toca(&a, t + 5 * H - 60 * 60, DESF, t), "no se repite enchufado");
    n0_agenda_carga(&a, false);
    n0_agenda_carga(&a, true);
    COMPRUEBA(!n0_agenda_toca(&a, t + 60, DESF, t), "ni con un cargador que entra y sale");
    COMPRUEBA(n0_agenda_toca(&a, t + N0_CARGA_HUECO_S, DESF, t), "pasado el cuarto de hora, sí");
    n0_agenda_carga(&a, false);
    COMPRUEBA(!n0_agenda_toca(&a, t + N0_CARGA_HUECO_S, DESF, t), "y al desenchufar se olvida");
    COMPRUEBA(n0_agenda_faltan_s(&a, 0, DESF, 0) == -1, "sin hora no hay despertador");
}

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
    test_exhaustiva();
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos == 0 ? 0 : 1;
}

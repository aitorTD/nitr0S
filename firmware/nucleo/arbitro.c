#include "arbitro.h"

#include <stdio.h>
#include <string.h>

#define SUELO_BATERIA_PCT 20
#define SUELO_BATERIA_CARGANDO_PCT 10

const char *n0_causa_str(n0_causa_t c) {
    switch (c) {
        case N0_DESPERTAR_ARRANQUE: return "arranque";
        case N0_DESPERTAR_BOTON: return "botón";
        case N0_DESPERTAR_TEMPORIZADOR: return "temporizador";
        case N0_DESPERTAR_MOVIMIENTO: return "movimiento";
        case N0_DESPERTAR_CARGA: return "carga";
        case N0_DESPERTAR_FALLO: return "fallo";
        case N0_DESPERTAR__MAX: break;
    }
    return "?";
}

const char *n0_decision_str(n0_decision_t d) {
    switch (d) {
        case N0_SEGUIR: return "seguir despierto";
        case N0_DORMIR_LIGERO: return "sueño ligero";
        case N0_DORMIR_PROFUNDO: return "sueño profundo";
        case N0_DORMIR_A_LA_FUERZA: return "sueño forzado";
    }
    return "?";
}

static uint64_t ahora(const n0_arbitro_t *a) { return a->ahora_us ? a->ahora_us() : 0; }

void n0_arbitro_init(n0_arbitro_t *a, n0_contabilidad_t *cont, uint64_t (*ahora_us)(void)) {
    memset(a, 0, sizeof(*a));
    a->cont = cont;
    a->ahora_us = ahora_us;
    a->techo_ms = N0_TECHO_DESPERTAR_MS;
    a->techo_absoluto_ms = N0_TECHO_ABSOLUTO_MS;
    a->estado = N0_ENERGIA_PROFUNDO;
    a->bateria_pct = 100;
}

bool n0_arbitro_despertar(n0_arbitro_t *a, n0_causa_t causa) {
    uint64_t t = ahora(a);
    a->estado = N0_ENERGIA_ACTIVO;
    a->causa_actual = causa;
    a->despierto_desde_us = t;
    a->vigilia_us = t;
    a->sin_interrumpir = false;  // no se hereda del despertar anterior
    a->ultimo_caducado[0] = 0;  // la culpa no se hereda del despertar anterior
    if (a->cont && causa < N0_DESPERTAR__MAX) a->cont->despertares[causa]++;

    if (causa == N0_DESPERTAR_MOVIMIENTO && a->cont) {
        // Ventana deslizante sencilla: se reinicia al cumplirse.
        if (t - a->cont->ventana_desde_us > (uint64_t)N0_MOVIMIENTO_VENTANA_MS * 1000u) {
            a->cont->ventana_desde_us = t;
            a->cont->movimiento_en_ventana = 0;
        }
        a->cont->movimiento_en_ventana++;
        if (a->cont->movimiento_en_ventana > N0_MOVIMIENTO_MAX) {
            // Racionado: el IMU en un bolsillo puede dispararse todo el día.
            return false;
        }
    }
    return true;
}

void n0_arbitro_actividad(n0_arbitro_t *a) {
    // No se deja pasar del absoluto: si ya se agotó, reiniciar el reloj de la
    // inactividad solo serviría para esconder que hay que dormir.
    uint64_t t = ahora(a);
    if (t - a->vigilia_us >= (uint64_t)a->techo_absoluto_ms * 1000u) return;
    a->despierto_desde_us = t;
}

void n0_arbitro_sin_interrumpir(n0_arbitro_t *a, bool si) { a->sin_interrumpir = si; }

static void limpiar_caducados(n0_arbitro_t *a) {
    uint64_t t = ahora(a);
    for (int i = 0; i < N0_MAX_CERROJOS; i++) {
        if (!a->cerrojos[i].usado || t < a->cerrojos[i].caduca_us) continue;
        // Caducar NO es lo mismo que soltar: soltar es devolverlo, caducar es
        // que el sistema tuvo que quitárselo. Se guarda el nombre para poder
        // atribuir el sueño forzado aunque el cerrojo ya no esté vivo.
        snprintf(a->ultimo_caducado, sizeof(a->ultimo_caducado), "%s", a->cerrojos[i].dueno);
        a->cerrojos[i].usado = false;
    }
}

int n0_cerrojo_pedir(n0_arbitro_t *a, const char *dueno, uint32_t ms) {
    limpiar_caducados(a);
    // La caducidad se acota al techo del despertar: pedir más no sirve de
    // nada, porque el árbitro va a dormir igual al llegar al techo.
    if (ms == 0 || ms > a->techo_ms) ms = a->techo_ms;
    for (int i = 0; i < N0_MAX_CERROJOS; i++) {
        if (a->cerrojos[i].usado) continue;
        n0_cerrojo_t *c = &a->cerrojos[i];
        c->usado = true;
        c->pedido_us = ahora(a);
        c->caduca_us = c->pedido_us + (uint64_t)ms * 1000u;
        snprintf(c->dueno, sizeof(c->dueno), "%s", dueno ? dueno : "anónimo");
        return i;
    }
    return -1;
}

void n0_cerrojo_soltar(n0_arbitro_t *a, int h) {
    if (h >= 0 && h < N0_MAX_CERROJOS) a->cerrojos[h].usado = false;
}

void n0_cerrojos_soltar_de(n0_arbitro_t *a, const char *dueno) {
    for (int i = 0; i < N0_MAX_CERROJOS; i++)
        if (a->cerrojos[i].usado && strcmp(a->cerrojos[i].dueno, dueno) == 0)
            a->cerrojos[i].usado = false;
}

int n0_cerrojos_vivos(n0_arbitro_t *a) {
    limpiar_caducados(a);
    int n = 0;
    for (int i = 0; i < N0_MAX_CERROJOS; i++)
        if (a->cerrojos[i].usado) n++;
    return n;
}

// El cerrojo que lleva más tiempo pedido: es a quien se culpa de un sueño
// forzado, porque es el que más probablemente se ha quedado colgado.
static const char *mas_viejo(n0_arbitro_t *a) {
    const n0_cerrojo_t *v = NULL;
    for (int i = 0; i < N0_MAX_CERROJOS; i++) {
        if (!a->cerrojos[i].usado) continue;
        if (!v || a->cerrojos[i].pedido_us < v->pedido_us) v = &a->cerrojos[i];
    }
    if (v) return v->dueno;
    // Sin cerrojos vivos: el culpable es quien dejó caducar el suyo. Un sueño
    // forzado sin culpable con nombre es un sueño forzado que no se puede
    // arreglar, así que esta rama no es un adorno.
    if (a->ultimo_caducado[0]) return a->ultimo_caducado;
    return "nadie";
}

n0_decision_t n0_arbitro_evaluar(n0_arbitro_t *a) {
    limpiar_caducados(a);
    uint64_t t = ahora(a);
    uint64_t quieto_ms = (t - a->despierto_desde_us) / 1000u;
    uint64_t vigilia_ms = (t - a->vigilia_us) / 1000u;

    // EL ORDEN DE ESTAS CUATRO LÍNEAS ES EL INVARIANTE, y se lee de arriba
    // abajo como una jerarquía de quién manda sobre quién.
    //
    // 1. El techo ABSOLUTO manda sobre todo. No lo reinicia nada, y por eso es
    //    él —y no ningún otro— el que sostiene «siempre se vuelve a dormir».
    if (vigilia_ms >= a->techo_absoluto_ms) return N0_DORMIR_A_LA_FUERZA;

    // 2. «No me interrumpas» manda sobre el resto, incluido el caso de no tener
    //    cerrojos ninguno. Eso es a propósito y es la diferencia con un
    //    cerrojo: un cerrojo dice «tengo trabajo», y si se acaba el trabajo se
    //    duerme; esto dice «si duermes se PIERDE algo», y eso no se acaba
    //    porque nadie pulse. Lo único que lo vence es la línea de arriba.
    if (a->sin_interrumpir) return N0_SEGUIR;

    // 3. El techo de INACTIVIDAD: nadie ha pulsado en todo este rato y nadie ha
    //    dicho que haya nada a medias, así que un cerrojo vivo aquí es
    //    indistinguible de uno olvidado.
    if (quieto_ms >= a->techo_ms) return N0_DORMIR_A_LA_FUERZA;

    // 4. Y por fin los cerrojos.
    if (n0_cerrojos_vivos(a) > 0) return N0_SEGUIR;

    // Sin cerrojos: dormir. Ligero solo si se espera algo enseguida, que hoy
    // es únicamente mientras carga.
    if (a->causa_actual == N0_DESPERTAR_CARGA) return N0_DORMIR_LIGERO;
    return N0_DORMIR_PROFUNDO;
}

void n0_arbitro_dormir(n0_arbitro_t *a, n0_decision_t d) {
    if (d == N0_SEGUIR) return;
    // La contabilidad va con la VIGILIA, no con lo que se lleva quieto: lo que
    // gasta batería es haber estado encendido, no haber estado sin pulsar.
    uint32_t ms = (uint32_t)((ahora(a) - a->vigilia_us) / 1000u);

    if (a->cont) {
        a->cont->ms_despierto_total += ms;
        if (ms > a->cont->ms_despierto_peor) a->cont->ms_despierto_peor = ms;
        // Contra el ABSOLUTO, no contra el de inactividad. Una sesión larga de
        // uso pasa de los quince segundos a propósito y no es un fallo de
        // nadie; contarla aquí convertiría este número en «veces que alguien
        // usó el aparato», que no sirve para diagnosticar nada.
        if (ms >= a->techo_absoluto_ms) a->cont->veces_sobre_techo++;
        if (d == N0_DORMIR_A_LA_FUERZA) {
            a->cont->suenos_forzados++;
            // Un sueño forzado SIN culpable con nombre es un sueño forzado que
            // no se puede arreglar.
            snprintf(a->cont->ultimo_culpable, sizeof(a->cont->ultimo_culpable), "%s", mas_viejo(a));
        }
    }

    // Se sueltan TODOS los cerrojos: al dormir no queda nadie esperando.
    for (int i = 0; i < N0_MAX_CERROJOS; i++) a->cerrojos[i].usado = false;
    a->estado = (d == N0_DORMIR_LIGERO) ? N0_ENERGIA_LIGERO : N0_ENERGIA_PROFUNDO;
}

bool n0_arbitro_puede_sincronizar(const n0_arbitro_t *a) {
    // Por debajo del suelo no se enciende la radio: hay que reservar para
    // pintar una pantalla y dormir. Cargando, el suelo baja.
    int suelo = (a->causa_actual == N0_DESPERTAR_CARGA) ? SUELO_BATERIA_CARGANDO_PCT
                                                        : SUELO_BATERIA_PCT;
    if (a->bateria_pct < suelo) return false;
    return a->cont == NULL || a->cont->fallos_sinc_seguidos < N0_FALLOS_ANTES_DE_ESPERA;
}

void n0_arbitro_sinc_resultado(n0_arbitro_t *a, bool ok) {
    if (!a->cont) return;
    if (ok) {
        a->cont->fallos_sinc_seguidos = 0;
    } else if (a->cont->fallos_sinc_seguidos < 0xFFFFFFFFu) {
        a->cont->fallos_sinc_seguidos++;
    }
}

uint32_t n0_arbitro_espera_ms(const n0_arbitro_t *a) {
    // Espera creciente a partir del quinto fallo, acotada a una hora: otro
    // reintento inmediato solo gasta batería.
    if (!a->cont || a->cont->fallos_sinc_seguidos < N0_FALLOS_ANTES_DE_ESPERA) return 0;
    uint32_t extra = a->cont->fallos_sinc_seguidos - N0_FALLOS_ANTES_DE_ESPERA;
    if (extra > 10) extra = 10;
    uint32_t ms = 60000u << (extra > 5 ? 5 : extra);
    return ms > 3600000u ? 3600000u : ms;
}

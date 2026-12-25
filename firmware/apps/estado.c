// App Estado y diagnóstico: lo que queda de Ajustes.
//
// Es la prueba de que las apps son pantallas igual que lo es el sistema: en
// vez de un caso especial tallado en C, es una app con cinco capacidades.
//
// Tiene DOS pantallas: la de estado y el editor de teclas. No son dos apps
// porque el editor no se abre desde el inicio, se abre desde aquí, y porque
// comparte la arena: el borrador del mapa de teclas vive en ella.
#include <stdio.h>
#include <string.h>

#include "../nucleo/almacen.h"
#include "../nucleo/app.h"
#include "../nucleo/clima.h"
#include "../nucleo/elegir.h"
#include "../nucleo/render.h"
#include "../nucleo/teclado.h"
#include "../nucleo/trozos.h"
#include "cambios.h"
#include "registro.h"

// LAS FILAS DE AJUSTES. Solo existen las que este aparato tiene: en el navegador no hay
// radio ni teclas, y una fila que no hace nada al elegirla es peor que una que falta.
//
// La lista se arma AQUÍ y en ningún otro sitio. Antes se contaban por un lado y se
// pintaban por otro, y hubo filas fantasma: se podían elegir y no se veían.
typedef enum {
    F_WIFI, F_SINCRONIZAR, F_BATERIA, F_PANTALLA, F_TIENDA, F_ESTADISTICAS, F_RELOJ, F_TECLAS,
    F_TECLADOS, F_VERSION, F_FALLO, F__N
} fila_t;

static bool hay_wifi(const n0_ctx_t *c) { return c->sv->wifi_estado != NULL; }

static int16_t filas(const n0_ctx_t *c, uint8_t out[F__N]) {
    const n0_servicios_t *sv = c->sv;
    int16_t n = 0;
    if (hay_wifi(c)) out[n++] = F_WIFI;
    out[n++] = F_SINCRONIZAR;
    out[n++] = F_BATERIA;
    if (sv->gusto) out[n++] = F_PANTALLA;
    if (sv->gusto) out[n++] = F_TIENDA;
    out[n++] = F_ESTADISTICAS;
    out[n++] = F_RELOJ;
    if (sv->teclas_leer) out[n++] = F_TECLAS;
    if (sv->gusto) out[n++] = F_TECLADOS;
    // El último fallo va dentro de Versión. Donde no la hay, aquí: diez filas es lo que cabe.
    out[n++] = sv->fw_estado ? F_VERSION : F_FALLO;
    return n;
}

// --- La pantalla de la versión ---
enum { FW_ESTA = 0, FW_NUEVA, FW_NOTAS, FW_ANTERIOR, FW_FALLO, FW__N };

// --- La pantalla del wifi ----------------------------------------------------
//
// Cuántas redes se enseñan. Diez y no todas las que haya: en un bloque de
// pisos se oyen treinta, y veinte de ellas son del vecino y no se van a elegir
// nunca. Se quedan las diez que mejor se oyen, que son las que pueden ser la
// tuya.
#define WIFI_MAX 14
#define WIFI_INTERRUPTOR 0
#define WIFI_BUSCAR 1
#define WIFI_RED0 2

// LAS FILAS DEL EDITOR, Y POR QUÉ SON LA MITAD QUE ANTES.
//
// La primera versión daba una fila a cada cosa que se puede cambiar: dos por
// tecla (corta y larga) y tres por combinación (las dos teclas y la acción).
// Veinticinco filas, tres páginas. El autor lo probó y dijo las dos cosas que
// estaban mal: «no me entero de cuál es cuál» y «hay muchas opciones».
//
// Son el mismo problema. Con veinticinco filas hay que paginar, y paginando
// no se ve el mapa: se ven trozos. Ahora cada tecla es UNA fila que enseña lo
// que hace al pulsarla y al mantenerla, y cada combinación es UNA fila que
// enseña las dos teclas y lo que hacen. Doce filas, una página, el mapa
// entero a la vez.
//
// Lo segundo —cuál es cuál— no se arregla con rótulos, porque las teclas de
// este aparato no llevan nada escrito y además su posición es una suposición
// (diseno/botones-del-aparato.md). Se arregla dejando que la pulses: eso es la
// primera fila.
#define EDIT_IDENT 0
#define EDIT_TECLA0 1
#define EDIT_COMBO0 (EDIT_TECLA0 + N0_TECLA__MAX)
#define EDIT_FABRICA (EDIT_COMBO0 + N0_COMBOS_MAX)
#define EDIT_FILAS (EDIT_FABRICA + 1)

typedef struct {
    char bateria[40];
    char sync[48];
    char reloj[40];
    char fallo[64];

    // --- la pantalla de la batería ---
    bool bat;
    char bnivel[8], bdice[24], bgasto[16], bdura[24], btension[16];
    char bpuntos[2 * N0_NIVELES + 1];
    char bdia[N0_NIVELES / 12 + 2][12];

    // --- cómo se ve: el menú y lo que se elige en él ---
    enum { VER_NO = 0, VER_MENU, VER_TEMA, VER_INICIO, VER_APAGADO, VER_ORDEN } ver;
    int16_t vsel, tsel;  // la fila del menú y la de dentro
    char vder[3][32];
    // El orden de las apps, mientras se cambia: no se guarda hasta que se suelta la que se mueve.
    uint8_t orden[N0_MAX_APPS], puestas;
    bool cogida;
    char orotulo[40];

    // --- la pantalla de la versión ---
    bool fw;
    n0_fw_t fws;
    int16_t fwsel, fwseguro;  // la fila que ya se ha elegido una vez, o -1
    bool fwespera;            // pedido: lo siguiente es un reinicio, o que no se pudo
    char fwnota[96];
    char fwder[40];
    // Las notas del parche: qué versión se está leyendo. La primera es la que hay para ponerse,
    // si la hay y se sabe lo que trae; las demás van en el firmware (cambios.h).
    bool notas, notas_nueva;
    int16_t nsel;
    char ntitulo[48];

    // --- los teclados ---
    bool tec, tecolvidar;  // olvidar se elige dos veces
    int16_t tecsel;
    char tecder[24];

    // --- cuándo se sincroniza ---
    bool sinc;
    int16_t sincsel;
    char sincder[N0_SINC_FILAS][20];
    n0_elige_t eli;

    bool editando;
    n0_teclas_t borrador;

    // --- la pantalla del wifi ---
    bool wifi;                 // está abierta
    uint8_t west;              // n0_wifi_estado_t
    char wssid[N0_WIFI_SSID];  // la red apuntada, si hay alguna
    n0_wifi_red_t redes[WIFI_MAX];
    int16_t wn;
    int16_t wolvidar;   // la que se está a punto de olvidar, o -1
    int16_t wsel;
    char wnota[96];   // qué pasó en el último intento, para decirlo
    char wder[WIFI_MAX][28];  // el rótulo derecho de cada red
    char wtitulo[48];         // «Contraseña de MiRed», para el teclado
    bool escribiendo;         // el teclado de la contraseña está abierto
    // LA CONTRASEÑA MIENTRAS SE ESCRIBE, y en ningún otro sitio. En cuanto se
    // entrega a la plataforma esto se pone a cero: lo que queda guardado lo
    // guarda la NVS del aparato, que no se monta en ningún ordenador.
    n0_entrada_t clave;
    int16_t red_elegida;
    // Lo que se le ha pedido a la plataforma y todavía no ha vuelto. El bucle
    // del aparato lo hace fuera del plazo del manejador y vuelve a entregar el
    // MISMO evento; esto es lo que hace que al volver se recoja el resultado
    // en vez de pedirlo otra vez.
    enum { WESPERA_NO = 0, WESPERA_BUSCAR, WESPERA_CONECTAR } wespera;

    int16_t sel;        // fila en la pantalla de estado
    int16_t sel_edit;   // fila en el editor
    int16_t fpp;        // filas por página: se lo dice el núcleo antes de pintar
    char aviso[80];     // por qué no se ha guardado, si no se ha guardado

    // Los rótulos del editor se arman aquí porque el árbol de vista guarda
    // PUNTEROS, no copias: una cadena en la pila del pintado sería un puntero
    // a basura en cuanto la función vuelva.
    char izq[EDIT_FILAS][24];
    char der[EDIT_FILAS][40];

    // Lo que se está esperando que pulses, si se está esperando algo.
    // IDENT = «dime cuál es esta»; COMBO = «dime qué dos teclas son».
    enum { ESCUCHA_NO = 0, ESCUCHA_IDENT, ESCUCHA_COMBO } escuchando;
    int16_t combo_que_escucha;
} estado_t;
_Static_assert(sizeof(estado_t) <= N0_ARENA_AJUSTES, "no cabe en su arena");

// El wifi se relee al arrancar la app, mucho antes de que esté escrito. Es
// una línea de declaración para no mover doscientas de sitio.
static void releer_wifi(n0_ctx_t *c, estado_t *e);

static const char *sync_txt(n0_sync_estado_t s) {
    switch (s) {
        case N0_SYNC_NUNCA: return "Nunca";
        case N0_SYNC_AL_DIA: return "Sincronizado";
        case N0_SYNC_PENDIENTE: return "Pendiente";
        case N0_SYNC_FALLANDO: return "Error";
    }
    return "?";
}

static void queda(char *out, size_t cap, int horas) {
    if (horas >= 48) snprintf(out, cap, "%d días", horas / 24);
    else snprintf(out, cap, "%d h", horas);
}

// Lo que va a la derecha de cada fila.
static void releer(n0_ctx_t *c, estado_t *e) {
    int pct = 0, mv = 0;
    bool cargando = false;
    if (c->sv->bateria && c->sv->bateria(c, &pct, &mv, &cargando) == N0_OK) {
        const int h = c->sv->bateria_horas && !cargando ? c->sv->bateria_horas(c) : -1;
        char q[24];
        if (h >= 0) queda(q, sizeof(q), h);
        snprintf(e->bateria, sizeof(e->bateria), "%d %%%s%s", pct, cargando || h >= 0 ? " · " : "",
                 cargando ? "Cargando" : h >= 0 ? q : "");
    } else {
        snprintf(e->bateria, sizeof(e->bateria), "No disponible");
    }

    n0_sync_estado_t s = N0_SYNC_NUNCA;
    if (c->sv->sync_estado) c->sv->sync_estado(c, &s);
    snprintf(e->sync, sizeof(e->sync), "%s", sync_txt(s));

    n0_reloj_estado_t r = N0_RELOJ_FIABLE;
    if (c->sv->reloj_estado) c->sv->reloj_estado(c, &r);
    snprintf(e->reloj, sizeof(e->reloj), "%s", r == N0_RELOJ_FIABLE ? "En hora" : "Sin ajustar");

    const char *uf = NULL;
    uint32_t rein = 0;
    if (!c->sv->diag || c->sv->diag(c, &uf, &rein) != N0_OK)
        snprintf(e->fallo, sizeof(e->fallo), "Sin registro");
    else if ((uf && uf[0]) || rein)
        // El molde con (unsigned) no sobra: en xtensa uint32_t es «long unsigned int».
        snprintf(e->fallo, sizeof(e->fallo), "%s · %u reinicio%s", uf && uf[0] ? uf : "Ninguno", (unsigned)rein,
                 rein == 1 ? "" : "s");
    else
        snprintf(e->fallo, sizeof(e->fallo), "Ninguno");
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = (estado_t *)c->estado;
    memset(e, 0, sizeof(*e));
    releer(c, e);

    e->fpp = 8;  // el armazón lo corrige antes de pintar
    n0_teclas_defecto(&e->borrador);
    if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
    // Qué red hay apuntada, para poder decirlo en la fila sin entrar. Esto NO
    // enciende la radio: preguntar por el ajuste es leer la NVS.
    e->red_elegida = -1;
    if (hay_wifi(c)) releer_wifi(c, e);
    if (c->sv->fw_estado) c->sv->fw_estado(c, &e->fws);
    return N0_OK;
}

void n0_estado_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado && fpp > 0) ((estado_t *)c->estado)->fpp = fpp;
}

// --- El editor de teclas -----------------------------------------------------

// Girar un valor por su lista. Es una lista CERRADA, así que girar es todo el
// editor: no hay forma mejor de elegir entre quince cosas que quepa en esta
// pantalla.
//
// Gira en los DOS sentidos desde que las dos teclas de abajo a la izquierda
// son «izquierda» y «derecha». Con quince opciones y una sola dirección,
// pasarse de la que buscabas costaba catorce pulsaciones más; con las dos,
// una. ELEGIR sigue girando hacia delante y no se va a ninguna parte: es lo
// que queda si alguien le quita el uso a esas dos teclas desde este mismo
// editor, y quedarse sin poder cambiar un valor dentro del editor de teclas
// sería la peor forma de quedarse fuera.
static uint8_t gira_accion(uint8_t a, int sentido) {
    // N0_ACT__MAX es «sin uso» y cuenta como una opción más, así que la rueda
    // tiene N0_ACT__MAX + 1 posiciones.
    int n = (int)N0_ACT__MAX + 1;
    int v = (a >= N0_ACT__MAX) ? (int)N0_ACT__MAX : (int)a;
    return (uint8_t)(((v + sentido) % n + n) % n);
}

// QUÉ HACE MANTENER UNA TECLA. No se elige: se deduce de lo que hace al
// pulsarla, y esa es la mitad de las opciones que tenía este editor.
//
// La primera versión dejaba configurar las dos por separado, doce filas solo
// para eso, y el autor dijo que había demasiadas. Mirando para qué servían: la
// pulsación larga de una tecla de mover tiene que REPETIR —si no, bajar una
// lista larga es un suplicio—, y la de elegir y volver tiene su acción larga
// propia porque el núcleo la tiene. Fuera de ahí no había ningún caso.
//
// Lo que no puede pasar es que mantener repita algo que no se debe repetir.
// Mantener «sincronizar» encendería la radio cada 600 ms.
static uint8_t larga_de(uint8_t corta) {
    switch (corta) {
        case N0_ACT_ANTERIOR:
        case N0_ACT_SIGUIENTE:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            return corta;  // las cuatro direcciones repiten
        case N0_ACT_ELEGIR: return N0_ACT_ELEGIR_LARGO;
        case N0_ACT_ATRAS: return N0_ACT_ATRAS_LARGO;
        default:
            // Ni repite ni tiene larga propia: mantenerla no hace nada. Y como
            // corta != larga, además deja de responder al pulsar y pasa a
            // responder al soltar, que es lo correcto para algo que no se
            // repite.
            return corta >= N0_ACT__MAX ? corta : N0_ACT__MAX;
    }
}

// Lo que se lee en la fila. «(repite)» es información, no decoración: es la
// diferencia entre bajar una lista de veinte y pulsar veinte veces.
static const char *larga_nota(uint8_t corta) {
    uint8_t l = larga_de(corta);
    if (corta >= N0_ACT__MAX) return "";
    if (l == corta) return " (repetición)";
    // Que «elegir» y «volver» tengan además una acción larga propia es cosa
    // del núcleo, no se elige aquí y no cambia nada de lo que se ve. Decirlo
    // sería una palabra más por fila para no decidir nada.
    return "";
}

// ELEGIR gira el valor de la fila. Mantener ELEGIR solo sirve en las filas de
// combinación, para pedir las dos teclas; en las demás no hace nada, y no
// hacer nada es mejor que esconder ahí media pantalla de opciones.
static void cambiar(estado_t *e, int16_t fila, bool larga, int sentido) {
    if (fila >= EDIT_TECLA0 && fila < EDIT_COMBO0) {
        if (larga) return;
        int tecla = fila - EDIT_TECLA0;
        e->borrador.corta[tecla] = gira_accion(e->borrador.corta[tecla], sentido);
        e->borrador.larga[tecla] = larga_de(e->borrador.corta[tecla]);
        return;
    }
    if (fila >= EDIT_COMBO0 && fila < EDIT_FABRICA) {
        n0_combo_t *k = &e->borrador.combo[fila - EDIT_COMBO0];
        // La larga NO gira nada: pide las teclas. Girar dos teclas por
        // separado era lo que llenaba la pantalla de filas en la versión de
        // antes, y encima había que adivinar cuál era «Inferior 2».
        if (!larga) k->accion = gira_accion(k->accion, sentido);
        return;
    }
    // Restaurar fábrica no es un valor que gire: izquierda y derecha no hacen
    // nada en esa fila, y hacerla girar en los dos sentidos la convertiría en
    // dos formas distintas de hacer lo mismo sin avisar.
    if (fila == EDIT_FABRICA && !larga && sentido > 0) {
        n0_teclas_defecto(&e->borrador);
        e->aviso[0] = 0;
    }
}

// Cuántas teclas hay en la máscara, y cuál es la primera.
static int cuantas_mascara(uint32_t m) {
    int n = 0;
    for (int i = 0; i < N0_TECLA__MAX; i++)
        if (m & (1u << i)) n++;
    return n;
}
static int primera_mascara(uint32_t m, int desde) {
    for (int i = desde; i < N0_TECLA__MAX; i++)
        if (m & (1u << i)) return i;
    return -1;
}

static void armar_filas(estado_t *e) {
    snprintf(e->izq[EDIT_IDENT], sizeof(e->izq[0]), "Identificar botón");
    if (e->escuchando == ESCUCHA_IDENT)
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "Pulsa un botón");
    else if (e->der[EDIT_IDENT][0] == 0)
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "Pulsa OK");

    for (int t = 0; t < N0_TECLA__MAX; t++) {
        int f = EDIT_TECLA0 + t;
        snprintf(e->izq[f], sizeof(e->izq[0]), "%s", n0_tecla_str((n0_tecla_t)t));
        snprintf(e->der[f], sizeof(e->der[0]), "%s%s",
                 n0_accion_str((n0_accion_t)e->borrador.corta[t]),
                 larga_nota(e->borrador.corta[t]));
    }

    for (int i = 0; i < N0_COMBOS_MAX; i++) {
        const n0_combo_t *k = &e->borrador.combo[i];
        int f = EDIT_COMBO0 + i;
        snprintf(e->izq[f], sizeof(e->izq[0]), "Combinación %d", i + 1);
        if (e->escuchando == ESCUCHA_COMBO && e->combo_que_escucha == i)
            snprintf(e->der[f], sizeof(e->der[0]), "Pulsa dos a la vez");
        else if (k->a == k->b)
            // Las dos teclas iguales quieren decir que no hay combinación. Y
            // en vez de decir solo «sin usar», dice CÓMO se usa: es la única
            // cosa del editor que no se hace con ELEGIR a secas, así que la
            // pista tiene que estar justo donde hace falta.
            snprintf(e->der[f], sizeof(e->der[0]), "Mantén OK");
        else
            snprintf(e->der[f], sizeof(e->der[0]), "%s+%s · %s",
                     n0_tecla_corta((n0_tecla_t)k->a), n0_tecla_corta((n0_tecla_t)k->b),
                     n0_accion_str((n0_accion_t)k->accion));
    }

    snprintf(e->izq[EDIT_FABRICA], sizeof(e->izq[0]), "Valores de fábrica");
    snprintf(e->der[EDIT_FABRICA], sizeof(e->der[0]), "Restaurar");
}

// Llegó la pulsación en crudo que se había pedido. `m` es el mapa de bits de
// teclas; 0 quiere decir que se agotó la espera sin que nadie pulsara.
static void llego_tecla(estado_t *e, uint32_t m) {
    int modo = e->escuchando;
    e->escuchando = ESCUCHA_NO;
    if (m == 0) {
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "Pulsa OK");
        return;
    }
    if (modo == ESCUCHA_IDENT) {
        int t = primera_mascara(m, 0);
        if (cuantas_mascara(m) != 1 || t < 0) {
            snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "Pulsa solo uno");
            return;
        }
        // Y además de decirlo, LLEVA hasta su fila: lo que se quiere después
        // de saber cuál es, es cambiarla.
        snprintf(e->der[EDIT_IDENT], sizeof(e->der[0]), "%s",
                 n0_tecla_str((n0_tecla_t)t));
        e->sel_edit = (int16_t)(EDIT_TECLA0 + t);
        return;
    }
    if (modo == ESCUCHA_COMBO) {
        int i = e->combo_que_escucha;
        if (i < 0 || i >= N0_COMBOS_MAX) return;
        if (cuantas_mascara(m) != 2) {
            snprintf(e->aviso, sizeof(e->aviso),
                     "Pulsa dos botones a la vez. Han llegado %d.",
                     cuantas_mascara(m));
            return;
        }
        int a = primera_mascara(m, 0);
        int b = primera_mascara(m, a + 1);
        e->borrador.combo[i].a = (uint8_t)a;
        e->borrador.combo[i].b = (uint8_t)b;
        // Una combinación recién hecha sin acción no sirve de nada, así que si
        // no la tenía se le pone una por defecto y ya se gira si no gusta.
        if (e->borrador.combo[i].accion >= N0_ACT__MAX)
            e->borrador.combo[i].accion = N0_ACT_SINCRONIZAR;
        e->aviso[0] = 0;
    }
}

// Guardar, si se puede. Devuelve false y deja el aviso puesto si el mapa
// dejaría el aparato sin forma de manejarse.
static bool guardar(n0_ctx_t *c, estado_t *e) {
    n0_accion_t falta = N0_ACT__MAX;
    if (!n0_teclas_utilizable(&e->borrador, &falta)) {
        snprintf(e->aviso, sizeof(e->aviso),
                 "Falta un botón para «%s».",
                 n0_accion_str(falta));
        return false;
    }
    if (c->sv->teclas_fijar && c->sv->teclas_fijar(c, &e->borrador) != N0_OK) {
        snprintf(e->aviso, sizeof(e->aviso), "No se ha podido guardar.");
        return false;
    }
    e->aviso[0] = 0;
    return true;
}

// --- El wifi -----------------------------------------------------------------

static const char *fuerza_txt(uint8_t f) {
    switch (f) {
        case 3: return "Señal buena";
        case 2: return "Señal media";
        default: return "Señal débil";
    }
}

// El rótulo derecho de cada red. Dice lo que hace falta para ELEGIR una: si es
// la que ya está apuntada, si va a pedir contraseña y cómo se oye. Lo demás
// —el canal, el BSSID, los dBm— es información de técnico y no cabe.
static void armar_redes(estado_t *e) {
    for (int16_t i = 0; i < e->wn && i < WIFI_MAX; i++) {
        const n0_wifi_red_t *r = &e->redes[i];
        if (i == e->wolvidar)
            snprintf(e->wder[i], sizeof(e->wder[0]), "Mantén para borrar");
        else if (r->lejos)
            snprintf(e->wder[i], sizeof(e->wder[0]), "Guardada");
        else if (r->guardada)
            snprintf(e->wder[i], sizeof(e->wder[0]), "Guardada · %s", fuerza_txt(r->fuerza) + 7);
        else if (r->abierta)
            // Que una red sea abierta no es una comodidad, es un aviso: lo que
            // se mande por ahí lo lee cualquiera que esté cerca. Por eso se
            // dice en la fila y no después de entrar.
            snprintf(e->wder[i], sizeof(e->wder[0]), "Abierta · %s", fuerza_txt(r->fuerza));
        else
            snprintf(e->wder[i], sizeof(e->wder[0]), "%s", fuerza_txt(r->fuerza));
    }
}

// Volver a preguntar en qué estado está el wifi. No busca redes: eso enciende
// la radio y cuesta segundos, así que solo pasa cuando alguien lo pide.
static void releer_wifi(n0_ctx_t *c, estado_t *e) {
    n0_wifi_estado_t w = N0_WIFI_APAGADO;
    e->wssid[0] = 0;
    if (c->sv->wifi_estado)
        c->sv->wifi_estado(c, &w, e->wssid, (int16_t)sizeof(e->wssid));
    e->west = (uint8_t)w;
    int n = 0;
    if (c->sv->wifi_n && c->sv->wifi_n(c, &n) == N0_OK) {
        if (n > WIFI_MAX) n = WIFI_MAX;
        e->wn = (int16_t)n;
        for (int16_t i = 0; i < e->wn; i++) {
            memset(&e->redes[i], 0, sizeof(e->redes[0]));
            if (c->sv->wifi_info) c->sv->wifi_info(c, i, &e->redes[i]);
        }
    } else {
        e->wn = 0;
    }
    armar_redes(e);
}

// Cuántas filas tiene la pantalla del wifi. Con el wifi apagado es UNA: el
// interruptor. Enseñar una lista de redes debajo de un wifi apagado sería
// enseñar algo con lo que no se puede hacer nada.
static int16_t wifi_filas(const estado_t *e) {
    if (e->west == N0_WIFI_APAGADO) return 1;
    return (int16_t)(WIFI_RED0 + e->wn);
}

// Pedir que se busquen redes. Solo PIDE: ver quién hay tarda unos segundos con
// la radio encendida, y de eso se encarga quien tiene el bucle.
static n0_err_t pedir_buscar(n0_ctx_t *c, estado_t *e) {
    if (!c->sv->wifi_buscar) return N0_OK;
    e->wespera = WESPERA_BUSCAR;
    snprintf(e->wnota, sizeof(e->wnota), "Buscando redes…");
    n0_err_t r = c->sv->wifi_buscar(c);
    if (r != N0_OK) {
        e->wespera = WESPERA_NO;
        snprintf(e->wnota, sizeof(e->wnota), "No disponible");
    }
    return N0_OK;
}

// Lo que ha vuelto de una espera. Se llama ANTES que nada en el manejador,
// porque el evento que llega es el mismo que la provocó: si no se consumiera
// aquí, elegir «buscar» volvería a buscar para siempre.
static void volvio_la_espera(n0_ctx_t *c, estado_t *e) {
    int que = e->wespera;
    e->wespera = WESPERA_NO;
    releer_wifi(c, e);
    if (que == WESPERA_BUSCAR) {
        if (e->wn == 0)
            snprintf(e->wnota, sizeof(e->wnota), "Ninguna");
        else
            snprintf(e->wnota, sizeof(e->wnota), e->wn == 1 ? "%d encontrada" : "%d encontradas", (int)e->wn);
        // Dejar el cursor encima de la primera red: es lo que se va a elegir.
        if (e->wn > 0 && e->wsel < WIFI_RED0) e->wsel = WIFI_RED0;
        return;
    }
    if (que == WESPERA_CONECTAR) {
        int r = 0;
        if (c->sv->wifi_ultimo) c->sv->wifi_ultimo(c, &r);
        if (r > 0)
            // Y se dice que la radio se apaga. Si no, lo siguiente que pasa
            // —que no hay internet hasta la próxima sincronización— parece un
            // fallo, y no lo es: es cómo dura la batería.
            // SIN el nombre de la red: ya está en la fila del interruptor,
            // que está dos filas más arriba, y un SSID largo echaría de la
            // fila al texto de la izquierda.
            snprintf(e->wnota, sizeof(e->wnota), "Conectado");
        else
            snprintf(e->wnota, sizeof(e->wnota), "Contraseña incorrecta");
    }
}

// Elegir una fila de la pantalla del wifi.
static n0_err_t wifi_elegir(n0_ctx_t *c, estado_t *e) {
    if (e->wsel == WIFI_INTERRUPTOR) {
        bool encender = (e->west == N0_WIFI_APAGADO);
        if (c->sv->wifi_permitir) c->sv->wifi_permitir(c, encender);
        releer_wifi(c, e);
        e->wnota[0] = 0;
        // Encenderlo y no enseñar nada sería dejar la pantalla igual que
        // estaba. Se busca en cuanto se enciende, que es lo que se venía a
        // hacer.
        if (encender && e->west != N0_WIFI_APAGADO) return pedir_buscar(c, e);
        if (!encender) {
            e->wsel = WIFI_INTERRUPTOR;
            // Y no se deja nota: la fila del interruptor ya pone «apagado»,
            // que es exactamente lo que habría que decir.
            e->wnota[0] = 0;
        }
        return N0_OK;
    }
    if (e->west == N0_WIFI_APAGADO) return N0_OK;
    if (e->wsel == WIFI_BUSCAR) return pedir_buscar(c, e);

    int16_t i = (int16_t)(e->wsel - WIFI_RED0);
    if (i < 0 || i >= e->wn) return N0_OK;
    e->red_elegida = i;
    if (e->redes[i].abierta) {
        // Una red abierta no tiene contraseña que escribir, así que no se abre
        // el teclado para no escribir nada.
        if (!c->sv->wifi_conectar) return N0_OK;
        e->wespera = WESPERA_CONECTAR;
        snprintf(e->wnota, sizeof(e->wnota), "Conectando a %s…", e->redes[i].ssid);
        return c->sv->wifi_conectar(c, e->redes[i].ssid, "");
    }
    e->escribiendo = true;
    snprintf(e->wtitulo, sizeof(e->wtitulo), "Contraseña de %s", e->redes[i].ssid);
    // SIN MAYÚSCULA INICIAL. En una lista de la compra la primera en mayúscula
    // acierta casi siempre; en una contraseña, una mayúscula que no toca es
    // una contraseña mala y encima no se ve por qué. El teclado ya lo tenía
    // previsto, y este es el sitio donde hacía falta.
    n0_entrada_init(&e->clave, e->wtitulo, NULL, N0_WIFI_CLAVE, false);
    return N0_OK;
}

// Cerrar el teclado de la contraseña. Se llame como se llame la salida, la
// contraseña se borra de la memoria de la app: de aquí en adelante la tiene la
// plataforma, que es quien la guarda donde no se lee.
static n0_err_t cerrar_clave(n0_ctx_t *c, estado_t *e) {
    bool entrar = (e->clave.estado == N0_ENTRADA_HECHA && e->clave.n > 0);
    n0_err_t r = N0_OK;
    if (entrar && c->sv->wifi_conectar && e->red_elegida >= 0 && e->red_elegida < e->wn) {
        e->wespera = WESPERA_CONECTAR;
        snprintf(e->wnota, sizeof(e->wnota), "Conectando a %s…",
                 e->redes[e->red_elegida].ssid);
        r = c->sv->wifi_conectar(c, e->redes[e->red_elegida].ssid, e->clave.texto);
    }
    memset(&e->clave, 0, sizeof(e->clave));
    e->escribiendo = false;
    return r;
}

// La red apuntada sobre la que está el cursor, o -1.
static int16_t red_olvidable(const n0_ctx_t *c, const estado_t *e) {
    const int16_t i = (int16_t)(e->wsel - WIFI_RED0);
    if (!c->sv->wifi_olvidar || e->west == N0_WIFI_APAGADO || i < 0 || i >= e->wn) return -1;
    return e->redes[i].guardada ? i : (int16_t)-1;
}

// Olvidar pide mantener dos veces: su contraseña no se puede recuperar.
static n0_err_t olvidar_red(n0_ctx_t *c, estado_t *e) {
    const int16_t i = red_olvidable(c, e);
    if (i < 0) return N0_OK;
    if (e->wolvidar != i) {
        e->wolvidar = i;
        armar_redes(e);
        return N0_OK;
    }
    e->wolvidar = -1;
    const bool ok = c->sv->wifi_olvidar(c, e->redes[i].ssid) == N0_OK;
    snprintf(e->wnota, sizeof(e->wnota), ok ? "Red borrada" : "Error al borrar");
    releer_wifi(c, e);
    if (e->wsel >= wifi_filas(e)) e->wsel = (int16_t)(wifi_filas(e) - 1);
    return N0_OK;
}

static n0_err_t wifi_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    // PRIMERO lo que volvió, porque el evento que llega es el que la pidió.
    if (e->wespera != WESPERA_NO) {
        volvio_la_espera(c, e);
        return N0_OK;
    }
    if (e->escribiendo) {
        if (!n0_entrada_evento(&e->clave, ev)) return N0_OK;
        if (e->clave.estado != N0_ENTRADA_ESCRIBIENDO) return cerrar_clave(c, e);
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    if (ev->accion == N0_ACT_ELEGIR_LARGO) return olvidar_red(c, e);
    // Cualquier otra tecla es que no.
    if (e->wolvidar >= 0) {
        e->wolvidar = -1;
        armar_redes(e);
        if (ev->accion == N0_ACT_ATRAS) return N0_OK;
    }
    int16_t n = wifi_filas(e);
    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE:
            e->wsel = (int16_t)((e->wsel + paso) % n);
            return N0_OK;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR:
            e->wsel = (int16_t)((e->wsel - paso % n + n) % n);
            return N0_OK;
        case N0_ACT_ELEGIR:
            return wifi_elegir(c, e);
        case N0_ACT_ATRAS:
            e->wifi = false;
            return N0_OK;
        default:
            return N0_OK;
    }
}

// --- La versión --------------------------------------------------------------

static int16_t fw_filas(const estado_t *e, uint8_t out[FW__N]) {
    int16_t n = 0;
    out[n++] = FW_ESTA;
    out[n++] = FW_NUEVA;
    out[n++] = FW_NOTAS;
    if (e->fws.anterior[0]) out[n++] = FW_ANTERIOR;
    out[n++] = FW_FALLO;
    return n;
}

// Lo que trae la que aún no se ha puesto. No cabe en la arena, y solo hay unos Ajustes.
static char g_notas_nueva[N0_FIRMWARE_NOTAS];

static void abrir_notas(estado_t *e) {
    e->notas = true;
    e->nsel = 0;
    e->notas_nueva = e->fws.nueva[0] && n0_almacen_firmware_notas(g_notas_nueva);
}

static void notas_evento(estado_t *e, const n0_evento_t *ev) {
    if (ev->accion == N0_ACT_ATRAS) e->notas = false;
    else e->nsel = n0_mover_sel(e->nsel, (int16_t)(n0_cambios_n + e->notas_nueva), 1, ev->accion, (int16_t)(ev->repeat > 0 ? ev->repeat : 1));
}

static void pintar_notas(n0_vista_t *v, estado_t *e) {
    const int16_t p = n0_pantalla(v, "Notas del parche");
    const int k = e->nsel - e->notas_nueva;
    // El número a secas: el commit, que va detrás del más, no le dice nada a nadie.
    if (k < 0) {
        const char *mas = strchr(e->fws.nueva, '+');
        snprintf(e->ntitulo, sizeof(e->ntitulo), "%.*s · Sin instalar", mas ? (int)(mas - e->fws.nueva) : 32, e->fws.nueva);
    } else snprintf(e->ntitulo, sizeof(e->ntitulo), "%s · %s", n0_cambios[k].version, n0_cambios[k].fecha);
    n0_texto_titulo(v, n0_texto(v, p, k < 0 ? g_notas_nueva : n0_cambios[k].cambios, e->nsel, (int16_t)(n0_cambios_n + e->notas_nueva)), e->ntitulo);
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Más reciente");
    n0_accion(v, b, N0_ACT_DERECHA, "Más antigua");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static bool fw_se_puede(const estado_t *e, int16_t fila) {
    return (fila == FW_NUEVA && e->fws.estado == N0_FW_LISTA) ||
           (fila == FW_ANTERIOR && e->fws.anterior[0]);
}

static n0_err_t fw_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    if (e->fwespera) return N0_OK;
    if (e->notas) {
        notas_evento(e, ev);
        return N0_OK;
    }
    uint8_t fs[FW__N];
    const int16_t n = fw_filas(e, fs), paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    const int16_t seguro = e->fwseguro;
    e->fwseguro = -1;
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE:
            e->fwsel = (int16_t)((e->fwsel + paso) % n);
            return N0_OK;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR:
            e->fwsel = (int16_t)((e->fwsel - paso % n + n) % n);
            return N0_OK;
        case N0_ACT_ATRAS:
            // Con la pregunta puesta, atrás es que no.
            if (seguro < 0) e->fw = false;
            return N0_OK;
        case N0_ACT_ELEGIR:
            break;
        default:
            return N0_OK;
    }
    const int16_t cual = fs[e->fwsel];
    if (cual == FW_NOTAS) abrir_notas(e);
    if (!fw_se_puede(e, cual) || !c->sv->fw_poner) return N0_OK;
    if (seguro != cual) {
        c->sv->fw_estado(c, &e->fws);  // la corriente, la de ahora
        if (fw_se_puede(e, cual)) e->fwseguro = cual;
        return N0_OK;
    }
    if (!e->fws.corriente) return N0_OK;
    const bool ant = cual == FW_ANTERIOR;
    const n0_err_t r = c->sv->fw_poner(c, ant);
    if (r != N0_OK) return r;
    e->fwespera = true;
    snprintf(e->fwnota, sizeof(e->fwnota), "Instalando %s", ant ? e->fws.anterior : e->fws.nueva);
    return N0_OK;
}

// Si llega aquí es que no se ha reiniciado: no se pudo.
static n0_err_t al_cambiar_datos(n0_ctx_t *c, uint32_t ds) {
    (void)ds;
    estado_t *e = (estado_t *)c->estado;
    releer(c, e);
    if (!c->sv->fw_estado) return N0_OK;
    c->sv->fw_estado(c, &e->fws);
    uint8_t fs[FW__N];
    if (e->fwsel >= fw_filas(e, fs)) e->fwsel = 0;
    if (e->fwespera) {
        e->fwespera = false;
        snprintf(e->fwnota, sizeof(e->fwnota), "Error al instalar");
    }
    return N0_OK;
}

static n0_err_t pintar_version(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    (void)c;
    const n0_fw_t *f = &e->fws;
    if (e->notas) {
        pintar_notas(v, e);
        return N0_OK;
    }
    int16_t p = n0_pantalla(v, "Versión");
    if (e->fwespera) {
        n0_ocupado(v, p, e->fwnota, 0, 0);
        n0_accion(v, n0_barra(v, p), N0_ACT_ATRAS, "Espera");
        return N0_OK;
    }
    int16_t l = n0_lista(v, p, e->fwsel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "nitr0S");
    n0_fila(v, l, "Versión actual", f->esta, N0_MARCA_NINGUNA);
    const char *pregunta = f->corriente ? "OK, confirmar" : "Batería baja";
    const char *der = "Sincronizado";
    if (f->estado == N0_FW_LISTA) der = f->nueva;
    else if (f->estado == N0_FW_BAJANDO) {
        // Al encender no se baja nada, solo al sincronizar: a cero hay que decir qué hacer.
        snprintf(e->fwder, sizeof(e->fwder), "Descargando %d %%", f->bajado);
        der = f->bajado ? e->fwder : "Sincroniza para descargar";
    } else if (f->estado == N0_FW_NO_FUE) der = "Error al iniciar";
    if (e->fwnota[0]) der = e->fwnota;
    n0_fila(v, l, "Actualización",
            e->fwseguro == FW_NUEVA ? pregunta : der, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Notas del parche", NULL, N0_MARCA_NINGUNA);
    if (f->anterior[0])
        n0_fila(v, l, "Versión anterior",
                e->fwseguro != FW_ANTERIOR ? f->anterior : f->corriente ? "OK, confirmar" : "Batería baja",
                N0_MARCA_NINGUNA);
    n0_fila(v, l, "Último error", e->fallo, N0_MARCA_NINGUNA);
    uint8_t fs[FW__N];
    const int16_t cual = e->fwsel < fw_filas(e, fs) ? fs[e->fwsel] : FW_ESTA;
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    if (cual == FW_NOTAS) n0_accion(v, b, N0_ACT_ELEGIR, "Leer");
    else if (fw_se_puede(e, cual)) n0_accion(v, b, N0_ACT_ELEGIR, cual == FW_ANTERIOR ? "Restaurar" : "Instalar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// --- Cómo se ve ------------------------------------------------------------------
//
// El tema se pone en el acto, y esta misma pantalla es la muestra: por eso no hay una vista
// previa aparte. Los widgets y la pantalla de apagado se eligen de la misma lista: OK pone y
// quita, y salen en el orden en que se ponen.
//
// Las apps se ordenan en la misma rejilla del inicio. OK coge una, las direcciones se la
// llevan y OK la suelta; con Atrás se queda donde estaba. Mantener OK la quita, y se vuelve a
// poner en la App Store.

enum { V_TEMA = 0, V_INICIO, V_APPS, V_APAGADO, V_CALIBRAR, V__N };

static n0_gusto_t gusto_de(const estado_t *e) {
    return e->ver == VER_TEMA ? N0_GUSTO_TEMA : e->ver == VER_INICIO ? N0_GUSTO_INICIO : N0_GUSTO_APAGADO;
}

static int16_t ver_filas(const n0_ctx_t *c, const estado_t *e) {
    if (e->ver == VER_MENU) return c->sv->pantalla_calibrar ? V__N : V_CALIBRAR;
    return e->ver == VER_TEMA ? N0_TEMAS : N0_TROZO__N;
}

static n0_err_t orden_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    const uint8_t app = e->orden[e->tsel];
    switch (ev->accion) {
        case N0_ACT_ELEGIR:
            if (e->cogida) n0_inicio_escribir(c, e->orden);
            e->cogida = !e->cogida;
            return N0_OK;
        case N0_ACT_ELEGIR_LARGO:
            if (e->cogida) return N0_OK;
            n0_inicio_poner(c, app, false);
            e->puestas = (uint8_t)n0_inicio_leer(c, e->orden);
            if (e->tsel >= e->puestas) e->tsel = (int16_t)(e->puestas - 1);
            return N0_OK;
        case N0_ACT_ATRAS:
            if (!e->cogida) e->ver = VER_MENU;
            e->cogida = false;
            n0_inicio_leer(c, e->orden);
            for (int16_t k = 0; k < e->puestas; k++)
                if (e->orden[k] == app) e->tsel = k;
            return N0_OK;
        default: {
            const int16_t a = n0_rejilla_mover(e->tsel, e->puestas, (uint8_t)ev->accion, (int16_t)(ev->repeat > 0 ? ev->repeat : 1));
            if (e->cogida) {
                // Las de en medio se corren un sitio.
                for (int16_t k = e->tsel; k != a; k = (int16_t)(k + (a > k ? 1 : -1))) e->orden[k] = e->orden[k + (a > k ? 1 : -1)];
                e->orden[a] = app;
            }
            e->tsel = a;
            return N0_OK;
        }
    }
}

static void pintar_orden(n0_vista_t *v, estado_t *e) {
    const n0_app_t *esta = n0_apps_app(e->orden[e->tsel]);
    snprintf(e->orotulo, sizeof(e->orotulo), "%s%s", e->cogida ? "Mover " : "", esta->nombre);
    const int16_t p = n0_pantalla(v, "Aplicaciones");
    const int16_t r = n0_rejilla(v, p, e->orotulo, NULL, e->tsel);
    n0_rejilla_mueve(v, r, e->cogida);
    for (int k = 0; k < e->puestas; k++) {
        const n0_app_t *a = n0_apps_app(e->orden[k]);
        n0_celda(v, r, a->nombre, a->id, NULL, N0_MARCA_NINGUNA);
    }
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, e->cogida ? "Soltar" : "Mover");
    if (!e->cogida && n0_app_quitable(esta)) n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Quitar");
    n0_accion(v, b, N0_ACT_ATRAS, e->cogida ? "Cancelar" : "Atrás");
}

static n0_err_t ver_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    if (e->ver == VER_ORDEN) return orden_evento(c, e, ev);
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1), n = ver_filas(c, e);
    int16_t *sel = e->ver == VER_MENU ? &e->vsel : &e->tsel;
    if (e->fpp > 0 && n > e->fpp && (ev->accion == N0_ACT_ANTERIOR || ev->accion == N0_ACT_SIGUIENTE)) {
        *sel = n0_mover_sel(*sel, n, e->fpp, ev->accion, paso);
        return N0_OK;
    }
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE:
            *sel = (int16_t)((*sel + paso) % n);
            return N0_OK;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR:
            *sel = (int16_t)((*sel - paso % n + n) % n);
            return N0_OK;
        case N0_ACT_ATRAS:
            e->ver = e->ver == VER_MENU ? VER_NO : VER_MENU;
            return N0_OK;
        case N0_ACT_ELEGIR:
            break;
        default:
            return N0_OK;
    }
    if (e->ver == VER_MENU) {
        if (*sel == V_CALIBRAR) return c->sv->pantalla_calibrar(c);
        static const uint8_t A[] = {VER_TEMA, VER_INICIO, VER_ORDEN, VER_APAGADO};
        e->ver = A[*sel];
        e->tsel = 0;
        e->cogida = false;
        if (e->ver == VER_ORDEN) e->puestas = (uint8_t)n0_inicio_leer(c, e->orden);
        if (e->ver == VER_TEMA) e->tsel = (int16_t)c->sv->gusto(c, N0_GUSTO_TEMA, -1);
        return N0_OK;
    }
    const n0_gusto_t g = gusto_de(e);
    int v = e->tsel;
    // La primera fila es «ninguno»: el logotipo, o el inicio con solo las aplicaciones.
    if (g != N0_GUSTO_TEMA && v)
        v = (int)n0_trozos_cambiar((uint32_t)c->sv->gusto(c, g, -1), (n0_trozo_que_t)v,
                                   g == N0_GUSTO_INICIO ? N0_TROZOS_INICIO : N0_TROZOS_APAGADO);
    if (g == N0_GUSTO_TEMA) n0_tema_poner(c, v);
    else c->sv->gusto(c, g, v);
    return N0_OK;
}

static const char *ninguno(n0_gusto_t g) { return g == N0_GUSTO_INICIO ? "Ninguno" : "Logotipo"; }

static const char *cuales(char *out, size_t cap, n0_gusto_t g, uint32_t v) {
    uint8_t q[N0_TROZOS_APAGADO];
    const int n = n0_trozos_leer(v, q);
    const char *uno = n ? n0_trozo_nombre((n0_trozo_que_t)q[0]) : ninguno(g);
    if (n > 1) snprintf(out, cap, "%s y %d más", uno, n - 1);
    else snprintf(out, cap, "%s", uno);
    return out;
}

static n0_err_t pintar_ver(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    if (e->ver == VER_ORDEN) {
        pintar_orden(v, e);
        return N0_OK;
    }
    static const char *const SITIO[4][N0_TROZOS_APAGADO] = {
        {NULL}, {"En uso"}, {"Arriba", "Abajo"}, {"Arriba", "Centro", "Abajo"}};
    static const char *const TITULO[] = {"", "Pantalla", "Temas", "Widgets", "Pantalla de apagado"};
    static const char *const ROTULO[] = {"", "Aspecto", "Aspecto", "Escoge hasta dos", "Escoge hasta tres"};
    int16_t p = n0_pantalla(v, TITULO[e->ver]);
    // Los temas ya no caben en una página.
    const int16_t n = ver_filas(c, e), fpp = e->fpp > 0 ? e->fpp : n, sel = e->ver == VER_MENU ? e->vsel : e->tsel;
    int16_t l = n0_lista(v, p, sel, (int16_t)(sel / fpp), (int16_t)((n + fpp - 1) / fpp), N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, ROTULO[e->ver]);
    const char *ok = "Elegir";
    if (e->ver == VER_MENU) {
        uint8_t o[N0_MAX_APPS];
        snprintf(e->vder[2], sizeof(e->vder[2]), "%d", n0_inicio_leer(c, o));
        n0_fila(v, l, "Temas", n0_tema(c->sv->gusto(c, N0_GUSTO_TEMA, -1))->nombre, N0_MARCA_NINGUNA);
        for (int i = 0; i < 2; i++) {
            const n0_gusto_t g = i ? N0_GUSTO_APAGADO : N0_GUSTO_INICIO;
            n0_fila(v, l, i ? "Pantalla de apagado" : "Widgets de inicio",
                    cuales(e->vder[i], sizeof(e->vder[i]), g, (uint32_t)c->sv->gusto(c, g, -1)), N0_MARCA_NINGUNA);
            if (!i)
                n0_fila(v, l, "Aplicaciones de inicio",
                        e->vder[2], N0_MARCA_NINGUNA);
        }
        if (c->sv->pantalla_calibrar) n0_fila(v, l, "Calibrar pantalla", NULL, N0_MARCA_NINGUNA);
    } else if (e->ver == VER_TEMA) {
        const int puesto = c->sv->gusto(c, N0_GUSTO_TEMA, -1);
        for (int i = 0; i < N0_TEMAS; i++)
            n0_fila(v, l, n0_tema(i)->nombre, i == puesto ? "En uso" : NULL, N0_MARCA_NINGUNA);
        ok = "Aplicar";
    } else {
        const n0_gusto_t g = gusto_de(e);
        uint8_t q[N0_TROZOS_APAGADO];
        const int hay = n0_trozos_leer((uint32_t)c->sv->gusto(c, g, -1), q);
        n0_fila(v, l, ninguno(g), hay ? NULL : "En uso", N0_MARCA_NINGUNA);
        for (int i = 1; i < N0_TROZO__N; i++) {
            const char *donde = NULL;
            for (int k = 0; k < hay; k++)
                if (q[k] == i) donde = SITIO[hay][k];
            if (donde && i == e->tsel) ok = "Quitar";
            else if (i == e->tsel) ok = "Añadir";
            n0_fila(v, l, n0_trozo_nombre((n0_trozo_que_t)i), donde, N0_MARCA_NINGUNA);
        }
    }
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    if (n > fpp) {
        n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    }
    n0_accion(v, b, N0_ACT_ELEGIR, ok);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// --- Los teclados ---------------------------------------------------------------
//
// Con cuál se escribe en las listas y en las notas. Las contraseñas van siempre letra a letra,
// que en el diccionario no están. Ver teclado.h.
enum { T_LETRAS = 0, T_RAPIDO, T_PROPIAS, T__N };

static n0_err_t tec_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    const int16_t paso = (int16_t)((ev->repeat > 0 ? ev->repeat : 1) % T__N);
    const bool olvidar = e->tecolvidar;
    e->tecolvidar = false;
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE: e->tecsel = (int16_t)((e->tecsel + paso) % T__N); break;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR: e->tecsel = (int16_t)((e->tecsel - paso + T__N) % T__N); break;
        case N0_ACT_ATRAS:
            if (!olvidar) e->tec = false;
            break;
        case N0_ACT_ELEGIR:
            if (e->tecsel == T_PROPIAS) {
                if (olvidar) n0_pal_propias_poner("");
                else e->tecolvidar = n0_pal_propias_n() > 0;
            } else if (e->tecsel == T_LETRAS || n0_teclado_rapido_vale(c)) {
                c->sv->gusto(c, N0_GUSTO_TECLADO, e->tecsel);
            }
            break;
        default: break;
    }
    return N0_OK;
}

static n0_err_t pintar_teclados(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    const bool vale = n0_teclado_rapido_vale(c);
    const int puesto = vale ? c->sv->gusto(c, N0_GUSTO_TECLADO, -1) : T_LETRAS;
    const int16_t p = n0_pantalla(v, "Teclados"), l = n0_lista(v, p, e->tecsel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Método de escritura");
    n0_fila(v, l, "Letra a letra", puesto == T_LETRAS ? "En uso" : NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Rápido", !vale ? "Faltan botones" : puesto == T_RAPIDO ? "En uso" : NULL, N0_MARCA_NINGUNA);
    snprintf(e->tecder, sizeof(e->tecder), "%d", n0_pal_propias_n());
    n0_fila(v, l, "Palabras aprendidas", e->tecolvidar ? "OK, borrar" : e->tecder, N0_MARCA_NINGUNA);
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    if (e->tecsel != T_PROPIAS) n0_accion(v, b, N0_ACT_ELEGIR, "Usar");
    else if (n0_pal_propias_n() > 0) n0_accion(v, b, N0_ACT_ELEGIR, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// --- Cuándo se sincroniza ---------------------------------------------------------
//
// OK pasa al valor siguiente, que son listas cortas; en la hora abre un reloj. Lo mismo se cambia en el panel. Qué
// quiere decir cada cosa, en agenda.h.
static int16_t sinc_filas(n0_ctx_t *c) {
    return n0_sinc_valor((uint32_t)c->sv->gusto(c, N0_GUSTO_SINC, -1), N0_SINC_SOLA) ? 1 + N0_SINC_FILAS : 2;
}

// Que no haya red no es que Ajustes se haya roto: a la segunda lo bloqueaba.
static n0_err_t sincronizar(n0_ctx_t *c, estado_t *e) {
    if (!c->sv->sync_forzar) return N0_OK;
    const n0_err_t r = c->sv->sync_forzar(c);
    releer(c, e);
    return r == N0_ERR_ESTADO ? N0_OK : r;
}

// La hora va de 1 a 24, porque el 0 es que no hay.
static void sinc_a_las(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    const n0_elige_que_t que = n0_elige_evento(&e->eli, ev);
    if (que == N0_ELIGE_HECHO) n0_sinc_fijar(c, N0_SINC_MINUTO, (uint8_t)(e->eli.min % 60));
    if (que == N0_ELIGE_HECHO) n0_sinc_fijar(c, N0_SINC_HORA, (uint8_t)(e->eli.min < 60 ? 24 : e->eli.min / 60));
    if (que == N0_ELIGE_QUITADO) n0_sinc_fijar(c, N0_SINC_HORA, 0);
}

static n0_err_t sinc_evento(n0_ctx_t *c, estado_t *e, const n0_evento_t *ev) {
    if (e->eli.abierto) {
        sinc_a_las(c, e, ev);
        return N0_OK;
    }
    const int16_t n = sinc_filas(c), paso = (int16_t)((ev->repeat > 0 ? ev->repeat : 1) % n);
    switch (ev->accion) {
        case N0_ACT_DERECHA:
        case N0_ACT_SIGUIENTE: e->sincsel = (int16_t)((e->sincsel + paso) % n); break;
        case N0_ACT_IZQUIERDA:
        case N0_ACT_ANTERIOR: e->sincsel = (int16_t)((e->sincsel - paso + n) % n); break;
        case N0_ACT_ATRAS: e->sinc = false; break;
        case N0_ACT_ELEGIR: {
            if (e->sincsel == 0) return sincronizar(c, e);
            const n0_sinc_campo_t cual = (n0_sinc_campo_t)(e->sincsel - 1);
            const uint32_t plan = (uint32_t)c->sv->gusto(c, N0_GUSTO_SINC, -1);
            if (cual == N0_SINC_HORA) {
                const int min = n0_sinc_minuto(plan);
                n0_elige_hora(&e->eli, "Sincronizar", "Cada día, incluso apagado", "Quitar", min < 0 ? 7 * 60 : min);
                break;
            }
            n0_sinc_fijar(c, cual, n0_sinc_otro(cual, n0_sinc_valor(plan, cual)));
            break;
        }
        default: break;
    }
    return N0_OK;
}

static n0_err_t pintar_sinc(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    if (e->eli.abierto) {
        n0_elige_pintar(v, &e->eli);
        return N0_OK;
    }
    static const char *const NOMBRE[N0_SINC_FILAS] = {"Automática", "En casa", "Fuera de casa", "Todos los días"};
    const uint32_t plan = (uint32_t)c->sv->gusto(c, N0_GUSTO_SINC, -1);
    const int16_t p = n0_pantalla(v, "Sincronizar"), l = n0_lista(v, p, e->sincsel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Servidor");
    n0_fila(v, l, "Sincronizar ahora", e->sync, N0_MARCA_NINGUNA);
    for (int k = 0; k + 1 < sinc_filas(c); k++) {
        n0_sinc_dice(e->sincder[k], sizeof(e->sincder[k]), plan, (n0_sinc_campo_t)k);
        n0_fila(v, l, NOMBRE[k], e->sincder[k], N0_MARCA_NINGUNA);
    }
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ELEGIR, e->sincsel ? "Cambiar" : "Ahora");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// Atrás es de esta app mientras haya algo abierto que la necesite: el teclado
// de la contraseña, donde atrás borra una letra y mantener atrás conecta, y el
// editor de teclas, donde atrás GUARDA el borrador. Antes las dos cosas
// cerraban la app: la contraseña se perdía entera por una letra y el mapa de
// teclas se tiraba en silencio. Ver retiene_atras en app.h.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    const estado_t *e = (const estado_t *)c->estado;
    if (!e) return false;
    // En Wifi, la corta vuelve a Ajustes; la larga sigue saliendo del todo.
    if ((e->wifi || e->bat || e->fw || e->ver || e->tec || e->sinc) && a == N0_ACT_ATRAS) return true;
    return e->escribiendo || e->editando;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = (estado_t *)c->estado;

    // La pulsación en crudo que se pidió. Llega una sola vez y solo si se
    // pidió, así que no hace falta comprobar que estábamos esperándola: si no
    // lo estábamos, llego_tecla no hace nada.
    if (ev->tipo == N0_EV_TECLA) {
        llego_tecla(e, ev->arg);
        return N0_OK;
    }
    // La pantalla del wifi se lo queda TODO, y antes del corte por tipo: el
    // evento que vuelve después de buscar o de conectar es el mismo que lo
    // pidió, y tiene que llegar hasta allí para que se recoja el resultado.
    if (e->wifi) return wifi_evento(c, e, ev);
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    if (e->fw) return fw_evento(c, e, ev);
    if (e->ver) return ver_evento(c, e, ev);
    if (e->tec) return tec_evento(c, e, ev);
    if (e->sinc) return sinc_evento(c, e, ev);
    if (e->bat) {
        if (ev->accion == N0_ACT_ATRAS) e->bat = false;
        return N0_OK;
    }

    // Mientras se espera una pulsación en crudo no llega ninguna acción —el
    // aparato no las emite—, así que esto solo pasa si la espera se agotó por
    // otro lado. Se cancela y la acción sigue su camino.
    if (e->escuchando != ESCUCHA_NO) e->escuchando = ESCUCHA_NO;

    if (e->editando) {
        switch (ev->accion) {
            case N0_ACT_SIGUIENTE:
                e->sel_edit = (int16_t)((e->sel_edit + ev->repeat) % EDIT_FILAS);
                return N0_OK;
            case N0_ACT_ANTERIOR:
                e->sel_edit = (int16_t)((e->sel_edit - ev->repeat % EDIT_FILAS + EDIT_FILAS) %
                                        EDIT_FILAS);
                return N0_OK;
            case N0_ACT_IZQUIERDA:
            case N0_ACT_DERECHA:
                // Cambiar el valor de la fila sin girar la lista entera. La
                // fila de «¿Cuál es cuál?» no tiene valor que cambiar.
                if (e->sel_edit != EDIT_IDENT)
                    cambiar(e, e->sel_edit, false,
                            ev->accion == N0_ACT_DERECHA ? +1 : -1);
                return N0_OK;
            case N0_ACT_ELEGIR:
                if (e->sel_edit == EDIT_IDENT) {
                    if (!c->sv->teclas_escuchar) return N0_OK;
                    e->escuchando = ESCUCHA_IDENT;
                    return c->sv->teclas_escuchar(c);
                }
                cambiar(e, e->sel_edit, false, +1);
                return N0_OK;
            case N0_ACT_ELEGIR_LARGO:
                if (e->sel_edit >= EDIT_COMBO0 && e->sel_edit < EDIT_FABRICA) {
                    if (!c->sv->teclas_escuchar) return N0_OK;
                    e->escuchando = ESCUCHA_COMBO;
                    e->combo_que_escucha = (int16_t)(e->sel_edit - EDIT_COMBO0);
                    return c->sv->teclas_escuchar(c);
                }
                cambiar(e, e->sel_edit, true, +1);
                return N0_OK;
            case N0_ACT_ATRAS:
                // Solo se sale si lo que hay guardaría bien. Si no, se queda
                // aquí con el aviso puesto, que es el único sitio donde se
                // puede arreglar.
                if (guardar(c, e)) e->editando = false;
                return N0_OK;
            case N0_ACT_ATRAS_LARGO:
                // La salida de emergencia: dejarlo como estaba y salir.
                n0_teclas_defecto(&e->borrador);
                if (c->sv->teclas_leer) c->sv->teclas_leer(c, &e->borrador);
                e->aviso[0] = 0;
                e->editando = false;
                return N0_OK;
            default:
                return N0_OK;
        }
    }

    uint8_t fs[F__N];
    const int16_t n = filas(c, fs);
    if (e->sel >= n) e->sel = 0;
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (ev->accion) {
        // Da la vuelta por los dos extremos: cabe en una página, y es más corto que
        // volver sobre tus pasos.
        case N0_ACT_DERECHA:
            e->sel = (int16_t)((e->sel + paso) % n);
            return N0_OK;
        case N0_ACT_IZQUIERDA:
            e->sel = (int16_t)((e->sel - paso % n + n) % n);
            return N0_OK;
        // Calibrar está en Pantalla y también en mantener OK, para quien ya lo sabe.
        case N0_ACT_ELEGIR_LARGO:
            return c->sv->pantalla_calibrar ? c->sv->pantalla_calibrar(c) : N0_OK;
        case N0_ACT_ELEGIR:
            break;
        default:
            return N0_OK;
    }
    switch ((fila_t)fs[e->sel]) {
        case F_WIFI:
            e->wifi = true;
            e->wolvidar = -1;
            e->wsel = WIFI_INTERRUPTOR;
            e->wnota[0] = 0;
            releer_wifi(c, e);
            // Entrar es pedir ver las redes. Con el wifi apagado no se busca: encender la
            // radio por abrir una pantalla es justo lo que este aparato no hace.
            return e->west != N0_WIFI_APAGADO ? pedir_buscar(c, e) : N0_OK;
        case F_SINCRONIZAR:
            if (!c->sv->gusto) return sincronizar(c, e);
            e->sinc = true;
            e->sincsel = 0;
            return N0_OK;
        case F_BATERIA:
            if (c->sv->bateria_historia) e->bat = true;
            return N0_OK;
        case F_PANTALLA:
            e->ver = VER_MENU;
            e->vsel = 0;
            return N0_OK;
        case F_TIENDA:
            c->abrir = "tienda";
            return N0_OK;
        case F_ESTADISTICAS:
            c->abrir = "estadisticas";
            return N0_OK;
        case F_TECLAS:
            e->editando = true;
            e->sel_edit = 0;
            e->aviso[0] = 0;
            return N0_OK;
        case F_TECLADOS:
            e->tec = true;
            e->tecolvidar = false;
            e->tecsel = c->sv->gusto(c, N0_GUSTO_TECLADO, -1) == T_RAPIDO ? T_RAPIDO : T_LETRAS;
            return N0_OK;
        case F_VERSION:
            e->fw = true;
            e->fwseguro = -1;
            e->fwnota[0] = 0;
            c->sv->fw_estado(c, &e->fws);
            e->fwsel = e->fws.estado == N0_FW_LISTA ? 1 : 0;  // la actualización, si hay
            e->notas = false;
            return N0_OK;
        default:  // el reloj y el último fallo solo se miran
            return N0_OK;
    }
}

static n0_err_t pintar_editor(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    (void)c;
    armar_filas(e);
    int16_t p = n0_pantalla(v, "Botones");
    if (e->aviso[0]) n0_error(v, p, "TEC-01", e->aviso, "Asígnala a otro botón.");
    // Las doce filas caben en una página, pero la paginación se queda: el
    // número de filas depende de N0_TECLA__MAX y de N0_COMBOS_MAX, y el día
    // que el aparato tenga una tecla más esto no puede empezar a comerse la
    // última en silencio.
    //
    // Se pagina como las demás listas del proyecto: se entregan TODAS las
    // filas con la selección ABSOLUTA y el número de página, y quien recorta
    // es el renderizador. La primera versión recortaba aquí y mandaba la
    // selección relativa, y la segunda página salía en blanco.
    int16_t fpp = e->fpp > 0 ? e->fpp : EDIT_FILAS;
    int16_t pags = (int16_t)((EDIT_FILAS + fpp - 1) / fpp);
    int16_t l = n0_lista(v, p, e->sel_edit, (int16_t)(e->sel_edit / fpp), pags,
                         N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Funciones");
    for (int16_t i = 0; i < EDIT_FILAS; i++)
        n0_fila(v, l, e->izq[i], e->der[i], N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    // El editor de teclas es lo ÚNICO con un eje horizontal de verdad: cada
    // fila lleva un valor que se recorre hacia delante y hacia atrás. Por eso
    // aquí izquierda y derecha cambian el valor, como en cualquier cosa
    // horizontal, y cambiar de fila lo hacen las laterales. En una lista
    // normal es al revés, porque allí no hay eje horizontal que respetar.
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Anterior");
    n0_accion(v, b, N0_ACT_DERECHA, "Siguiente");
    n0_accion(v, b, N0_ACT_ELEGIR, "Cambiar");
    n0_accion(v, b, N0_ACT_ATRAS, "Guardar");
    return N0_OK;
}

static n0_err_t pintar_wifi(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    (void)c;
    if (e->escribiendo) {
        int16_t p = n0_pantalla(v, e->clave.etiqueta);
        n0_entrada_vista(v, p, &e->clave);
        n0_entrada_barra(v, p, &e->clave, "Conectar");
        return N0_OK;
    }

    int16_t p = n0_pantalla(v, "Wifi");

    // MIENTRAS SE ESPERA, SOLO LA ESPERA. Un bloque centrado se pinta encima
    // de todo el cuerpo, así que ponerlo junto a la lista escribiría una cosa
    // encima de la otra. Y además es lo correcto: mientras la radio busca no
    // se puede tocar nada, así que no hay nada que enseñar debajo.
    if (e->wespera != WESPERA_NO) {
        n0_ocupado(v, p, e->wnota, 0, 0);
        int16_t be = n0_barra(v, p);
        n0_accion(v, be, N0_ACT_ATRAS, "Espera");
        return N0_OK;
    }

    int16_t n = wifi_filas(e);
    int16_t fpp = e->fpp > 0 ? e->fpp : n;
    int16_t pags = (int16_t)((n + fpp - 1) / fpp);
    // ABRE y no MARCA: aquí no hay nada que esté hecho o sin hacer. Lo que
    // hay son filas en las que se entra, y la columna de marcas quedaría vacía
    // en todas menos en una, diciendo con una «x» algo que la fila ya dice con
    // palabras a la derecha.
    int16_t l = n0_lista(v, p, e->wsel, (int16_t)(e->wsel / fpp), pags, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Redes");

    // El interruptor. Lo que enseña a la derecha no es «sí/no»: es lo que hay,
    // que con el wifi encendido es el nombre de la red apuntada. Saber a qué
    // red va el aparato es media pantalla de esta pantalla.
    const char *der0 = "Desactivado";
    if (e->west == N0_WIFI_LISTO) der0 = e->wssid[0] ? e->wssid : "Activado";
    else if (e->west == N0_WIFI_SIN_RED) der0 = "Sin conexión";
    n0_fila(v, l, "Wifi", der0, N0_MARCA_NINGUNA);

    if (e->west != N0_WIFI_APAGADO) {
        // LO ÚLTIMO QUE PASÓ VA AQUÍ, en la derecha de esta fila, y no en un
        // rótulo ni en un bloque. Un bloque centrado se pinta sobre el cuerpo
        // entero y taparía las redes —que es justo lo que hay que ver después
        // de buscar—, y el rótulo de una lista no lo pinta el renderizador.
        // Por eso las notas son cortas: lo que no quepa aquí, no cabe.
        n0_fila(v, l, "Buscar redes", e->wnota[0] ? e->wnota : NULL, N0_MARCA_NINGUNA);
        for (int16_t i = 0; i < e->wn && i < WIFI_MAX; i++)
            n0_fila(v, l, e->redes[i].ssid, e->wder[i], N0_MARCA_NINGUNA);
    }

    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ELEGIR, e->wsel == WIFI_INTERRUPTOR ? "Cambiar" : "Elegir");
    if (red_olvidable(c, e) >= 0) n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static n0_err_t pintar_bateria(n0_ctx_t *c, n0_vista_t *v, estado_t *e) {
    int16_t p = n0_pantalla(v, "Batería");
    int pct = 0, mv = 0;
    bool cargando = false;
    static n0_bateria_historia_t h;
    if (!c->sv->bateria || c->sv->bateria(c, &pct, &mv, &cargando) != N0_OK ||
        c->sv->bateria_historia(c, &h) != N0_OK) {
        n0_vacio(v, p, "Batería no disponible", "Reinicia el dispositivo.");
    } else {
        const int horas = cargando || !c->sv->bateria_horas ? -1 : c->sv->bateria_horas(c);
        snprintf(e->bnivel, sizeof(e->bnivel), "%d", pct);
        if (horas >= 0) {
            char q[16];
            queda(q, sizeof(q), horas);
            snprintf(e->bdice, sizeof(e->bdice), "%s %s", horas == 1 ? "Queda" : "Quedan", q);
        }
        else snprintf(e->bdice, sizeof(e->bdice), "%s", cargando ? "Cargando" : "");
        // Desde el primer día que se sabe, y nunca menos de uno entero: con una tarde
        // estirada a todo lo ancho, bajar un 1 % parecería una caída.
        int f = 0;
        while (f < N0_NIVELES - 13 && h.niveles[f] == 0) f++;
        for (int i = f; i < N0_NIVELES; i++)
            snprintf(e->bpuntos + 2 * (i - f), 3, "%02x", h.niveles[i]);
        int16_t b = n0_bateria(v, p, e->bnivel, e->bdice, e->bpuntos);

        const int64_t largo = (int64_t)(N0_NIVELES - 1 - f) * N0_NIVELES_S, ini = h.fin_local_s - largo;
        const int dias = (int)(largo / 86400), cada = dias > 8 ? 3 : dias > 4 ? 2 : 1;
        int k = 0;
        for (int64_t d = ini / 86400 + 1; d * 86400 <= h.fin_local_s; d++, k++) {
            if (k >= (int)(sizeof(e->bdia) / sizeof(e->bdia[0]))) break;
            int dd, mm;
            n0_dia_civil((int32_t)d, &dd, &mm);
            e->bdia[k][0] = 0;
            if (k % cada == 0) snprintf(e->bdia[k], sizeof(e->bdia[k]), "%d %s", dd, N0_MESES_CORTOS[mm - 1]);
            n0_bateria_dia(v, b, e->bdia[k], (int16_t)((d * 86400 - ini) * 1000 / largo));
        }
        if (h.gasto_dia > 0) {
            snprintf(e->bgasto, sizeof(e->bgasto), "%d,%d %%", h.gasto_dia / 10, h.gasto_dia % 10);
            snprintf(e->bdura, sizeof(e->bdura), "%d,%d días", 9000 / h.gasto_dia / 10, 9000 / h.gasto_dia % 10);
        } else {
            snprintf(e->bgasto, sizeof(e->bgasto), "Midiendo");
            snprintf(e->bdura, sizeof(e->bdura), "Midiendo");
        }
        snprintf(e->btension, sizeof(e->btension), "%d mV", mv);
        n0_bateria_dato(v, b, "Consumo diario", e->bgasto);
        n0_bateria_dato(v, b, "Autonomía", e->bdura);
        n0_bateria_dato(v, b, "Tensión", e->btension);
    }
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = (estado_t *)c->estado;
    if (e->wifi) return pintar_wifi(c, v, e);
    if (e->editando) return pintar_editor(c, v, e);
    if (e->bat) return pintar_bateria(c, v, e);
    if (e->fw) return pintar_version(c, v, e);
    if (e->ver) return pintar_ver(c, v, e);
    if (e->tec) return pintar_teclados(c, v, e);
    if (e->sinc) return pintar_sinc(c, v, e);

    int16_t p = n0_pantalla(v, "Ajustes");
    int16_t l = n0_lista(v, p, e->sel, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "Dispositivo");
    uint8_t fs[F__N];
    const int16_t n = filas(c, fs);
    for (int16_t i = 0; i < n; i++) {
        switch ((fila_t)fs[i]) {
            case F_WIFI:
                n0_fila_icono(v, l, "aj-wifi", "Wifi", e->west == N0_WIFI_APAGADO ? "Desactivado"
                              : e->wssid[0] ? e->wssid : "Sin conexión");
                break;
            case F_SINCRONIZAR: n0_fila_icono(v, l, "aj-sinc", "Sincronizar", e->sync); break;
            case F_BATERIA: n0_fila_icono(v, l, "aj-bateria", "Batería", e->bateria); break;
            case F_PANTALLA:
                n0_fila_icono(v, l, "aj-pantalla", "Pantalla", n0_tema(c->sv->gusto(c, N0_GUSTO_TEMA, -1))->nombre);
                break;
            case F_TIENDA: n0_fila_icono(v, l, "tienda", "App Store", NULL); break;
            case F_ESTADISTICAS: n0_fila_icono(v, l, "estadisticas", "Estadísticas", NULL); break;
            case F_RELOJ: n0_fila_icono(v, l, "aj-reloj", "Reloj", e->reloj); break;
            case F_TECLAS: n0_fila_icono(v, l, "aj-teclas", "Botones", NULL); break;
            case F_TECLADOS:
                n0_fila_icono(v, l, "aj-teclado", "Teclados",
                              c->sv->gusto(c, N0_GUSTO_TECLADO, -1) == T_RAPIDO && n0_teclado_rapido_vale(c) ? "Rápido" : "Letra a letra");
                break;
            case F_VERSION:
                n0_fila_icono(v, l, "aj-version", "Versión",
                              e->fws.estado == N0_FW_LISTA ? "Actualización" : e->fws.esta);
                break;
            case F_FALLO: n0_fila_icono(v, l, "aj-fallo", "Último error", e->fallo); break;
            default: break;
        }
    }
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

const n0_app_t n0_app_estado = {
    .api_required = 1,
    .id = "estado",
    // «Ajustes» y no «Estado»: es la baldosa que el diseño pone ahí, y lo que
    // esta app enseña —batería, sincronización, reloj y último fallo— es
    // exactamente lo que se busca al abrir los ajustes de un aparato. El id
    // sigue siendo «estado», porque el id es del sistema y el nombre es de la
    // pantalla; cambiar el id obligaría a tocar el guion y las capturas por
    // una palabra.
    .nombre = "Ajustes",
    .capacidades = N0_CAP_POWER_READ | N0_CAP_SYNC_STATUS | N0_CAP_SYNC_FORCE |
                   N0_CAP_DIAG | N0_CAP_TIME_STATUS | N0_CAP_DEVICE_CONTROL |
                   // La radio, para elegir la red de casa desde el aparato. Es
                   // la capacidad más cara de las nueve y la única que gasta
                   // batería por sí sola, así que la declara UNA app y se ve
                   // aquí escrito cuál.
                   N0_CAP_RADIO,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = al_cambiar_datos,
    .al_parar = NULL,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};

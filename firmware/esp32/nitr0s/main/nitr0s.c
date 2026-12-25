// nitr0s — el arranque del firmware en el aparato. La costura, y nada más.
//
// Aquí no hay lógica: todo lo que decide algo está en el núcleo, que es el
// mismo código que corre en el simulador y en el navegador. Este fichero solo
// conecta las piezas de ESP-IDF a los agujeros que el núcleo dejó: el reloj
// monótono, el registro en flash, el transporte, los botones, el panel y el
// árbitro.
//
// ORDEN DE ARRANQUE, y el orden importa:
//   1. contabilidad y causa del despertar — antes de nada, para que un
//      reinicio por cuelgue quede contado aunque lo de abajo falle;
//   2. ajustes (NVS) — sin identidad no se puede ni firmar ni sincronizar;
//   3. registro desde flash — ANTES de las apps, que ya lo quieren leído;
//   4. árbitro — y si la causa está racionada, a dormir sin encender nada más;
//   5. botones y panel;
//   6. apps.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "actualiza.h"
#include "ajustes.h"
#include "botones.h"
#include "consolapantalla.h"
#include "driver/gpio.h"
#include "driver/usb_serial_jtag.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "guardado.h"
#include "panel.h"
#include "patas.h"
#include "contenido.h"
#include "red.h"
#include "repasos_sd.h"
#include "reloj.h"
#include "selector.h"
#include "sueno.h"

#include "../../../apps/registro.h"
#include "../../../nucleo/palabras.h"
#include "../../../nucleo/agenda.h"
#include "../../../nucleo/alarma.h"
#include "../../../nucleo/aviso.h"
#include "../../../nucleo/final.h"
#include "../../../nucleo/diario.h"
#include "../../../nucleo/almacen.h"
#include "../../../nucleo/lanzador.h"
#include "../../../nucleo/portada.h"
#include "energia.h"
#include "librospi.h"
#include "libroteca.h"
#include "tarjeta.h"
#include "../../../nucleo/sinc.h"
#include "../../../nucleo/version.h"

static const char *ETQ = "nitr0s";

// Las tipografías que usa este fichero por su cuenta: el aviso de
// sincronización y la portada de encender y apagar. Las de las pantallas las
// elige la maqueta, no esto.
extern const n0_fuente_t n0_fuente_pequena;
extern const n0_fuente_t n0_fuente_cuerpo;

// El conjunto de datos que se sincroniza. Es el mismo número que usan el
// simulador y la consola: 2001.
#define DATASET 2001u

extern const n0_maqueta_t n0_maqueta_densa;
static RTC_DATA_ATTR int g_tema;  // en n0_temas. En RTC: la portada sale antes de leer los ajustes
static uint32_t g_trozos[N0_GUSTO__N];  // qué llevan el inicio y la pantalla de apagado, y en qué orden
static bool g_tema_nuevo;  // recién cambiado: se friega la pantalla entera

// --- La memoria del sistema, toda estática y toda contada ---------------------
//
// Nada de esto se reserva en el montón. En un firmware que tiene que dormir y
// despertar miles de veces, una reserva que falla al tercer día es un aparato
// que se queda en negro sin explicación; si no cabe, no arranca, y eso se ve
// el primer día.
static uint8_t *g_log;  // GUARDADO_TAM, el registro. En la PSRAM: la interna es de la radio y el TLS
#define VALORES_TAM (64 * 1024)  // el almacén de valores del fusionador, en la PSRAM
// La respuesta del servidor NO se reserva aquí: los buffers del ciclo de
// sincronización son suyos y están en nucleo/sinc.c, dimensionados desde el
// CMakeLists de este componente. Tener aquí otro habría sido 16 KB que nadie
// usaba, y el compilador del aparato lo dijo al primer intento.

// --- Lo que baja del servidor ------------------------------------------------
//
// Esto es el ESPEJO EN RAM de la región de entrada, y tiene que ser la región
// ENTERA y no el trozo que acaba de llegar: guardado_anadir() escribe por
// desplazamiento absoluto dentro de la partición, así que quien llama es el
// dueño de la copia completa. De ahí el orden del gancho de abajo: primero se
// copia el trozo al final del espejo, después se añade a la flash.
//
// NO ES ESTÁTICO como el resto de la memoria de este fichero, y es la
// excepción: son 112 KB y la SRAM interna no los tiene. Va a la PSRAM, igual
// que el lienzo. Si no cabe, el aparato arranca, funciona y sincroniza; lo que
// no hace es recordar lo ajeno, y eso se dice por la consola en vez de
// disimularlo.
static uint8_t *g_recibido;
static size_t g_recibido_n;
static bool g_recibido_lleno;

static struct {
    n0_almacen_t *al;  // 200 KB: en la PSRAM
    n0_sinc_t sinc;
    n0_arbitro_t arb;
    n0_lanzador_t lanz;
    n0_servicios_t sv;
    uint64_t device_id;
    int ciclos_ok;
    bool hay_red;
} S;

// Quitar de la región lo que ya no manda: las noticias y el tiempo de días pasados.
// Con una edición diaria, sin esto se llenaría en unos meses.
//
// Entre borrar y reescribir hay cerca de un segundo en el que un corte de corriente
// la deja vacía. No se pierde nada: sin registro la marca de agua vuelve a cero y la
// sincronización siguiente lo baja todo otra vez.
#define COMPACTAR_DESDE (32 * 1024)
static void compactar_recibido(bool asentado) {
    size_t antes = g_recibido_n;
    size_t queda = n0_almacen_compactar(S.al, N0_REG_ENTRADA, g_recibido, antes, S.al->log,
                                        S.al->n, asentado);
    if (queda == antes) return;
    // Detrás de `queda` hay restos del registro viejo, así que guardado_recuperar()
    // ve la cola sucia, borra la región y escribe solo lo bueno.
    g_recibido_n = queda;
    bool ok = guardado_recuperar(GUARDADO_ENTRADA, g_recibido, queda);
    ESP_LOGI(ETQ, "registro de entrada compactado: de %u a %u bytes%s", (unsigned)antes,
             (unsigned)queda, ok ? "" : " (NO se pudo escribir)");
}

// Los dos registros, justo después de una sincronización entera. Es el único momento en
// que se puede tocar el de salida y olvidar lo borrado: ver n0_almacen_compactar().
//
// EL ORDEN ES LO QUE LO HACE SEGURO. Lo de este aparato no está en ningún otro sitio de
// aquí, así que antes de borrar su región se deja una copia al final de la de entrada, que
// al arrancar se lee igual. En cada hueco en que se puede ir la corriente hay una copia
// entera; pruebas/test_nucleo.c corta en todos.
#define ORDENAR_SALIDA (24 * 1024)
#define ORDENAR_ENTIDADES (N0_MAX_ENTIDADES * 5 / 8)
#define ORDENAR_GANA (4 * 1024)
static void ordenar_registros(void) {
    if (!g_recibido || !guardado_hay(GUARDADO_ENTRADA) || !guardado_hay(GUARDADO_SALIDA)) return;
    if (S.al->n < ORDENAR_SALIDA && S.al->fus.n < ORDENAR_ENTIDADES) return;
    const int64_t t0 = esp_timer_get_time();
    const size_t antes = S.al->n;
    const int ents = S.al->fus.n;
    compactar_recibido(true);
    if (g_recibido_n + antes > RECIBIDO_TAM) {
        ESP_LOGW(ETQ, "no cabe la copia del registro de salida: no se compacta");
        return;
    }
    uint8_t *copia = g_recibido + g_recibido_n;
    memcpy(copia, S.al->log, antes);
    size_t q = n0_almacen_compactar(S.al, N0_REG_SALIDA, copia, antes, g_recibido, g_recibido_n, true);
    if (antes - q < ORDENAR_GANA) return;
    // La copia, escrita y vuelta a leer. Si no está, no se borra nada.
    if (!guardado_anadir(GUARDADO_ENTRADA, g_recibido, g_recibido_n + q) ||
        !guardado_igual(GUARDADO_ENTRADA, g_recibido, g_recibido_n + q)) {
        ESP_LOGE(ETQ, "la copia del registro de salida no se escribió bien: no se toca");
        return;
    }
    g_recibido_n += q;
    // La marca va en bytes de un registro que va a cambiar. A cero es seguro: lo peor es
    // volver a mandar algo que el servidor ya tiene, y lo repetido lo descarta.
    ajustes_fijar_marca(0);
    memcpy(S.al->log, copia, q);
    S.al->n = q;
    S.sinc.enviado_bytes = q;
    if (!guardado_recuperar(GUARDADO_SALIDA, S.al->log, q) ||
        !guardado_igual(GUARDADO_SALIDA, S.al->log, q)) {
        ESP_LOGE(ETQ, "el registro de salida no se escribió bien: queda la copia en el de entrada");
        return;
    }
    ajustes_fijar_marca(q);
    compactar_recibido(true);  // y fuera la copia
    ESP_LOGI(ETQ, "registros ordenados: salida de %u a %u bytes, %d entidades de %d, %d ms",
             (unsigned)antes, (unsigned)q, S.al->fus.n, ents, (int)((esp_timer_get_time() - t0) / 1000));
}

// Todo compartido: quién gana un empate lo decide la tabla de dueños del
// fusionador por tipo de entidad, no esto.
static n0_dueno_t dueno(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

static void *pedir_psram(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

// EL REGISTRO DE SALIDA SE PERDIÓ, o no se sabe: lo de fábrica formatea su partición. Se
// pide a la Pi lo que tiene de este aparato y se le manda lo que descartó por repetido; ver
// n0_almacen_conciliar(). La flash no se toca hasta que la Pi lo tiene todo: si se corta
// antes, la vez siguiente se empieza de nuevo.
#define SUYO_TAM (256 * 1024)
static void conciliar_registro(void) {
    if (!g_recibido || !guardado_hay(GUARDADO_SALIDA)) return;
    n0_almacen_t *nuevo = pedir_psram(sizeof(*nuevo));
    n0_concilia_t *tmp = pedir_psram(sizeof(*tmp));
    uint8_t *log = pedir_psram(GUARDADO_TAM), *val = pedir_psram(S.al->fus.val_cap), *suyo = pedir_psram(SUYO_TAM);
    const size_t enviado = S.sinc.enviado_bytes, antes = g_recibido_n;
    size_t n_suyo = 0, asentado = 0;
    int van = -1;
    n0_sinc_res_t r = N0_SINC_RECHAZADO;
    if (nuevo && tmp && log && val && suyo &&
        (r = n0_sinc_mias(&S.sinc, suyo, SUYO_TAM, &n_suyo, red_transporte())) == N0_SINC_OK) {
        n0_almacen_init(nuevo, log, GUARDADO_TAM, S.device_id, dueno, val, S.al->fus.val_cap);
        van = n0_almacen_conciliar(nuevo, S.al, suyo, n_suyo, g_recibido, antes, tmp, &asentado);
    }
    if (van >= 0) {
        S.sinc.enviado_bytes = asentado;
        for (int i = 0; i < 48 && r == N0_SINC_OK && (S.sinc.enviado_bytes < nuevo->n || S.sinc.ultimas_ops > 0); i++)
            r = n0_sinc_ciclo(&S.sinc, nuevo, red_transporte());
    }
    if (van >= 0 && r == N0_SINC_OK && S.sinc.enviado_bytes == nuevo->n) {
        uint8_t *mi_log = S.al->log, *mis_valores = S.al->fus.valores;
        memcpy(mi_log, log, nuevo->n);
        memcpy(mis_valores, val, nuevo->fus.val_n);
        *S.al = *nuevo;
        S.al->log = mi_log;
        S.al->fus.valores = mis_valores;
        if (guardado_rehacer(GUARDADO_SALIDA, S.al->log, S.al->n)) {
            ajustes_fijar_marca(S.al->n);
            ajustes_fijar_conciliado(true);
        } else {
            ESP_LOGE(ETQ, "el registro recuperado no se pudo escribir: se repetirá");
        }
        ESP_LOGI(ETQ, "registro conciliado: la Pi tenía %u bytes de este aparato y le faltaban %d cambios",
                 (unsigned)n_suyo, van);
    } else {
        ESP_LOGW(ETQ, "el registro no se pudo conciliar (%s, %d): se repetirá", n0_sinc_str(r), van);
        S.sinc.enviado_bytes = enviado;
        // Lo que bajara mientras tanto está guardado, pero fusionado en el otro.
        if (g_recibido_n > antes) n0_fusion_aplicar_log(&S.al->fus, g_recibido + antes, g_recibido_n - antes);
    }
    free(nuevo);
    free(tmp);
    free(log);
    free(val);
    free(suyo);
}

// El gancho que el almacén llama con lo que acaba de fusionar del servidor.
// Recibe el PREFIJO VÁLIDO —lo que la fusión supo leer— y no los bytes que
// entraron: guardar lo que no se sabe leer sería guardar basura y volver a
// tropezar con ella en el arranque siguiente.
static void al_recibir(const uint8_t *log, size_t n) {
    if (!g_recibido || !log || n == 0) return;
    if (!guardado_hay(GUARDADO_ENTRADA)) return;

    if (g_recibido_n + n > RECIBIDO_TAM) compactar_recibido(false);
    if (g_recibido_n + n > RECIBIDO_TAM) {
        // Ni compactada cabe. Lo que baje a partir de aquí se fusiona en RAM y
        // funciona en esta sesión, pero NO sobrevive al apagón. Se dice una vez y se
        // sigue: callarlo serían datos que alguien cree guardados y no lo están.
        if (!g_recibido_lleno) {
            ESP_LOGE(ETQ, "la región de entrada está llena (%u de %u): lo que baje ya no sobrevivirá al apagón",
                     (unsigned)g_recibido_n, (unsigned)RECIBIDO_TAM);
            g_recibido_lleno = true;
        }
        return;
    }

    memcpy(g_recibido + g_recibido_n, log, n);
    g_recibido_n += n;
    // Si la flash falla, el espejo se queda por delante y NO se retrocede:
    // guardado_anadir() solo apunta lo que de verdad escribió, así que el
    // añadido siguiente vuelve a intentar el tramo entero por su cuenta.
    if (!guardado_anadir(GUARDADO_ENTRADA, g_recibido, g_recibido_n))
        ESP_LOGE(ETQ, "no se pudo guardar lo recibido: se perderá al apagar");
}

// --- Servicios que pone la plataforma ----------------------------------------

static n0_err_t sv_bateria(n0_ctx_t *c, int *pct, int *mv, bool *cargando) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    energia_t e;
    if (!energia_leer(&e)) return N0_ERR_NO_ENCONTRADO;
    if (pct) *pct = e.pct;
    if (mv) *mv = e.mv;
    if (cargando) *cargando = e.cargando;
    return N0_OK;
}

static n0_err_t sv_diag(n0_ctx_t *c, const char **ultimo_fallo, uint32_t *reinicios) {
    if (!(c->capacidades & N0_CAP_DIAG)) return N0_ERR_SIN_CAP;
    if (ultimo_fallo) *ultimo_fallo = S.lanz.ultimo_err ? n0_err_codigo(S.lanz.ultimo_err) : "";
    if (reinicios) {
        const n0_contabilidad_t *k = sueno_contabilidad();
        *reinicios = k->despertares[N0_DESPERTAR_FALLO];
    }
    return N0_OK;
}

static n0_err_t sv_sync_estado(n0_ctx_t *c, n0_sync_estado_t *out) {
    if (!(c->capacidades & N0_CAP_SYNC_STATUS)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    const n0_contabilidad_t *k = sueno_contabilidad();
    if (k->fallos_sinc_seguidos >= N0_FALLOS_ANTES_DE_ESPERA) *out = N0_SYNC_FALLANDO;
    // «NUNCA» MIRA LA CONTABILIDAD, NO `ciclos_ok`.
    //
    // `ciclos_ok` vive en la RAM del programa y el aparato reinicia cada vez
    // que despierta del sueño profundo, así que valía cero casi siempre: el
    // tablero ponía «SIN SINCRONIZAR» al encender aunque se hubiera puesto al
    // día dos minutos antes. Es exactamente lo que se veía en la pantalla, y
    // no era que no sincronizara: era que no se acordaba.
    else if (k->ultima_sinc_s == 0 && S.ciclos_ok == 0) *out = N0_SYNC_NUNCA;
    else if (S.sinc.enviado_bytes < S.al->n) *out = N0_SYNC_PENDIENTE;
    else *out = N0_SYNC_AL_DIA;
    return N0_OK;
}

static n0_err_t sv_tablero_hora(n0_ctx_t *c, n0_tablero_hora_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    reloj_texto_tablero(out->hora, (int)sizeof(out->hora), out->fecha,
                        (int)sizeof(out->fecha));
    out->sinc_min = -1;
    const n0_contabilidad_t *k = sueno_contabilidad();
    int64_t ahora = reloj_ahora_s();
    // La hora de pared, para quien tenga que calcular la EDAD de un dato que
    // trae su propia fecha dentro. Va a 0 si el reloj no es de fiar, y eso no
    // es un hueco: con 0 el tablero enseña el dato SIN edad, que es mejor que
    // una edad calculada con un reloj dudoso.
    out->ahora_s = ahora;
    out->desfase_s = reloj_desfase_s(ahora);
    // Hacen falta las dos: la hora de entonces y la de ahora. Y la resta tiene
    // que salir positiva —un reloj que se ajusta hacia atrás a mitad de camino
    // dejaría un «hace -3 min», que no es un dato, es un fallo a la vista.
    if (k->ultima_sinc_s > 0 && ahora > 0 && ahora >= k->ultima_sinc_s) {
        int64_t min = (ahora - k->ultima_sinc_s) / 60;
        if (min > 0x7fffffff) min = 0x7fffffff;
        out->sinc_min = (int32_t)min;
    }
    return N0_OK;
}


// El lienzo que está en pantalla ahora mismo. Lo reserva reservar_lienzo() al
// arrancar y el porqué está contado allí; aquí hace falta su nombre porque el
// aviso de sincronización pinta encima de lo que ya hay.
static uint8_t *g_lienzo;

// --- El aviso de «estoy sincronizando» ---------------------------------------
//
// QUÉ FORMA TIENE Y QUÉ CUESTA. El barrido del panel recorre PUERTAS, y una
// puerta es una COLUMNA del lienzo porque el cristal está montado girado. O
// sea que lo que abarata un refresco parcial es que la ventana sea ESTRECHA EN
// X: el alto no se paga, el ancho sí, y casi en proporción.
//
// ESTO ERA UN CUADRADO DE 64 PX EN LA ESQUINA, con tres puntos dentro y sin una
// palabra, porque a 64 px no cabía ninguna. Costaba 64 puertas de 480, que son
// unos 80 ms. El autor pidió el 20-12-2026 una caja de texto en el CENTRO que
// ponga SINCRONIZANDO, y eso cambia el precio: la caja mide 240 px de ancho,
// o sea la mitad de las puertas, unos 300 ms.
//
// Un cuadrito en una esquina con tres puntos hay que saberse lo que significa;
// «SINCRONIZANDO» en medio de la pantalla no hay que aprendérselo. Y desde el
// 23-12-2026 no le cuesta nada a la sincronización: se pinta mientras la radio
// arranca, y no se quita aparte, que lo de después ya repinta la pantalla.
//
// VA ALINEADO A BYTE en X a propósito: así guardar lo que había debajo y
// devolverlo después es copiar bytes enteros, sin máscaras de bits. 120 y 240
// son los dos múltiplos de 8 que dejan la caja centrada en un panel de 480.
#define AVISO_X 120   // 120/8 = 15 bytes justos; 480-240-120 = 120 al otro lado
#define AVISO_ANCHO 240
#define AVISO_ALTO 88
#define AVISO_Y ((N0_PANEL_ALTO - AVISO_ALTO) / 2)

// Lo que había debajo del aviso, para devolverlo cuando acabe. 2640 bytes, y
// son estáticos como todo lo demás de este fichero.
static uint8_t g_aviso_debajo[(AVISO_ANCHO / 8) * AVISO_ALTO];
static bool g_aviso_puesto;

// Hasta que no haya habido un pintado completo no hay plano viejo válido en el
// controlador, y sin eso el refresco parcial no pinta: redibuja contra basura.
static bool g_pintado_alguna_vez;

static void aviso_copiar(uint8_t *destino, const uint8_t *origen) {
    for (int f = 0; f < AVISO_ALTO; f++)
        memcpy(destino + (size_t)f * (AVISO_ANCHO / 8),
               origen + (size_t)(AVISO_Y + f) * PANEL_BYTES_POR_FILA + AVISO_X / 8,
               AVISO_ANCHO / 8);
}

static void aviso_pegar(uint8_t *lienzo, const uint8_t *origen) {
    for (int f = 0; f < AVISO_ALTO; f++)
        memcpy(lienzo + (size_t)(AVISO_Y + f) * PANEL_BYTES_POR_FILA + AVISO_X / 8,
               origen + (size_t)f * (AVISO_ANCHO / 8), AVISO_ANCHO / 8);
}

// La caja, solo en el lienzo.
static void aviso_dibujar(void) {
    aviso_copiar(g_aviso_debajo, g_lienzo);
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_rect_t caja = {AVISO_X, AVISO_Y, AVISO_ANCHO, AVISO_ALTO};
    // Caja negra con marco blanco por dentro. El marco no es adorno: sobre
    // un tablero que ya tiene reglas y cajas punteadas, un rectángulo negro
    // a secas se lee como parte del dibujo; con un filo blanco alrededor se
    // lee como algo que se ha puesto encima.
    n0_rect_lleno(&lz, caja, N0_TINTA);
    n0_rect_borde(&lz, (n0_rect_t){(int16_t)(AVISO_X + 5), (int16_t)(AVISO_Y + 5),
                                   AVISO_ANCHO - 10, AVISO_ALTO - 10}, N0_PAPEL);
    const char *texto = "SINCRONIZANDO";
    int16_t aw = n0_texto_ancho(&n0_fuente_cuerpo, texto);
    int16_t tx = (int16_t)(AVISO_X + (AVISO_ANCHO - aw) / 2);
    if (tx < AVISO_X + 10) tx = AVISO_X + 10;
    int16_t ty = (int16_t)(AVISO_Y + (AVISO_ALTO - n0_fuente_cuerpo.alto_linea) / 2 +
                           n0_fuente_cuerpo.ascenso);
    n0_texto_pintar(&lz, &n0_fuente_cuerpo, tx, ty, texto, N0_PAPEL);
    g_aviso_puesto = true;
}

static void aviso_pintar(void) {
    int ms = 0;
    panel_err_t e = panel_pintar_parcial(g_lienzo, AVISO_X, AVISO_Y, AVISO_ANCHO,
                                         AVISO_ALTO, &ms);
    if (e != PANEL_OK)
        ESP_LOGW(ETQ, "el aviso de sincronización no se pudo pintar: %s",
                 panel_err_str(e));
}

static void aviso_sincronizando(bool encendido) {
    if (!g_lienzo || !panel_listo() || !g_pintado_alguna_vez || encendido == g_aviso_puesto) return;
    if (encendido) {
        aviso_dibujar();
    } else {
        aviso_pegar(g_lienzo, g_aviso_debajo);
        g_aviso_puesto = false;
    }
    aviso_pintar();
}

// Convertir un .epub tarda: hay que descomprimirlo entero, y eso pasa dentro
// de una llamada que la app cree instantánea. Sin avisar, el aparato se queda
// quieto y mudo medio minuto, que es indistinguible de haberse colgado.
//
// Se usa el MISMO cuadro de «estoy a algo» que la sincronización, y se pinta
// una sola vez: repintarlo en cada porcentaje serían cien refrescos parciales
// de 180 ms, o sea dieciocho segundos de panel para contar algo que nadie está
// mirando con un cronómetro. El cuadro dice «espera», no «va por el 43%», y
// eso es lo que hace falta saber.
static void aviso_libro(int pct) {
    if (pct <= 0) aviso_sincronizando(true);
    else if (pct >= 100) aviso_sincronizando(false);
}

// --- La pantalla a la vez que la red --------------------------------------------
//
// Pedido por el autor el 23-12-2026: «que mientras se sincroniza se calibre la pantalla,
// no que se acabe de sincronizar y que luego se calibre». Un barrido es esperar al
// cristal, y una sincronización es esperar a la red: las dos esperas caben juntas. El
// aparato tiene dos núcleos; la radio y el bucle van en el 0, y esto en el otro.
//
// LA REGLA, que es lo que lo hace seguro sin un cerrojo por función: mientras hay un
// trabajo en marcha, el lienzo y el panel SON SUYOS. Quien vaya a tocarlos espera antes
// (fondo_esperar), y sincronizar_ahora() no sale nunca con uno pendiente. O sea que
// fuera de una sincronización esto no existe.
static SemaphoreHandle_t g_fondo_fin;
static bool g_fondo_en_marcha;
static void (*g_fondo_que)(void);

static void fondo_tarea(void *nada) {
    (void)nada;
    g_fondo_que();
    ESP_LOGD(ETQ, "pantalla en segundo plano: sobraron %u de pila", (unsigned)uxTaskGetStackHighWaterMark(NULL));
    xSemaphoreGive(g_fondo_fin);
    vTaskDelete(NULL);
}

static void fondo_esperar(void) {
    if (!g_fondo_en_marcha) return;
    // Sin plazo: por dentro todo son esperas con el suyo (PANEL_ESPERA_MS).
    xSemaphoreTake(g_fondo_fin, portMAX_DELAY);
    g_fondo_en_marcha = false;
}

static void fondo_lanzar(void (*que)(void)) {
    fondo_esperar();
    if (!g_fondo_fin) g_fondo_fin = xSemaphoreCreateBinary();
    g_fondo_que = que;
    g_fondo_en_marcha = g_fondo_fin && xTaskCreatePinnedToCore(fondo_tarea, "pantalla", 6144, NULL, 1, NULL, 1) == pdPASS;
    // Sin sitio para la tarea, como siempre: primero una cosa y luego la otra.
    if (!g_fondo_en_marcha) que();
}

static bool calibrar_pedido = false;

// Recién calibrado el cristal está en blanco, y lo siguiente tiene que ser un completo.
static bool g_cristal_en_blanco;
static bool g_calibrada;
// La red ya ha acabado: lo que falte por pintar lo pinta quien viene detrás, y con lo nuevo.
static volatile bool g_red_acabada;

static void calibrar(void) {
    const panel_err_t e = panel_calibrar(2);
    if (e != PANEL_OK) ESP_LOGE(ETQ, "no se pudo calibrar: %s", panel_err_str(e));
    g_cristal_en_blanco = true;
    g_calibrada = true;
}

// Lo normal es que la red acabe antes. Si no —una versión nueva bajando— no se deja a nadie
// delante de una hoja en blanco: vuelve lo que había, con el cartel encima.
static void fondo_calibrar(void) {
    calibrar();
    if (!g_red_acabada && g_aviso_puesto && panel_pintar(g_lienzo) == PANEL_OK) g_cristal_en_blanco = false;
}

// EL ICONO DEL WIFI, mientras la radio está dentro de una red. Es una ventana de 32
// columnas: unos cuarenta milisegundos de barrido, y no toca el resto.
static bool g_icono_puesto;
static n0_rect_t g_icono_sitio;
static void icono_pintar(void) {
    int ms = 0;
    const n0_rect_t r = g_icono_sitio;
    if (panel_pintar_parcial(g_lienzo, r.x, r.y, r.w, r.h, &ms) != PANEL_OK)
        ESP_LOGW(ETQ, "el icono del wifi no se pudo pintar");
}
static void icono_radio(bool encendida) {
    if (encendida == g_icono_puesto) return;
    if (!g_lienzo || !panel_listo() || !g_pintado_alguna_vez || !n0_radio_sitio(&g_icono_sitio)) return;
    fondo_esperar();
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_radio_pintar(&lz, g_icono_sitio, encendida);
    g_icono_puesto = encendida;
    fondo_lanzar(icono_pintar);
}

// Cuándo toca sin que nadie lo pida. En la RTC: tiene que acordarse dormido.
static RTC_DATA_ATTR n0_agenda_t g_agenda;
static bool g_estante_cambiado;  // han llegado libros, y la app Libros puede estar abierta
static bool g_fue_en_casa;  // la última sincronización encontró a la Pi en la misma red

typedef enum {
    SINC_A_MANO,      // los dos botones, o la fila de Ajustes
    SINC_AL_ENCENDER, // detrás de la portada
    SINC_SOLA,        // la agenda: sin cartel, solo el icono
    SINC_APAGADO,     // la de la mañana, apagado: ni cartel ni icono
} motivo_t;

// Un ciclo entero: enciende la radio, sincroniza, la apaga. SIEMPRE la apaga,
// también cuando falla. El cerrojo lleva nombre y caducidad, que es lo que
// impide que un fallo de red deje el aparato despierto para siempre.
static n0_intento_t ciclo_de_sincronizacion(motivo_t motivo) {
    // EL INTERRUPTOR DE WIFI, lo primero y antes del árbitro. Se mira aquí y
    // no dentro de red_encender() para no contarlo como un fallo de red: un
    // fallo hace que el árbitro espacie el reintento siguiente, y esto no es
    // que la red falle, es que no hay red porque alguien la apagó. Contarlo
    // dejaría al aparato esperando cada vez más tiempo para no hacer nada.
    if (!ajustes_wifi_permitido()) {
        ESP_LOGW(ETQ, "el wifi está apagado en Ajustes: no se sincroniza");
        return N0_INTENTO_FALLO;
    }
    if (!n0_arbitro_bateria_da(&S.arb)) {
        ESP_LOGW(ETQ, "poca batería: no se enciende la radio");
        return N0_INTENTO_FALLO;
    }
    int cer = n0_cerrojo_pedir(&S.arb, "sinc", 20000);
    bool ok = false;
    const int64_t t0 = esp_timer_get_time();
    g_red_acabada = false;
    // El cristal, a lo suyo mientras la radio arranca.
    if (motivo == SINC_A_MANO && g_lienzo && panel_listo()) {
        const bool calibra = calibrar_pedido;
        if (g_pintado_alguna_vez && !g_aviso_puesto) aviso_dibujar();
        calibrar_pedido = false;
        if (calibra) fondo_lanzar(fondo_calibrar);
        else if (g_aviso_puesto) fondo_lanzar(aviso_pintar);
    }
    // Qué libros hay y por dónde va cada uno: antes de la radio, y sale en este mismo ciclo.
    librospi_contar();
    // Si no lo ha pedido nadie, una tecla manda más: se deja y se la atiende. Apagado, solo la
    // de encender: las demás no hacen nada.
    bool (*const tecla)(void) = motivo == SINC_APAGADO ? botones_encendido_pulsado : botones_en_cola;
    bool (*const prisa)(void) = motivo == SINC_A_MANO ? NULL : tecla;
    red_cortar_si(prisa);
    int64_t t_red = 0, t_ops = 0;
    if (red_encender()) {
        t_red = esp_timer_get_time();
        // Con un cartel o una portada que ya lo dice, el icono sobra.
        if (motivo == SINC_SOLA) icono_radio(true);
        // CICLOS HASTA QUE NO QUEDE NADA, no uno y a casa.
        //
        // El servidor tope lo que manda en cada respuesta —ver
        // MaxOpsPorRespuesta—, así que una puesta al día de verdad son varios
        // viajes. Con un solo ciclo por pulsación, ponerse al día habría
        // costado una pulsación por trozo, y «sincronizar» tiene que querer
        // decir sincronizado, no un poco más cerca.
        //
        // Para y vuelve: cuando un ciclo no trae operaciones, cuando falla, o
        // al llegar al tope de vueltas. El tope está porque un servidor que
        // devolviera siempre lo mismo —un error nuestro, no suyo— dejaría la
        // radio encendida dando vueltas hasta vaciar la batería, y de los dos
        // males ese es el peor con diferencia.
        const int VUELTAS_MAX = 24;
        // Lo que se ha hecho hoy, para el panel. Con la radio ya encendida y no antes, que sale
        // en este mismo ciclo; y si el registro va lleno de lo que no ha podido salir, que espere.
        if (S.al->n < GUARDADO_TAM / 4 * 3) n0_diario_publicar();
        n0_sinc_res_t r = N0_SINC_OK;
        int vueltas = 0;
        do {
            r = n0_sinc_ciclo(&S.sinc, S.al, red_transporte());
            vueltas++;
        } while (r == N0_SINC_OK && S.sinc.ultimas_ops > 0 && vueltas < VUELTAS_MAX &&
                 !(prisa && prisa()));
        ok = (r == N0_SINC_OK);
        t_ops = esp_timer_get_time();
        ESP_LOGI(ETQ, "sincronización: %s (HTTP %d), %d entidades, %d viaje(s)",
                 n0_sinc_str(r), S.sinc.ultimo_http, S.al->fus.n, vueltas);
        if (ok && vueltas >= VUELTAS_MAX && S.sinc.ultimas_ops > 0)
            ESP_LOGW(ETQ, "me planto a las %d vueltas y aún venían operaciones",
                     VUELTAS_MAX);
        // Si la respuesta no se pudo leer, POR QUÉ. Las tres causas se
        // arreglan en sitios distintos y el mensaje de arriba no distingue.
        if (r == N0_SINC_RESPUESTA_MALA)
            ESP_LOGE(ETQ, "la respuesta no se pudo abrir: %s (%u bytes)",
                     n0_sobre_str(S.sinc.ultimo_sobre),
                     (unsigned)S.sinc.ultimo_n_resp);
        // El suelo del montón DURANTE el ciclo, que es el momento más caro de
        // todo el firmware: la radio y el TLS a la vez. Si esto se acerca a
        // cero el aparato no se cuelga hoy, se cuelga el día que el servidor
        // mande una cadena de certificados un poco más larga. Es el número
        // que hay que mirar antes de añadir cualquier estática nueva.
        ESP_LOGI(ETQ, "montón: %u libres, mínimo histórico %u, hueco mayor %u",
                 (unsigned)esp_get_free_heap_size(),
                 (unsigned)esp_get_minimum_free_heap_size(),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        if (ok) {
            S.ciclos_ok++;
            ajustes_fijar_marca(S.sinc.enviado_bytes);
            // CUÁNDO fue, a la memoria RTC, para que el tablero pueda decirlo
            // después de dormir. Se apunta la hora de pared y no el monótono
            // porque el monótono se pone a cero en cada despertar: una resta
            // sobre él daría «hace 4 segundos» recién encendido el aparato.
            // Si no hay hora fiable se queda a 0 y el tablero no dice cuándo,
            // que es lo honrado: sin reloj no hay «hace cuánto».
            sueno_contabilidad()->ultima_sinc_s = reloj_ahora_s();
        }
        if (ok && S.sinc.ultimas_ops == 0 && S.sinc.enviado_bytes == S.al->n && !ajustes_conciliado())
            conciliar_registro();
        // El tema y las apps que se hayan cambiado en el panel.
        if (ok && n0_compartidos_al_dia(&S.lanz)) ESP_LOGI(ETQ, "el panel ha cambiado el tema o las apps");
        // La Pi no ha contestado, y con ella venía la hora: que la dé internet.
        if (!ok && !(prisa && prisa())) reloj_poner_en_hora_por_red();
        // Lo que haya bajado el servidor ya está en el registro en RAM; a la
        // flash va ahora, antes de apagar nada.
        guardado_anadir(GUARDADO_SALIDA, S.al->log, S.al->n);

        // `enviado == n`: lo que se escriba a partir de aquí ya no estaría asentado.
        if (ok && S.sinc.ultimas_ops == 0 && S.sinc.enviado_bytes == S.al->n) ordenar_registros();

        // Y LOS BANCOS DE PREGUNTAS, AHORA, CON LA RADIO YA ENCENDIDA.
        //
        // El registro acaba de traer los punteros —nombre, categoría y hash de
        // cada banco publicado en la consola—, pero no los bytes. Se piden
        // aquí, dentro del mismo ciclo, porque encender la radio es lo más
        // caro que hace el aparato y porque la alternativa sería encenderla
        // cuando alguien entra en la app, que es justo lo que este firmware no
        // hace: nadie quiere esperar doce segundos a que haya IP con la
        // pantalla de un test delante.
        //
        // Va después de guardar el registro y no antes: si bajar falla, lo que
        // ya se sincronizó queda guardado igual. Un banco que no bajó se
        // vuelve a intentar en el ciclo siguiente sin que cueste nada, porque
        // lo que ya está en la cache no se vuelve a pedir.
        if (ok && !(prisa && prisa())) contenido_bajar_pendientes();
        if (ok && !(prisa && prisa())) repasos_subir(&S.sinc, red_transporte(), prisa);
        // Los libros que se hayan subido al panel: son megas, y una tecla los deja para luego.
        // Al encender no, que hay alguien esperando.
        if (ok && motivo != SINC_AL_ENCENDER && !tecla()) {
            red_cortar_si(tecla);
            const int libros = librospi_poner_al_dia(tecla);
            if (libros & LIBROSPI_ESTANTE) g_estante_cambiado = true;
            // Que el panel sepa ya cuáles han llegado, y no en la próxima.
            if (libros & LIBROSPI_DICHO) {
                guardado_anadir(GUARDADO_SALIDA, S.al->log, S.al->n);
                if (!tecla() && n0_sinc_ciclo(&S.sinc, S.al, red_transporte()) == N0_SINC_OK)
                    ajustes_fijar_marca(S.sinc.enviado_bytes);
            }
        }
        // Una versión nueva son un par de megas. Al encender no, que hay alguien esperando;
        // y pedida a mano, una tecla también la deja para luego.
        if (ok && motivo != SINC_AL_ENCENDER && !tecla()) {
            red_cortar_si(tecla);
            actualiza_bajar(tecla);
        }
    }
    const bool por_casa = g_fue_en_casa = red_por_casa();
    red_apagar();
    red_cortar_si(NULL);
    g_red_acabada = true;
    // En qué se ha ido el tiempo. Es la línea que hay que mirar antes de volver a
    // acelerar nada.
    const int64_t t_fin = esp_timer_get_time();
    if (t_red)
        ESP_LOGI(ETQ, "tiempos: entrar en la red %d ms, operaciones %d ms (%s), lo demás %d ms; en total %d ms",
                 (int)((t_red - t0) / 1000), (int)((t_ops - t_red) / 1000), por_casa ? "por casa" : "por fuera",
                 (int)((t_fin - t_ops) / 1000), (int)((t_fin - t0) / 1000));
    icono_radio(false);
    // El cartel no se quita aquí: quien lo pidió repinta la pantalla entera al volver, y
    // pintar() ya sabe que está puesto.
    fondo_esperar();
    if (esp_timer_get_time() - t_fin > 50 * 1000)
        ESP_LOGI(ETQ, "y %d ms más de pantalla", (int)((esp_timer_get_time() - t_fin) / 1000));
    n0_cerrojo_soltar(&S.arb, cer);
    // «No estoy en casa» no es un fallo, y dejarlo a medias por una tecla tampoco.
    const n0_intento_t como = ok ? N0_INTENTO_BIEN
                              : prisa && prisa() ? N0_INTENTO_CORTADO
                              : red_habia() ? N0_INTENTO_FALLO : N0_INTENTO_SIN_RED;
    if (como == N0_INTENTO_BIEN || como == N0_INTENTO_FALLO) n0_arbitro_sinc_resultado(&S.arb, ok);
    return como;
}

static bool sincronizar_ahora(motivo_t motivo) {
    const n0_intento_t como = ciclo_de_sincronizacion(motivo);
    fondo_esperar();  // la portada, si no se ha llegado ni a encender la radio
    n0_agenda_hecho(&g_agenda, reloj_ahora_s(), como, g_fue_en_casa);
    return como == N0_INTENTO_BIEN;
}

static n0_agenda_ahora_t para_la_agenda(void) {
    const int64_t s = reloj_ahora_s();
    return (n0_agenda_ahora_t){s, reloj_desfase_s(s), sueno_contabilidad()->ultima_sinc_s,
                               S.sinc.enviado_bytes < S.al->n, g_trozos[N0_GUSTO_SINC]};
}

static RTC_DATA_ATTR n0_autonomia_t g_autonomia;
static RTC_DATA_ATTR uint32_t g_pintados;

static RTC_DATA_ATTR n0_niveles_t g_niveles;

static n0_err_t sv_bateria_historia(n0_ctx_t *c, n0_bateria_historia_t *out) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    n0_niveles_en_orden(&g_niveles, out->niveles);
    const int64_t fin = (int64_t)g_niveles.ultimo * N0_NIVELES_S;
    out->fin_local_s = fin + reloj_desfase_s(fin);
    out->gasto_dia = n0_autonomia_gasto_dia(&g_autonomia);
    return N0_OK;
}

static int sv_bateria_horas(n0_ctx_t *c) {
    (void)c;
    return n0_autonomia_horas(&g_autonomia);
}

// El gasto, apuntado solo. Se mira como mucho una vez por minuto; se guarda cuando toca.
static void bateria_vuelta(void) {
    static int64_t mirado;
    const int64_t t = esp_timer_get_time();
    if (mirado && t - mirado < 60LL * 1000 * 1000) return;
    energia_t e;
    if (!energia_leer(&e)) return;
    mirado = t;
    const n0_contabilidad_t *k = sueno_contabilidad();
    n0_nivel_t m = {
        .hora_s = reloj_fiable() ? reloj_ahora_s() : 0,
        .pct = (uint8_t)e.pct,
        .mv = (uint16_t)e.mv,
        .cargando = e.cargando,
        .cable = usb_serial_jtag_is_connected(),
        .estimado = e.estimado,
        // Lo apuntado es hasta la última vez que durmió; si no es una cabezada, se suma lo
        // que lleva ahora.
        .ms_despierto = k->ms_despierto_total +
                        (S.arb.estado == N0_ENERGIA_ACTIVO
                             ? (uint32_t)((reloj_ahora_us() - S.arb.vigilia_us) / 1000) : 0),
        .ms_radio = red_ms_total(),
        .pintados = g_pintados,
        .forzados = k->suenos_forzados,
    };
    for (int i = 0; i < N0_DESPERTAR__MAX; i++) m.despertares += k->despertares[i];
    n0_niveles_apunta(&g_niveles, m.hora_s, m.pct, m.cable || m.cargando);
    if (!n0_autonomia_mira(&g_autonomia, &m)) return;
    repasos_anotar_muestra(&m);
    ESP_LOGI(ETQ, "estado: batería %d%%, %d mV%s, quedan %d h", e.pct, e.mv,
             m.cable || m.cargando ? ", con cable" : "", n0_autonomia_horas(&g_autonomia));
}

// ¿Se acaba de enchufar, o hace ya un rato de la última? Entonces, ahora: busca las redes
// guardadas y, si hay alguna, entra y sincroniza (ver agenda.h). Se llama solo cuando el
// aparato está quieto. Devuelve si ha sincronizado.
static bool sincronizar_si_toca(void) {
    static int64_t mirado;
    int64_t t = esp_timer_get_time();
    if (mirado && t - mirado < 5 * 1000 * 1000) return false;
    mirado = t;
    if (!S.hay_red || !ajustes_wifi_permitido()) return false;
    if (n0_pomo_contando(n0_pomo(), reloj_ahora_s())) return false;
    energia_t e;
    if (energia_leer(&e)) {
        S.arb.bateria_pct = e.pct;
        S.arb.cargando = e.cargando;
        n0_agenda_carga(&g_agenda, e.cargando);
        // Enchufado casi vacío: se espera a que suba y no se pierde el turno.
        if (e.cargando && !n0_arbitro_bateria_da(&S.arb)) return false;
    }
    const n0_agenda_ahora_t h = para_la_agenda();
    if (!n0_agenda_toca(&g_agenda, &h)) return false;
    // Con poca batería ni se busca, y se vuelve a mirar cuando toque otra vez.
    if (!n0_arbitro_bateria_da(&S.arb)) {
        n0_agenda_hecho(&g_agenda, h.ahora_s, N0_INTENTO_FALLO, false);
        return false;
    }
    ESP_LOGI(ETQ, "busco red yo solo: %s", g_agenda.por_carga ? "se ha enchufado" : "ya toca");
    const bool ok = sincronizar_ahora(SINC_SOLA);
    n0_arbitro_actividad(&S.arb);
    return ok;
}

// TOPE de rápidos seguidos antes de limpiar a la fuerza. Era 8 y se sube a 24
// porque la limpieza ya no espera al tope: la hace el reposo. El tope queda
// como red de seguridad para quien navega sin parar y nunca para.
#define RAPIDOS_SEGUIDOS 24

// La limpieza se hace cuando dejas de pulsar, no en medio. Y NO después de
// cualquier navegación: hace falta que se haya acumulado fantasma.
//
// La primera versión decía «rapidos > 0», o sea que pulsabas UNA tecla,
// parabas segundo y medio y te comías un barrido completo de 1,3 s en
// negativo. Medido en el aparato: «barrido de limpieza tras 1 rápidos». Eso no
// es limpiar, es molestar.
//
// REAJUSTADO EL 16-12-2026, y el ajuste va en las DOS direcciones a la vez
// porque las dos quejas son la misma cosa vista por sus dos extremos:
//
//   «el barrido molesta aunque no esté pulsando»  ->  esperar MÁS a que pares
//   «con poco uso ya se ven restos de antes»      ->  limpiar con MENOS rápidos
//
// Si solo se baja el tope, vuelve el barrido en medio de la lectura. Si solo
// se sube la espera, el fantasma se queda. Van juntos: hacen falta cuatro
// rápidos para que haya algo que limpiar, y seis segundos sin tocar nada para
// que limpiarlo no interrumpa a nadie.
//
// NO SIRVIÓ, Y SE HA QUITADO. El 20-12-2026 se midió que seis segundos quieto
// no quiere decir que hayas terminado: cazando caracteres en el teclado de la
// pantalla se pasa de seis entre tecla y tecla, y el barrido caía en medio de
// escribir una contraseña. Ahora la limpieza ordinaria se hace SOLO antes de
// dormir, que es el único momento en que no interrumpe a nadie. El texto de
// arriba se conserva porque la pregunta que se hacía sigue abierta.

// Lo que se queda el aparato despierto tras una pulsación. Ver el comentario
// largo donde se pide, en el bucle de eventos: lo que lo fija no es una cifra
// redonda, es que un refresco cuesta 602 ms medidos.
#define ENTRADA_CERROJO_MS 10000
#define LIMPIAR_DESDE 4

// Con cuánta suciedad se limpia al echar una CABEZADA, que es a los diez segundos
// de parar. Es más que LIMPIAR_DESDE porque ahí todavía puede haber alguien
// leyendo la pantalla, y el autor ya dijo tres veces lo que piensa de los
// barridos. Limpiar a fondo se deja para antes del sueño profundo.
#define LIMPIAR_EN_CABEZADA 16

// Cuánto se aguanta en sueño ligero antes de pasar al profundo.
#define CABEZADAS_MS (30ll * 60 * 1000)

// Cada cuántos tics del reloj se barre a conciencia. 30 son media hora, que es
// la escala en la que se nota la suciedad de un dígito refrescado por ventana.
// Más a menudo sería parpadear por nada; menos, dejar el reloj emborronándose.
#define TICS_POR_BARRIDO 30

// PINTA_DESPERTAR es «completa, salvo que no haga falta ninguna»: compara
// contra la firma que sobrevivió al sueño y, si el cristal ya enseña esto, no
// toca el panel. Si cambió algo, barre entero, porque del plano viejo del
// controlador —que sí se pierde— no se puede fiar un refresco rápido.
//
// PINTA_RELOJ es el repintado del minuto, y tiene modo propio por una razón
// concreta: NO cuenta para la deuda de fantasma. Un tic mueve un dígito —unos
// 40 px de ancho— y su suciedad se queda ahí dentro; contarlo como un rápido
// de navegación haría que un aparato QUIETO sobre la mesa se barriera entero
// cada cuatro minutos, que es el parpadeo más tonto posible: metro y medio de
// inversión de colores para enseñar que ha pasado un minuto.
//
// A cambio, quien lo usa barre a conciencia cada media hora. Es lo que hace
// cualquier reloj de tinta electrónica, y es la frecuencia correcta: la
// suciedad de un dígito se nota a las horas, no a los minutos.
typedef enum {
    PINTA_COMPLETA,
    PINTA_RAPIDA,
    PINTA_LIMPIEZA,
    PINTA_DESPERTAR,
    PINTA_RELOJ,
} pinta_t;

// También en memoria RTC, y por la misma razón que la firma: si la cuenta se
// pusiera a cero en cada despertar, con el aparato usándose a ratos cortos
// —que es como se usa— nunca llegaría al barrido de limpieza y el fantasma se
// iría acumulando sin que nada lo fregara jamás.
static RTC_DATA_ATTR unsigned rapidos;

// --- La ventana que de verdad cambió ----------------------------------------
//
// EN ESTE PANEL EL COSTE DE UN REFRESCO ESCALA CON EL ANCHO DE LA VENTANA, no
// con su alto: el cristal va montado girado, el barrido recorre PUERTAS y una
// puerta es una COLUMNA del lienzo. Una franja horizontal fina cuesta casi lo
// mismo que la pantalla entera; una vertical, casi nada.
//
// De ahí esto: antes de mandar el lienzo se mira QUÉ COLUMNAS han cambiado, y
// si el cambio cabe en una franja estrecha se manda solo esa franja. El
// teclado es lo que lo pedía —el cursor entre dos celdas son 90 px y una
// letra nueva son 14—, pero no sabe nada de esto y no tiene por qué: aquí se
// compara el resultado, así que cualquier pantalla que cambie poco en
// horizontal se abarata sola.
//
// Lo que se guarda NO es el lienzo anterior, que serían 48 KB: es una firma
// por cada columna de bytes, 240 bytes en total. La resolución es de 8 px en
// x, que sobra para decidir, y el alto no se acota porque no se paga.
#define COLS_BYTE (N0_PANEL_ANCHO / 8)
// Hasta dónde se estira una ventana antes de rendirse y barrer entero.
//
// ERA 160 Y SE SUBE A 256, y el 160 estaba mal razonado. Decía que por encima
// no compensa «porque se paga el preámbulo de una ventana para acabar
// barriendo media pantalla», y el preámbulo son cuatro órdenes de nueve bytes:
// nada. Una ventana NUNCA es más cara que el barrido entero, así que el tope
// solo tiene sentido como lo que es, el ancho a partir del cual el ahorro deja
// de merecer el fantasma extra que deja la forma de onda rápida.
//
// 256 son 32 columnas de byte, poco más de la mitad del ancho. Lo que lo
// decide es el TABLERO DE INICIO: las aplicaciones van en cuatro columnas de
// unos 115 px de paso, así que moverse una casilla de lado cambia DOS
// casillas, unos 230 px. Con el tope en 160 eso caía al barrido entero —607 ms
// por pulsación— y con 256 entra por la ventana. Moverse en vertical ya
// entraba, porque cambia una sola columna de casillas.
#define VENTANA_MAX 256

// LA FIRMA DE LO QUE HAY EN EL CRISTAL, EN MEMORIA RTC.
//
// La tinta no se borra al dormir: lo que se pintó sigue puesto, y sigue puesto
// cuando el aparato despierta y arranca de cero. Lo único que se perdía era el
// SABERLO, y por eso cada despertar empezaba con un barrido completo —segundo
// y pico de inversión de colores— para volver a enseñar, casi siempre, lo
// mismo que ya estaba.
//
// Son 240 bytes en memoria RTC: una firma por columna de byte. Con ellos, al
// despertar se dibuja el lienzo, se compara, y si no cambió nada no se toca el
// panel. Cero barridos, cero parpadeo, y el aparato aparece encendido en vez
// de aparecer encendiéndose.
//
// Al arrancar de verdad la sección .rtc.data se pone a cero, así que la firma
// no vale y el primer pintado es entero. Que es lo correcto: de un cristal que
// lleva quién sabe cuánto apagado no se sabe nada.
static RTC_DATA_ATTR uint32_t g_col[COLS_BYTE];
static RTC_DATA_ATTR uint32_t g_col_firma;
#define FIRMA_COL 0x434F4C31u  // «COL1»

// EL ORDEN DE LAS DOS VUELTAS NO ES INDIFERENTE, y esto es media firma de
// coste por cada pintado.
//
// La cuenta es la misma —FNV-1a por columna, en orden de y creciente— pero
// antes la vuelta de fuera era la columna y la de dentro la fila, así que para
// cada una de las 60 columnas se recorría EL LIENZO ENTERO leyendo un byte de
// cada 60. El lienzo son 48 KB y vive en la PSRAM: cada uno de esos bytes se
// trae una línea de caché de 32 para aprovechar uno, y la línea ya no está
// cuando le toca el turno a la columna de al lado. Sesenta pasadas de 48 KB.
//
// Con las vueltas al revés el lienzo se lee UNA VEZ y de corrido, que es como
// la memoria externa quiere que la lean, y los 60 acumuladores viven en la
// pila, o sea en memoria interna. El resultado es byte a byte el mismo: cada
// columna sigue viendo sus bytes en el mismo orden.
static void firmas_col(const uint8_t *bits, uint32_t *out) {
    for (int c = 0; c < COLS_BYTE; c++) out[c] = 2166136261u;
    for (int y = 0; y < N0_PANEL_ALTO; y++) {
        const uint8_t *fila = bits + (size_t)y * COLS_BYTE;
        for (int c = 0; c < COLS_BYTE; c++) {
            out[c] ^= fila[c];
            out[c] *= 16777619u;
        }
    }
}

typedef enum { CAMBIO_NADA, CAMBIO_ESTRECHO, CAMBIO_ANCHO } cambio_t;

static cambio_t que_cambio(const uint8_t *bits, int16_t *x, int16_t *w) {
    uint32_t nueva[COLS_BYTE];
    firmas_col(bits, nueva);
    if (g_col_firma != FIRMA_COL) {
        memcpy(g_col, nueva, sizeof(nueva));
        g_col_firma = FIRMA_COL;
        return CAMBIO_ANCHO;  // el primero siempre entero: no hay con qué comparar
    }
    int c0 = -1, c1 = -1, cuantas = 0;
    for (int c = 0; c < COLS_BYTE; c++)
        if (nueva[c] != g_col[c]) {
            if (c0 < 0) c0 = c;
            c1 = c;
            cuantas++;
        }
    memcpy(g_col, nueva, sizeof(nueva));
    if (c0 < 0) return CAMBIO_NADA;
    int ancho = (c1 - c0 + 1) * 8;
    if (ancho > VENTANA_MAX) {
        // POR QUÉ SE DICE CUÁNTAS COLUMNAS CAMBIARON Y NO SOLO EL ANCHO.
        //
        // Esto es una CAJA ENVOLVENTE, y una caja no distingue dos casos que
        // piden arreglos opuestos: «cambió una franja ancha de verdad» y
        // «cambiaron dos cosas pequeñas en extremos opuestos». Lo segundo es
        // lo que pasa cuando la cuña del cursor está en la columna 0 y el
        // porcentaje de batería en la 59: dos columnas de sesenta, y la caja
        // las cuenta como la pantalla entera.
        //
        // El 20-12-2026 se midió en el aparato que la ventana parcial apenas
        // abarata nada (562 ms contra 602), así que este log no está para
        // afinar la ventana: está para saber QUÉ se repinta de más.
        ESP_LOGI(ETQ, "cambio ancho: columnas %d..%d (%d px), %d de %d cambiaron",
                 c0, c1, ancho, cuantas, COLS_BYTE);
        return CAMBIO_ANCHO;
    }
    *x = (int16_t)(c0 * 8);
    *w = (int16_t)ancho;
    return CAMBIO_ESTRECHO;
}

// Hay un campo de texto en pantalla. Lo pone y lo quita pintar(), mirando el
// árbol de vista; aquí solo vive para poder decirlo en el registro una vez y no
// en cada pintado.
static bool g_escribiendo = false;

// La app solo PIDE calibrar; no calibra. Calibrar tarda seis segundos y el
// lanzador le pone un plazo a los manejadores de evento: hacerlo aquí dentro
// devolvía APP-04 (N0_ERR_PLAZO) y la pantalla decía «la app estado falló».
// El lanzador tenía razón. Lo ejecuta el bucle, fuera del plazo.
static n0_err_t sv_teclas_leer(n0_ctx_t *c, n0_teclas_t *out) {
    if (!(c->capacidades & N0_CAP_DEVICE_CONTROL)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    botones_mapa(out);
    return N0_OK;
}

static n0_err_t sv_teclas_fijar(n0_ctx_t *c, const n0_teclas_t *t) {
    if (!(c->capacidades & N0_CAP_DEVICE_CONTROL)) return N0_ERR_SIN_CAP;
    if (!t) return N0_ERR_ARG;
    // Se comprueba AQUÍ además de en la app. La app es quien enseña el aviso,
    // pero el servicio es la última puerta antes de la flash y un mapa con el
    // que no se puede manejar el aparato no se guarda aunque lo pida quien lo
    // pida.
    if (!n0_teclas_utilizable(t, NULL)) return N0_ERR_ARG;
    if (!ajustes_fijar_teclas(t)) return N0_ERR_ALMACEN;
    botones_fijar_mapa(t);
    ESP_LOGI(ETQ, "mapa de teclas nuevo, guardado");
    return N0_OK;
}

static n0_err_t sv_teclas_escuchar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_DEVICE_CONTROL)) return N0_ERR_SIN_CAP;
    botones_escuchar();
    return N0_OK;
}

static n0_err_t sv_pantalla_calibrar(n0_ctx_t *c) {
    (void)c;
    if (!panel_listo()) return N0_ERR_SIN_CAP;
    calibrar_pedido = true;
    return N0_OK;
}

// PREPARAR UN LIBRO: aquí solo se anota. Convertir un .epub tarda segundos y
// esto se llama desde un manejador de evento, que tiene 50 ms. Es el mismo caso
// que sv_pantalla_calibrar, y se resuelve igual: lo hace el bucle.
static char g_preparar_id[N0_LIBRO_ID];
static bool preparar_pedido = false;

// --- El plazo que pide una app ----------------------------------------------
//
// «Vuelve a llamarme dentro de N ms», y llega como N0_EV_PLAZO. Lo pide el
// margen de arrepentimiento de las listas: marcar algo hecho lo manda a
// Completados, pero no de golpe.
//
// LAS DOS MITADES. Apuntar el instante es la fácil; la que hace que esto
// funcione es el CERROJO. Sin él, el árbitro duerme el aparato a los pocos
// segundos de la última tecla —que es exactamente el caso— y el plazo no se
// cumple nunca. Con él, el aparato se queda despierto justo lo que dure.
//
// Y el cerrojo CADUCA, como todos los del árbitro: medio segundo más que el
// plazo. Un cerrojo eterno es un aparato que no duerme, y «el aparato se quedó
// sin batería en el bolsillo» es el fallo más caro que puede tener esto.
#define PLAZO_TOPE_MS 10000u

static uint64_t g_plazo_us;
static int g_plazo_cerrojo = -1;

static void plazo_quitar(void) {
    g_plazo_us = 0;
    if (g_plazo_cerrojo >= 0) {
        n0_cerrojo_soltar(&S.arb, g_plazo_cerrojo);
        g_plazo_cerrojo = -1;
    }
}

static n0_err_t sv_avisar_en(n0_ctx_t *c, uint32_t ms) {
    (void)c;
    if (ms == 0) return N0_ERR_ARG;
    if (ms > PLAZO_TOPE_MS) ms = PLAZO_TOPE_MS;
    // Uno solo: pedir otro sustituye al anterior, y el cerrojo viejo se suelta
    // antes de pedir el nuevo para no ir dejando cerrojos por el camino.
    plazo_quitar();
    g_plazo_cerrojo = n0_cerrojo_pedir(&S.arb, "plazo", ms + 500);
    if (g_plazo_cerrojo < 0) return N0_ERR_CUOTA;  // sin cerrojo no hay promesa
    g_plazo_us = reloj_ahora_us() + (uint64_t)ms * 1000;
    return N0_OK;
}

// Los viajes a la tarjeta y a la NVS, descontados del plazo de la app.
static void no_es_de_la_app(uint64_t us) { S.lanz.us_ajenos += us; }

static n0_err_t sv_libros_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf,
                                uint32_t tope, uint32_t *puestos) {
    int64_t t0 = esp_timer_get_time();
    n0_err_t e = libroteca_texto(c, id, desde, buf, tope, puestos);
    S.lanz.us_ajenos += (uint64_t)(esp_timer_get_time() - t0);
    return e;
}

static n0_err_t sv_libros_n(n0_ctx_t *c, int *n) {
    int64_t t0 = esp_timer_get_time();
    n0_err_t e = libroteca_n(c, n);
    S.lanz.us_ajenos += (uint64_t)(esp_timer_get_time() - t0);
    return e;
}

static n0_err_t sv_libros_preparar(n0_ctx_t *c, const char *id) {
    (void)c;
    if (!id || !id[0]) return N0_ERR_ARG;
    snprintf(g_preparar_id, sizeof(g_preparar_id), "%s", id);
    preparar_pedido = true;
    return N0_OK;
}

// --- Los bytes de un banco de preguntas --------------------------------------
//
// La app pide por hash y recibe el buffer entero; quien lo entiende es
// nucleo/banco.c, que es código del núcleo y se prueba en el ordenador. Aquí
// solo se traen bytes, y no se enciende la radio para traerlos: lo que no esté
// en la cache se bajó —o no— en la última sincronización, y hacer esperar doce
// segundos a que haya IP con una pregunta en la pantalla no es una opción.
static n0_err_t sv_banco_bytes(n0_ctx_t *c, const char *hash64, const char **datos,
                               size_t *n) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!hash64 || !datos) return N0_ERR_ARG;
    size_t cuantos = 0;
    // Leer la tarjeta y comprobar el hash no cuenta en el plazo de la app.
    int64_t t0 = esp_timer_get_time();
    const char *b = contenido_abrir(hash64, &cuantos);
    S.lanz.us_ajenos += (uint64_t)(esp_timer_get_time() - t0);
    if (!b) return N0_ERR_NO_ENCONTRADO;
    *datos = b;
    if (n) *n = cuantos;
    return N0_OK;
}

static n0_err_t sv_test_respuesta(n0_ctx_t *c, const n0_respuesta_t *r) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    return repasos_anotar(r) ? N0_OK : N0_ERR_SIN_CAP;
}

static const n0_plan_tabla_t *sv_tests_plan(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_STORE)) return NULL;
    int64_t t0 = esp_timer_get_time();  // leer la tarjeta no cuenta en el plazo de la app
    const n0_plan_tabla_t *p = repasos_plan();
    S.lanz.us_ajenos += (uint64_t)(esp_timer_get_time() - t0);
    return p;
}

static uint32_t sv_ahora_ms(n0_ctx_t *c) {
    (void)c;
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static n0_err_t sv_tests_gusto(n0_ctx_t *c, uint32_t *v, bool guardar) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (guardar) return ajustes_fijar_tests(*v) ? N0_OK : N0_ERR_ARG;
    return ajustes_tests(v) ? N0_OK : N0_ERR_NO_ENCONTRADO;
}

static const char *sv_banco_por_que(n0_ctx_t *c) {
    (void)c;
    return contenido_por_que();
}

static n0_err_t sv_sync_forzar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_SYNC_FORCE)) return N0_ERR_SIN_CAP;
    return sincronizar_ahora(SINC_A_MANO) ? N0_OK : N0_ERR_ESTADO;
}

// --- El wifi -----------------------------------------------------------------
//
// Buscar redes y entrar en una son las DOS cosas más lentas que puede pedir
// una app: la primera son unos segundos con la radio encendida y la segunda
// hasta doce. Un manejador de evento tiene cincuenta milisegundos, así que
// aquí solo se anota y lo hace el bucle, igual que con calibrar y con
// preparar un libro.
static bool g_wifi_buscar_pedido = false;
static bool g_wifi_conectar_pedido = false;
static char g_wifi_ssid[N0_WIFI_SSID];
// LA CONTRASEÑA, el único sitio de todo el firmware donde está en claro fuera
// de la NVS, y durante el tiempo que tarda el bucle en recogerla: en cuanto
// red_conectar_a() vuelve, esto se pone a cero. No se registra, no se enseña
// y no se guarda aquí.
static char g_wifi_clave[N0_WIFI_CLAVE + 1];
static int g_wifi_ultimo = 0;  // 0 nada todavía, 1 entró, -1 no entró

static n0_err_t sv_wifi_estado(n0_ctx_t *c, n0_wifi_estado_t *out, char *ssid, int16_t cap) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    if (ssid && cap > 0) ssid[0] = 0;
    if (!ajustes_wifi_permitido()) {
        *out = N0_WIFI_APAGADO;
        return N0_OK;
    }
    ajustes_red_t r[AJUSTES_REDES];
    int n = ajustes_redes(r);
    *out = n ? N0_WIFI_LISTO : N0_WIFI_SIN_RED;
    if (ssid && cap > 0) {
        if (n == 1) snprintf(ssid, (size_t)cap, "%s", r[0].ssid);
        else if (n > 1) snprintf(ssid, (size_t)cap, "Redes guardadas: %d", n);
    }
    memset(r, 0, sizeof(r));  // traen las claves
    return N0_OK;
}

static n0_err_t sv_wifi_permitir(n0_ctx_t *c, bool si) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!si) red_apagar();  // apagarlo es apagarlo ahora, no a partir de luego
    return ajustes_fijar_wifi_permitido(si) ? N0_OK : N0_ERR_ALMACEN;
}

static n0_err_t sv_wifi_buscar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!ajustes_wifi_permitido()) return N0_ERR_ESTADO;
    g_wifi_buscar_pedido = true;
    return N0_OK;
}

// Solo los nombres. Al día desde el último sv_wifi_n.
static char g_apuntadas[AJUSTES_REDES][AJUSTES_MAX_SSID + 1];

static bool se_oye(const char *ssid) {
    n0_wifi_red_t h;
    for (int i = 0; red_hallada(i, &h); i++)
        if (!strcmp(h.ssid, ssid)) return true;
    return false;
}

static n0_err_t sv_wifi_olvidar(n0_ctx_t *c, const char *ssid) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    return ajustes_olvidar_red(ssid) ? N0_OK : N0_ERR_ALMACEN;
}

static n0_err_t sv_wifi_n(n0_ctx_t *c, int *n) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!n) return N0_ERR_ARG;
    // Las que se oyen y, detrás, las apuntadas que no: también se tienen que poder olvidar.
    ajustes_red_t r[AJUSTES_REDES];
    const int k = ajustes_redes(r);
    memset(g_apuntadas, 0, sizeof(g_apuntadas));
    for (int i = 0; i < k; i++) memcpy(g_apuntadas[i], r[i].ssid, sizeof(r[i].ssid));
    memset(r, 0, sizeof(r));  // traen las claves
    *n = red_halladas();
    for (int i = 0; i < k; i++) *n += !se_oye(g_apuntadas[i]);
    return N0_OK;
}

static n0_err_t sv_wifi_info(n0_ctx_t *c, int i, n0_wifi_red_t *out) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (red_hallada(i, out)) {
        // La búsqueda pudo ser antes de apuntarla o de olvidarla.
        out->guardada = false;
        for (int k = 0; k < AJUSTES_REDES; k++)
            if (g_apuntadas[k][0] && !strcmp(g_apuntadas[k], out->ssid)) out->guardada = true;
        return N0_OK;
    }
    i -= red_halladas();
    for (int k = 0; k < AJUSTES_REDES && i >= 0; k++) {
        if (!g_apuntadas[k][0] || se_oye(g_apuntadas[k]) || i-- > 0) continue;
        memset(out, 0, sizeof(*out));
        strlcpy(out->ssid, g_apuntadas[k], sizeof(out->ssid));
        out->guardada = out->lejos = true;
        return N0_OK;
    }
    return N0_ERR_NO_ENCONTRADO;
}

static n0_err_t sv_wifi_conectar(n0_ctx_t *c, const char *ssid, const char *clave) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!ssid || !ssid[0]) return N0_ERR_ARG;
    if (!ajustes_wifi_permitido()) return N0_ERR_ESTADO;
    snprintf(g_wifi_ssid, sizeof(g_wifi_ssid), "%s", ssid);
    snprintf(g_wifi_clave, sizeof(g_wifi_clave), "%s", clave ? clave : "");
    g_wifi_conectar_pedido = true;
    return N0_OK;
}

static n0_err_t sv_wifi_ultimo(n0_ctx_t *c, int *resultado) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!resultado) return N0_ERR_ARG;
    *resultado = g_wifi_ultimo;
    return N0_OK;
}

// --- La pantalla cuando todavía no hay panel ---------------------------------
//
// El volcado por consola vive en consolapantalla.c, sin una sola llamada a
// ESP-IDF, para que se compile también en el ordenador: `make consola` enseña
// su salida con pantallas de verdad antes de grabar nada en el aparato.

// El lienzo son 48 000 bytes y NO vive en una estática: se pide al montón
// aquí y se suelta al salir. No es tacañería, es que no cabe de otra forma.
// El aparato tiene 512 KB de SRAM, de los que el enlazador deja unos 341 KB
// para datos, y entre el registro (48 KB), la tabla de entidades (36 KB) y el
// almacén de valores (32 KB) ya no queda sitio para tener a la vez el lienzo
// y la pila de TLS que hace falta para sincronizar. Pintar y sincronizar
// nunca pasan a la vez, así que se turnan el mismo montón.
//
// Si el malloc falla no se pinta y se dice; antes eso era imposible y ahora
// es un fallo normal que tiene que verse, no un cuelgue.

// Cada cuántos refrescos rápidos se intercala uno completo. El rápido va
// directo y deja fantasmas; el completo pasa cada píxel por negro y blanco y
// los limpia, pero tarda del orden de un segundo. Ocho es el compromiso: se
// navega fluido y la limpieza se nota poco porque llega cuando ya hay restos.
// EL LIENZO SE RESERVA AL ARRANCAR Y NO SE SUELTA.
//
// Antes se pedía y se soltaba en cada pintado. Eso funcionó hasta que no:
// el 16-12-2026 el aparato dijo «sin memoria para el lienzo (48 000 B, libres
// 95 148)». Sobraba memoria y aun así no cabía, porque lo que hace falta son
// 48 000 bytes SEGUIDOS y el montón llevaba horas con la radio y el TLS
// entrando y saliendo. Un hueco grande solo está garantizado una vez: nada más
// arrancar, antes de que se levante nada.
//
// El precio es que durante la sincronización hay 48 KB menos. Por eso la línea
// del «mínimo histórico» que imprime el ciclo de sincronización pasa a ser el
// número a vigilar, y por eso ahora también se imprime EL HUECO MÁS GRANDE,
// que es el que decide de verdad si una reserva cabe.
static uint8_t *g_lienzo;

// EL LIENZO VA A LA PSRAM, Y PUEDE IR PORQUE NADIE LO MANDA POR DMA.
//
// Esto se aprendió del peor modo: con la PSRAM recién encendida y la pila de
// main subida a 16 KB, los 48 KB SEGUIDOS de SRAM interna que el lienzo
// necesitaba dejaron de existir, y el aparato se quedó con la pantalla
// congelada repitiendo «sin memoria para el lienzo» en cada tecla. Encender 8
// MB de memoria y quedarse sin sitio para el lienzo: lo que faltaba no era
// memoria, era memoria INTERNA Y SEGUIDA, que es la más cara que hay aquí.
//
// Y el lienzo no la necesita. Al panel no se le manda NUNCA el lienzo: panel.c
// lee fila a fila, las copia a su lote estático —ese sí interno y de DMA— y
// manda el lote. El lienzo solo lo tocan la CPU al pintarlo y la CPU al
// copiarlo, y para eso la caché de la PSRAM basta y sobra. Los 80 MHz en octal
// se notan en microsegundos frente a los 607 ms que tarda un refresco.
//
// Se queda la vuelta atrás a la interna por si algún día la PSRAM no arranca
// —IGNORE_NOTFOUND lo permite—, y entonces esto vuelve a ser lo que era.
static void reservar_lienzo(void) {
    g_lienzo = heap_caps_malloc(PANEL_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    const char *donde = "PSRAM";
    if (!g_lienzo) {
        g_lienzo = heap_caps_malloc(PANEL_BYTES, MALLOC_CAP_8BIT | MALLOC_CAP_INTERNAL);
        donde = "SRAM interna";
    }
    // LOS NÚMEROS QUE SE DAN SON LOS DE LA INTERNA. Con la PSRAM encendida, el
    // «hueco mayor» de MALLOC_CAP_8BIT son 8 MB y no dice nada: el aparato se
    // quedó congelado enseñando «hueco mayor 8257536» mientras lo que faltaba
    // eran 48 KB internos. Un diagnóstico que mide lo que no falta es peor que
    // ninguno.
    if (g_lienzo)
        ESP_LOGI(ETQ, "lienzo reservado en %s: %d B (interna: %u libres, hueco mayor %u)",
                 donde, (int)PANEL_BYTES,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
    else
        ESP_LOGE(ETQ, "no cabe el lienzo ni recién arrancado (%d B, interna: hueco mayor %u)",
                 (int)PANEL_BYTES,
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
}

// --- La alarma de un recordatorio ----------------------------------------------
//
// MIENTRAS SUENA, EL CARTEL SE PINTA EN VEZ DE LA APP, y la app no se entera: sigue abierta
// debajo, con lo que se estuviera escribiendo. Qué ha sonado y qué se ha visto está en memoria
// RTC, porque el cartel aguanta en el cristal con el aparato dormido, y apagado.
static RTC_DATA_ATTR n0_alarma_estado_t g_alarma;
// Para qué alarma se ha puesto el despertador, o 0 si es para otra cosa.
static RTC_DATA_ATTR int64_t g_suena_s;

static n0_alarma_t g_suenan[N0_ALARMAS];
static int las_que_suenan(int *total) {
    *total = 0;
    return g_alarma.hasta_s ? n0_almacen_alarmas(g_alarma.vista_s, g_alarma.hasta_s, g_suenan, N0_ALARMAS, total) : 0;
}

// El cartel, o con `cuadro` de cero en adelante una estampa de su animación.
static bool alarma_dibujar(n0_lienzo_t *l, int cuadro) {
    int total;
    const int n = las_que_suenan(&total);
    if (n == 0) return false;
    // La hora grande es la de ahora, y avanza. Apagado no hay quien la ponga al día: la suya.
    n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    (void)sv_tablero_hora(&S.lanz.propio, &h);
    const char *ahora = g_alarma.apagado ? NULL : h.hora[0] ? h.hora : g_suenan[n - 1].hora;
    if (cuadro < 0) n0_alarma_cartel(l, n0_tema(g_tema), g_suenan, n, total, ahora);
    else n0_alarma_cuadro(l, n0_tema(g_tema), cuadro, g_suenan, n, total, ahora);
    return true;
}

// EL DEL FINAL DEL POMODORO SE QUEDA hasta que se pulse algo: es su título, o NULL si no lo hay. La
// app sigue contando debajo. Si suena un recordatorio, va por encima, y al quitarlo vuelve este.
static const char *g_fin;

// El minuto, ¿se pinta? El cartel, siempre: está por encima de lo que se esté escribiendo.
static bool el_minuto_se_pinta(void) {
    return g_alarma.hasta_s || (!g_escribiendo && !n0_apps_pomodoro_activo(&S.lanz));
}

static void pintar(pinta_t modo) {
    fondo_esperar();  // por si acaso: ver la regla allí
    g_pintados++;
    // Si la reserva del arranque falló se intenta igual: es peor no pintar. Y
    // se intenta por el mismo camino, PSRAM primero: con un malloc() a secas
    // esto solo miraba la SRAM interna, que es justo la que puede faltar.
    if (!g_lienzo) reservar_lienzo();
    uint8_t *bits = g_lienzo;
    if (!bits) {
        ESP_LOGE(ETQ, "sin memoria para el lienzo (%d B, interna: %u libres, hueco mayor %u)",
                 (int)PANEL_BYTES,
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
        return;
    }
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    int64_t t_dibujo = esp_timer_get_time();
    if (!alarma_dibujar(&lz, -1)) {
        // La app se pinta aunque la tape el cartel: del árbol sale si hay un campo de texto abierto.
        n0_pintar(&S.lanz, &lz, n0_tema(g_tema));
        if (g_fin) {
            n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            n0_final_cuadro(&lz, n0_tema(g_tema), N0_FINAL_CUADROS - 1, g_fin);
        }
    }
    ESP_LOGI(ETQ, "dibujar: %d ms", (int)((esp_timer_get_time() - t_dibujo) / 1000));
    // Qué app, qué paso y cuánto tardó: con el código solo no se sabe dónde mirar.
    if (S.lanz.error_pendiente && S.lanz.ultima_app) {
        for (int i = 0; i < S.lanz.n_apps; i++) {
            if (strcmp(S.lanz.apps[i].app->id, S.lanz.ultima_app) != 0) continue;
            const uint32_t *u = S.lanz.apps[i].us_peor;
            ESP_LOGW(ETQ, "falló %s en %s con %s. Peores us: arrancar %u, evento %u, datos %u, "
                          "parar %u, pintar %u",
                     S.lanz.ultima_app, S.lanz.ultimo_gancho, n0_err_codigo(S.lanz.ultimo_err),
                     (unsigned)u[0], (unsigned)u[1], (unsigned)u[3], (unsigned)u[4],
                     (unsigned)u[5]);
        }
    }

    // ¿HAY UN CAMPO DE TEXTO ABIERTO? Se mira en el árbol que se acaba de
    // pintar, y no en una variable que alguien tenga que acordarse de poner y
    // de quitar. Mientras lo haya, ni se duerme por inactividad ni se barre:
    // las dos cosas se llevan por delante lo tecleado y sin guardar.
    //
    // Se recalcula en CADA pintado a propósito. Si la app cierra el campo, el
    // siguiente pintado ya no lo ve y el aparato vuelve a dormirse solo; así no
    // existe el caso de «se quedó puesto para siempre».
    {
        const n0_vista_t *v = n0_ultima_vista();
        bool escribiendo = false;
        for (int16_t i = 0; v && i < v->n; i++)
            if (v->nodos[i].tipo == N0_NODO_ENTRADA) { escribiendo = true; break; }
        if (escribiendo != g_escribiendo) {
            // Con %s y no con un ternario de literales: ESP_LOGI pega el
            // formato con el resto del mensaje, así que el primer argumento
            // tiene que ser UN literal. La cabecera de mentira no lo caza
            // porque allí es una función normal.
            ESP_LOGI(ETQ, "campo de texto %s",
                     escribiendo ? "abierto: ni duermo ni barro" : "cerrado: vuelvo a lo normal");
            g_escribiendo = escribiendo;
        }
        n0_arbitro_sin_interrumpir(&S.arb, escribiendo);
    }
    if (panel_listo()) {
        // El rápido solo vale si el controlador tiene un plano viejo válido,
        // o sea si antes hubo un completo. Por eso el primer pintado pasa
        // rapido=false y por eso un fallo del rápido cae al completo en vez
        // de dejar la pantalla a medias.
        panel_err_t e;
        // SIEMPRE se recalcula la firma, sea cual sea el modo: describe lo
        // que queda en el cristal, y si se dejara sin actualizar tras un
        // completo, la siguiente ventana se calcularía contra una imagen que
        // ya no está y dejaría píxeles viejos sin barrer.
        int16_t vx = 0, vw = 0;
        cambio_t cam = que_cambio(bits, &vx, &vw);
        // El aviso de «sincronizando» se pinta DIRECTAMENTE sobre el cristal,
        // sin pasar por el lienzo, así que la firma no lo conoce. Mientras
        // esté puesto, una ventana estrecha no lo borraría y se quedaría ahí
        // colgado: con el aviso puesto se barre entero.
        if (g_aviso_puesto && cam != CAMBIO_ANCHO) cam = CAMBIO_ANCHO;
        // De blanco a negro con un rápido se queda debajo el tema de antes.
        if (g_tema_nuevo) modo = PINTA_LIMPIEZA;
        g_tema_nuevo = false;
        // Ni debajo de una app un cartel, que es casi todo tinta. Ni debajo del otro.
        static int habia_cartel;
        const int cartel = g_alarma.hasta_s ? 1 : g_fin ? 2 : 0;
        if (habia_cartel && habia_cartel != cartel) modo = PINTA_LIMPIEZA;
        habia_cartel = cartel;
        if (g_calibrada) rapidos = 0;
        g_calibrada = false;
        // Con el cristal en blanco, un rápido compararía contra algo que ya no está.
        if (g_cristal_en_blanco) modo = PINTA_COMPLETA;
        g_cristal_en_blanco = false;
        if (cam == CAMBIO_NADA &&
            (modo == PINTA_RAPIDA || modo == PINTA_DESPERTAR || modo == PINTA_RELOJ)) {
            // Nada cambió: no se barre. Un barrido que no cambia nada es
            // medio segundo de parpadeo para enseñar lo mismo. Solo vale
            // para el rápido: una limpieza se pide precisamente para
            // refrescar lo que YA hay.
            return;
        }
        if (modo == PINTA_RELOJ) {
            // El minuto. Si cambió poco —lo normal: un dígito— va por ventana
            // y no suma deuda. Si cambió mucho es que la pantalla de turno
            // enseña algo más que la hora, y entonces se barre a conciencia:
            // con el aparato quieto no hay prisa y el cristal queda limpio.
            if (cam == CAMBIO_ESTRECHO) {
                int ms = 0;
                e = panel_pintar_parcial(bits, vx, 0, vw, N0_PANEL_ALTO, &ms);
                if (e != PANEL_OK) {
                    ESP_LOGW(ETQ, "la ventana del reloj falló (%s): barro entero",
                             panel_err_str(e));
                    e = panel_pintar_limpiando(bits);
                    rapidos = 0;
                }
            } else {
                // Cambió algo más que la hora, casi siempre la batería, que está
                // en la otra punta. Aquí se barría en negativo; un rápido entero
                // enseña lo mismo y no da un fogonazo sin que nadie toque nada.
                e = panel_pintar_rapido(bits);
                rapidos++;
            }
        } else if (modo == PINTA_RAPIDA && cam == CAMBIO_ESTRECHO && rapidos < RAPIDOS_SEGUIDOS) {
            int ms = 0;
            e = panel_pintar_parcial(bits, vx, 0, vw, N0_PANEL_ALTO, &ms);
            if (e == PANEL_OK) {
                ESP_LOGD(ETQ, "ventana de %d px en x=%d: %d ms", vw, vx, ms);
                // Una ventana ensucia como un rápido, así que cuenta igual
                // para el barrido de limpieza. No contarla dejaría el
                // fantasma acumulándose sin que nada lo fregara.
                rapidos++;
            } else {
                ESP_LOGW(ETQ, "la ventana falló (%s): voy al rápido", panel_err_str(e));
                e = panel_pintar_rapido(bits);
                if (e == PANEL_OK) rapidos++;
            }
        } else if (modo == PINTA_RAPIDA && rapidos < RAPIDOS_SEGUIDOS) {
            e = panel_pintar_rapido(bits);
            if (e == PANEL_OK) {
                rapidos++;
            } else {
                ESP_LOGW(ETQ, "el refresco rápido falló (%s): voy al completo",
                         panel_err_str(e));
                e = panel_pintar(bits);
                rapidos = 0;
            }
        } else if (modo == PINTA_LIMPIEZA) {
            // Limpieza. NO es el mismo completo del arranque: ese siembra el
            // plano viejo en blanco, y con semilla blanca el barrido solo
            // redibuja lo que va a negro y deja el fondo aparcado con el
            // fantasma puesto. El de fregar siembra el complemento, así que
            // cada píxel pasa por una transición.
            ESP_LOGI(ETQ, "barrido de limpieza tras %u rápidos", rapidos);
            e = panel_pintar_limpiando(bits);
            rapidos = 0;
        } else {
            e = panel_pintar(bits);
            rapidos = 0;
        }
        if (e != PANEL_OK) {
            ESP_LOGE(ETQ, "el panel falló: %s", panel_err_str(e));
            // Si el barrido falló, lo que hay en el cristal ya no es lo que
            // dice la firma. Se invalida para que el siguiente pintado sea
            // entero en vez de una ventana calculada sobre una mentira.
            g_col_firma = 0;
        } else {
            g_pintado_alguna_vez = true;
        }
        // Lo que se acaba de pintar ya no lleva el aviso: si estaba puesto,
        // está en la pantalla vieja y no en esta.
        g_aviso_puesto = false;
    } else {
        // Las dos: los bloques para mirarlos por encima, y la pantalla
        // exacta para herramientas/pantalla.py. El «ruido» de 64 KB por
        // refresco no es ruido cuando la consola ES la pantalla.
        consola_pantalla(bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        consola_pantalla_base64(bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    }
}

// --- El Pomodoro ---------------------------------------------------------------
//
// El motor es nucleo/pomodoro.c y no sabe ni qué hora es. Aquí se le guarda, se mira si
// ha cambiado el minuto y se monta el número del final. Funciona igual con la app
// cerrada: lo que cuenta es la hora a la que empezó.

static void pomodoro_guardar(void) {
    n0_pomo_t *p = n0_pomo();
    if (!p->sucio) return;
    // Se da por guardado aunque falle: reintentarlo en cada vuelta serían cien
    // escrituras por segundo contra una flash que acaba de decir que no.
    p->sucio = false;
    if (!ajustes_fijar_pomodoro(&p->d, sizeof(p->d)))
        ESP_LOGE(ETQ, "no se pudo guardar el pomodoro");
}

// EL DIARIO, que es de donde salen las estadísticas. Se guarda al cerrar y al dormir, y si se
// sigue despierto, cada cinco minutos: con cada página serían cientos de escrituras al día.
#define DIARIO_CADA_US (5 * 60 * 1000000LL)
static void diario_guardar(bool ya) {
    static int64_t ultima;
    n0_diario_t *d = n0_diario();
    const int64_t t = esp_timer_get_time();
    if (!d->sucio || (!ya && t - ultima < DIARIO_CADA_US)) return;
    ultima = t;
    d->sucio = false;
    if (!ajustes_fijar_diario(&d->d, sizeof(d->d))) ESP_LOGE(ETQ, "no se pudo guardar el diario");
}

static void pomodoro_cargar(void) {
    static n0_pomo_datos_t d;
    size_t n = ajustes_pomodoro(&d, sizeof(d));
    int64_t ahora = reloj_ahora_s();
    bool ok = n0_pomo_cargar(n0_pomo(), &d, n, ahora, reloj_desfase_s(ahora));
    if (n > 0 && !ok) ESP_LOGW(ETQ, "pomodoro guardado que no cuadra (%u B): de fábrica", (unsigned)n);
    pomodoro_guardar();
}

// La del final del Pomodoro, las veces que digan los ajustes. Sin `titulo` es la de un recordatorio.
// Una tecla la corta, y se queda en la cola: la recoge quien llama, o cartel_tecla().
static void animar(const char *titulo, int cuadros) {
    if (!panel_listo() || !g_lienzo) return;
    if (!g_pintado_alguna_vez) return;  // un rápido necesita algo debajo
    for (int k = 0; k < cuadros; k++) {
        if (botones_en_cola() || botones_alguno_pulsado()) break;
        n0_lienzo_t lz;
        n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        if (titulo) n0_final_cuadro(&lz, n0_tema(g_tema), k, titulo);
        else if (!alarma_dibujar(&lz, k)) break;
        if (panel_pintar_rapido(g_lienzo) != PANEL_OK) break;
        rapidos++;
    }
    // Se ha pintado sin pasar por pintar(): lo que dice la firma ya no es verdad.
    g_col_firma = 0;
}

// Lo que toque ahora mismo. Se llama en cada vuelta del bucle y en cada cabezada.
static void pomodoro_vuelta(void) {
    static int16_t minutos = -1;
    pomodoro_guardar();
    n0_pomo_t *p = n0_pomo();
    int64_t ahora = reloj_ahora_s();
    if (ahora <= 0 || p->d.estado != N0_POMO_CORRIENDO) {
        minutos = -1;
        return;
    }
    n0_pomo_foto_t f;
    n0_pomo_foto(p, ahora, &f);
    if (f.terminado && !p->avisado) {
        p->avisado = true;
        minutos = f.minutos;
        ESP_LOGI(ETQ, "pomodoro: se acabó el tiempo");
        if (!n0_apps_pomodoro_delante(&S.lanz)) ESP_LOGW(ETQ, "no se pudo abrir el pomodoro");
        g_fin = f.fase == N0_POMO_CONCENTRACION ? "Fin del enfoque" : "Fin del descanso";
        animar(g_fin, n0_pomo_repeticiones(p) * N0_FINAL_CUADROS);
        // Con una tecla esperando no se barre: ella quita el cartel, y son dos segundos menos.
        if (!botones_en_cola()) pintar(PINTA_LIMPIEZA);
        return;
    }
    if (f.minutos == minutos) return;
    bool primero = minutos < 0;  // acaba de empezar: lo ha pintado la propia tecla
    minutos = f.minutos;
    if (!primero && !g_fin && n0_apps_pomodoro_activo(&S.lanz)) pintar(PINTA_RELOJ);
}

// Espera a que suelten y tira lo pulsado.
static void tragar_teclas(void) {
    for (int i = 0; i < 150 && botones_alguno_pulsado(); i++) vTaskDelay(pdMS_TO_TICKS(10));
    n0_evento_t ev;
    while (botones_siguiente(&ev)) {}
}

// Pone el cartel, con su animación. Lo que se pulse mientras tanto no era para él: se corta la
// animación y se tira, que nadie quite una alarma sin haberla leído.
static void alarma_sonar(void) {
    int total;
    const int n = las_que_suenan(&total);
    if (n == 0) return;
    ESP_LOGI(ETQ, "alarma: %d recordatorios, %s", total, g_alarma.apagado ? "apagado" : "encendido");
    if (!g_pintado_alguna_vez) pintar(PINTA_COMPLETA);  // un rápido necesita algo debajo
    animar(NULL, n0_alarma_cuadros(n0_tema(g_tema)));
    pintar(PINTA_LIMPIEZA);
    // Apagado, lo que se esté pulsando puede ser el botón de encender: lo mira quien llama.
    if (!g_alarma.apagado) tragar_teclas();
}

static void alarma_vuelta(void) {
    static int64_t mirado;
    const int64_t ahora = reloj_ahora_s();
    if (ahora == mirado) return;
    mirado = ahora;
    switch (n0_alarma_mirar(&g_alarma, ahora)) {
        case N0_ALARMA_SUENA: alarma_sonar(); break;
        case N0_ALARMA_SE_FUE: pintar(PINTA_LIMPIEZA); break;
        default: break;
    }
}

// Con el cartel puesto, cualquier tecla lo quita, y la pulsación se gasta en eso. La de encendido
// también, que no deja evento. Dice si había cartel.
static bool cartel_tecla(void) {
    if (!g_alarma.hasta_s && !g_fin) return false;
    tragar_teclas();
    // De uno en uno, y el del recordatorio es el que se ve.
    if (g_alarma.hasta_s) n0_alarma_quitar(&g_alarma);
    else g_fin = NULL;
    return true;
}

// Dentro de cuánto despertarse solo: la alarma, o la red si toca antes. `red_s` es -1 si no toca.
//
// EL OSCILADOR DEL SUEÑO SE VA, hasta un par de puntos por cien. Con la red se llega tarde a
// propósito, que llegar antes es despertar para nada. Con la alarma se llega antes, y lo que falte
// lo dice el reloj bueno al despertar: ver app_main.
static int64_t despertar_en(int64_t red_s) {
    const int64_t ahora = reloj_ahora_s(), a = n0_alarma_faltan_s(&g_alarma, ahora);
    const int64_t pronto = a - a / 32 - 5;
    g_suena_s = 0;
    if (red_s >= 0) red_s += 60;
    if (a < 0 || (red_s >= 0 && red_s < pronto)) return red_s;
    g_suena_s = ahora + a;
    return pronto > 0 ? pronto : 0;
}

// Milisegundos hasta que haya que volver a mirar, o `tope` si no hay nada contando. Con
// la app cerrada solo importa el final.
static int64_t pomodoro_espera_ms(int64_t tope) {
    int64_t ahora = reloj_ahora_s();
    n0_pomo_t *p = n0_pomo();
    if (!n0_pomo_contando(p, ahora)) return tope;
    n0_pomo_foto_t f;
    n0_pomo_foto(p, ahora, &f);
    int64_t s = n0_apps_pomodoro_activo(&S.lanz) ? f.cambia_en_s : f.queda_s > 0 ? f.queda_s : 60;
    // El reloj va a segundos: medio de más, para no despertar rozando.
    int64_t ms = s * 1000 + 500;
    return ms < tope ? ms : tope;
}

// --- Apagar ------------------------------------------------------------------

// Deja la pantalla de apagado puesta y DUERME PARA SIEMPRE. No vuelve.
//
// El orden importa y no es el obvio: primero se pinta y LUEGO se duerme el
// panel. La tinta conserva lo último que recibió sin gastar nada, así que lo
// que quede en el cristal es lo que se va a ver mientras el aparato esté
// apagado —días, semanas—. Dormir el panel antes dejaría puesta la última
// pantalla de la app, que es justo lo que no dice «esto está apagado».
//
// Y se pinta con un refresco COMPLETO a propósito, aunque tarde 1,3 s. Esta
// pantalla es casi toda tinta, el rápido no la asentaría bien y además es la
// que más tiempo va a estar puesta: un fantasma aquí se queda semanas.
// DÓNDE ESTABAS, EN MEMORIA RTC.
//
// Del sueño profundo se vuelve ARRANCANDO: la RAM se pierde a propósito, y con
// ella la selección de la pantalla de inicio. El efecto, visto el 17-12-2026,
// es que el aparato «se despista»: estabas en la segunda aplicación, lo dejas
// un rato, le das a una tecla y vuelve a la primera. No es un fallo de la
// navegación; es que ese aparato de después no es el mismo de antes y no tenía
// forma de saberlo.
//
// Cuatro bytes en memoria RTC arreglan el síntoma entero. No se guarda la pila
// de apps —eso sí que se pierde, y debe perderse, porque una app a medias no
// se puede reconstruir de cuatro bytes—, solo por dónde ibas en el inicio.
static RTC_DATA_ATTR int32_t g_sel_inicio;
static RTC_DATA_ATTR uint32_t g_sel_firma;
#define SEL_FIRMA 0x53454C30u  // «SEL0»

// La portada que hay en el lienzo, al cristal.
static bool g_portada_sembrada, g_portada_bien;
static void portada_al_cristal(void) {
    g_portada_bien = false;
    panel_err_t e = g_portada_sembrada ? panel_pintar_rapido(g_lienzo) : panel_pintar(g_lienzo);
    if (g_portada_sembrada && e != PANEL_OK) e = panel_pintar(g_lienzo);
    if (e != PANEL_OK) {
        ESP_LOGE(ETQ, "no pude pintar la portada: %s", panel_err_str(e));
        return;
    }
    // Un completo deja el plano viejo del controlador al día, así que a partir
    // de aquí el refresco rápido ya vale. Importa al encender: el tablero que
    // viene detrás se pinta en 607 ms y no en 1339.
    g_pintado_alguna_vez = true;

    // Y LA FIRMA, QUE FALTABA, Y COSTÓ UN «SE QUEDA EN ENCENDIENDO».
    //
    // Esta función pinta en el panel SIN pasar por pintar(), así que no tocaba
    // g_col. Y g_col vive en memoria RTC: sobrevive al apagón. O sea que al
    // encender, el primer pintado comparaba el tablero contra la firma del
    // tablero DE ANTES de apagarse, decía «no ha cambiado nada» y no pintaba.
    // El cristal se quedaba enseñando «ENCENDIENDO» hasta que pulsabas algo,
    // que es justo como llegó el informe.
    //
    // Se apunta lo que se acaba de pintar, que es la verdad: así el pintado
    // siguiente ve que el cristal enseña una portada, no un tablero, y lo
    // cambia entero. No se invalida y ya está porque la firma no es una
    // bandera: es una descripción de lo que hay en el cristal.
    firmas_col(g_lienzo, g_col);
    g_col_firma = FIRMA_COL;
    g_portada_bien = true;
}

// La portada, en el lienzo. Al apagar, el recordatorio que haya sonado apagado y, si no, lo que se
// haya elegido en Ajustes; lo demás es siempre el logotipo. Falso si no hay lienzo.
static bool dibujar_portada(const char *rotulo) {
    if (!g_lienzo) reservar_lienzo();
    if (!g_lienzo) return false;
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    bool hoja = false;
    if (!strcmp(rotulo, "APAGADO")) {
        if (g_alarma.apagado && alarma_dibujar(&lz, -1)) return true;
        n0_trozo_fila_t *filas = pedir_psram(sizeof(*filas) * N0_HOJA_FILAS_TOTAL);
        hoja = n0_pintar_apagado(&S.lanz, &lz, n0_tema(g_tema), NITR0S_VERSION, filas);
        free(filas);
    }
    if (!hoja) n0_portada(&lz, NITR0S_VERSION, rotulo, n0_tema(g_tema));
    return true;
}

// La portada con un rótulo abajo. Se pinta en DOS momentos y por eso es una
// función: al apagar, diciendo cómo se vuelve a encender, y al encender con el
// botón, diciendo que ya se puede soltar.
//
// Devuelve si llegó al cristal. Si no hay panel no es un fallo del que haya que
// volverse: el aparato funciona por la consola serie y lo dice al arrancar.
//
// `antes`, si no es nulo, es el rótulo de la portada que debería seguir puesta en
// el cristal. Si la firma confirma que es así, se le dice al controlador y la
// nueva entra con un refresco rápido: medio segundo en vez de 1339 ms.
//
// `a_la_vez`: no espera al cristal. Solo justo antes de sincronizar, que es quien espera.
static bool pintar_portada(const char *rotulo, const char *antes, bool a_la_vez) {
    if (!g_lienzo) reservar_lienzo();
    if (!g_lienzo) return false;
    n0_lienzo_t lz;
    bool sembrada = false;
    if (antes && panel_listo() && g_col_firma == FIRMA_COL) {
        n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_portada(&lz, NITR0S_VERSION, antes, n0_tema(g_tema));
        uint32_t f[COLS_BYTE];
        firmas_col(g_lienzo, f);
        sembrada = memcmp(f, g_col, sizeof(f)) == 0 && panel_sembrar(g_lienzo) == PANEL_OK;
    }
    dibujar_portada(rotulo);
    if (!panel_listo()) {
        consola_pantalla(g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        return false;
    }
    g_portada_sembrada = sembrada;
    if (a_la_vez) {
        fondo_lanzar(portada_al_cristal);
        return true;
    }
    portada_al_cristal();
    return g_portada_bien;
}
// Las apps cerradas y todo escrito: de aquí se va a apagar o a cambiar de versión.
static void recoger(void) {
    actualiza_sana();
    repasos_vaciar();
    // Apagar SÍ olvida dónde estabas. Encender es empezar, y quien enciende
    // espera la primera aplicación, no la que dejó ayer a medias.
    g_sel_firma = 0;

    // Primero se cierran las apps y se vuelca el registro. Da igual por dónde
    // haya entrado la orden —la acción APAGAR o el botón de encendido—: lo
    // escrito tiene que sobrevivir al apagón, y de aquí abajo ya no se vuelve.
    n0_desenrollar(&S.lanz);
    {
        int64_t ahora = reloj_ahora_s();
        n0_pomo_al_apagar(n0_pomo(), ahora, reloj_desfase_s(ahora));
        pomodoro_guardar();
    }
    diario_guardar(true);
    guardado_anadir(GUARDADO_SALIDA, S.al->log, S.al->n);
    libroteca_guardar();  // aquí, que más abajo se desmonta la tarjeta
}

// Cuánto falta para la sincronización de la mañana con el aparato apagado, o -1.
static int64_t faltan_apagado_s(void) {
    if (!S.hay_red || !ajustes_wifi_permitido()) return -1;
    const n0_agenda_ahora_t h = para_la_agenda();
    return n0_agenda_apagado_s(&g_agenda, &h);
}

static void dejar_apagado(void);
static void apagar_de_verdad(void) {
    ESP_LOGI(ETQ, "apagando (%s)", NITR0S_VERSION);
    n0_alarma_quitar(&g_alarma);
    recoger();

    // AQUÍ PONE «APAGADO», Y SON DOS PALABRAS Y NO UNA INSTRUCCIÓN.
    //
    // Aquí llegó a poner «MANTÉN EL BOTÓN PARA ENCENDER», con este
    // razonamiento: encender pide mantener el botón 1200 ms, la tinta no se
    // borra, así que con el dedo en el botón lo que se lee es «APAGADO», que
    // dice lo contrario de lo que está pasando. El autor lo quitó el
    // 20-12-2026, y queda escrito aquí para que no vuelva a entrar solo.
    //
    // Su diseño son dos estados y ya está: APAGADO mientras lo está, y
    // ENCENDIENDO en cuanto el botón cuenta, que es la señal de que se puede
    // soltar. El aviso de arriba no era un tercer estado, era este mismo
    // haciendo dos trabajos, y una pantalla de apagado que te da órdenes no
    // dice lo que más falta hace saber: que está apagado.
    //
    // Quien coge el relevo es el arranque, en 1·0·1, que pinta «ENCENDIENDO».
    if (!pintar_portada("APAGADO", NULL, false))
        ESP_LOGW(ETQ, "la pantalla de apagado no llegó al cristal: apago igual");
    dejar_apagado();
}

// Con las apps ya recogidas y la pantalla de apagado puesta.
static void dejar_apagado(void) {
    // La tarjeta, desmontada. Una FAT a medio escribir es una FAT rota, y la
    // tarjeta es de quien usa el aparato: lleva sus libros y los escribió
    // desde un ordenador. De aquí abajo ya no se vuelve.
    tarjeta_desmontar();

    // La radio antes que el panel: encendida consume más que todo lo demás
    // junto, y el aparato no va a volver a mirarla.
    red_apagar();
    panel_dormir();
    sueno_apagar(despertar_en(faltan_apagado_s()));  // no vuelve
}

// Despertado solo con el aparato apagado, y ya hecho lo que fuera: a apagarse otra vez. El cristal
// solo se toca si lo que enseña la pantalla de apagado ya no es lo mismo. Vuelve solo si alguien
// mantiene el botón de encendido.
static void volver_a_apagado(void) {
    if (botones_encendido_pulsado() && botones_encendido_mantenido(BOTONES_ENCENDER_MS)) return;
    ESP_LOGI(ETQ, "me vuelvo a apagar");
    recoger();
    if (panel_listo()) {
        uint32_t f[COLS_BYTE];
        if (!dibujar_portada("APAGADO")) dejar_apagado();
        firmas_col(g_lienzo, f);
        if (g_col_firma != FIRMA_COL || memcmp(f, g_col, sizeof(f)) != 0) {
            g_portada_sembrada = false;
            portada_al_cristal();
        }
    }
    dejar_apagado();
}

// LA DE LA MAÑANA, APAGADO. Se despierta sola, se pone al día y se vuelve a apagar, y desde
// fuera no se nota: el cristal solo cambia si lo que enseña la pantalla de apagado —el
// horario, la compra— ya no es lo mismo. Vuelve como la de arriba.
static void ponerse_al_dia_apagado(void) {
    ESP_LOGI(ETQ, "apagado, y es la hora de sincronizar");
    const bool ok = sincronizar_ahora(SINC_APAGADO);
    ESP_LOGI(ETQ, "sincronizado: %s", ok ? "sí" : "no");
    volver_a_apagado();
}

// UN RECORDATORIO, APAGADO: la animación, y a dormir otra vez con el cartel puesto, que dice
// que está apagado. No espera a nadie: quedarse despierto gastaría lo que apagarlo quería ahorrar.
static void sonar_apagado(void) {
    g_alarma.apagado = true;
    alarma_vuelta();
    volver_a_apagado();
}

// Han mantenido el botón mientras hacía algo apagado: es encender, como siempre.
static bool encender_de_apagado(void) {
    botones_encendido_perdonar();
    (void)botones_apagado_pedido();  // lo que llevara mantenido hasta aquí
    pintar_portada("ENCENDIENDO", "APAGADO", false);
    return true;
}

// Cambiar de versión lo hace el bucle: son unos veinte segundos.
static bool version_pedida, version_anterior;
static n0_err_t sv_fw_poner(n0_ctx_t *c, bool anterior) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    version_pedida = true;
    version_anterior = anterior;
    return N0_OK;
}

// Vuelve solo si no se ha podido, y sin haber cerrado nada.
static void cambiar_de_version(bool anterior) {
    if (!actualiza_preparar(anterior)) {
        ESP_LOGE(ETQ, "no se ha podido cambiar de versión");
        return;
    }
    recoger();
    n0_alarma_quitar(&g_alarma);
    pintar_portada("ACTUALIZANDO", NULL, false);
    tarjeta_desmontar();
    red_apagar();
    panel_dormir();
    actualiza_poner(anterior);  // no vuelve
}

// El servicio que ve el núcleo. Apagar lo pide una ACCIÓN, y la acción puede
// venir de una combinación de teclas; el botón de encendido no pasa por aquí
// porque no pasa por el mapa.
static n0_err_t sv_apagar(n0_ctx_t *c) {
    (void)c;
    apagar_de_verdad();
    return N0_OK;  // inalcanzable: lo de arriba no vuelve
}

// --- Cabezadas ---------------------------------------------------------------

// Ha bajado algo sin que nadie tocara nada: que la app se entere, y a la pantalla.
static void avisar_de_datos(void) {
    n0_evento_t ev = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
    n0_evento(&S.lanz, &ev);
    pintar(PINTA_RAPIDA);
}

// Duerme ligero hasta que alguien pulse o se acabe el plazo. Devuelve true si hay
// que seguir usando el aparato, false si toca dormir profundo.
//
// CADA MINUTO ABRE UN OJO para poner la hora al día. Antes, a los pocos segundos
// de dejarlo en la mesa el inicio se quedaba clavado en la hora a la que lo
// soltaste. En una pantalla sin reloj el lienzo sale igual y el panel no se toca.
static bool cabecear(n0_decision_t d, int64_t *min_pintado) {
    // Con la radio encendida el sueño ligero no entra.
    red_apagar();
    if (rapidos >= LIMPIAR_EN_CABEZADA && !g_escribiendo && !g_alarma.hasta_s && !g_fin) pintar(PINTA_LIMPIEZA);

    n0_arbitro_dormir(&S.arb, d);
    // Los cerrojos se han soltado todos; el del plazo de una app, también.
    g_plazo_cerrojo = -1;

    int64_t fin = esp_timer_get_time() + CABEZADAS_MS * 1000;
    bool seguir = false;
    for (;;) {
        if (botones_alguno_pulsado() || botones_en_cola()) { seguir = true; break; }
        // CON EL POMODORO CONTANDO NO SE PASA AL PROFUNDO: ahí se pierden la pantalla y
        // el aviso. El plazo empieza a correr cuando deja de contar, y siempre deja:
        // olvidado, para solo una hora después de cumplirse.
        const bool pomo = n0_pomo_contando(n0_pomo(), reloj_ahora_s());
        if (pomo) fin = esp_timer_get_time() + CABEZADAS_MS * 1000;
        int64_t queda_ms = (fin - esp_timer_get_time()) / 1000;
        if (queda_ms <= 0) break;
        int64_t s = reloj_ahora_s();
        // Medio segundo de más, para no despertar rozando el cambio de minuto.
        int64_t al_minuto = s > 0 ? (60 - s % 60) * 1000 + 500 : queda_ms;
        // Su pantalla no enseña la hora: se despierta en SUS minutos y no en los del reloj.
        if (pomo && !el_minuto_se_pinta()) al_minuto = queda_ms;
        al_minuto = pomodoro_espera_ms(al_minuto);
        const int64_t suena = n0_alarma_faltan_s(&g_alarma, s);
        if (suena >= 0 && suena * 1000 + 500 < al_minuto) al_minuto = suena * 1000 + 500;
        sueno_cabezada_t c =
            sueno_cabezada((uint32_t)(al_minuto < queda_ms ? al_minuto : queda_ms));
        if (c == SUENO_CABEZADA_NO) {
            if (!pomo) break;
            // Si no se puede dormir, se espera despierto: mejor batería que perder el aviso.
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        reloj_tras_dormir();
        int64_t m = reloj_ahora_s() > 0 ? reloj_ahora_s() / 60 : -1;
        if (c == SUENO_CABEZADA_BOTON) {
            // El minuto se da por pintado: lo pintará la propia pulsación. Si no,
            // el tic del reloj se colaría delante y serían dos refrescos.
            if (m >= 0) *min_pintado = m;
            if (cartel_tecla()) pintar(PINTA_LIMPIEZA);
            seguir = true;
            break;
        }
        pomodoro_vuelta();
        alarma_vuelta();
        if (m >= 0 && m != *min_pintado && (g_alarma.hasta_s || !g_escribiendo)) {
            *min_pintado = m;
            if (el_minuto_se_pinta()) pintar(PINTA_RELOJ);
        }
        // Enchufar el cable durante la cabezada: el ordenador solo lo ve con el
        // chip despierto, así que se le da un momento para que se presente.
        //
        // SIN MIRAR LA PATA DE CARGA. Es el STAT del cargador, alta solo
        // MIENTRAS CARGA: con la batería llena está baja aunque haya cable, y el
        // Mac no veía el aparato (22-12-2026). Es un segundo por minuto durante
        // media hora como mucho, y una tecla lo corta en el acto.
        bateria_vuelta();
        repasos_vaciar();
        if (!g_escribiendo && sincronizar_si_toca()) {
            avisar_de_datos();
            int64_t m2 = reloj_ahora_s() > 0 ? reloj_ahora_s() / 60 : -1;
            if (m2 >= 0) *min_pintado = m2;
        }
        for (int k = 0; k < 50 && !seguir; k++) {
            vTaskDelay(pdMS_TO_TICKS(20));
            seguir = usb_serial_jtag_is_connected() || botones_alguno_pulsado();
        }
        if (seguir) break;
    }
    if (!seguir) n0_arbitro_despertar(&S.arb, N0_DESPERTAR_TEMPORIZADOR);
    return seguir;
}

// --- Arranque ----------------------------------------------------------------

// Segundos hasta la próxima vez que toca buscar red, o -1.
static int64_t faltan_s(void) {
    if (!S.hay_red || !ajustes_wifi_permitido()) return -1;
    const n0_agenda_ahora_t h = para_la_agenda();
    const int64_t f = n0_agenda_faltan_s(&g_agenda, &h);
    // Cinco minutos como poco: lo que no se ha podido hacer despierto no va a poder ahora.
    return f >= 0 && f < 300 ? 300 : f;
}

// Si alguno no se guarda, vale hasta apagar.
static int sv_gusto(n0_ctx_t *c, n0_gusto_t cual, int poner) {
    (void)c;
    if (cual != N0_GUSTO_TEMA) {
        if (poner >= 0 && (uint32_t)poner != g_trozos[cual]) ajustes_fijar_gusto(cual, g_trozos[cual] = (uint32_t)poner);
        return (int)g_trozos[cual];
    }
    if (poner >= 0 && poner < N0_TEMAS && poner != g_tema) {
        g_tema = poner;
        g_tema_nuevo = true;
        ajustes_fijar_gusto(cual, (uint32_t)poner);
    }
    return g_tema;
}

#ifdef NITR0S_MEDIR
#include "medir.h"
#endif

void app_main(void) {
    // 1. La contabilidad primero: un reinicio por cuelgue tiene que quedar
    //    contado aunque todo lo de abajo falle.
    n0_contabilidad_t *cont = sueno_contabilidad();
    n0_causa_t causa = sueno_causa();
    // Este arranque viene de un apagado de verdad, no de un enchufe. Cambia dos
    // cosas: no se abre la ventana de reconfigurar por consola, y hay prisa por
    // enseñar algo, porque el cristal está enseñando «APAGADO».
    bool vengo_de_apagado = false;
    ESP_LOGI(ETQ, "arranque: %s, %u B de montón, %s", n0_causa_str(causa),
             (unsigned)esp_get_free_heap_size(), NITR0S_VERSION);
    // LA PSRAM, DICHA EN VOZ ALTA. Va encendida en octal y con
    // IGNORE_NOTFOUND, o sea que si no arrancara el aparato seguiría
    // funcionando y nadie se enteraría hasta que un .epub volviera a fallar
    // por falta de memoria. Esta línea es para enterarse antes.
    {
        size_t psram = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
        if (psram > 0)
            ESP_LOGI(ETQ, "PSRAM: %u KB libres (hueco mayor %u KB)",
                     (unsigned)(psram / 1024),
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024));
        else
            ESP_LOGW(ETQ, "sin PSRAM: los .epub grandes no se podrán convertir");
    }
    // Lo que se vio al dormir la última vez. Casi siempre no hay nada que
    // contar; cuando lo hay, es la explicación de por qué el aparato no para
    // de arrancar, y es lo primero que se quiere leer al enchufar el cable.
    if (sueno_patas_caidas())
        ESP_LOGW(ETQ, "la última vez que me dormí había patas bajas: 0x%08x",
                 (unsigned)sueno_patas_caidas());

    // 1·0. ¿VENIMOS DE ESTAR APAGADOS? Entonces hay que mantener el botón.
    //
    // Va lo PRIMERO de todo, antes incluso de reservar el lienzo, porque lo
    // que decide es si este arranque va a existir siquiera. Despertar un
    // aparato en un bolsillo es barato; encenderlo no debería serlo, y la
    // única forma de que «mantener para encender» exista es esta: el chip
    // despierta con el primer contacto, comprueba que el dedo sigue ahí, y si
    // no sigue se vuelve a dormir sin pintar nada.
    //
    // Cuesta los 1200 ms de comprobación a unos pocos miliamperios, una vez
    // por roce. Pagar eso es lo que compra que el aparato no se encienda solo.
    //
    // Salvo que se haya despertado él, para la sincronización de la mañana: ver
    // ponerse_al_dia_apagado.
    bool de_manana = sueno_vengo_de_apagado() && causa == N0_DESPERTAR_TEMPORIZADOR;
    if (sueno_vengo_de_apagado() && !de_manana) {
        if (!botones_encendido_mantenido(BOTONES_ENCENDER_MS)) {
            ESP_LOGI(ETQ, "roce en el botón de encendido: sigo apagado");
            sueno_seguir_apagado();  // no vuelve
        }
        ESP_LOGI(ETQ, "encendido a propósito");
        vengo_de_apagado = true;
        // La causa deja de ser «botón»: para todo lo de abajo esto es un
        // arranque en frío, porque lo es. La RAM se perdió, el registro hay
        // que releerlo, y quien enciende espera ver datos de hoy.
        causa = N0_DESPERTAR_ARRANQUE;
    }

    // LAS TECLAS, YA. Antes se abrían después de leer la flash y a punto de
    // pintar, y todo lo pulsado hasta entonces no existía: «enciendo y tarda en
    // funcionar los botones». Ahora se muestrean desde aquí y lo que se pulse
    // mientras arranca espera en la cola y entra en el primer pintado. El mapa va
    // delante porque la acción se decide al pulsar, no al recoger.
    bool hay_ajustes = ajustes_init();
    ajustes_al_tardar(no_es_de_la_app);
    actualiza_arranca();
    if (!botones_init()) ESP_LOGE(ETQ, "sin botones: el aparato no responderá");
    {
        n0_teclas_t t;
        if (ajustes_teclas(&t)) {
            botones_fijar_mapa(&t);
            ESP_LOGI(ETQ, "mapa de teclas: el guardado en ajustes");
        }
    }
    // El dedo que acaba de encender sigue puesto: que no apague.
    if (vengo_de_apagado) botones_encendido_perdonar();

    // 1·0·1. «ENCENDIENDO», Y AQUÍ ARRIBA POR UNA RAZÓN MEDIDA.
    //
    // Pedido por el autor el 20-12-2026: «que cuando ponga apagado y yo
    // mantenga el botón cambie el texto de apagado a encendiendo para saber que
    // tengo que dejar de pulsar». Es exactamente el problema: sin esto no hay
    // forma de saber que el botón ya ha contado.
    //
    // VA LO SEGUNDO DE TODO, antes de la NVS, del registro y de las apps,
    // porque lo que se gana es TIEMPO HASTA QUE SE VE ALGO y ese tiempo se
    // cuenta desde el dedo. Puesto donde estaba el panel —después de leer la
    // flash— el aviso habría aparecido a los 3,4 s, que es cuando ya se ve el
    // tablero: habría avisado de algo que ya había pasado.
    //
    // LO QUE CUESTA: un barrido completo de 1339 ms que antes no se hacía. Pero
    // no se paga entero, porque deja el plano viejo del controlador al día y el
    // tablero de después pasa de 1339 ms a 607: el arranque crece unos 600 ms y
    // el primer aviso baja de 3,4 s a 2,6.
    //
    // SOLO al encender con el botón. Al despertar de un sueño corto no hay nada
    // que avisar —la pantalla ya enseña el tablero— y un barrido aquí sería el
    // parpadeo que costó quitar.
    bool panel_abierto = false;
    if (vengo_de_apagado) {
        panel_err_t pe0 = panel_init();
        panel_abierto = (pe0 == PANEL_OK);
        if (!panel_abierto)
            ESP_LOGW(ETQ, "sin panel al encender (%s)", panel_err_str(pe0));
        else if (!pintar_portada("ENCENDIENDO", "APAGADO", false))
            ESP_LOGW(ETQ, "no se pudo avisar de que estaba encendiendo");
    }

    // 1a. El lienzo, antes que nada. Es la reserva más grande del firmware y
    //     la única que necesita un hueco seguido de 48 KB; pedirla ahora es la
    //     única forma de que esté garantizada.
    reservar_lienzo();

    // 1b. El selector de firmware. Va aquí, lo primero que se mira después de
    //     la contabilidad, porque su razón de ser es sacarte de un firmware
    //     que no arranca bien: cuanto más código haya corrido antes, menos
    //     sirve. Solo lee una pata como entrada, así que no puede romper nada.
    if (causa == N0_DESPERTAR_ARRANQUE && selector_piden_fabrica()) {
        ESP_LOGW(ETQ, "tecla de fábrica pulsada al arrancar");
        if (selector_ir_a_fabrica()) {
            ESP_LOGW(ETQ, "reiniciando al firmware de fábrica");
            esp_restart();
        }
        // Si no se pudo, se sigue con nitr0S: ya lo ha dicho el selector.
    }

    reloj_init();

    // 1c. ¿ME HE DESPERTADO PARA UNA ALARMA? Se despierta antes de hora (ver despertar_en): si
    //     falta más de un minuto, lo que quede se duerme, y no se ha encendido nada.
    bool por_alarma = false;
    if (causa == N0_DESPERTAR_TEMPORIZADOR && g_suena_s > 0 && reloj_ahora_s() > 0) {
        const int64_t falta = g_suena_s - reloj_ahora_s();
        if (falta > 60) {
            ESP_LOGI(ETQ, "la alarma es dentro de %lld s: sigo durmiendo", (long long)falta);
            const int64_t s = falta - falta / 32 - 5;
            if (de_manana) sueno_apagar(s);  // ninguna de las dos vuelve
            sueno_seguir_dormido(s);
        }
        por_alarma = true;
    }

    // 2. Identidad. Sin ella el aparato no puede firmar nada, así que se pide
    //    por la consola y se reinicia; no se sigue a medias.
    uint8_t secreto[AJUSTES_MAX_SECRETO];
    size_t n_sec = 0;
    if (!hay_ajustes || !ajustes_identidad(&S.device_id, secreto, sizeof(secreto), &n_sec)) {
        if (hay_ajustes && ajustes_pedir_por_consola()) {
            esp_restart();
        }
        ESP_LOGE(ETQ, "sin identidad: el aparato funciona en local pero no sincroniza");
        S.device_id = 0;
        n_sec = 0;
    }

    // 2b. Qué hay guardado de verdad, y una puerta para cambiarlo.
    //
    //     Lo primero es para poder descartar un error de tecleo en un minuto en
    //     vez de en una tarde. Lo segundo porque hasta ahora la URL del
    //     servidor se escribía UNA VEZ y no había forma de cambiarla sin
    //     borrar la NVS entera —que aquí no se puede, porque es la de fábrica
    //     y lleva la calibración de radio—. Mudar el servidor de sitio es una
    //     cosa normal; quedarse sin salida después de hacerlo, no.
    //
    //     La ventana solo en arranque en frío: ver ajustes_ventana_reconfigurar.
    if (hay_ajustes) {
        ajustes_decir();
        // La ventana de reconfigurar NO se abre al encender con el botón. Son
        // tres segundos esperando una tecla por el puerto serie, y quien
        // enciende el aparato con el botón no tiene ninguna consola delante:
        // son tres segundos de pantalla de apagado puesta mientras parece que
        // no pasa nada. En un arranque de enchufe sí se abre, que es cuando
        // hay un ordenador al otro lado.
        //
        // Y TAMPOCO SE ABRE SIN UN ORDENADOR DELANTE. «Arranque de enchufe» no
        // es lo mismo que «arranque con consola»: un cargador de pared o una
        // batería externa también arrancan el aparato, y ahí los tres segundos
        // de espera son tres segundos de pantalla de apagado puesta esperando
        // una tecla que nadie puede teclear. usb_serial_jtag_is_connected()
        // mira si llegan paquetes SOF, así que solo dice que sí con un
        // ordenador de verdad —es la misma comprobación con la que el bucle
        // decide no dormirse, y allí lleva tiempo acertando.
        if (causa == N0_DESPERTAR_ARRANQUE && !vengo_de_apagado &&
            usb_serial_jtag_is_connected() && ajustes_ventana_reconfigurar(3)) {
            esp_restart();
        }
    }

    // 3. El registro, de la flash. Se carga ENCIMA DE SÍ MISMO para no pagar un
    //    segundo buffer de 80 KB.
    S.al = pedir_psram(sizeof(*S.al));
    uint8_t *valores = pedir_psram(VALORES_TAM);
    g_log = pedir_psram(GUARDADO_TAM);
    if (!S.al || !valores || !g_log) {
        ESP_LOGE(ETQ, "sin PSRAM para el estado: no se puede seguir");
        abort();
    }
    const int64_t t_carga = esp_timer_get_time();
    n0_almacen_init(S.al, g_log, (size_t)GUARDADO_TAM, S.device_id, dueno, valores, VALORES_TAM);
    size_t leidos = guardado_abrir(GUARDADO_SALIDA, g_log, (size_t)GUARDADO_TAM);
    if (leidos > 0) {
        size_t validos = n0_almacen_cargar(S.al, g_log, leidos);
        if (!guardado_recuperar(GUARDADO_SALIDA, g_log, validos))
            ESP_LOGE(ETQ, "el registro no se podrá guardar: los cambios se perderán al dormir");
    } else {
        ESP_LOGW(ETQ, "sin partición de registro: nada de lo que se haga sobrevivirá");
    }
    n0_almacen_activar(S.al);
    n0_almacen_formato_instante(reloj_formato_instante);
    n0_almacen_reloj(reloj_ahora_s, reloj_desfase_s);

    // 3b. Y lo que bajó del servidor, de SU región.
    //
    //     Se vuelve a aplicar ENTERO. Puede hacerse porque la fusión es
    //     idempotente por construcción —la clave es (autor, lamport)—, así que
    //     repetir el registro deja el almacén igual que estaba al apagar.
    //
    //     De ahí sale además la marca de agua: por dónde iba el flujo del
    //     servidor no se guarda en ningún contador aparte, se DEDUCE del
    //     registro. Un contador guardado por su cuenta es un número que puede
    //     quedarse por delante de los datos —se apunta y se corta la corriente
    //     antes de escribir las operaciones— y entonces el aparato pide desde
    //     un punto al que nunca llegó y se salta lo de en medio para siempre.
    uint64_t recibido_hasta = 0;
    g_recibido = heap_caps_malloc(RECIBIDO_TAM, MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    if (!g_recibido) {
        ESP_LOGE(ETQ, "sin sitio en PSRAM para el registro de entrada (%u B): lo del servidor NO sobrevivirá al apagón",
                 (unsigned)RECIBIDO_TAM);
    } else {
        size_t leidos_ent = guardado_abrir(GUARDADO_ENTRADA, g_recibido, RECIBIDO_TAM);
        if (leidos_ent > 0) {
            g_recibido_n = n0_almacen_recibir(S.al, g_recibido, leidos_ent);
            recibido_hasta = n0_sinc_tope_lamport(g_recibido, g_recibido_n, S.device_id);
            ESP_LOGI(ETQ, "recibido: %u bytes buenos, lamport hasta %llu",
                     (unsigned)g_recibido_n, (unsigned long long)recibido_hasta);
            if (!guardado_recuperar(GUARDADO_ENTRADA, g_recibido, g_recibido_n))
                ESP_LOGE(ETQ, "la región de entrada no admite añadidos: lo que baje se perderá al apagar");
            else if (g_recibido_n > COMPACTAR_DESDE)
                compactar_recibido(false);
        } else {
            ESP_LOGW(ETQ, "sin región de entrada: lo del servidor NO sobrevivirá al apagón");
        }
    }
    // El gancho se pone DESPUÉS de la relectura de arriba, y el orden importa:
    // puesto antes, n0_almacen_recibir() habría llamado a al_recibir() con lo
    // que acababa de salir de la flash y lo habría vuelto a escribir detrás de
    // sí mismo, duplicando la región en cada arranque.
    n0_almacen_al_recibir(al_recibir);
    ESP_LOGI(ETQ, "estado: %d entidades en %d ms, salida %u B, entrada %u B%s", S.al->fus.n,
             (int)((esp_timer_get_time() - t_carga) / 1000), (unsigned)S.al->n,
             (unsigned)g_recibido_n, S.al->fus.desbordado ? ", DESBORDADO" : "");

    if (n_sec > 0) {
        n0_sinc_init(&S.sinc, S.device_id, DATASET, secreto, n_sec);
        S.sinc.enviado_bytes = (size_t)ajustes_marca();
        if (S.sinc.enviado_bytes > S.al->n) {
            ESP_LOGW(ETQ, "faltan %u bytes del registro de salida: se pedirán a la Pi",
                     (unsigned)(S.sinc.enviado_bytes - S.al->n));
            S.sinc.enviado_bytes = S.al->n;
            ajustes_fijar_conciliado(false);
        }
        // Por dónde iba el flujo del servidor, sacado del registro de entrada.
        // Sin esto el aparato pedía el conjunto ENTERO en cada arranque: 54
        // entidades y cinco viajes para no traer nada nuevo.
        S.sinc.recibido_hasta = recibido_hasta;
        S.hay_red = red_init();
    }
    // El secreto no se queda en la pila de app_main.
    memset(secreto, 0, sizeof(secreto));

    // 4. El árbitro. Si la causa está racionada —el movimiento en un bolsillo—
    //    se vuelve a dormir sin encender ni el panel ni la radio.
    n0_arbitro_init(&S.arb, cont, reloj_ahora_us);

    // La batería, de verdad. El árbitro la usa para no encender la radio con
    // el aparato casi vacío, así que se lee ANTES de preguntarle si se sigue.
    //
    // Si no hay medidor se deja en 100. No es optimismo: es que el suelo de
    // batería sirve para no gastar lo poco que queda, y aplicarlo sobre un
    // número que nadie ha medido dejaría el aparato sin sincronizar para
    // siempre por una lectura que no existe. Un fallo del medidor no puede
    // apagar funciones.
    energia_init();
    {
        energia_t e;
        if (energia_leer(&e)) {
            S.arb.bateria_pct = e.pct;
            ESP_LOGI(ETQ, "batería: %d%% (%d mV)%s%s", e.pct, e.mv,
                     e.cargando ? ", cargando" : "",
                     e.estimado ? ", estimado de la tensión" : "");
        } else {
            S.arb.bateria_pct = 100;
            ESP_LOGW(ETQ, "sin lectura de batería: el árbitro la da por llena");
        }
    }
    if (!n0_arbitro_despertar(&S.arb, causa)) {
        ESP_LOGW(ETQ, "causa racionada: a dormir otra vez");
        sueno_ejecutar(&S.arb, N0_DORMIR_PROFUNDO, despertar_en(faltan_s()));
        return;
    }

    // 5. Entrada y pantalla. Las teclas ya están abiertas desde el principio.

    // La tecla con la que acaban de encender el aparato, entregada como lo que
    // es: una pulsación. Va aquí, con el mapa ya puesto y antes del primer
    // pintado, para que la primera pantalla que se ve YA sea la de después de
    // esa tecla y no la de antes. Si no venimos de un despertar por botón, la
    // máscara es 0 y esto no hace nada.
    //
    // De un APAGADO no se entrega nada: de ahí solo se vuelve manteniendo el
    // botón de encendido, y encender no es una orden para nadie más.
    if (!sueno_vengo_de_apagado()) {
        uint64_t patas = sueno_patas_que_despertaron();
        if (patas) {
            ESP_LOGI(ETQ, "me despertó la máscara 0x%llx: entrego esa pulsación",
                     (unsigned long long)patas);
            botones_encolar_despertar(patas);
        }
    }
    // El panel, si no lo abrió ya el aviso de encendido de arriba. Abrirlo dos
    // veces no es idempotente: spi_bus_initialize() falla a la segunda.
    if (!panel_abierto) {
        panel_err_t pe = panel_init();
        if (pe != PANEL_OK)
            ESP_LOGW(ETQ, "sin panel (%s): las pantallas van por la consola",
                     panel_err_str(pe));
    }

    // AQUÍ HABÍA UNA PANTALLA QUE DECÍA «ENCENDIENDO», Y SE HA QUITADO.
    //
    // Tenía razón de ser y ha dejado de tenerla, que es la mejor forma de que
    // algo sobre. Se puso cuando entre soltar el botón y ver algo pasaban
    // doce segundos —la sincronización estaba en medio del arranque—, y en
    // doce segundos un aparato que no reacciona parece roto: la reacción
    // normal es volver a mantener el botón, que es justo lo que no hay que
    // hacer.
    //
    // Pero la pantalla costaba un barrido completo, 1339 ms medidos, y el
    // arranque de verdad costaba otro. Dos inversiones de la pantalla entera,
    // una detrás de otra, para enseñar la segunda. Quitada la sincronización
    // del arranque, lo que queda por hacer hasta el primer pintado son cuatro
    // décimas: leer la flash y cargar las apps. El aviso tardaba más en
    // aparecer que lo que avisaba.
    //
    // Encender pasa de ~3,1 s con dos parpadeos a ~1,7 s con uno. Eso no es
    // optimizar: es lo que pidió el autor el 17-12-2026 al decir que encender
    // y apagar no van fluidos.

    // 6. Las apps, con la misma tabla de servicios que en el simulador más lo
    //    que solo existe aquí.
    S.sv = N0_SERVICIOS_ALMACEN;
    S.sv.bateria = sv_bateria;
    S.sv.bateria_horas = sv_bateria_horas;
    S.sv.gusto = sv_gusto;
    {
        char *mias = malloc(N0_PAL_PROPIAS);
        if (mias && ajustes_palabras(mias, N0_PAL_PROPIAS)) n0_pal_propias_poner(mias);
        n0_pal_propias_guardar();  // acaban de salir de ahí
        free(mias);
    }
    g_tema = (int)ajustes_gusto(N0_GUSTO_TEMA, 0);
    if (g_tema >= N0_TEMAS) g_tema = 0;
    g_trozos[N0_GUSTO_INICIO] = ajustes_gusto(N0_GUSTO_INICIO, N0_TROZOS_DE_FABRICA);
    for (int g = N0_GUSTO_APAGADO; g < N0_GUSTO_SINC; g++) g_trozos[g] = ajustes_gusto((n0_gusto_t)g, 0);
    g_trozos[N0_GUSTO_SINC] = ajustes_gusto(N0_GUSTO_SINC, N0_SINC_DE_FABRICA);
    S.sv.fw_estado = actualiza_estado;
    S.sv.fw_poner = sv_fw_poner;
    S.sv.bateria_historia = sv_bateria_historia;
    S.sv.diag = sv_diag;
    S.sv.reloj_estado = reloj_servicio_estado;
    S.sv.tablero_hora = sv_tablero_hora;
    S.sv.sync_estado = sv_sync_estado;
    S.sv.sync_forzar = sv_sync_forzar;
    S.sv.pantalla_calibrar = sv_pantalla_calibrar;
    S.sv.wifi_estado = sv_wifi_estado;
    S.sv.wifi_permitir = sv_wifi_permitir;
    S.sv.wifi_buscar = sv_wifi_buscar;
    S.sv.wifi_n = sv_wifi_n;
    S.sv.wifi_info = sv_wifi_info;
    S.sv.wifi_conectar = sv_wifi_conectar;
    S.sv.wifi_olvidar = sv_wifi_olvidar;
    S.sv.wifi_ultimo = sv_wifi_ultimo;
    S.sv.avisar_en = sv_avisar_en;
    S.sv.teclas_leer = sv_teclas_leer;
    S.sv.teclas_fijar = sv_teclas_fijar;
    S.sv.teclas_escuchar = sv_teclas_escuchar;
    S.sv.apagar = sv_apagar;
    // Los libros solo si hay tarjeta. Sin ella los punteros se quedan nulos y
    // la app lo dice: «aquí no hay tarjeta» no es lo mismo que «no tienes
    // libros», y la diferencia se nota cuando alguien va a copiar libros.
    if (tarjeta_init()) {
        libroteca_al_trabajar(aviso_libro);
        S.sv.libros_n = sv_libros_n;
        S.sv.libros_info = libroteca_info;
        S.sv.libros_texto = sv_libros_texto;
        S.sv.libros_marcar = libroteca_marcar;
        S.sv.libros_portada = libroteca_portada;
        S.sv.libros_letra = libroteca_letra;
        S.sv.libros_preparar = sv_libros_preparar;
    }
    S.sv.banco_bytes = sv_banco_bytes;
    S.sv.banco_por_que = sv_banco_por_que;
    S.sv.tests_gusto = sv_tests_gusto;
    S.sv.test_respuesta = sv_test_respuesta;
    S.sv.ahora_ms = sv_ahora_ms;
    S.sv.tests_plan = sv_tests_plan;
    // La cache de los bancos de preguntas, que también vive en la tarjeta.
    // Va DESPUÉS de montarla y aparte de los libros a propósito: son dos cosas
    // que usan la tarjeta y que fallan por separado, y juntarlas haría que
    // quedarse sin sitio para un banco apagase los libros.
    contenido_init();
    repasos_init(S.device_id);
    // Sin corriente se pierde el resumen de la gráfica: se rehace con lo de la tarjeta.
    if (g_niveles.ultimo == 0) repasos_niveles(&g_niveles);

    n0_lanzador_init(&S.lanz, &S.sv, reloj_ahora_us);
    n0_lanzador_arbitro(&S.lanz, &S.arb);
    n0_apps_arenas(pedir_psram);
    if (!n0_sinc_memoria(pedir_psram)) ESP_LOGE(ETQ, "sin sitio para sincronizar");
    int cargadas = n0_registrar_apps(&S.lanz);
    ESP_LOGI(ETQ, "%d de %d apps cargadas", cargadas, n0_apps_n());
    n0_compartidos_al_dia(&S.lanz);

    if (de_manana && !por_alarma) {
        // El oscilador del sueño se adelanta en una noche entera: lo que falte, dormido.
        const n0_agenda_ahora_t h = para_la_agenda();
        if (n0_agenda_pronto_s(&h) > 0) {
            ESP_LOGI(ETQ, "aún no es la hora: sigo apagado");
            sueno_apagar(despertar_en(faltan_apagado_s()));  // no vuelve
        }
        ponerse_al_dia_apagado();
        vengo_de_apagado = encender_de_apagado();
        causa = N0_DESPERTAR_ARRANQUE;
    }

    n0_apps_fijar_fpp(&S.lanz, n0_filas_por_pagina(&n0_maqueta_densa, N0_PANEL_ALTO));
    n0_apps_fijar_caja(&S.lanz, &n0_maqueta_densa, N0_PANEL_ANCHO, N0_PANEL_ALTO);

    // Y donde estabas, si venías de dormir. La condición de arriba importa:
    // en un arranque de verdad la memoria RTC puede traer basura de antes del
    // corte, y de ahí la firma; y aunque fuera buena, encender es empezar.
    if (causa != N0_DESPERTAR_ARRANQUE && g_sel_firma == SEL_FIRMA &&
        g_sel_inicio > 0 && g_sel_inicio < cargadas) {
        S.lanz.sel_inicio = (int16_t)g_sel_inicio;
        ESP_LOGD(ETQ, "vuelvo a la aplicación %d", (int)g_sel_inicio);
    }

    // El Pomodoro, por donde fuera. Si estaba contando es que esto es un reinicio, porque
    // al apagar se pausa: se vuelve a su pantalla como si no hubiera pasado nada.
    {
        // El diario, primero: al cargar el Pomodoro se puede cerrar un bloque, y se apunta. Si
        // no hay, al revés: empieza con lo que el Pomodoro tenía.
        static n0_diario_datos_t d;
        const bool hay = n0_diario_cargar(&d, ajustes_diario(&d, sizeof(d)), NULL);
        pomodoro_cargar();
        if (!hay) n0_diario_cargar(NULL, 0, n0_pomo());
    }
    if (n0_pomo_contando(n0_pomo(), reloj_ahora_s())) n0_apps_pomodoro_delante(&S.lanz);

    // LA ALARMA, antes que nada. Hasta que sea la hora se espera despierto, que es menos de un
    // minuto; la pantalla sigue como estaba.
    if (por_alarma) {
        // Apagado, el botón de encendido no deja evento: se mira la pata.
        for (int i = 0; i < 700 && reloj_ahora_s() < g_suena_s && !botones_en_cola() && !botones_encendido_pulsado(); i++)
            vTaskDelay(pdMS_TO_TICKS(100));
        if (de_manana) {
            sonar_apagado();
            vengo_de_apagado = encender_de_apagado();
            causa = N0_DESPERTAR_ARRANQUE;
        } else alarma_vuelta();
    }
    // Encenderlo es haber visto el recordatorio que hacía de pantalla de apagado.
    if (vengo_de_apagado && g_alarma.apagado) n0_alarma_quitar(&g_alarma);
    g_alarma.apagado = false;
    g_suena_s = 0;
    // Dormido con el cartel puesto, lo que lo despierta lo quita. Sea la tecla que sea.
    if (causa == N0_DESPERTAR_BOTON) cartel_tecla();
    const bool sonando = por_alarma && g_alarma.hasta_s;

    // AL ENCENDER SE SINCRONIZA, Y LA PANTALLA PRINCIPAL SALE YA AL DÍA.
    //
    // Pedido por el autor el 22-12-2026, y es lo contrario de lo que pidió el 17: entonces
    // eran doce segundos a ciegas esperando a una red que no estaba. Ahora se dice en la
    // portada, sin red conocida se sabe en dos o tres segundos, y una tecla lo corta.
    //
    // Solo al encender. Al despertar con una tecla se quiere la pantalla ya.
    bool nada_nuevo = false;
    const bool solo_de_paso = causa == N0_DESPERTAR_TEMPORIZADOR || causa == N0_DESPERTAR_CARGA;
    if (causa == N0_DESPERTAR_ARRANQUE) {
        n0_agenda_carga(&g_agenda, gpio_get_level(PATA_CARGA) != 0);
        if (S.hay_red && ajustes_wifi_permitido() && !n0_pomo_contando(n0_pomo(), reloj_ahora_s())) {
            const int64_t t0 = esp_timer_get_time();
            pintar_portada("SINCRONIZANDO", vengo_de_apagado ? "ENCENDIENDO" : NULL, true);
            bool ok = sincronizar_ahora(SINC_AL_ENCENDER);
            ESP_LOGI(ETQ, "sincronizar al encender: %s en %d ms", ok ? "sí" : "no",
                     (int)((esp_timer_get_time() - t0) / 1000));
        }
    } else if (solo_de_paso) {
        if (causa == N0_DESPERTAR_CARGA) sueno_carga_resultado(gpio_get_level(PATA_CARGA) != 0);
        // Con la alarma recién puesta la red espera: que quien venga a quitarla pueda.
        nada_nuevo = (sonando || !sincronizar_si_toca()) && causa == N0_DESPERTAR_TEMPORIZADOR;
        // El árbitro duerme ligero tras una carga, y aquí ya no hay nada que esperar.
        n0_arbitro_despertar(&S.arb, N0_DESPERTAR_TEMPORIZADOR);
    }

    // EL PRIMER PINTADO, Y LA DEUDA DE LIMPIEZA QUE SE TRAIGA.
    //
    // De un arranque de verdad, entero y sin preguntar. Del sueño, sin barrer
    // si nada cambió.
    //
    // Pero antes de eso hay que mirar si se debe una limpieza, porque `rapidos`
    // sobrevive al sueño y la deuda también. Si se debe, se paga AHORA: el
    // aparato acaba de despertar, nadie está pulsando todavía, y un barrido
    // aquí vale infinitamente menos que el mismo barrido metido en medio de la
    // primera pulsación.
    pinta_t primero;
    if (rapidos >= LIMPIAR_DESDE) primero = PINTA_LIMPIEZA;
    // Si el aviso de «ENCENDIENDO» ya barrió entero, el plano viejo del
    // controlador está al día y el tablero entra con un rápido: 607 ms en vez
    // de 1339. Sin esto el encendido pagaría los dos barridos enteros, que es
    // justo lo que se quitó en su día.
    else if (causa == N0_DESPERTAR_ARRANQUE && g_pintado_alguna_vez) primero = PINTA_RAPIDA;
    else if (causa == N0_DESPERTAR_ARRANQUE) primero = PINTA_COMPLETA;
    else primero = PINTA_DESPERTAR;

    // LA TECLA DEL DESPERTAR SE ENTREGA ANTES DE ESTE PINTADO, no en el bucle.
    //
    // Si se dejara al bucle se pintaría dos veces: primero la pantalla de
    // antes de la tecla y, 600 ms después, la de después. Dos barridos para
    // enseñar un paso. Entregándola aquí, lo primero que aparece en el cristal
    // ya es el resultado de lo que la persona pulsó.
    bool con_tecla = false;
    {
        n0_evento_t evd;
        while (!g_alarma.hasta_s && botones_siguiente(&evd)) {
            con_tecla = true;
            n0_arbitro_actividad(&S.arb);
            n0_err_t ed = n0_evento(&S.lanz, &evd);
            if (ed != N0_OK)
                ESP_LOGW(ETQ, "la app devolvió %s con la tecla del despertar",
                         n0_err_codigo(ed));
        }
    }
    // Despertó solo a buscar red y no la había: la pantalla se queda como estaba. Un
    // barrido cada media hora para cambiar el minuto no lo quiere nadie.
    nada_nuevo = nada_nuevo && !con_tecla;
    if (!nada_nuevo) pintar(primero);

    // Los libros y sus portadas, a la memoria, con la pantalla ya puesta: así la
    // estantería se abre sin esperar a la tarjeta.
    if (!nada_nuevo && tarjeta_montada()) libroteca_calentar();

#ifdef NITR0S_MEDIR
    medir();
#endif

    // --- El bucle ------------------------------------------------------------
    // Por qué minuto iba el reloj la última vez que se pintó. -1 es «todavía
    // no lo sé», y el primer paso por el bucle solo lo apunta.
    int64_t min_pintado = -1;
    unsigned tics_reloj = 0;
    bool aviso_usb = false;
    // Uno solo, renovado en cada pulsación. Y UNO YA AL EMPEZAR: la tecla que
    // despierta el aparato no pedía ninguno, así que pintaba y se volvía a dormir
    // en el acto. Cada pulsación siguiente pagaba otro arranque entero.
    // Salvo que se haya despertado solo: entonces no hay nadie mirando.
    bool sin_nadie = solo_de_paso && !sonando && !con_tecla && !botones_en_cola();
    int cer_entrada = sin_nadie ? -1 : n0_cerrojo_pedir(&S.arb, "entrada", ENTRADA_CERROJO_MS);
    for (;;) {
        // Los botones ya NO se muestrean desde aquí. Lo hace su propio
        // temporizador a 5 ms, porque una vuelta de este bucle que pinta tarda
        // 717 ms y se comía las pulsaciones cortas: medido, las de 100 ms se
        // perdían todas. Aquí solo se recoge lo que haya dejado en la cola.

        // El botón de encendido se mira antes que la cola: si alguien lo ha
        // mantenido pulsado, lo que haya en la cola ya no importa.
        if (botones_apagado_pedido()) {
            ESP_LOGI(ETQ, "botón de encendido mantenido: apago");
            apagar_de_verdad();  // no vuelve
        }

        bool repintar = false;
        n0_evento_t ev;
        if ((botones_en_cola() || botones_encendido_pulsado()) && cartel_tecla()) {
            sin_nadie = false;
            n0_arbitro_actividad(&S.arb);
            n0_cerrojo_soltar(&S.arb, cer_entrada);
            cer_entrada = n0_cerrojo_pedir(&S.arb, "entrada", ENTRADA_CERROJO_MS);
            repintar = true;
        }
        while (botones_siguiente(&ev)) {
            // SEÑAL DE VIDA, Y UN SOLO CERROJO QUE SE RENUEVA.
            //
            // Antes esto pedía un cerrojo nuevo de 3 s por pulsación y no lo
            // soltaba nunca: ocho ranuras, una por tecla, y a partir de la
            // novena `pedir` devolvía -1. Funcionaba de casualidad, porque los
            // de antes iban caducando.
            //
            // Los 3 s eran el fallo gordo. Un refresco son 602 ms medidos, así
            // que tres segundos son cuatro pulsaciones: si te paras a mirar el
            // teclado de la pantalla, el árbitro duerme el aparato y te
            // llevas la pila de apps y el borrador por delante. Diez segundos
            // son dieciséis pulsaciones de margen para pensar, y siguen siendo
            // un plazo acotado que caduca solo.
            sin_nadie = false;
            n0_arbitro_actividad(&S.arb);
            n0_cerrojo_soltar(&S.arb, cer_entrada);
            cer_entrada = n0_cerrojo_pedir(&S.arb, "entrada", ENTRADA_CERROJO_MS);
            n0_err_t e = n0_evento(&S.lanz, &ev);
            if (e != N0_OK) ESP_LOGW(ETQ, "la app devolvió %s", n0_err_codigo(e));
            repintar = true;

            // SI LA APP HA PEDIDO PREPARAR UN LIBRO, se hace AQUÍ: fuera del
            // plazo del manejador y dentro todavía del bucle de eventos.
            //
            // Y antes de hacerlo se pinta, porque lo que la app acaba de
            // devolver es la pantalla de «Preparando el libro...» y de nada
            // sirve enseñarla cuando ya ha terminado. Son tres segundos
            // mirando el cristal: tienen que decir qué pasa.
            //
            // Después se vuelve a entregar EL MISMO evento. El libro ya está
            // convertido, así que esta vez la app lo abre y se lee. Que sea el
            // mismo evento y no una llamada a abrir el libro es lo que hace
            // que la app siga siendo la única que decide qué significa pulsar.
            if (preparar_pedido) {
                preparar_pedido = false;
                pintar(PINTA_RAPIDA);
                bool listo = libroteca_preparar(g_preparar_id);
                if (!listo)
                    ESP_LOGW(ETQ, "no se pudo preparar el libro %s", g_preparar_id);
                n0_err_t e2 = n0_evento(&S.lanz, &ev);
                if (e2 != N0_OK)
                    ESP_LOGW(ETQ, "la app devolvió %s al reabrir", n0_err_codigo(e2));
                // Si la conversión falló, la app puede haberlo vuelto a pedir
                // al reabrir. No se le hace caso: ya se intentó una vez por
                // pulsación, y libroteca se acuerda de que ese libro no se
                // puede abrir, así que la próxima vez dará un error de verdad
                // en vez de «Preparando el libro...» para siempre.
                preparar_pedido = false;
                // Convertir deja la pantalla con el aviso de trabajo puesto y
                // pintado a trozos: lo de después tiene que ser un completo.
                pintar(PINTA_COMPLETA);
                repintar = false;
            }

            // EL WIFI: buscar redes o entrar en una. Lo mismo que el libro —la
            // app pide, esto lo hace fuera del plazo y vuelve a entregar el
            // mismo evento— con dos diferencias que importan.
            //
            // La primera es que SE PINTA ANTES. Buscar son unos segundos y
            // entrar hasta doce, con la radio encendida y la pantalla quieta:
            // sin el «Buscando redes…» delante, el aparato parece colgado
            // justo cuando más está haciendo.
            //
            // La segunda es que después se pinta un COMPLETO y no un rápido.
            // Dos razones, y las dos son buenas por separado: la pantalla
            // cambia entera —de un aviso centrado a una lista— y un refresco
            // rápido deja resquicios de lo que había; y lo que había podía ser
            // la contraseña del wifi escrita en grande, que es lo último que
            // debe quedarse marcado en un cristal de tinta electrónica.
            if (g_wifi_buscar_pedido || g_wifi_conectar_pedido) {
                bool conectar = g_wifi_conectar_pedido;
                g_wifi_buscar_pedido = false;
                g_wifi_conectar_pedido = false;
                pintar(PINTA_RAPIDA);
                if (conectar) {
                    g_wifi_ultimo = red_conectar_a(g_wifi_ssid, g_wifi_clave) ? 1 : -1;
                    // La contraseña se va de la RAM en cuanto el driver la
                    // tiene. A partir de aquí solo existe en la NVS.
                    memset(g_wifi_clave, 0, sizeof(g_wifi_clave));
                } else {
                    red_explorar();
                }
                n0_err_t e3 = n0_evento(&S.lanz, &ev);
                if (e3 != N0_OK)
                    ESP_LOGW(ETQ, "la app devolvió %s al volver del wifi", n0_err_codigo(e3));
                // Lo que la app haya podido volver a pedir al recoger el
                // resultado NO se hace: una pulsación, un intento. Si no, un
                // fallo de red se convertiría en un bucle de intentos con la
                // radio encendida, que es la forma más rápida de vaciar la
                // batería que tiene este aparato.
                g_wifi_buscar_pedido = false;
                g_wifi_conectar_pedido = false;
                pintar(PINTA_COMPLETA);
                repintar = false;
            }
        }

        // Lo que se haya escrito va a la flash ANTES de pintar y antes de
        // dormir: la promesa del almacén es que una escritura sobrevive al
        // corte, y quien la cumple es esto.
        if (guardado_hay(GUARDADO_SALIDA) && guardado_escrito(GUARDADO_SALIDA) != S.al->n &&
            !guardado_anadir(GUARDADO_SALIDA, S.al->log, S.al->n))
            ESP_LOGE(ETQ, "no se pudo guardar el registro");
        if (n0_pal_propias_guardar() && !ajustes_fijar_palabras(n0_pal_propias()))
            ESP_LOGE(ETQ, "no se pudieron guardar las palabras");

        if (repintar) {
            n0_apps_fijar_fpp(&S.lanz, n0_filas_por_pagina(&n0_maqueta_densa, N0_PANEL_ALTO));
    n0_apps_fijar_caja(&S.lanz, &n0_maqueta_densa, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            pintar(PINTA_RAPIDA);
        }
        // Por dónde vas en el libro, con la página ya en el cristal: escribir en
        // la tarjeta antes de pintar se notaría en cada pase.
        libroteca_guardar();
        diario_guardar(false);

        // LAS PORTADAS QUE FALTAN, de una en una y solo si llevas un momento sin
        // tocar nada: mientras se saca una, el aparato no atiende. Se repinta una
        // vez, al acabar con las de la página, y no con cada una.
        {
            static int64_t quieto_desde;
            int act = n0_activa(&S.lanz);
            bool en_libros = act >= 0 && strcmp(S.lanz.apps[act].app->id, "libros") == 0;
            if (g_estante_cambiado) {
                g_estante_cambiado = false;
                if (en_libros) avisar_de_datos();
            }
            if (repintar || !en_libros || botones_alguno_pulsado()) {
                quieto_desde = esp_timer_get_time();
            } else if (libroteca_tapa_pendiente() &&
                       esp_timer_get_time() - quieto_desde > 300 * 1000) {
                libroteca_tapa_sacar();
                if (!libroteca_tapa_pendiente()) {
                    n0_evento_t evt = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
                    n0_evento(&S.lanz, &evt);
                    pintar(PINTA_RAPIDA);
                }
                continue;
            } else if (libroteca_tapa_pendiente()) {
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;  // sin dejar que se duerma entre medias
            } else if (libroteca_adelantar()) {
                continue;
            }
        }

        // EL MINUTO. Hasta ahora el reloj del tablero se quedaba congelado
        // entre pulsación y pulsación: la pantalla solo se repintaba con
        // eventos, así que marcaba la hora a la que tocaste algo por última
        // vez. Un reloj que miente sobre la hora es peor que no tener reloj.
        //
        // Se mira el MINUTO y no los segundos porque el tablero solo enseña
        // minutos: repintar cada segundo serían sesenta refrescos para que
        // cambie algo una vez.
        //
        // Y se pinta SIEMPRE, sin mirar en qué pantalla estamos. No hace falta
        // mirarlo: si la de turno no enseña la hora, el lienzo sale idéntico,
        // que_cambio() dice que no cambió nada y esto no llega a tocar el
        // panel. El coste de un tic en una app cualquiera son las firmas de
        // 240 columnas, que son microsegundos.
        //
        // CON LA BATERÍA SOLA ESTO CASI NO CORRE, y hay que decirlo: el
        // aparato se duerme a los pocos segundos y el bucle deja de existir.
        // La hora que queda en el cristal es la del momento de dormirse, y se
        // pone al día al despertar. Despertar cada minuto solo para repintar
        // costaría la batería entera, y no es lo que hace un aparato que vive
        // meses con una carga.
        {
            int64_t ahora_tic = reloj_ahora_s();
            int64_t min_ahora = ahora_tic > 0 ? ahora_tic / 60 : -1;
            if (min_ahora >= 0 && min_ahora != min_pintado) {
                bool primero = min_pintado < 0;
                min_pintado = min_ahora;
                // El primero no pinta: solo apunta por dónde va el reloj. Sin
                // esto, el arranque haría un refresco de más para enseñar lo
                // que el pintado inicial acababa de poner.
                // CON UN CAMPO DE TEXTO ABIERTO, EL RELOJ ESPERA. Una hora
                // un minuto vieja mientras escribes una contraseña no le
                // importa a nadie; un refresco de 602 ms en medio, o peor, el
                // barrido de 1339 ms que toca cada treinta tics, sí. El minuto
                // no se pierde: min_pintado ya está puesto, así que al cerrar
                // el campo el siguiente tic lo pone al día.
                // El Pomodoro lleva su propio minuto, y un barrido en negativo a mitad de un
                // bloque parecería que se ha acabado el tiempo. Con el cartel de un
                // recordatorio, parecería que vuelve a sonar.
                if (!primero && el_minuto_se_pinta()) {
                    if (g_alarma.hasta_s) {
                        pintar(PINTA_RELOJ);
                    } else if (++tics_reloj >= TICS_POR_BARRIDO) {
                        tics_reloj = 0;
                        pintar(PINTA_LIMPIEZA);
                    } else {
                        pintar(PINTA_RELOJ);
                    }
                }
            }
        }

        pomodoro_vuelta();
        alarma_vuelta();

        // EL PLAZO QUE PIDIÓ UNA APP. Ver avisar_en en app.h.
        //
        // Se mira aquí, en el bucle, y no con un temporizador aparte: lo que
        // hay que hacer al cumplirse es entregar un evento y repintar, y las
        // dos cosas son de este hilo. Un temporizador que las hiciera desde
        // otro estaría pintando mientras este pinta.
        if (g_plazo_us != 0 && reloj_ahora_us() >= g_plazo_us) {
            plazo_quitar();
            n0_evento_t evp = {N0_EV_PLAZO, 0, 0, 0};
            n0_evento(&S.lanz, &evp);
            // Sin n0_arbitro_actividad: esto no es una pulsación. Un plazo
            // que diera señal de vida sería un temporizador capaz de mantener
            // el aparato despierto solo, que es justo lo que el techo prohíbe.
            pintar(PINTA_RAPIDA);
        }

        if (version_pedida) {
            version_pedida = false;
            cambiar_de_version(version_anterior);
            avisar_de_datos();
        }
        // Medio minuto dando vueltas y con la pantalla en marcha: esta versión vale.
        if (esp_timer_get_time() > 30 * 1000 * 1000 && panel_listo()) actualiza_sana();

        if (calibrar_pedido) {
            // Sin red que esperar: por la fila de Ajustes, o con el wifi apagado.
            calibrar_pedido = false;
            calibrar();
            // Calibrar deja el cristal BLANCO y el plano viejo blanco, así que
            // lo de después tiene que ser un completo: el rápido compararía
            // contra un plano que ya no describe lo que hay.
            pintar(PINTA_COMPLETA);
        }

        // AQUÍ HABÍA UN BARRIDO DE LIMPIEZA A LOS SEIS SEGUNDOS DE REPOSO, Y
        // SE HA QUITADO. Es la tercera vez que este barrido se mueve, y van
        // tres informes de uso que dicen lo mismo con palabras distintas:
        //
        //   «la pantalla entera invierte colores y se pierde esa pulsación»
        //   «el barrido vuelve a la pantalla principal y borra el progreso»
        //   «los barridos molestan más que aportan, no son funcionales»
        //
        // Moverlo del tope al reposo no bastó, porque seis segundos quieto no
        // quiere decir que hayas terminado: cazando caracteres en el teclado de
        // la pantalla se pasa de seis segundos entre tecla y tecla sin
        // esfuerzo, y entonces el barrido cae EN MEDIO de escribir.
        //
        // El único momento en que limpiar no interrumpe a nadie es justo antes
        // de dormir: nadie está pulsando, la pantalla se va a quedar quieta un
        // buen rato, y la deuda de `rapidos` sobrevive al sueño en memoria RTC
        // así que no se pierde. Ese barrido ya existe, unas líneas más abajo, y
        // ahora es el único ordinario. Queda de red el tope RAPIDOS_SEGUIDOS
        // para quien navega sin parar y nunca llega a dormirse.

        // La hora, anclada por nuestra cuenta mientras el cristal la lleva
        // bien. Por dentro se limita a una vez cada cinco segundos.
        reloj_anclar();

        n0_decision_t d = n0_arbitro_evaluar(&S.arb);
        if (d == N0_SEGUIR) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        // Con el dedo todavía encima no se duerme: despertaríamos por esa misma
        // pulsación y el aparato entraría en un bucle de despertares.
        if (botones_alguno_pulsado()) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        bateria_vuelta();
        repasos_vaciar();

        // YA NADIE LO ESTÁ USANDO: si toca buscar red, ahora.
        if (!g_escribiendo && sincronizar_si_toca()) avisar_de_datos();

        // CON EL CABLE PUESTO NO SE DUERME.
        //
        // Dormir es para ahorrar batería, y enchufado no hay batería que
        // ahorrar. Pero la razón de verdad por la que esto existe es otra, y
        // es de herramienta: al dormirse, el ESP32 apaga su USB y el aparato
        // DESAPARECE del ordenador. Eso convierte cada flasheo en una carrera
        // contra un cronómetro de pocos segundos, y esa carrera se puede
        // perder muchas veces seguidas.
        //
        // Peor todavía: la ventana se encoge justo cuando más falta hace. Con
        // la sincronización fallando, el árbitro deja de encender la radio
        // para no gastar, y lo que eran nueve segundos despierto pasan a ser
        // dos. O sea que cuanto peor va algo, menos tiempo hay para arreglarlo.
        //
        // usb_serial_jtag_is_connected() mira si llegan paquetes SOF, así que
        // solo dice que sí con un ORDENADOR de verdad delante. Un cargador o
        // una batería externa no cuentan, que es exactamente lo que se quiere:
        // en un bolsillo, con una batería externa, el aparato sigue durmiendo.
        if (usb_serial_jtag_is_connected()) {
            if (!aviso_usb) {
                uint32_t cn, cb, cf;
                sueno_cabezadas(&cn, &cb, &cf);
                ESP_LOGI(ETQ, "USB conectado: no duermo mientras haya cable. Cabezadas: %u, "
                              "%u por botón, %u fallidas",
                         (unsigned)cn, (unsigned)cb, (unsigned)cf);
                aviso_usb = true;
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        aviso_usb = false;

        // PRIMERO, CABEZADAS. Con la app abierta tal cual y el panel sin dormir,
        // para que la tecla siguiente sea una tecla y no un arranque.
        const bool pomo = n0_pomo_contando(n0_pomo(), reloj_ahora_s());
        if (!sin_nadie && (d != N0_DORMIR_LIGERO || pomo) && cabecear(d, &min_pintado)) {
            n0_arbitro_despertar(&S.arb, N0_DESPERTAR_BOTON);
            n0_arbitro_sin_interrumpir(&S.arb, g_escribiendo);
            cer_entrada = n0_cerrojo_pedir(&S.arb, "entrada", ENTRADA_CERROJO_MS);
            continue;
        }

        // Antes de dormir, la pila de apps se desenrolla y el panel se manda
        // dormir. La tinta retiene lo último que se pintó sin gastar nada.
        n0_desenrollar(&S.lanz);
        diario_guardar(true);
        libroteca_guardar();

        // LA LIMPIEZA QUE SE DEBA, ANTES DE DORMIR. Y esto es un arreglo de un
        // fallo que metí yo.
        //
        // `rapidos` cuenta refrescos sucios desde la última limpieza y vive en
        // memoria RTC para que la deuda no se borre al dormir. Pero la
        // limpieza solo se disparaba tras seis segundos de reposo DESPIERTO, y
        // el aparato se duerme antes de llegar a seis. O sea que la cuenta
        // subía y no bajaba nunca: pasados 24, el rápido deja de valer y cada
        // pulsación se convierte en un barrido completo de 1339 ms. Para
        // siempre, y empeorando la sensación de que el aparato no responde,
        // incluida la de que apagar tarda, porque la orden de apagar espera a
        // que termine el pintado que haya en curso.
        //
        // Aquí es donde toca pagarla: se va a dormir, la pantalla se va a
        // quedar quieta un buen rato y no hay nadie pulsando. Solo en el
        // profundo: el ligero vuelve enseguida y sería un parpadeo en medio.
        //
        // Y VALE PARA EL FORZADO TAMBIÉN, no solo para el profundo ordinario.
        // Se escapaba, y es la explicación de «le doy un toque al botón y la
        // pantalla se invierte porque sí»: un sueño forzado se iba sin pagar la
        // deuda, la deuda sobrevive en memoria RTC, y el PRIMER pintado del
        // despertar siguiente la pagaba —un barrido en negativo— justo cuando
        // acabas de pulsar para usar el aparato. Lo único que sigue fuera es el
        // ligero, que vuelve enseguida y sería un parpadeo en medio.
        if (d != N0_DORMIR_LIGERO && rapidos >= LIMPIAR_DESDE) {
            pintar(PINTA_LIMPIEZA);
        }

        // Lo último que se sabe de dónde estabas, antes de que la RAM deje de
        // existir. Va después de desenrollar porque desenrollar es justo lo
        // que deja el inicio como pantalla activa.
        g_sel_inicio = S.lanz.sel_inicio;
        g_sel_firma = SEL_FIRMA;

        // AQUÍ SE PUSO UNA LÍNEA DE REGISTRO CON LA HORA, Y SE QUITÓ EN EL
        // ACTO: no se puede leer. Con el cable puesto el aparato NO DUERME —a
        // propósito, unas líneas más arriba—, así que un registro justo antes
        // de dormirse es un registro que nunca se imprime con nadie delante.
        //
        // La deriva del reloj se mide donde sí se puede: al recibir la hora del
        // servidor, en reloj.c. Sincronizar funciona con el cable puesto.
        // Y el ancla, lo último antes de que el reloj pase a manos del RC: a
        // partir de aquí lo que mida el hueco es él, y cuanto más fresca sea el
        // ancla menos hueco tiene que medir.
        reloj_anclar();
        if (panel_listo()) actualiza_sana();

        panel_dormir();
        sueno_ejecutar(&S.arb, d, despertar_en(faltan_s()));
        // Del sueño LIGERO se vuelve aquí; del profundo no se vuelve.
        if (panel_init() != PANEL_OK) { /* ya avisado arriba */ }
        n0_arbitro_despertar(&S.arb, N0_DESPERTAR_BOTON);
    }
}

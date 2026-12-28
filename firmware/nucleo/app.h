// app — la costura entre el núcleo y las apps.
//
// Es la cabecera que B9 del brief exigía ANTES de la primera app, y la
// especifica diseno/api-del-nucleo.md. Seis funciones y dos tipos opacos.
//
// No hay ninguna función de dibujo, ninguna de red y ninguna de fichero, y no
// es una omisión: son las no-capacidades de §5.1 expresadas en la cabecera.
#ifndef NITR0S_APP_H
#define NITR0S_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "autonomia.h"
#include "clima.h"
#include "horario.h"
#include "calendario.h"
#include "planificador.h"
#include "pomodoro.h"
#include "vista.h"

#define N0_API_VERSION 1  // la que ofrece este núcleo
#define N0_API_FLOOR 1    // la más vieja que sigue cargando

typedef enum {
    N0_OK = 0,
    N0_ERR_ARG,
    N0_ERR_ESTADO,
    N0_ERR_CUOTA,
    N0_ERR_NO_ENCONTRADO,
    N0_ERR_SIN_CAP,    // capacidad no concedida: en el aparato no debería ocurrir
    N0_ERR_PLAZO,      // el gancho agotó su presupuesto de reloj
    N0_ERR_ALMACEN,
    N0_ERR_ESQUEMA,
    N0_ERR_INTERNO,
} n0_err_t;

const char *n0_err_codigo(n0_err_t e);  // "APP-03", para la pantalla de error

// --- Capacidades -------------------------------------------------------------
// Lista CERRADA. Lo que no está, no existe (manifiesto §5).
typedef enum {
    N0_CAP_STORE = 1u << 0,
    N0_CAP_SYNC_STATUS = 1u << 1,
    N0_CAP_SYNC_FORCE = 1u << 2,
    N0_CAP_POWER_READ = 1u << 3,
    N0_CAP_DEVICE_CONTROL = 1u << 4,
    N0_CAP_RADIO = 1u << 5,
    N0_CAP_UPDATE = 1u << 6,
    N0_CAP_DIAG = 1u << 7,
    N0_CAP_TIME_STATUS = 1u << 8,
} n0_cap_t;

// --- Las teclas físicas y lo que hace cada una -------------------------------
//
// El núcleo nunca ha sabido que hay botones: solo ve acciones. Eso sigue
// siendo verdad. Lo que entra aquí es el MAPA entre las dos cosas, porque la
// pantalla que deja cambiarlo es una app y una app es código del núcleo.
//
// Las teclas se nombran por su POSICIÓN y no por lo que hacen, que es lo que
// permite que lo que hacen se pueda cambiar. Qué pata es cada posición es cosa
// del aparato y no sale de esta cabecera: el simulador y el navegador no
// tienen patas y enseñan esta pantalla igual.
//
// El mapa de este aparato, con lo que está comprobado y lo que no, en
// diseno/botones-del-aparato.md.
// El orden ES la posición en el plástico: las dos laterales van una a cada
// lado, primero la izquierda, y la fila de abajo se lee de izquierda a
// derecha. De ese orden depende que la barra de acciones ponga cada etiqueta
// encima de su botón, así que cambiarlo cambia la pantalla.
typedef enum {
    N0_TECLA_LAT_IZQ = 0,  // lateral izquierda
    N0_TECLA_LAT_DER,      // lateral derecha
    N0_TECLA_INF_1,        // inferior, la primera por la izquierda
    N0_TECLA_INF_2,
    N0_TECLA_INF_3,
    N0_TECLA_INF_4,
    N0_TECLA__MAX,
} n0_tecla_t;

// Cuántas combinaciones caben. Cuatro, porque la pantalla que las edita son
// tres filas por combinación y más de doce filas de combinaciones convierten
// los ajustes en un formulario.
#define N0_COMBOS_MAX 4

// Dos teclas a la vez. Con a == b la combinación está vacía y no se mira.
// UN LIBRO DE LA TARJETA.
//
// `id` es el nombre del fichero sin extensión, y es lo que se usa para pedir
// su texto y para guardar por dónde va. No es un n0_id_t: un libro no es una
// entidad del registro, no se sincroniza y no tiene versiones.
//
// `leido` y `bytes` son BYTES, no páginas ni por cientos. Las páginas dependen
// del tamaño de letra y de la pantalla, así que guardar una página haría que
// cambiar la letra te moviera la marca de lectura.
// 96 y no 32. El 32 era un número puesto a ojo cuando los libros de ejemplo
// se llamaban «Moby Dick», y el primer libro de verdad que se metió en la
// tarjeta ya no cabía: «Secretos_y_mentiras_-_Nativel_Preciado» son 38
// caracteres. Un nombre de fichero largo es lo normal, no el caso raro.
#define N0_LIBRO_ID 96
#define N0_LIBRO_TITULO 64
#define N0_LIBRO_AUTOR 48

typedef struct {
    char id[N0_LIBRO_ID];
    char titulo[N0_LIBRO_TITULO];
    char autor[N0_LIBRO_AUTOR];  // vacío si el libro no lo dice
    uint32_t bytes;
    uint32_t leido;
    bool portada;  // tiene portada, o puede tenerla y aún no se ha mirado
} n0_libro_t;
// Cuánto se lleva leído, de 0 a 100: lo dicen igual la app y el panel.
int16_t n0_libro_pct(const n0_libro_t *b);
// En qué orden van en la estantería, como en qsort: los empezados y sin acabar delante, y
// dentro de cada montón por el título, sin contar tildes ni mayúsculas.
int n0_libro_orden(const n0_libro_t *a, const n0_libro_t *b);

// UNA RED WIFI QUE EL APARATO HA OÍDO.
//
// No es una entidad, no se sincroniza y no se guarda: es lo que había en el
// aire cuando se miró. La única parte duradera de todo esto es la red elegida
// y su contraseña, y eso vive en la NVS del aparato y no pasa nunca por aquí.
//
// `fuerza` va en BARRAS de 0 a 3 y no en dBm. Un dBm es un número negativo que
// no significa nada para quien está mirando cuál de las dos redes de su casa
// coge mejor, y convertirlo es cosa de quien tiene la radio: el núcleo no sabe
// de antenas igual que no sabe de husos horarios.
//
// `abierta` es «no pide contraseña», y por eso se enseña: conectarse a una red
// abierta no es lo mismo que conectarse a la de casa, y el aparato no lo va a
// hacer sin que se vea.
#define N0_WIFI_SSID 33  // 32 bytes de SSID y el cero
#define N0_WIFI_CLAVE 64

typedef struct {
    char ssid[N0_WIFI_SSID];
    uint8_t fuerza;  // 0..3 barras
    bool abierta;    // no pide contraseña
    bool guardada;   // está apuntada en el aparato
    bool lejos;      // apuntada, pero ahora no se oye
} n0_wifi_red_t;

// EN QUÉ ESTADO ESTÁ LA RADIO, y por qué son solo tres.
//
// Lo que NO hay aquí es «conectado»: este aparato no está conectado casi
// nunca, y decir que lo está sería mentir en la pantalla. La radio se enciende
// para un ciclo de sincronización y se apaga al acabarlo —es lo que hace que
// la batería dure meses—, así que entre dos sincronizaciones no hay conexión
// que enseñar. Lo que sí hay es una red APUNTADA, y eso es lo que la pantalla
// dice.
typedef enum {
    // Apagado desde Ajustes: la radio no se enciende para nada, tampoco para
    // sincronizar. Es el modo avión de este aparato.
    N0_WIFI_APAGADO = 0,
    // Encendido y sin ninguna red apuntada: hay que elegir una.
    N0_WIFI_SIN_RED,
    // Encendido y con red apuntada. La radio está apagada ahora mismo, y eso
    // es lo normal.
    N0_WIFI_LISTO,
} n0_wifi_estado_t;

// El nivel de los últimos días, para dibujarlo. Los puntos, como en autonomia.h.
typedef struct {
    uint16_t niveles[N0_NIVELES];  // del más viejo al más nuevo
    int64_t fin_local_s;           // cuándo es el último, en hora local
    int gasto_dia[N0_MODOS];       // décimas de % al día, -1 si no se sabe
} n0_bateria_historia_t;

// Las versiones del propio nitr0S.
typedef enum {
    N0_FW_AL_DIA = 0,  // no hay ninguna más nueva
    N0_FW_BAJANDO,     // la hay, y aún no está entera aquí
    N0_FW_LISTA,       // bajada y comprobada
    N0_FW_NO_FUE,      // se puso y no arrancaba: se ha vuelto a la de antes
} n0_fw_estado_t;
typedef struct {
    uint8_t estado;      // n0_fw_estado_t
    uint8_t bajado;      // %
    bool corriente;      // hay batería o cable para ponerse otra
    char esta[32];
    char nueva[32];
    char anterior[32];   // "" si no hay ninguna guardada
} n0_fw_t;

// Una respuesta de un test, tal como se guarda. Ver repasos.h.
typedef struct {
    uint64_t question_id;
    uint32_t bank_id;
    uint32_t tardo_ms;
    uint8_t elegida;
    bool acierto;
    bool examen;
    bool primera;  // empieza una sesión
} n0_respuesta_t;

typedef struct {
    uint8_t a, b;    // n0_tecla_t
    uint8_t accion;  // n0_accion_t, o N0_ACT__MAX para «ninguna»
} n0_combo_t;

typedef struct {
    uint8_t corta[N0_TECLA__MAX];  // n0_accion_t, o N0_ACT__MAX = sin uso
    uint8_t larga[N0_TECLA__MAX];
    n0_combo_t combo[N0_COMBOS_MAX];
} n0_teclas_t;

// El mapa de fábrica: el que el aparato ha tenido siempre cableado en C.
void n0_teclas_defecto(n0_teclas_t *t);

// ¿SE PUEDE SALIR DE AQUÍ CON ESTE MAPA? Es la pregunta que impide que alguien
// se quede sin aparato. Un mapa sin «atrás» deja encerrado en la pantalla que
// estés; uno sin «elegir» no deja entrar en ninguna; uno sin «siguiente» ni
// «anterior» no deja moverse. Las cuatro tienen que estar en alguna parte:
// corta, larga o combinación.
//
// `falta` recibe, si no es nula, la primera acción que falta.
bool n0_teclas_utilizable(const n0_teclas_t *t, n0_accion_t *falta);

// Qué tecla produce esta acción con este mapa, o -1 si ninguna la produce
// sola. Mira primero la pulsación corta y luego la larga; NO mira las
// combinaciones, porque una combinación no tiene un sitio en el plástico y lo
// que esto contesta es «¿debajo de qué botón va esta etiqueta?».
//
// Lo usa el renderizador para poner cada etiqueta de la barra encima de su
// botón. Vive aquí y no en el renderizador porque es una pregunta sobre el
// MAPA, y el mapa es del núcleo.
int n0_tecla_de_accion(const n0_teclas_t *t, n0_accion_t a);

const char *n0_tecla_str(n0_tecla_t t);    // «Lateral izquierda»
const char *n0_tecla_corta(n0_tecla_t t);  // «Izq», para donde no cabe lo otro
const char *n0_accion_str(n0_accion_t a);  // «Elegir»; «sin uso» fuera de rango

// --- Eventos -----------------------------------------------------------------
typedef enum {
    N0_EV_ACCION = 0,       // una acción semántica
    // Ir a la fila visible N de la lista que haya en pantalla. NO es «táctil»:
    // es el plan B de SELECCIÓN DIRECTA que el brief dejó escrito para cuando
    // el panel no tenga refresco parcial —numerar las filas y mapearlas sobre
    // los botones—. El móvil lo usa con el dedo y el aparato lo usará con los
    // botones; para la app es el mismo evento.
    N0_EV_FILA,
    N0_EV_DATOS_CAMBIADOS,  // un conjunto de datos suyo cambió
    // UNA PULSACIÓN EN CRUDO, sin pasar por el mapa. Es la excepción a «el
    // núcleo nunca ve botones», y existe por una razón concreta: el editor de
    // teclas tiene que poder decir CUÁL ES CUÁL, y en un aparato cuyas teclas
    // no llevan nada escrito la única forma honrada de saberlo es que la
    // pulses.
    //
    // No llega nunca sola: hay que pedirla con teclas_escuchar(), llega UNA y
    // el aparato vuelve a emitir acciones por su cuenta. `arg` es un mapa de
    // bits de n0_tecla_t con todo lo que llegó a estar pulsado a la vez, así
    // que vale igual para «qué tecla es esta» que para «estas dos juntas».
    // Con arg == 0 quiere decir que se agotó la espera y no se pulsó nada.
    N0_EV_TECLA,
    // SE CUMPLIÓ EL PLAZO QUE PEDISTE con `avisar_en`. Llega UNA vez y solo a
    // la app que lo pidió, y solo si sigue abierta.
    //
    // Es el único evento que no lo provoca ni una persona ni un dato: lo
    // provoca el paso del tiempo. Existe por el margen de arrepentimiento de
    // las listas —marcar algo hecho lo manda a Completados, pero no de
    // inmediato— y está escrito en general porque «haz esto dentro de N
    // milisegundos» no tiene nada de particular de esa app.
    //
    // NO ES UN RELOJ. No se repite, no se puede pedir uno periódico y el
    // aparato puede dormirse antes de que llegue: si eso pasa, no llega y ya
    // está. Lo que dependa de él tiene que seguir siendo correcto si no
    // llegara nunca, igual que el cerrojo del árbitro, que tampoco es eterno.
    N0_EV_PLAZO,
} n0_ev_tipo_t;

typedef struct {
    uint8_t tipo;    // n0_ev_tipo_t
    uint8_t accion;  // n0_accion_t
    uint8_t repeat;  // pulsaciones agrupadas: nunca se descartan, se agrupan
    uint32_t arg;
} n0_evento_t;

// --- Servicios ---------------------------------------------------------------
// Cada puntero está presente SOLO si su capacidad fue concedida. Uno no
// concedido llega NULO y se comprueba al cargar, no al llamarlo.
typedef struct n0_ctx n0_ctx_t;

typedef enum { N0_SYNC_NUNCA = 0, N0_SYNC_AL_DIA, N0_SYNC_PENDIENTE, N0_SYNC_FALLANDO } n0_sync_estado_t;
typedef enum { N0_RELOJ_FIABLE = 0, N0_RELOJ_DUDOSO } n0_reloj_estado_t;

// Lo que el tablero de inicio necesita para pintar su cabecera y su pie, y que
// no da ningún otro servicio: `reloj_estado` dice SI la hora vale, no cuál es,
// y `sync_estado` dice en qué estado está la sincronización, no cuándo fue.
//
// POR QUÉ LA HORA VA ESCRITA Y LO DE LA SINCRONIZACIÓN EN MINUTOS. El núcleo
// no sabe de husos ni de calendarios a propósito: no incluye <time.h> en
// ninguna parte, igual que pasa con n0_almacen_formato_instante(). Una fecha
// en español necesita un calendario y un huso, así que la escribe la
// plataforma; «hace tres minutos» es una resta y una cadena, así que eso lo
// hace el núcleo y se dice igual en el aparato, en el simulador y en el
// navegador.
//
// Una cadena VACÍA es «no lo sé», y el tablero pinta su hueco marcado. Aquí no
// se rellena con "--:--": quien decide cómo se dibuja la ausencia de un dato
// es el renderizador, no el reloj.
typedef struct {
    char hora[8];      // "20:32"
    char fecha[40];    // "Sábado, 20 dic 2026"
    // Minutos desde la última sincronización buena. -1 es «ninguna que yo
    // sepa», que no es lo mismo que 0: cero son los primeros sesenta segundos.
    int32_t sinc_min;
    // La hora de pared en segundos Unix, o 0 si el aparato no tiene ninguna de
    // fiar. Hace falta para la EDAD de los datos que traen su propia fecha
    // dentro —el parte del tiempo trae la hora de la medida—, y va aquí porque
    // el núcleo no incluye <time.h> a propósito: restar dos instantes sí lo
    // sabe hacer, saber qué hora es no.
    int64_t ahora_s;
    // Lo que hay que sumarle para tener la hora de aquí, verano incluido. Con eso el
    // núcleo sabe a qué día pertenece un instante sin saber de husos.
    int32_t desfase_s;
} n0_tablero_hora_t;

// La identidad de una entidad es el par (creador, seq) de 16 bytes. La app lo
// trata como opaco: lo recibe al iterar y lo devuelve al escribir.
typedef struct {
    uint64_t creador;
    uint64_t seq;
} n0_id_t;

// Una nota en la lista: su primer renglón y cuándo se tocó («hoy 09:00»), o "" si no se sabe.
#define N0_NOTA_MAX 2000  // bytes que caben en una, con el cero
typedef struct {
    n0_id_t id;
    int64_t tocada_s;
    char titulo[64];
    char cuando[24];
} n0_nota_titulo_t;

typedef enum {
    N0_GUSTO_TEMA = 0,  // su número en n0_temas
    N0_GUSTO_INICIO,    // qué trozos lleva la pantalla principal: ver trozos.h
    N0_GUSTO_APAGADO,   // y cuáles la de apagado; 0 es el logotipo
    N0_GUSTO_ORDEN,     // cómo van las apps en el inicio: ver n0_orden_leer
    N0_GUSTO_APPS,      // y cuáles no están como vinieron: ver n0_app_puesta
    N0_GUSTO_ORDEN2,    // el orden de la trece en adelante
    N0_GUSTO_TECLADO,   // si sugiere palabras: ver N0_SIN_SUGERENCIAS
    N0_GUSTO_SINC,      // cuándo se sincroniza solo: ver agenda.h
    N0_GUSTO__N,
} n0_gusto_t;

// Cuándo toca un recordatorio, en hora de aquí: quien lo elige piensa en su reloj, y pasarlo a
// la universal es cosa del almacén.
typedef struct {
    int64_t ahora_s;  // en segundos desde 1970; 0 si no hay hora de fiar
    int64_t toca_s;   // lo mismo; 0 si no tiene fecha
    uint8_t repite;   // N0_REPITE_*
} n0_cuando_t;

// Un recordatorio que acaba de sonar.
#define N0_ALARMAS 8
typedef struct {
    int64_t cuando_s;
    char hora[6];     // «09:30», la de aquí
    char texto[140];
} n0_alarma_t;

typedef struct {
    n0_err_t (*lista_abrir)(n0_ctx_t *, uint32_t ds, void **it);
    // OJO: el `texto` que devuelve apunta a memoria DEL SISTEMA que se
    // reutiliza en la llamada siguiente. Si la app lo va a guardar, tiene que
    // COPIARLO a su arena. Guardar el puntero y seguir iterando hace que todas
    // las filas acaben enseñando el último texto leído, y es un fallo que no
    // se ve hasta que se mira la pantalla.
    // `secundario` es el dato de debajo del texto cuando el conjunto lo tiene
    // —la hora de un recordatorio— y se deja NULO cuando no. Quien no lo
    // quiera pasa NULL, y quien lo pase tiene que tratar el NULO: una cadena
    // vacía no es «sin hora», es una línea en blanco ocupando sitio.
    //
    // Va en la MISMA llamada y no en un servicio aparte a propósito: un
    // «dame el secundario de la última fila» depende del estado escondido del
    // iterador, y ese acoplamiento no se ve en la firma hasta que alguien
    // llama en otro orden y recibe el dato de otra fila.
    n0_err_t (*lista_siguiente)(n0_ctx_t *, void *it, const char **texto,
                                const char **secundario, n0_id_t *id, uint8_t *marca);
    n0_err_t (*lista_cerrar)(n0_ctx_t *, void *it);
    n0_err_t (*marcar)(n0_ctx_t *, uint32_t ds, n0_id_t id, bool hecho);
    // Crear una entidad con su texto, y cambiarle el texto a una que ya
    // existe. Son los dos servicios que hacían falta para que el teclado
    // sirva de algo: sin ellos se puede escribir y no se puede guardar.
    //
    // Una creación NUNCA es conflicto —el modelo de fusión ya lo decía por el
    // agente y vale igual para el teclado—, así que un artículo escrito aquí
    // entra y punto. Cambiar el texto de uno que ya existe sí puede chocar
    // con la consola, y entonces gana el aparato y lo otro queda en el
    // registro de conflictos, visible.
    n0_err_t (*crear)(n0_ctx_t *, uint32_t ds, const char *texto, n0_id_t *out);
    n0_err_t (*texto_fijar)(n0_ctx_t *, uint32_t ds, n0_id_t id, const char *texto);
    // El texto ENTERO de una, que lista_siguiente lo da cortado a una línea. Con el cero, y
    // por un carácter completo si no cabe.
    n0_err_t (*texto_leer)(n0_ctx_t *, uint32_t ds, n0_id_t id, char *buf, size_t cap);
    // La fecha de un recordatorio, y cambiársela. Leer con un id a cero da solo la hora que es.
    n0_err_t (*recordatorio)(n0_ctx_t *, n0_id_t id, n0_cuando_t *q, bool poner);
    // Borrarla. No tiene vuelta atrás desde aquí: quien lo pide lo ha preguntado antes.
    n0_err_t (*borrar)(n0_ctx_t *, uint32_t ds, n0_id_t id);
    n0_err_t (*sync_estado)(n0_ctx_t *, n0_sync_estado_t *out);
    n0_err_t (*sync_forzar)(n0_ctx_t *);
    // `cargando` puede ser NULL si a quien pregunta le da igual. Va en este
    // servicio y no en otro porque son el mismo dato mirado dos veces: un
    // porcentaje que sube no se distingue de uno que baja sin saber si hay
    // cable, y quien pinta la pila necesita los dos a la vez o pinta mentiras.
    n0_err_t (*bateria)(n0_ctx_t *, int *pct, int *mv, bool *cargando);
    // Las horas que quedan usándolo, al ritmo medido, o -1 si aún no se sabe.
    int (*bateria_horas)(n0_ctx_t *);
    // Cómo se quiere ver el aparato. Con `poner` a -1 solo pregunta. La app no pinta
    // distinto por esto: lo mira quien pinta.
    int (*gusto)(n0_ctx_t *, n0_gusto_t cual, int poner);
    n0_err_t (*bateria_historia)(n0_ctx_t *, n0_bateria_historia_t *out);
    // Qué nitr0S lleva puesto y cuál se puede poner. NULO donde no se cambia así.
    n0_err_t (*fw_estado)(n0_ctx_t *, n0_fw_t *out);
    // Ponerse la nueva o volver a la anterior. Solo se apunta: lo hace el bucle, y si sale
    // bien el aparato se reinicia. Si no, llega N0_EV_DATOS_CAMBIADOS.
    n0_err_t (*fw_poner)(n0_ctx_t *, bool anterior);
    n0_err_t (*reloj_estado)(n0_ctx_t *, n0_reloj_estado_t *out);
    // La hora de pared escrita y cuánto hace de la última sincronización. Lo
    // pide el shell para su tablero; una app normal no lo necesita, y quien no
    // lo tenga lo deja NULO: el tablero pinta entonces sus huecos marcados,
    // que es lo que hizo durante meses con el aparato en hora.
    n0_err_t (*tablero_hora)(n0_ctx_t *, n0_tablero_hora_t *out);
    n0_err_t (*diag)(n0_ctx_t *, const char **ultimo_fallo, uint32_t *reinicios);
    // Calibrar la pantalla: descargar la tinta residual que deja ver
    // resquicios de lo anterior. Solo lo tiene el aparato de verdad; en el
    // simulador y en el navegador es NULL y la app lo trata.
    n0_err_t (*pantalla_calibrar)(n0_ctx_t *);
    // El mapa de teclas. Leerlo no cuesta nada; fijarlo lo guarda para
    // siempre, así que quien lo fija tiene que haber comprobado antes que el
    // mapa es utilizable: el aparato no se lo va a preguntar dos veces.
    n0_err_t (*teclas_leer)(n0_ctx_t *, n0_teclas_t *out);
    n0_err_t (*teclas_fijar)(n0_ctx_t *, const n0_teclas_t *);
    // Pedir UNA pulsación en crudo, que llega como N0_EV_TECLA. Mientras se
    // espera, el aparato NO emite acciones: es el único momento en que las
    // teclas dejan de hacer lo que hacen, y por eso se agota solo pasados unos
    // segundos aunque nadie pulse y aunque quien lo pidió se haya ido.
    n0_err_t (*teclas_escuchar)(n0_ctx_t *);
    // Apagar. No es dormir: dormir lo decide el árbitro y de ello se vuelve
    // con cualquier tecla, mientras que de esto solo se vuelve manteniendo el
    // botón de encendido. Quien lo implemente deja la pantalla de apagado
    // puesta ANTES de irse, porque después no hay después.
    //
    // En el simulador y en el navegador es NULL, y entonces la acción contesta
    // N0_ERR_ESTADO en vez de fingir que apagó algo.
    n0_err_t (*apagar)(n0_ctx_t *);

    // --- Los libros de la tarjeta --------------------------------------
    //
    // Es el primer servicio que saca datos de la TARJETA y no del registro, y
    // por eso no se parece a los de arriba: no hay entidades, ni versiones, ni
    // fusión. Un libro es un fichero que alguien copió a la tarjeta desde un
    // ordenador; el aparato no lo creó y no lo va a sincronizar. Lo único suyo
    // es por dónde va leyendo, y eso sí es un dato del aparato.
    //
    // La app no sabe que hay una tarjeta, ni ficheros, ni FAT. Pide el libro
    // número i y un trozo de su texto. En el simulador esto se sirve de un
    // directorio del escritorio y en el navegador no existe, que es como tiene
    // que ser: un servicio que falta se trata, uno que miente no.
    n0_err_t (*libros_n)(n0_ctx_t *, int *n);
    n0_err_t (*libros_info)(n0_ctx_t *, int i, n0_libro_t *out);
    // Un trozo de texto desde el byte `desde`. Pone hasta `tope` bytes y dice
    // cuántos puso; cero significa que se acabó el libro.
    //
    // Se lee POR TROZOS y no entero porque un libro no cabe: el montón libre
    // del aparato son unas decenas de KB y una novela son cientos. Paginar
    // sobre un trozo es lo que hace que el tamaño del libro no importe.
    n0_err_t (*libros_texto)(n0_ctx_t *, const char *id, uint32_t desde, char *buf,
                             uint32_t tope, uint32_t *puestos);
    // Por dónde va. Se guarda en la tarjeta, al lado del libro: así el libro y
    // su marca viajan juntos, y sacar la tarjeta y ponerla en otro aparato
    // conserva la lectura.
    n0_err_t (*libros_marcar)(n0_ctx_t *, const char *id, uint32_t leido);
    // La portada, ya en un bit y al tamaño que se pide. La convierte quien
    // tiene el fichero delante, no la app: el formato de lo que hay en la
    // tarjeta es cosa de la plataforma, igual que el formato de la NVS.
    //
    // N0_ERR_ESTADO es «todavía no»: sacarla de un .epub tarda, así que queda
    // apuntada y, cuando esté, llega N0_EV_DATOS_CAMBIADOS.
    n0_err_t (*libros_portada)(n0_ctx_t *, const char *id, uint8_t *bits, int16_t ancho,
                               int16_t alto);
    // PEDIR que se prepare un libro, que no es lo mismo que prepararlo.
    //
    // Un .epub hay que convertirlo a texto la primera vez que se abre, y eso
    // tarda SEGUNDOS: el libro de la tarjeta del autor son 208 KB de texto en
    // quince capítulos y se tarda 3,3 s en sacarlos. Un manejador de evento
    // tiene 50 ms de plazo (N0_PRESUP_EVENTO_US), así que hacerlo dentro
    // devolvía APP-04 aunque la conversión hubiera salido bien, y la pantalla
    // decía que la app había fallado.
    //
    // Es exactamente el caso de pantalla_calibrar, y se resuelve igual: la app
    // pide, y quien tiene el bucle lo hace fuera del plazo y vuelve a entregar
    // el evento. Devolver N0_OK aquí significa «anotado», no «hecho».
    //
    // Puede no existir: en el simulador y en el navegador no hay nada que
    // convertir, y una app que lo trata como opcional funciona en los tres.
    n0_err_t (*libros_preparar)(n0_ctx_t *, const char *id);
    // El tamaño de letra del lector, que se recuerda de un libro a otro. Con
    // `poner` a false lee, y con true guarda. Puede no existir.
    n0_err_t (*libros_letra)(n0_ctx_t *, int *letra, bool poner);

    // --- Los bancos de preguntas ----------------------------------------
    //
    // La app de Test ve los bancos de dos maneras y hacen falta las dos. Los
    // PUNTEROS —nombre, categoría, hash— le llegan por el registro, como
    // cualquier otra entidad, con lista_abrir sobre su conjunto de datos. Los
    // BYTES de las preguntas no: viajan por el canal de contenido, los guarda
    // la plataforma en la tarjeta nombrados por su hash, y esto es lo que los
    // devuelve.
    //
    // Se da el BUFFER ENTERO y no una pregunta suelta a propósito. Quien sabe
    // leer el JSON de un banco es nucleo/banco.c, que es código del núcleo y
    // se prueba en el ordenador; si la plataforma devolviera preguntas ya
    // partidas, ese lector viviría tres veces —aparato, simulador,
    // navegador— y las tres se irían separando. La plataforma trae bytes, el
    // núcleo los entiende.
    //
    // El puntero vale HASTA LA LLAMADA SIGUIENTE a este mismo servicio: es un
    // buffer que la plataforma reutiliza, no una copia para la app. Y NO
    // ENCIENDE LA RADIO: lo que no esté bajado no está, y la app lo dice en
    // vez de dejar a alguien esperando doce segundos a que haya IP con una
    // pregunta delante. Lo que falte se baja en la sincronización siguiente.
    //
    // Las NOTICIAS van por aquí también: su edición es otro contenido con su hash.
    //
    // Puede no existir: en el navegador no hay tarjeta. Una app que lo trata
    // como opcional funciona en las tres plataformas.
    n0_err_t (*banco_bytes)(n0_ctx_t *, const char *hash64, const char **datos, size_t *n);
    // Las noticias leídas, por su id. Con `poner` a false deja en `ids` hasta `*n` y
    // en `*n` cuántas; con true guarda esas y ninguna más. La edición la publica el
    // servidor y esto lo escribe solo el aparato, cada cosa en su campo.
    n0_err_t (*noticias_leidas)(n0_ctx_t *, uint32_t *ids, int *n, bool poner);
    // Los títulos de las notas, la última que se tocó la primera. En `*n`, cuántas caben, y
    // vuelve con cuántas hay. Con texto_leer se lee una entera.
    n0_err_t (*notas)(n0_ctx_t *, n0_nota_titulo_t *out, int *n);
    // El tiempo que hace y la semana. N0_ERR_NO_ENCONTRADO si no ha llegado ninguno; con
    // una Pi sin actualizar hay medida y `prev` sale con cero días.
    n0_err_t (*clima)(n0_ctx_t *, n0_tiempo_dato_t *ahora, n0_prevision_t *prev);
    // Lo que toca el día `dia` (desde 1970), y hasta qué día llega lo que se sabe. Un día
    // sin nada es N0_OK con cero bloques; N0_ERR_NO_ENCONTRADO, que no ha llegado ninguno.
    n0_err_t (*horario)(n0_ctx_t *, int32_t dia, n0_horario_dia_t *out, int32_t *hasta);
    // El calendario del mes que empieza en `primero`, y los eventos y recordatorios de `dia`.
    // N0_ERR_NO_ENCONTRADO si no hay ni unos ni otros.
    n0_err_t (*calendario)(n0_ctx_t *, int32_t primero, int32_t dia, n0_calendario_t *out);
    // El temporizador. Se da el de verdad y no una copia: sigue contando con la app
    // cerrada, y quien lo guarda y lo despierta es la plataforma, que mira `sucio`.
    n0_err_t (*pomodoro)(n0_ctx_t *, n0_pomo_t **out);
    // Por qué no están, para poder decirlo en la pantalla. Nunca NULL cuando
    // el servicio existe.
    const char *(*banco_por_que)(n0_ctx_t *);
    // Cómo se quieren los tests, para la próxima vez: un número que solo entiende la app.
    // Leer da N0_ERR_NO_ENCONTRADO si nunca se ha elegido.
    n0_err_t (*tests_gusto)(n0_ctx_t *, uint32_t *v, bool guardar);
    // Apuntar una respuesta para siempre. Con N0_OK está guardada o a punto: subirla no es
    // cosa de la app. `ahora_ms` es un cronómetro, no una hora: solo sirve para restar.
    n0_err_t (*test_respuesta)(n0_ctx_t *, const n0_respuesta_t *r);
    uint32_t (*ahora_ms)(n0_ctx_t *);
    // Cuándo toca cada pregunta, con lo contestado hasta ahora. Es la tabla viva, no una copia.
    // NULL si no se puede saber.
    const n0_plan_tabla_t *(*tests_plan)(n0_ctx_t *);

    // --- El wifi -------------------------------------------------------
    //
    // El SEGUNDO servicio que no toca el registro, y el único que enciende
    // algo. Existe porque elegir la red de casa era, hasta ahora, una cosa
    // que solo se podía hacer por la consola USB con el aparato enchufado a
    // un ordenador: llevárselo a otro sitio significaba llevarse también el
    // cable y el portátil.
    //
    // `wifi_buscar` y `wifi_conectar` solo PIDEN. Mirar qué redes hay tarda
    // unos segundos y entrar en una puede tardar doce, y un manejador de
    // evento tiene 50 ms (N0_PRESUP_EVENTO_US): hacerlo aquí dentro daría
    // APP-04 y la pantalla diría que la app ha fallado. Es el mismo caso que
    // pantalla_calibrar y libros_preparar y se resuelve igual: la app pide,
    // quien tiene el bucle lo hace fuera del plazo y vuelve a entregar el
    // mismo evento. Devolver N0_OK aquí significa «anotado», no «hecho».
    //
    // LA CONTRASEÑA ENTRA POR AQUÍ Y NO SALE NUNCA. No hay ningún servicio
    // que la devuelva, ni para enseñarla ni para comprobarla: lo que se
    // guarda lo guarda la plataforma en su NVS, y lo único que el núcleo
    // puede saber de una red es si está apuntada o no (`guardada`).
    //
    // Puede no existir: en el simulador es de mentira y en el navegador no
    // hay radio, así que la pantalla de Ajustes no enseña la fila. Una app
    // que lo trata como opcional funciona en los tres.
    n0_err_t (*wifi_estado)(n0_ctx_t *, n0_wifi_estado_t *out, char *ssid, int16_t cap);
    // Encender o apagar el wifi del todo. Apagado quiere decir apagado: no se
    // sincroniza, y eso tiene que estar dicho en la pantalla que lo apaga.
    n0_err_t (*wifi_permitir)(n0_ctx_t *, bool si);
    n0_err_t (*wifi_buscar)(n0_ctx_t *);  // PIDE: tarda segundos
    n0_err_t (*wifi_n)(n0_ctx_t *, int *n);
    n0_err_t (*wifi_info)(n0_ctx_t *, int i, n0_wifi_red_t *out);
    // Borra una apuntada, con su contraseña. Puede no existir.
    n0_err_t (*wifi_olvidar)(n0_ctx_t *, const char *ssid);
    // PIDE conectarse. `clave` vacía es una red abierta. Si entra, la red
    // queda apuntada para siempre y la radio se vuelve a apagar.
    n0_err_t (*wifi_conectar)(n0_ctx_t *, const char *ssid, const char *clave);
    // Cómo fue el último intento: 0 ninguno todavía, 1 bien, -1 mal. Lo lee la
    // app cuando se le vuelve a entregar el evento, para decirlo en pantalla.
    n0_err_t (*wifi_ultimo)(n0_ctx_t *, int *resultado);

    // --- Un plazo -------------------------------------------------------
    //
    // «Vuelve a llamarme dentro de `ms`», y llega como N0_EV_PLAZO. Es lo
    // único que una app puede pedirle al tiempo.
    //
    // Quien lo implemente tiene DOS obligaciones, y la segunda es la que lo
    // hace servir de algo: entregar el evento cuando toque, y mantener el
    // aparato despierto hasta entonces, pidiendo un cerrojo al árbitro. Sin
    // lo segundo el plazo es una promesa que el sueño se lleva por delante.
    //
    // Y UNA PROHIBICIÓN: el cerrojo caduca, como todos. Un plazo largo no
    // puede impedir dormir para siempre, así que quien lo implemente lo
    // acota. Unos segundos es lo que esto es.
    //
    // Pedirlo dos veces sustituye al anterior: una app tiene un plazo, no una
    // cola. Puede no existir —en el navegador no hay bucle propio— y quien lo
    // use tiene que seguir siendo correcto sin él: entonces lo que fuera a
    // pasar al cumplirse el plazo pasa en el acto, que es la degradación
    // honrada de «dentro de cinco segundos».
    n0_err_t (*avisar_en)(n0_ctx_t *, uint32_t ms);
} n0_servicios_t;

struct n0_ctx {
    const char *app_id;
    uint32_t capacidades;
    const n0_servicios_t *sv;
    void *estado;   // estado privado de la app, en su arena
    void *arena;    // la posee el SISTEMA y la libera entera
    size_t arena_n;
    size_t arena_usada;
    // La app que hay que abrir encima de esta en cuanto acabe el evento: la pone la App
    // Store. Al cerrarla se vuelve aquí.
    const char *abrir;
};

// Reserva en la arena de la app. El sistema la tira entera al abandonarla, que
// es lo que hace que matar una app sea recuperable en vez de una fuga.
void *n0_reservar(n0_ctx_t *c, size_t n);

// LA FICHA DE UNA APP en la App Store. Cada app lleva la suya en su fichero, que es quien
// sabe lo que hace. Quien cambie una app cambia también sus novedades.
typedef enum { N0_CAT_ESTUDIO = 0, N0_CAT_LECTURA, N0_CAT_DIA, N0_CAT__N } n0_categoria_t;
typedef struct {
    uint8_t categoria;      // n0_categoria_t
    // No viene en el inicio: se pone desde la tienda. No cambia nunca de valor, que lo que
    // se guarda es si está como vino.
    bool a_demanda;
    const char *subtitulo;  // qué es, en un renglón
    const char *texto;      // qué hace
    const char *novedades;  // lo último que se le ha cambiado
    const char *version;    // y en qué nitr0S
    const char *datos;      // de dónde salen: «Panel web», «Tarjeta SD»…
} n0_ficha_t;

typedef struct {
    uint16_t api_required;
    const char *id;
    const char *nombre;
    uint32_t capacidades;  // lo que el manifiesto declara

    n0_err_t (*al_arrancar)(n0_ctx_t *, bool frio);
    n0_err_t (*al_evento)(n0_ctx_t *, const n0_evento_t *);
    n0_err_t (*al_volver)(n0_ctx_t *);
    n0_err_t (*al_cambiar_datos)(n0_ctx_t *, uint32_t dataset_id);
    n0_err_t (*al_parar)(n0_ctx_t *);
    n0_err_t (*pintar)(n0_ctx_t *, n0_vista_t *);

    // ¿SE QUEDA LA APP CON «ATRÁS» AHORA MISMO?
    //
    // Por defecto no, y por defecto atrás lo maneja el shell: «siempre hay
    // vuelta atrás» no puede depender de que cada app se acuerde. Eso sigue
    // igual para las apps que no implementen esto.
    //
    // POR QUÉ HACÍA FALTA. Con un teclado abierto, atrás es BORRAR —es lo que
    // hace cualquier teléfono y lo que la propia barra de la pantalla venía
    // prometiendo— y mantener atrás es GUARDAR. Ninguna de las dos llegaba:
    // el shell las interceptaba y cerraba la app, así que escribir una
    // palabra mal significaba perderla entera, y en el editor de teclas
    // «Guardar» tiraba el borrador en silencio. Se vio el 20-12-2026, al
    // escribir la primera contraseña de wifi: una letra mal y a empezar.
    //
    // CÓMO SIGUE HABIENDO SALIDA. La responsabilidad pasa a la app, y la
    // prueba la comprueba por fuera: ninguna puede retener atrás para
    // siempre. El teclado cumple sola —atrás con el campo vacío cancela—, y
    // de ahí en adelante ya no retiene y la pulsación siguiente cierra.
    //
    // Se pregunta en cada evento y no se guarda: lo que retiene no es la app,
    // es la pantalla que tenga puesta en ese momento.
    //
    // SE PREGUNTA POR UNA ACCIÓN CONCRETA, atrás o mantener-atrás, y no «por
    // atrás» en general. La diferencia hizo falta en cuanto las listas
    // quisieron mandar a Completados con mantener-atrás: una pantalla puede
    // querer quedarse con la larga y soltar la corta, y de hecho es lo normal
    // —la corta es la salida, y la salida no se toca—. Preguntando por las
    // dos a la vez, quedarse con la larga obligaba a quedarse también con la
    // única forma de salir.
    bool (*retiene_atras)(n0_ctx_t *, n0_accion_t);

    // Lo que cuenta de ella la App Store. NULO en las que no se quitan: ver n0_app_quitable.
    const n0_ficha_t *ficha;
    // Un apartado de Ajustes, y no una app más: no sale en el inicio ni en la App Store, y la
    // abre Ajustes con `abrir`.
    bool en_ajustes;
} n0_app_t;

#endif

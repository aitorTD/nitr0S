// almacen — la API de datos que ven las apps, sobre el registro de operaciones.
//
// Una escritura que devuelve N0_OK está EN EL REGISTRO, con marco y CRC, y
// sobrevive a un corte de corriente. No está necesariamente sincronizada, y la
// app no tiene forma de preguntarlo porque no debe: eso lo cuenta la consola
// con sus dos estados de entrega.
//
// Las apps escriben aquí, el almacén añade al registro, y `sinc` lo drena
// según su calendario. Exponer la sincronización a las apps invertiría la
// dependencia y destruiría en silencio el funcionamiento sin red.
#ifndef NITR0S_ALMACEN_H
#define NITR0S_ALMACEN_H

#include "app.h"
#include "fusion.h"
#include "trozos.h"

typedef struct {
    uint8_t *log;      // registro de salida, solo se añade
    size_t cap;
    size_t n;          // bytes usados
    n0_fusion_t fus;   // estado fusionado, derivado del registro

    uint64_t device_id;
    uint64_t lamport;      // monótono, se persiste ANTES de usarse
    uint64_t creator_seq;  // reparte los identificadores que acuña este aparato
    bool lleno;            // el registro no admite más: cuota agotada
} n0_almacen_t;

// `valores` y `val_cap` son el almacén de valores del fusionador: lo pone
// quien llama, igual que el registro.
void n0_almacen_init(n0_almacen_t *a, uint8_t *log, size_t cap, uint64_t device_id,
                     n0_dueno_t (*dueno)(uint16_t), uint8_t *valores, size_t val_cap);

// Carga un registro existente: pasada de recuperación y fusión. Devuelve los
// bytes válidos, que pueden ser menos que n si el final estaba roto.
size_t n0_almacen_cargar(n0_almacen_t *a, const uint8_t *bytes, size_t n);

// Acuña una entidad nueva. El par (creador, seq) es único por construcción:
// no necesita entropía, que es justo lo que no hay cuando esp_random() corre
// sin radio.
n0_entidad_t n0_almacen_crear(n0_almacen_t *a, uint16_t tipo);

// Escribe un campo. La versión se calcula desde el registro, que es la verdad.
n0_err_t n0_almacen_fijar(n0_almacen_t *a, n0_entidad_t e, uint16_t tipo,
                          uint16_t campo, const void *valor, uint16_t n);
n0_err_t n0_almacen_borrar(n0_almacen_t *a, n0_entidad_t e, uint16_t tipo);

// Fusiona operaciones que vienen del servidor. No se emiten: ya son hechos de
// otro autor.
//
// Devuelve cuántos bytes eran un registro válido, que no tienen por qué ser los
// `n` que se le pasan: el que llama puede tener un buffer leído de la flash con
// la cola sin estrenar detrás, y necesita saber dónde acaba lo bueno.
size_t n0_almacen_recibir(n0_almacen_t *a, const uint8_t *log, size_t n);

// --- Cuando se pierde el registro de salida --------------------------------------
//
// Volver al firmware de fábrica formatea su partición y se lo lleva (pasó el 23-12-2026).
// El aparato vuelve entonces a contar desde uno, y el servidor da por repetido, sin decir
// nada, todo lo que use un número viejo: lo tachado aquí no salía tachado en la consola.
//
// `suyo` es lo que el servidor tiene de este aparato (n0_sinc_mias) y se reescribe. En
// `nuevo`, vacío y con el mismo device_id, queda el registro de verdad: eso, y detrás, con
// números nuevos, lo que se ve en `viejo` y el servidor no tiene. Lo creado aquí con un
// identificador que ya era de otra cosa se lleva otro.
//
// Devuelve cuántas operaciones hay que mandar, y -1 si no cabe; *asentado es lo que ocupa lo
// que el servidor ya tiene. Se llama justo después de una sincronización entera, y sin nada
// perdido no manda nada.
typedef struct {
    int n;
    struct { uint64_t seq, lamport, en_servidor, otro; bool distinto; } c[N0_MAX_ENTIDADES];
} n0_concilia_t;
int n0_almacen_conciliar(n0_almacen_t *nuevo, const n0_almacen_t *viejo, uint8_t *suyo, size_t n_suyo,
                         const uint8_t *entrada, size_t n_entrada, n0_concilia_t *tmp, size_t *asentado);

// --- El parte del tiempo ------------------------------------------------------
//
// El clima LLEGA COMO CONTENIDO, igual que la compra y los recordatorios: el
// servidor lo baja de internet y lo escribe como una entidad más del conjunto
// de datos. Eso no es comodidad, es la única forma que encaja con este
// aparato: el Xteink solo habla con la Pi, no tiene DNS propio ni sitio donde
// guardar la clave de una API de terceros, y darle un segundo interlocutor
// sería darle una segunda forma de quedarse sin datos.
//
// Y al llegar como contenido se guarda solo: cae en el registro de entrada con
// todo lo demás y sobrevive al apagón sin una línea de código extra. Un clima
// de hace seis horas con su edad escrita es más útil que un hueco, que es
// justo lo que el servidor ya decidió al guardar la hora de la MEDIDA en vez
// de la de la descarga.
//
// Lee el parte del almacén activo. Devuelve false si no hay ninguno, que no es
// lo mismo que uno viejo: sin parte no se pinta clima, con uno viejo se pinta
// con su edad al lado.
bool n0_almacen_tiempo(n0_tiempo_dato_t *out);
// La semana, de esa misma entidad. Falso si no ha llegado o no se entiende.
bool n0_almacen_prevision(n0_prevision_t *out);

// --- La versión de nitr0S que hay para ponerse ---------------------------------
//
// La anuncia la Pi (servidor/internal/firmware). Que el anuncio venga por aquí, dentro del
// sobre firmado, es lo que lo hace de fiar: los bytes se bajan sin firmar y se comparan con
// este hash.
typedef struct {
    char hash[65];
    char version[32];
    int64_t fecha_s;  // la del commit: solo interesa una más nueva que la puesta
    uint32_t tamano;
} n0_firmware_t;
// Falso si no hay ninguna o el anuncio no está entero.
bool n0_almacen_firmware(n0_firmware_t *out);
// Lo que trae: un cambio por renglón. Falso si la Pi no lo ha dicho.
#define N0_FIRMWARE_NOTAS 1200
bool n0_almacen_firmware_notas(char out[N0_FIRMWARE_NOTAS]);

// --- Los libros que hay subidos al panel ---------------------------------------
//
// La lista de los que tiene que haber en la tarjeta (servidor/internal/libros). Por el
// registro solo viene el hash de la lista: ella y los libros se bajan aparte, así que pueden
// ser cientos sin que el registro crezca.
typedef struct {
    char hash[65];
    char titulo[N0_LIBRO_TITULO];
    char autor[N0_LIBRO_AUTOR];
    uint32_t tamano;
    bool epub;  // si no, texto
} n0_libro_pi_t;
// El hash de la lista, o falso si no ha llegado ninguna.
bool n0_almacen_libros_pi(char hash[65]);
// Va sacando los libros de una lista ya bajada. `*va` empieza en 0; falso cuando no hay más.
bool n0_libro_pi_leer(const uint8_t *v, size_t n, size_t *va, n0_libro_pi_t *out);

// --- La estantería, para el panel ------------------------------------------------
//
// TODOS los libros de la tarjeta, los haya puesto quien los haya puesto, y por dónde va cada
// uno. Lo dice el aparato y nadie más: es una entidad suya, y su identificador se sabe de
// antemano para que no haya dos.
#define N0_ESTANTE 1000u  // de N0_CREADOR_AJUSTES, lejos de los números de los ajustes
#define N0_ESTANTE_LIBRO (1 + 4 + 1 + N0_LIBRO_TITULO + 1 + N0_LIBRO_AUTOR)  // lo más que ocupa uno
// Pone uno en `v` y devuelve lo que ocupa: el porcentaje, los cuatro primeros bytes de su hash
// si es de la Pi o ceros si no, y el título y el autor con su largo delante; en los de la Pi,
// vacíos.
size_t n0_estante_libro(uint8_t v[N0_ESTANTE_LIBRO], const n0_libro_t *b, const uint8_t hash[4]);
// Va en páginas de N0_MAX_VALOR, cada una en su campo: un 1 y los libros seguidos. Verdadero
// si es algo nuevo que decir.
#define N0_ESTANTE_PAGINAS 4
bool n0_almacen_estante(int pagina, const uint8_t *v, size_t n);

// --- El diario, para las estadísticas --------------------------------------------
//
// Una entidad por mes, que solo escribe el aparato: ver diario.h y servidor/internal/diario.
#define N0_DIARIO_BASE 10000u  // de N0_CREADOR_AJUSTES, más el mes (n0_mes_de)
#define N0_DIARIO_CAMPO_DIAS 1
#define N0_DIARIO_CAMPO_LIBROS 2
const uint8_t *n0_almacen_diario(int32_t mes, uint16_t campo, uint16_t *n);  // NULL si no hay
int32_t n0_almacen_diario_primero(void);  // el primer mes que hay, o -1
n0_err_t n0_almacen_diario_fijar(int32_t mes, uint16_t campo, const void *v, uint16_t n);
// Hoy, en días desde 1970 y hora de aquí; 0 si no hay hora de fiar.
int32_t n0_almacen_hoy(void);

// --- Los ajustes que se comparten con el panel ---------------------------------
//
// El tema y qué apps están puestas se cambian en el aparato o en la consola. Cada uno es una
// entidad con un valor de un octeto, y su identificador se sabe de antemano: así no hace
// falta que uno de los dos lados la cree antes que el otro, y poner una app allí no pisa la
// que se quita aquí a la vez. A igual versión gana el aparato.
//
// Los números son los de servidor/internal/ajustes, y no se cambian.
#define N0_CREADOR_AJUSTES 0x03000000u
#define N0_AJUSTE_TEMA 1u
#define N0_AJUSTE_SINC 10u  // más n0_sinc_campo_t: cuándo se sincroniza solo
#define N0_AJUSTE_APP 100u  // más el número de la app en el registro
// Lo que vale, o -1 si nadie lo ha escrito.
int n0_almacen_ajuste(uint64_t cual);
// No escribe nada si ya valía eso.
n0_err_t n0_almacen_ajuste_fijar(uint64_t cual, uint8_t valor);

// --- Los recordatorios más próximos -------------------------------------------
//
// Para el panel de la pantalla principal. Es una lectura del almacén y no un
// servicio de app por lo mismo que el parte del tiempo: el inicio es del
// lanzador, que no abre conjuntos de datos.
typedef struct {
    char texto[64];
    char cuando[24];   // ya escrito por la plataforma; "" si no hay hora
    int64_t cuando_s;  // unix UTC, 0 si no tiene hora
    bool vencido;      // su hora ya pasó y sigue sin marcar
} n0_proximo_t;

// Llena `out` con los `max` recordatorios SIN HACER que tocan antes y devuelve
// cuántos puso. En `pendientes`, si no es nulo, deja cuántos hay para hoy.
//
// EL ORDEN: primero los que están por venir, del más cercano al más lejano;
// luego los vencidos, del más reciente al más viejo; y al final los que no
// tienen hora. Los vencidos no van delante a propósito: tres cosas olvidadas
// hace un mes taparían para siempre la cita de esta tarde. Con `ahora_s` a 0
// —reloj dudoso— no se sabe qué ha vencido, y van todos por fecha.
//
// LOS DE MAÑANA EN ADELANTE NO SALEN, aunque sobre sitio, ni cuentan en `pendientes`: están
// en la app, en Próximos. Sin hora de fiar no se sabe qué día es, y salen todos.
int n0_almacen_proximos(int64_t ahora_s, n0_proximo_t *out, int max, int *pendientes);

// Lo que queda por comprar, en el orden de la app: cuántas filas puso, y en `total` cuánto
// hay.
int n0_almacen_compra(n0_trozo_fila_t *out, int max, int *total);
// Lo de n0_servicios_t, para el sistema. Falso si no ha llegado ninguno.
bool n0_almacen_horario(int32_t dia, n0_horario_dia_t *out, int32_t *hasta);
bool n0_almacen_calendario(int32_t primero, int32_t dia, n0_calendario_t *out);
// Suma los recordatorios sin hacer, cada uno en su día. Los que se repiten cada semana o cada
// mes salen todas las veces; los diarios no, que llenarían el mes. Devuelve si hay alguno.
bool n0_almacen_calendario_avisos(int32_t primero, int32_t dia, n0_calendario_t *out);

// --- La alarma de los recordatorios --------------------------------------------
//
// Cuándo suena el primero que toca después de `tras`, en segundos Unix, o 0 si ninguno. Los
// que se repiten cuentan todas las veces, aunque el de ayer siga sin marcar.
int64_t n0_almacen_alarma_tras(int64_t tras);
// Los que han sonado después de `tras` y hasta `hasta`, por su hora: cuántos puso, y en
// `total` cuántos son.
int n0_almacen_alarmas(int64_t tras, int64_t hasta, n0_alarma_t *out, int max, int *total);

// Quién se entera de lo que acaba de entrar, para poder GUARDARLO.
//
// Esto existe porque lo recibido no entra en el registro de salida —cada lado
// es dueño del suyo— y durante meses eso quiso decir que no se guardaba en
// ningún sitio: todo lo que mandaba el servidor vivía en RAM y desaparecía al
// cortar la corriente. Un aparato que se define como «sin conexión primero» y
// que pierde lo ajeno en cada arranque es justo lo contrario.
//
// Va como gancho y no como una llamada dentro del almacén porque DÓNDE se
// guarda es cosa de la plataforma: en el aparato es una partición de flash, en
// el simulador no hay nada que guardar y en el navegador sería otra cosa. Es el
// mismo reparto que n0_almacen_formato_instante().
//
// A quien lo instale le llegan los bytes TAL CUAL vinieron, que son un registro
// de operaciones con sus marcos: se pueden añadir a un fichero y volver a
// aplicarlos con esta misma función al arrancar. Sin instalar nada, no se
// guarda y el almacén se comporta como siempre.
void n0_almacen_al_recibir(void (*f)(const uint8_t *log, size_t n));

// --- Compactar los registros ---------------------------------------------------
//
// Quita de un registro lo que ya no manda, en el mismo sitio, y devuelve lo que ocupa
// ahora. Volver a aplicar los dos registros da el mismo estado. `a` tiene que haberlos
// aplicado los dos ya, y `otro` es el que no se está compactando.
//
// ASENTADO quiere decir que acaba de haber una sincronización entera: el servidor tiene
// todo lo de aquí y aquí está todo lo suyo. Solo entonces:
//   · se puede compactar el de SALIDA. Antes, esas operaciones aún hay que mandarlas, y lo
//     enviado se apunta en bytes: quien llama tiene que rehacer esa marca;
//   · se OLVIDA lo borrado. Primero se quita lo que tuviera, y su lápida solo cuando en
//     ninguno de los dos registros queda nada más de ella: así un corte de corriente entre
//     escribir uno y otro no puede resucitar nada.
//
// El de salida no se puede reescribir a pelo: es el único sitio donde está lo de este
// aparato, y entre borrar la flash y escribirla hay un hueco. Quien llama deja ANTES una
// copia al final del de entrada, que se lee igual al arrancar; la siguiente compactación
// del de entrada la quita, porque ya está en el de salida.
typedef enum { N0_REG_ENTRADA = 0, N0_REG_SALIDA } n0_registro_t;
// Las lápidas de aquí sobre cosas del servidor se guardan más: si se perdiera el registro
// de entrada y se bajara todo otra vez, son lo único que dice que aquello se borró.
#define N0_LAPIDAS_AJENAS 128
size_t n0_almacen_compactar(n0_almacen_t *a, n0_registro_t cual, uint8_t *log, size_t n,
                            const uint8_t *otro, size_t n_otro, bool asentado);

// La tabla de servicios que el lanzador entrega a las apps.
extern const n0_servicios_t N0_SERVICIOS_ALMACEN;

// El almacén activo. En el aparato hay uno; se deja explícito en vez de
// escondido para que se vea que es estado global del sistema, no de la app.
void n0_almacen_activar(n0_almacen_t *a);

// Instala quién sabe escribir un instante —segundos Unix— de forma que una
// persona lo lea. Lo pone la PLATAFORMA, no el almacén: hace falta el huso
// horario y una hora de pared fiable, y el almacén no tiene ninguna de las dos.
//
// Escribe en el buffer que se le da, hasta `cap` bytes contando el cero final.
// Dejarlo vacío significa «no tengo con qué», y entonces la fila se pinta sin
// segunda línea, que es lo correcto: una hora corrida de huso en un
// recordatorio es peor que ninguna hora.
//
// Sin formateador instalado, los campos de instante no se pintan.
void n0_almacen_formato_instante(void (*f)(int64_t s, char *buf, int cap));

// La hora de pared (0 si no es de fiar) y lo que se separa de la universal en un instante.
// Hace falta para saber cuándo vuelve a tocar un recordatorio que se repite.
void n0_almacen_reloj(int64_t (*ahora_s)(void), int32_t (*desfase_s)(int64_t s));

#endif

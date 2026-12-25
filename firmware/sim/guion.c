// Ejecuta el lanzador con las tres apps de v1 y un guion de pulsaciones, y
// escribe una tira de pantallas. Es el primer trozo del aparato funcionando de
// extremo a extremo: núcleo, lanzador, apps y renderizador, todo el código que
// acabará dentro.
// El simulador es código de anfitrión, así que puede pedir POSIX; el núcleo
// se queda en C11 estricto porque se compila tal cual para el aparato.
#define _DEFAULT_SOURCE  // timegm()

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "../nucleo/almacen.h"
#include "../nucleo/aviso.h"
#include "../nucleo/diario.h"
#include "../nucleo/lanzador.h"
#include "../apps/registro.h"
#include "pbm.h"

#include "../nucleo/panel.h"

#define ANCHO N0_PANEL_ANCHO
#define ALTO N0_PANEL_ALTO

extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_estado;
extern const n0_servicios_t ALMACEN_FALSO;
extern const n0_maqueta_t n0_maqueta_densa;
extern int g_gustos_falsos[N0_GUSTO__N];

void almacen_reset(void);
void almacen_poner(uint32_t id, const char *texto, uint8_t marca);

// Lo que el aparato todavía no puede hacer y un ordenador sí: pasar de
// segundos Unix a una hora que se lee. «hoy»/«mañana» en vez de la fecha
// cuando cae cerca, porque en una pantalla que se mira de pasada «18 dic» hace
// pensar y «mañana» no.
static int64_t g_atras;  // para apuntar algo en otro día
static int64_t ahora_s_local(void) { return (int64_t)time(NULL) - g_atras; }
static int32_t desfase_local(int64_t s) {
    time_t t = (time_t)s;
    struct tm l;
    if (!localtime_r(&t, &l)) return 0;
    return (int32_t)(timegm(&l) - t);
}

static void formato_instante_local(int64_t t, char *buf, int cap) {
    time_t s = (time_t)t;
    struct tm cuando;
    if (!localtime_r(&s, &cuando)) { buf[0] = 0; return; }

    time_t ahora_s = time(NULL);
    struct tm hoy;
    if (!localtime_r(&ahora_s, &hoy)) { buf[0] = 0; return; }

    // Días de diferencia por fecha de calendario, no por horas: entre las
    // 23:00 y la 1:00 hay dos horas y un «mañana».
    struct tm a = cuando, b = hoy;
    a.tm_hour = 12; a.tm_min = 0; a.tm_sec = 0; a.tm_isdst = -1;
    b.tm_hour = 12; b.tm_min = 0; b.tm_sec = 0; b.tm_isdst = -1;
    long dias = (long)((mktime(&a) - mktime(&b)) / 86400);

    const char *dia = NULL;
    if (dias == 0) dia = "hoy";
    else if (dias == 1) dia = "mañana";
    else if (dias == -1) dia = "ayer";

    if (dia)
        snprintf(buf, (size_t)cap, "%s %02d:%02d", dia, cuando.tm_hour, cuando.tm_min);
    else
        snprintf(buf, (size_t)cap, "%d/%d %02d:%02d", cuando.tm_mday, cuando.tm_mon + 1,
                 cuando.tm_hour, cuando.tm_min);
}

static uint64_t ahora_us(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)(ts.tv_nsec / 1000);
}

static uint8_t g_bits[((ANCHO + 7) / 8) * ALTO];
static uint8_t g_log[64 * 1024];
static n0_contabilidad_t g_contab;
static n0_arbitro_t g_arbitro;
static uint8_t g_valores[32 * 1024];
static n0_almacen_t g_almacen;

// El aparato de v1 solo tiene entidades compartidas; el esquema de verdad lo
// publicará el manifiesto.
static n0_dueno_t dueno(uint16_t tipo) {
    (void)tipo;
    return N0_DUENO_COMPARTIDO;
}

// La tabla de servicios se COMPONE: los datos los da el almacén de verdad, y
// la batería y el diagnóstico siguen siendo de mentira porque no hay hardware.
// Que esto sea una tabla de punteros y no herencia es lo que lo hace posible.
// El plazo del guion. No hay bucle aquí, así que se apunta y nada más: lo
// cumple un paso del guion, igual que el segundo ELEGIR del wifi hace de
// segundo reparto. Que haya que hacerlo a mano es lo que enseña la costura.
static n0_err_t guion_avisar_en(n0_ctx_t *c, uint32_t ms) {
    (void)c;
    (void)ms;
    return N0_OK;
}

static n0_err_t nada(n0_ctx_t *c) {
    (void)c;
    return N0_OK;
}
static n0_err_t teclas_leer(n0_ctx_t *c, n0_teclas_t *out) {
    (void)c;
    n0_teclas_defecto(out);
    return N0_OK;
}

static n0_servicios_t componer(void) {
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;
    sv.avisar_en = guion_avisar_en;
    sv.bateria = ALMACEN_FALSO.bateria;
    sv.bateria_horas = ALMACEN_FALSO.bateria_horas;
    sv.gusto = ALMACEN_FALSO.gusto;
    sv.pantalla_calibrar = nada;
    sv.teclas_leer = teclas_leer;
    sv.fw_estado = ALMACEN_FALSO.fw_estado;
    sv.fw_poner = ALMACEN_FALSO.fw_poner;
    sv.bateria_historia = ALMACEN_FALSO.bateria_historia;
    sv.diag = ALMACEN_FALSO.diag;
    sv.sync_forzar = ALMACEN_FALSO.sync_forzar;
    // Los libros tampoco salen del almacén: viven en la tarjeta, y aquí la
    // tarjeta es de mentira.
    sv.libros_n = ALMACEN_FALSO.libros_n;
    sv.libros_info = ALMACEN_FALSO.libros_info;
    sv.libros_texto = ALMACEN_FALSO.libros_texto;
    sv.libros_marcar = ALMACEN_FALSO.libros_marcar;
    sv.libros_portada = ALMACEN_FALSO.libros_portada;
    // Y un banco de preguntas de mentira, para poder recorrer la app de Test
    // sin tarjeta ni servidor. Ver sim/almacen_falso.c.
    sv.banco_bytes = ALMACEN_FALSO.banco_bytes;
    sv.banco_por_que = ALMACEN_FALSO.banco_por_que;
    // El wifi de mentira, para que la pantalla que elige la red de casa se
    // pueda recorrer sin radio. Ver sim/almacen_falso.c.
    sv.wifi_estado = ALMACEN_FALSO.wifi_estado;
    sv.wifi_permitir = ALMACEN_FALSO.wifi_permitir;
    sv.wifi_buscar = ALMACEN_FALSO.wifi_buscar;
    sv.wifi_n = ALMACEN_FALSO.wifi_n;
    sv.wifi_info = ALMACEN_FALSO.wifi_info;
    sv.wifi_conectar = ALMACEN_FALSO.wifi_conectar;
    sv.wifi_olvidar = ALMACEN_FALSO.wifi_olvidar;
    sv.wifi_ultimo = ALMACEN_FALSO.wifi_ultimo;
    return sv;
}

// Carga el registro que produjo el servidor, si está. Son los MISMOS bytes que
// la prueba cruzada: lo que se pinta en la pantalla sale de operaciones que
// fusionó el servidor en Go.
static size_t cargar_del_servidor(const char *ruta, uint8_t *dst, size_t cap) {
    FILE *f = fopen(ruta, "rb");
    if (!f) return 0;
    size_t n = fread(dst, 1, cap, f);
    fclose(f);
    return n;
}

// El reloj del guion, que se puede adelantar: así un pomodoro entero cabe en un paso.
static int64_t g_adelanto;
static n0_err_t hora_del_guion(n0_ctx_t *c, n0_tablero_hora_t *out) {
    (void)c;
    memset(out, 0, sizeof(*out));
    out->sinc_min = -1;
    out->ahora_s = (int64_t)time(NULL) + g_adelanto;
    int m = (int)(out->ahora_s % 86400 / 60);
    snprintf(out->hora, sizeof(out->hora), "%02d:%02d", m / 60 % 24, m % 60);
    const int32_t dia = (int32_t)(out->ahora_s / 86400);
    int d, mes;
    n0_dia_civil(dia, &d, &mes);
    const time_t t = (time_t)out->ahora_s;
    snprintf(out->fecha, sizeof(out->fecha), "%s, %d %s %d", N0_DIAS_SEMANA[n0_dia_semana(dia)], d,
             N0_MESES_CORTOS[mes - 1], gmtime(&t)->tm_year + 1900);
    return N0_OK;
}

// Repasos de hace unos días: la primera toca hoy y la segunda se falló.
static const n0_plan_tabla_t *plan_del_guion(n0_ctx_t *c) {
    (void)c;
    static n0_plan_t t[16];
    static n0_plan_tabla_t p = {t, 16, 0};
    if (!p.n) {
        const int64_t s = (int64_t)time(NULL) - 3 * 86400;
        n0_plan_apunta(&p, 1, true, s - 2 * 86400);
        n0_plan_apunta(&p, 2, false, s);
    }
    return &p;
}

// Mes y medio de pomodoros, para que las gráficas tengan algo que enseñar.
// Un horario de estudiante, con el formato de servidor/internal/horario. Los días pares de
// la semana son iguales y el miércoles viene además con su fecha.
typedef struct { int ini, fin; const char *que, *donde; } cosa_t;
static uint16_t dia_a_bytes(uint8_t *b, uint16_t w, uint16_t clave, const cosa_t *c, int n) {
    b[w++] = (uint8_t)(clave >> 8);
    b[w++] = (uint8_t)clave;
    b[w++] = (uint8_t)n;
    for (int i = 0; i < n; i++) {
        const size_t nt = strlen(c[i].que), nl = strlen(c[i].donde);
        const uint8_t k[6] = {(uint8_t)(c[i].ini >> 8), (uint8_t)c[i].ini, (uint8_t)(c[i].fin >> 8),
                              (uint8_t)c[i].fin, (uint8_t)nt, (uint8_t)nl};
        memcpy(b + w, k, 6);
        memcpy(b + w + 6, c[i].que, nt);
        memcpy(b + w + 6 + nt, c[i].donde, nl);
        w = (uint16_t)(w + 6 + nt + nl);
    }
    return w;
}

static void sembrar_horario(int64_t miercoles) {
    static const cosa_t PAR[] = {{540, 630, "Psicología del aprendizaje", "Aula 3"},
                                 {660, 780, "Test TAI", ""},
                                 {1020, 1110, "Inglés", "Escuela de idiomas"}};
    static const cosa_t IMPAR[] = {{600, 720, "Estadística", "Aula 12"},
                                   {960, 1080, "Repaso", "Biblioteca"},
                                   {1140, 1200, "Gimnasio", ""}};
    static const cosa_t HOY[] = {{480, 495, "Desayuno", ""},
                                 {540, 630, "Psicología del aprendizaje", "Aula 3"},
                                 {645, 780, "Test TAI: redes", "Biblioteca de la UNED"},
                                 {840, 870, "Comida", ""},
                                 {960, 1050, "Fundamentos de investigación en psicología", "Casa"},
                                 {1050, 1080, "Llamar al dentista", ""},
                                 {1140, 1230, "Gimnasio", "Con Marta"},
                                 {1290, 1350, "Leer", ""}};
    static uint8_t s[2048] = {1, 0, 0, 7}, d[2048];
    uint16_t w = 4;
    for (uint16_t i = 0; i < 6; i++) w = dia_a_bytes(s, w, i, i % 2 ? IMPAR : PAR, 3);
    w = dia_a_bytes(s, w, 6, NULL, 0);
    n0_entidad_t e = n0_almacen_crear(&g_almacen, 70);
    n0_almacen_fijar(&g_almacen, e, 70, 1, s, w);
    const int64_t hasta = miercoles + 25;
    d[0] = 1;
    d[1] = (uint8_t)(hasta >> 8);
    d[2] = (uint8_t)hasta;
    d[3] = 1;
    w = dia_a_bytes(d, 4, (uint16_t)miercoles, HOY, 8);
    n0_almacen_fijar(&g_almacen, e, 70, 2, d, w);
}

// Un mes con de todo, con el formato de servidor/internal/calendario.
static void sembrar_calendario(int64_t hoy) {
    static const struct { int d, mas; uint16_t ini, fin; const char *que, *donde; } C[] = {
        {-9, 0, 540, 600, "Dentista", ""},
        {-2, 5, 0xFFFF, 0xFFFF, "Vacaciones Marta", ""},
        {0, 0, 600, 690, "Examen de Estadística", "Aula magna"},
        {0, 0, 1020, 0xFFFF, "Recoger el paquete", ""},
        {0, 0, 1230, 1380, "Cena con la familia de Marta en el restaurante", "Casa Paco"},
        {1, 0, 1080, 1140, "Peluquería", ""},
        {4, 1, 1080, 720, "Viaje a Granada", "Estación de Atocha"},
        {7, 0, 0xFFFF, 0xFFFF, "Cumpleaños de Aitana", ""},
        {8, 0, 480, 540, "Uno", ""}, {8, 0, 540, 600, "Dos", ""}, {8, 0, 600, 660, "Tres", ""},
        {8, 0, 660, 720, "Cuatro", ""}, {8, 0, 720, 780, "Cinco", ""}, {8, 0, 780, 840, "Seis", ""},
        {8, 0, 840, 900, "Siete", ""},
    };
    static uint8_t b[2048];
    const int64_t desde = hoy - 45, hasta = hoy + 300;
    const uint8_t cab[5] = {1, (uint8_t)(desde >> 8), (uint8_t)desde, (uint8_t)(hasta >> 8), (uint8_t)hasta};
    memcpy(b, cab, 5);
    uint16_t w = 5;
    for (size_t i = 0; i < sizeof(C) / sizeof(C[0]); i++) {
        const int64_t d = hoy + C[i].d;
        const size_t nt = strlen(C[i].que), nl = strlen(C[i].donde);
        const uint8_t k[9] = {(uint8_t)(d >> 8), (uint8_t)d, (uint8_t)C[i].mas, (uint8_t)(C[i].ini >> 8),
                              (uint8_t)C[i].ini, (uint8_t)(C[i].fin >> 8), (uint8_t)C[i].fin, (uint8_t)nt, (uint8_t)nl};
        memcpy(b + w, k, 9);
        memcpy(b + w + 9, C[i].que, nt);
        memcpy(b + w + 9 + nt, C[i].donde, nl);
        w = (uint16_t)(w + 9 + nt + nl);
    }
    n0_entidad_t e = n0_almacen_crear(&g_almacen, 80);
    n0_almacen_fijar(&g_almacen, e, 80, 1, b, w);
    // Y recordatorios: uno suelto, otro de cada semana y otro diario, que no sale.
    static const struct { int d, h; uint8_t repite; const char *que; } R[] = {
        {0, 9, 0, "Renovar el DNI"}, {-2, 20, 2, "Sacar el reciclaje"}, {0, 22, 1, "Tomar la pastilla"}, {1, 13, 0, "Pagar el recibo de la comunidad"}};
    for (size_t i = 0; i < sizeof(R) / sizeof(R[0]); i++) {
        e = n0_almacen_crear(&g_almacen, 12);
        const uint64_t local = (uint64_t)(hoy + R[i].d) * 86400 + (uint64_t)R[i].h * 3600;
        const uint64_t t = local - (uint64_t)desfase_local((int64_t)local);
        uint8_t t8[8];
        for (int k = 0; k < 8; k++) t8[k] = (uint8_t)(t >> (56 - 8 * k));
        n0_almacen_fijar(&g_almacen, e, 12, 1, R[i].que, (uint16_t)strlen(R[i].que));
        n0_almacen_fijar(&g_almacen, e, 12, 4, t8, 8);
        if (R[i].repite) n0_almacen_fijar(&g_almacen, e, 12, 5, &R[i].repite, 1);
    }
}

static void sembrar_pomodoros(void) {
    n0_pomo_t *p = n0_pomo();
    static const uint8_t HECHOS[7] = {6, 8, 5, 7, 3, 0, 2};
    const int64_t hoy = (int64_t)time(NULL) / 86400 * 86400;
    for (int d = 45; d > 0; d--) {
        for (int k = 0; k < HECHOS[(hoy / 86400 - d) % 7]; k++) {
            int64_t t = hoy - d * 86400 + 9 * 3600 + k * 2000;
            n0_pomo_pulsar(p, t, 0);
            n0_pomo_terminar(p, t + 1500 + 60 * (k % 4), 0);
            n0_pomo_pulsar(p, t + 1700, 0);
            n0_pomo_terminar(p, t + 2000, 0);
        }
    }
    n0_pomo_ciclo_nuevo(p, hoy, 0);
    p->sucio = false;
}

// Cinco meses de todo, y unos libros. El Pomodoro ya ha apuntado lo suyo.
static void sembrar_diario(void) {
    const int32_t hoy = n0_diario_hoy();
    static const uint8_t MINUTOS[9] = {35, 52, 18, 0, 44, 61, 27, 73, 40}, TEST[5] = {20, 0, 35, 10, 0};
    static const struct { int hace; const char *que; } L[] = {
        {131, "El árbol de la ciencia"}, {104, "La isla del tesoro"}, {77, "Niebla"},
        {52, "Los pazos de Ulloa"}, {29, "Veinte mil leguas de viaje submarino"}, {12, "La Regenta"}, {3, "Frankenstein"},
    };
    size_t k = 0;
    for (int32_t d = hoy - 150; d <= hoy; d++) {
        const int m = MINUTOS[d % 9] * (d % 7 == 3 ? 2 : 1), t = TEST[d % 5];
        n0_diario_sumar_en(d, N0_DIARIO_LECTURA_S, m * 60);
        n0_diario_sumar_en(d, N0_DIARIO_PAGINAS, m * 3 / 4);
        n0_diario_sumar_en(d, N0_DIARIO_PREGUNTAS, t);
        n0_diario_sumar_en(d, N0_DIARIO_ACIERTOS, t * (70 + d % 20) / 100);
        n0_diario_sumar_en(d, N0_DIARIO_TARJETAS, t ? 0 : 12);
        n0_diario_sumar_en(d, N0_DIARIO_RECORDATORIOS, d % 4);
        n0_diario_sumar_en(d, N0_DIARIO_NOTICIAS, d % 3 * 2);
        n0_diario_sumar_en(d, N0_DIARIO_COMPRA, d % 7 == 4 ? 14 : 0);
        if (k < sizeof(L) / sizeof(L[0]) && hoy - L[k].hace == d) {
            g_atras = (int64_t)L[k].hace * 86400;
            n0_diario_terminado(L[k++].que);
            g_atras = 0;
        }
    }
    n0_diario_publicar();
}

typedef struct {
    const char *app;      // abrir esta app, o NULL para seguir
    n0_accion_t accion;
    uint8_t repeat;
    int cerrar;
    int plazo;            // cumplir el plazo pendiente en vez de pulsar nada;
                          // con más de 1, además pasan esos segundos
    const char *nombre;   // nombre del fotograma
} paso_t;

// Con `tema` se recorre entero en otro de los de n0_temas.
int guion_ejecutar(const char *dir, int tema) {
    g_gustos_falsos[N0_GUSTO_TEMA] = tema;
    n0_lanzador_t l;
    n0_lienzo_t lz;
    char ruta[512];

    // Almacén de verdad: registro de operaciones y fusión, el mismo código que
    // pasa la prueba cruzada contra el servidor.
    n0_almacen_init(&g_almacen, g_log, sizeof(g_log), 0xD0, dueno, g_valores, sizeof(g_valores));
    n0_almacen_activar(&g_almacen);

    static uint8_t del_servidor[64 * 1024];
    size_t ns = cargar_del_servidor("pruebas/datos/registro.bin", del_servidor, sizeof(del_servidor));
    if (ns > 0) {
        n0_almacen_recibir(&g_almacen, del_servidor, ns);
        printf("recibidas %zu bytes de operaciones del servidor\n", ns);
    } else {
        // Sin el registro del servidor, el aparato crea las suyas: es el caso
        // de un aparato que todavía no ha sincronizado nunca.
        const char *suyas[] = {"Leche entera", "Pan de centeno", "Pilas AAA", "Café molido"};
        for (size_t i = 0; i < sizeof(suyas) / sizeof(suyas[0]); i++) {
            n0_entidad_t e = n0_almacen_crear(&g_almacen, 10);
            n0_almacen_fijar(&g_almacen, e, 10, 1, suyas[i], (uint16_t)strlen(suyas[i]));
        }
        printf("sin registro del servidor: el aparato ha creado %d ítems propios\n", 4);
    }

    // Recordatorios (tipo 12) con su hora (campo 4). Van SIEMPRE, vengan o no
    // operaciones del servidor: el guion tiene que poder enseñar Tareas igual
    // que enseña Compra, y uno se deja a propósito sin hora, que es un
    // recordatorio perfectamente válido y la fila que hay que saber mirar.
    {
        // El `cuando` son ocho bytes big-endian de segundos Unix, igual que lo
        // escriben la consola y el agente. Se fijan a una fecha concreta para
        // que las capturas salgan iguales hoy y dentro de un año.
        static const struct { const char *texto; int64_t cuando; } RECS[] = {
            {"Llamar al médico", 1766041200},           // 2025-12-18 09:00 CET
            {"Sacar la basura", 1766086200},            // el mismo día, 21:30
            {"Entregar la práctica de Fisiología", 1766184000},
            {"Comprar el regalo", 0},                   // sin hora, y es válido
            {"Tomar la pastilla", 1766044800},          // este se repite cada día
        };
        for (size_t i = 0; i < sizeof(RECS) / sizeof(RECS[0]); i++) {
            n0_entidad_t e = n0_almacen_crear(&g_almacen, 12);
            n0_almacen_fijar(&g_almacen, e, 12, 1, RECS[i].texto, (uint16_t)strlen(RECS[i].texto));
            if (RECS[i].cuando) {
                uint8_t b[8];
                int64_t t = RECS[i].cuando;
                for (int k = 7; k >= 0; k--) { b[k] = (uint8_t)(t & 0xFF); t >>= 8; }
                n0_almacen_fijar(&g_almacen, e, 12, 4, b, 8);
                if (i == 4) n0_almacen_fijar(&g_almacen, e, 12, 5, "\x01", 1);
            }
        }
    }
    // Bancos de preguntas (tipo 20) en las dos puertas: campo 2 el nombre,
    // campo 3 la categoría y campo 1 el hash de su contenido. Van siempre, por
    // lo mismo que los recordatorios: el guion tiene que poder recorrer la app
    // de Test, y para eso hacen falta bancos en las DOS categorías, porque lo
    // que se comprueba es justamente que cada puerta enseña los suyos.
    //
    // Los hashes son de mentira y da igual que lo sean: en el simulador
    // banco_bytes devuelve el mismo banco de muestra para cualquier hash. Lo
    // que de verdad tiene un hash detrás se prueba contra el servidor.
    {
        static const struct { const char *nombre, *categoria, *hash; } BANCOS[] = {
            {"Constitucion, titulo I", "tai",
             "1111111111111111111111111111111111111111111111111111111111111111"},
            {"Redes, direccionamiento IP", "tai",
             "2222222222222222222222222222222222222222222222222222222222222222"},
            {"Psicologia del aprendizaje", "psicologia",
             "3333333333333333333333333333333333333333333333333333333333333333"},
            {"Vocabulario de inglés, unidad 4", "tarjetas",
             "6666666666666666666666666666666666666666666666666666666666666666"},
            {"Fechas de la Constitución", "tarjetas",
             "7777777777777777777777777777777777777777777777777777777777777777"},
        };
        for (size_t i = 0; i < sizeof(BANCOS) / sizeof(BANCOS[0]); i++) {
            n0_entidad_t e = n0_almacen_crear(&g_almacen, 20);
            n0_almacen_fijar(&g_almacen, e, 20, 2, BANCOS[i].nombre,
                             (uint16_t)strlen(BANCOS[i].nombre));
            n0_almacen_fijar(&g_almacen, e, 20, 3, BANCOS[i].categoria,
                             (uint16_t)strlen(BANCOS[i].categoria));
            n0_almacen_fijar(&g_almacen, e, 20, 1, BANCOS[i].hash,
                             (uint16_t)strlen(BANCOS[i].hash));
        }
    }
    // Notas (tipo 13): el texto y cuándo se tocó.
    {
        static const struct { const char *t; int hace_min; } N[] = {
            {"Ideas para el cumpleaños de Marta\n\nReservar mesa en el sitio nuevo de la plaza. Mirar si hay algo en el "
             "teatro ese fin de semana.\nLe hacía falta una mochila para el portátil, de las que se abren por "
             "arriba.\n\nLlamar a su hermana antes del viernes, que no se nos adelante con el regalo.", 25},
            {"Matrícula del coche\n0000 XYZ", 26 * 60},
            {"Preguntas para la tutoría de Estadística, que es el jueves\n1. El error tipo II", 5 * 1440},
            {"Libros pendientes\nEl infinito en un junco", 0}};
        for (size_t i = 0; i < sizeof(N) / sizeof(N[0]); i++) {
            n0_entidad_t e = n0_almacen_crear(&g_almacen, 13);
            n0_almacen_fijar(&g_almacen, e, 13, 1, N[i].t, (uint16_t)strlen(N[i].t));
            const uint64_t t = (uint64_t)time(NULL) - (uint64_t)N[i].hace_min * 60;
            uint8_t b[8];
            for (int k = 0; k < 8; k++) b[k] = (uint8_t)(t >> (56 - 8 * k));
            if (N[i].hace_min) n0_almacen_fijar(&g_almacen, e, 13, 2, b, 8);
        }
    }
    // La edición de noticias (tipo 50, campo 1 su hash), con una ya leída.
    {
        static const char H[] = "5555555555555555555555555555555555555555555555555555555555555555";
        static const uint8_t LEIDAS[] = {0, 0, 0, 4};
        n0_entidad_t e = n0_almacen_crear(&g_almacen, 50);
        n0_almacen_fijar(&g_almacen, e, 50, 1, H, 64);
        n0_almacen_fijar(&g_almacen, e, 50, 2, LEIDAS, 4);
    }
    // El tiempo (tipo 40): ocho días desde hoy, cada uno con un cielo distinto para
    // verlos todos. El formato es el de servidor/internal/tiempo/prevision.go.
    {
        static const struct { uint8_t c; int8_t max, min; uint8_t prob, mm, viento; } D[] = {
            {4, 13, 6, 60, 12, 18}, {1, 15, 4, 5, 0, 9},  {8, 11, 7, 95, 184, 42}, {7, 2, -3, 80, 61, 25},
            {3, 9, -1, 10, 0, 4},   {0, 16, 2, 0, 0, 12}, {6, 12, 5, 45, 23, 30}, {2, 14, 6, 20, 0, 15}};
        int64_t hoy = (int64_t)time(NULL) / 86400, medido = (int64_t)time(NULL) - 600;
        uint8_t b[400] = {1, 0, (uint8_t)(hoy >> 8), (uint8_t)hoy, 8, 64, 7, 'G', 'r', 'a', 'n', 'a', 'd', 'a'};
        uint16_t w = 14;
        for (int i = 0; i < 8; i++) {
            const uint8_t d[12] = {D[i].c, (uint8_t)D[i].max, (uint8_t)D[i].min, D[i].prob, 0, D[i].mm,
                                   D[i].viento, 72, 505 >> 8, 505 & 255, 1081 >> 8, 1081 & 255};
            memcpy(b + w, d, 12);
            w = (uint16_t)(w + 12);
        }
        for (int i = 0; i < 64; i++) {
            int h = i % 8, m = D[i / 8].min, r = D[i / 8].max - m;
            static const int CURVA[8] = {2, 1, 0, 5, 9, 10, 6, 4};
            b[w++] = h == 7 ? 0 : h % 3 == 2 ? 1 : D[i / 8].c;
            b[w++] = (uint8_t)(m + r * CURVA[h] / 10);
            b[w++] = (uint8_t)(D[i / 8].prob * (h % 4) / 3);
        }
        n0_entidad_t e = n0_almacen_crear(&g_almacen, 40);
        uint8_t t8[8];
        for (int i = 0; i < 8; i++) t8[i] = (uint8_t)((uint64_t)medido >> (56 - 8 * i));
        n0_almacen_fijar(&g_almacen, e, 40, 2, "\0\x09", 2);
        n0_almacen_fijar(&g_almacen, e, 40, 3, "\0\x51", 2);
        n0_almacen_fijar(&g_almacen, e, 40, 4, t8, 8);
        n0_almacen_fijar(&g_almacen, e, 40, 6, "\x01", 1);
        n0_almacen_fijar(&g_almacen, e, 40, 5, b, w);
        n0_almacen_fijar(&g_almacen, e, 40, 1, "\x01", 1);
    }
    // El horario se mira en miércoles: a las 11:20, a las 14:40 y ya de noche.
    int64_t miercoles = (int64_t)time(NULL) / 86400 + 1;
    while (n0_dia_semana((int32_t)miercoles) != 3) miercoles++;
    sembrar_horario(miercoles);
    sembrar_calendario(miercoles);
    // El simulador corre en un ordenador con reloj y con husos, así que SÍ
    // puede escribir la hora. El aparato todavía no, y por eso esto se instala
    // desde la plataforma y no vive dentro del almacén.
    n0_almacen_formato_instante(formato_instante_local);
    n0_almacen_reloj(ahora_s_local, desfase_local);
    n0_fusion_ordenar(&g_almacen.fus);

    static n0_servicios_t sv;
    sv = componer();
    sv.tablero_hora = hora_del_guion;
    sv.tests_plan = plan_del_guion;
    sembrar_pomodoros();
    sembrar_diario();
    n0_lanzador_init(&l, &sv, ahora_us);

    // El árbitro es el único autorizado a dormir, y el lanzador le quita a
    // cada app sus cerrojos al abandonarla.
    memset(&g_contab, 0, sizeof(g_contab));
    n0_arbitro_init(&g_arbitro, &g_contab, ahora_us);
    n0_lanzador_arbitro(&l, &g_arbitro);
    n0_arbitro_despertar(&g_arbitro, N0_DESPERTAR_BOTON);
    int cargadas = n0_registrar_apps(&l);
    if (cargadas != n0_apps_n()) {
        fprintf(stderr, "solo se cargaron %d de %d apps\n", cargadas, n0_apps_n());
        return 1;
    }

    const int hasta_las_11_20 =
        (int)(miercoles * 86400 + 680 * 60 - (int64_t)time(NULL)) - (17 + 11 + 6 + 1) * 60;
    const paso_t GUION[] = {
        {"listas", 0, 0, 0, 0, "01-listas-abre"},
        // DERECHA y no SIGUIENTE: en una lista, siguiente es la PÁGINA
        // siguiente y derecha es la fila de abajo. Con SIGUIENTE el cursor
        // saltaba al final y los dos ELEGIR caían en la misma fila, o sea
        // marcar y deshacer.
        {NULL, N0_ACT_DERECHA, 2, 0, 0, "02-listas-baja-dos"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "03-listas-marca"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "04-listas-baja"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "05-listas-marca-otra"},
        // El margen de arrepentimiento: lo que se acaba de marcar sigue en la
        // lista y la barra ofrece deshacerlo. Cumplido el plazo, se va.
        {NULL, 0, 0, 0, 1, "06-listas-margen-cumplido"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "07-listas-completados"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "08-listas-vuelve"},
        {NULL, 0, 0, 1, 0, "09-inicio"},
        {"tareas", 0, 0, 0, 0, "10-tareas-abre"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "10b-tareas-proximos"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "10c-tareas-hechos"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, "11-tareas-baja"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "12-tareas-marca"},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "12b-tareas-mas"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 2, 0, 0, "12c-tareas-ficha"},
        {NULL, N0_ACT_IZQUIERDA, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "12d-tareas-dia"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "12e-tareas-hora"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, NULL},
        {NULL, 0, 0, 1, 0, "13-inicio"},
        // Test entra por su puerta: primero se elige asignatura y después el
        // banco. La bajada de en medio es la que enseña que las dos puertas
        // llevan a sitios distintos, que es la razón de que haya dos.
        {"tests", 0, 0, 0, 0, "14-tests-puertas"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "15-tests-puerta-psicologia"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "16-tests-bancos-psicologia"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "17-tests-vuelve-a-puertas"},
        {NULL, N0_ACT_IZQUIERDA, 1, 0, 0, "18-tests-puerta-tai"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "19-tests-bancos-tai"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "20-tests-antes-de-empezar"},
        {NULL, N0_ACT_ANTERIOR, 3, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "20a-tests-solo-fallos"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 3, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "20b-tests-pregunta-1"},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, "21-tests-elige-b"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "22-tests-acierto"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "22b-tests-pregunta-2"},
        {NULL, N0_ACT_SIGUIENTE, 2, 0, 0, "23-tests-elige-c"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "23b-tests-acierto"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "24-tests-pregunta-3"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "24b-tests-fallada"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "25-tests-resultado"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "25b-tests-fallo"},
        {NULL, 0, 0, 1, 0, "26-inicio"},
        {"estado", 0, 0, 0, 0, "27-estado"},
        {NULL, N0_ACT_DERECHA, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "28-bateria"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "28b-bateria-vuelve"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "28c-pantalla"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "28d-temas"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "28e-widgets"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        // Las apps: Libros se quita y el Calendario se lleva arriba.
        {NULL, N0_ACT_DERECHA, 1, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "28f-apps"},
        {NULL, N0_ACT_SIGUIENTE, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "28g-apps-quita"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 1, 0, 0, "28h-apps-mover"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "28i-pantalla"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        // El wifi, que es la primera.
        //
        // El segundo ELEGIR de aquí NO elige nada: recoge la búsqueda. En el
        // aparato la hace el bucle fuera del plazo del manejador y vuelve a
        // entregar el mismo evento; aquí no hay bucle, así que el evento
        // siguiente hace de ese segundo reparto. Que el guion tenga que
        // hacerlo a mano es justo lo que enseña dónde está la costura.
        {NULL, N0_ACT_IZQUIERDA, 3, 0, 0, "29-estado-fila-wifi"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "30-wifi-buscando"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "31-wifi-redes"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "32-wifi-otra-red"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "33-wifi-clave"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "34-wifi-vuelve"},
        {NULL, N0_ACT_IZQUIERDA, 1, 0, 0, "34b-wifi-apuntada"},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "34c-wifi-olvidar"},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "34d-wifi-olvidada"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "34e-wifi-vuelve-a-ajustes"},
        // La versión: la última, dando la vuelta por arriba. Primero sus notas.
        {NULL, N0_ACT_IZQUIERDA, 1, 0, 0, "34f-estado-fila-version"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "34g-version"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "34j-notas-del-parche"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "34k-notas-instalada"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_IZQUIERDA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "34h-version-seguro"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "34i-version-preparando"},
        {NULL, 0, 0, 1, 0, "35-inicio"},
        {"libros", 0, 0, 0, 0, "36-libros-estanteria"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "37-libros-baja"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "38-libros-leyendo"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "39-libros-pagina-2"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "39b-libros-menu"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "39c-libros-letra"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "39d-libros-listo"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "40-libros-cierra"},
        {NULL, 0, 0, 1, 0, "41-inicio"},
        {"noticias", 0, 0, 0, 0, "42-noticias-titulares"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "43-noticias-leyendo"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "44-noticias-ultima"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "45-noticias-acabada"},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, "46-noticias-pagina-2"},
        {NULL, 0, 0, 1, 0, "47-inicio"},
        {"clima", 0, 0, 0, 0, "48-clima-hoy"},
        {NULL, N0_ACT_DERECHA, 2, 0, 0, "49-clima-tormenta"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "50-clima-nieve"},
        {NULL, 0, 0, 1, 0, "51-inicio"},
        {"pomodoro", 0, 0, 0, 0, "52-pomodoro-listo"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "53-pomodoro-corre"},
        {NULL, 0, 0, 0, 17 * 60, "54-pomodoro-a-8-min"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "55-pomodoro-pausa"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "56-pomodoro-sigue"},
        {NULL, 0, 0, 0, 11 * 60, "57-pomodoro-tiempo"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "58-pomodoro-descanso"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "59-pomodoro-descansando"},
        {NULL, 0, 0, 0, 6 * 60, "60-pomodoro-descanso-acabado"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "61-pomodoro-bloque-2"},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, "62-pomodoro-hoy"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "63-pomodoro-semana"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "64-pomodoro-mes"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "65-pomodoro-todo"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "66-pomodoro-vuelve"},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "67-pomodoro-ajustes"},
        {NULL, N0_ACT_SIGUIENTE, 5, 0, 0, "68-pomodoro-media-hora"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "69-pomodoro-vuelve"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "70-pomodoro-corre"},
        {NULL, 0, 0, 0, 60, "71-pomodoro-un-minuto"},
        {NULL, 0, 0, 1, 0, "72-inicio-contando"},
        {NULL, 0, 0, 0, hasta_las_11_20, "73-inicio-otro-dia"},
        {"horario", 0, 0, 0, 0, "74-horario-ahora"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "75-horario-semana"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "76-horario-semana-jueves"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "77-horario-manana"},
        {NULL, N0_ACT_DERECHA, 3, 0, 0, "78-horario-domingo"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "79-horario-semana-domingo"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "80-horario-vuelve"},
        {NULL, 0, 0, 0, 200 * 60, "81-horario-libre"},
        {NULL, 0, 0, 0, 480 * 60, "82-horario-acabado"},
        {"calendario", 0, 0, 0, 0, "83-calendario-hoy"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "84-calendario-manana"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "85-calendario-viaje"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "86-calendario-viaje-vuelta"},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, "87-calendario-libre"},
        {NULL, N0_ACT_IZQUIERDA, 4, 0, 0, "88-calendario-lleno"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "89-calendario-vuelve"},
        {NULL, N0_ACT_SIGUIENTE, 5, 0, 0, "90-calendario-otro-mes"},
        {NULL, 0, 0, 1, 0, NULL},
        {"estado", 0, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 5, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "91-estadisticas"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "91b-lectura-semana"},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "91c-lectura-mes"},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "91d-lectura-todo"},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "91e-lectura-hoy"},
        {NULL, N0_ACT_DERECHA, 1, 0, 0, "91f-test-hoy"},
        {NULL, N0_ACT_ANTERIOR, 1, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "91g-tarjetas-mes"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_IZQUIERDA, 2, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "91h-libros-leidos"},
        // La App Store: dos páginas, y Tarjetas se obtiene y se abre desde su ficha.
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, "91i-vuelve-a-ajustes"},
        {NULL, N0_ACT_IZQUIERDA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "92-tienda"},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, "92b-tienda-2"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "92c-ficha-compra"},
        {NULL, N0_ACT_IZQUIERDA, 3, 0, 0, "92d-ficha-tarjetas"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "92e-ficha-obtenida"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "93-tarjetas"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "93b-anverso"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "93c-reverso"},
        {NULL, N0_ACT_IZQUIERDA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "93d-anverso-largo"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "93e-reverso-largo"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "93f-queda"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "93g-fin"},
        {NULL, 0, 0, 1, 0, NULL},
        {NULL, 0, 0, 1, 0, NULL},
        {NULL, 0, 0, 1, 0, NULL},
        {"tienda", 0, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 1, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 4, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "94-ficha-notas"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "94b-notas"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "94c-nota"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "94d-nota-anadir"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "94e-nota-borrar"},
        // Los teclados: se elige el rápido y se sigue la nota con él.
        {NULL, 0, 0, 1, 0, NULL},
        {NULL, 0, 0, 1, 0, NULL},
        {"estado", 0, 0, 0, 0, NULL},
        {NULL, N0_ACT_IZQUIERDA, 2, 0, 0, "95-ajustes-teclados"},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "95b-teclados"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "95c-teclados-rapido"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 3, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "95d-sincronizar"},
        {NULL, N0_ACT_IZQUIERDA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 3, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 5, 0, 0, "95e-sincronizar-hora"},
        {NULL, 0, 0, 1, 0, NULL},
        {"notas", 0, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, "96-rapido-vacio"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, "96b-rapido-a-medias"},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "96c-rapido-puesta"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, "96d-rapido-opciones"},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, "96e-rapido-la-segunda"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_DERECHA, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ANTERIOR, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL}, {NULL, N0_ACT_ATRAS, 0, 0, 0, "96f-rapido-frase-larga"},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, "96g-rapido-signos"},
        {NULL, N0_ACT_ATRAS, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, NULL}, {NULL, N0_ACT_ELEGIR, 0, 0, 0, "96h-rapido-no-la-conoce"},
        {NULL, N0_ACT_ELEGIR_LARGO, 0, 0, 0, NULL},
        {NULL, N0_ACT_SIGUIENTE, 0, 0, 0, "96i-rapido-letras"},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, NULL},
        {NULL, N0_ACT_ATRAS_LARGO, 0, 0, 0, "96j-nota-seguida"},
    };
    const int N = (int)(sizeof(GUION) / sizeof(GUION[0]));

    int escritas = 0;
    for (int i = 0; i < N; i++) {
        const paso_t *p = &GUION[i];
        if (p->plazo > 1) g_adelanto += p->plazo;
        if (p->app) {
            n0_err_t e = n0_abrir(&l, p->app, true);
            if (e != N0_OK) fprintf(stderr, "  abrir %s dio %s\n", p->app, n0_err_codigo(e));
        } else if (p->cerrar) {
            n0_cerrar(&l);
        } else if (p->plazo) {
            n0_evento_t ev = {N0_EV_PLAZO, 0, 0, 0};
            n0_evento(&l, &ev);
        } else {
            n0_evento_t ev = {N0_EV_ACCION, (uint8_t)p->accion, p->repeat, 0};
            n0_err_t e = n0_evento(&l, &ev);
            if (e != N0_OK) fprintf(stderr, "  evento dio %s\n", n0_err_codigo(e));
        }

        // El shell le dice a la app cuántas filas caben: la maqueta no es cosa de la app.
        // Cuáles tienen lista lo sabe el registro.
        n0_apps_fijar_fpp(&l, n0_filas_por_pagina(&n0_maqueta_densa, ALTO));
        n0_apps_fijar_caja(&l, &n0_maqueta_densa, ANCHO, ALTO);

        // Con la pila vacía SÍ hay algo que pintar: la pantalla de inicio, que
        // es del lanzador. Esta línea decía «continue» desde cuando el inicio
        // no existía todavía, así que el guion fotografiaba las ocho apps por
        // dentro y nunca la pantalla desde la que se entra a ellas —la única
        // que se ve siempre—. Un guion de regresión que no mira la pantalla
        // principal es el que deja pasar justo lo que todo el mundo ve.

        if (!p->nombre) continue;
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        n0_pintar(&l, &lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]));
        snprintf(ruta, sizeof(ruta), "%s/%s.pbm", dir, p->nombre);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }

    // El inicio y la pantalla de apagado con otros trozos.
    static n0_trozo_fila_t filas[N0_HOJA_FILAS_TOTAL];
    static const int INICIOS[] = {0, 1, 2, 3, 4, 5, 0x32, 0x54, 0x21},
                     APAGADOS[] = {1, 2, 3, 4, 5, 0x31, 0x54, 0x321, 0x542};
    while (n0_activa(&l) >= 0) n0_cerrar(&l);
    g_gustos_falsos[N0_GUSTO_ORDEN] = g_gustos_falsos[N0_GUSTO_ORDEN2] = 0;
    g_gustos_falsos[N0_GUSTO_APPS] = 3 << 11;  // las trece
    for (size_t k = 0; k < sizeof(INICIOS) / sizeof(INICIOS[0]); k++) {
        g_gustos_falsos[N0_GUSTO_INICIO] = INICIOS[k];
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        n0_pintar(&l, &lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]));
        snprintf(ruta, sizeof(ruta), "%s/95-trece-%x.pbm", dir, (unsigned)INICIOS[k]);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }
    g_gustos_falsos[N0_GUSTO_ORDEN] = g_gustos_falsos[N0_GUSTO_ORDEN2] = g_gustos_falsos[N0_GUSTO_APPS] = 0;
    g_adelanto = miercoles * 86400 + 680 * 60 - (int64_t)time(NULL);
    for (size_t k = 0; k < sizeof(INICIOS) / sizeof(INICIOS[0]); k++) {
        g_gustos_falsos[N0_GUSTO_INICIO] = INICIOS[k];
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        n0_pintar(&l, &lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]));
        snprintf(ruta, sizeof(ruta), "%s/90-inicio-%x.pbm", dir, (unsigned)INICIOS[k]);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }
    const int64_t adelanto = g_adelanto;
    for (size_t k = 0; k < sizeof(APAGADOS) / sizeof(APAGADOS[0]); k++) {
        g_gustos_falsos[N0_GUSTO_APAGADO] = APAGADOS[k];
        g_adelanto = APAGADOS[k] == 5 ? 0 : adelanto;  // el parte es de hoy: con sus siete días
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        if (!n0_pintar_apagado(&l, &lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]), "0.9.9", filas)) {
            fprintf(stderr, "la pantalla de apagado %x no se pinta\n", (unsigned)APAGADOS[k]);
            return 1;
        }
        snprintf(ruta, sizeof(ruta), "%s/91-apagado-%x.pbm", dir, (unsigned)APAGADOS[k]);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }
    g_gustos_falsos[N0_GUSTO_INICIO] = N0_TROZOS_DE_FABRICA;
    g_gustos_falsos[N0_GUSTO_APAGADO] = 0;
    g_adelanto = adelanto;

    for (int k = 0; k < N0_POMO_CUADROS; k++) {
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        n0_pomo_destello(&lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]), k, "Fin del enfoque");
        snprintf(ruta, sizeof(ruta), "%s/80-destello-%d.pbm", dir, k);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }

    // La alarma de un recordatorio: uno, tres a la vez, demasiados, y uno al rato y apagado.
    static const char *const SUENAN[] = {"Llamar al dentista para cambiar la cita del jueves", "Tomar la pastilla", "Sacar el reciclaje",
                                         "Pagar el recibo de la comunidad", "Regar las plantas del balcón", "Recoger el paquete",
                                         "Comprar pilas", "Escribir a Marta"};
    static const int CUANTOS[] = {1, 3, 12, 1, 1};
    static const char *const AHORA[] = {"09:30", "09:30", "09:30", "09:47", NULL};
    static const char *const COMO[] = {"", "", "", "-luego", "-apagado"};
    for (int k = 0; k < 5; k++) {
        static n0_alarma_t q[N0_ALARMAS];
        const int n = CUANTOS[k] < N0_ALARMAS ? CUANTOS[k] : N0_ALARMAS;
        for (int i = 0; i < n; i++) {
            snprintf(q[i].texto, sizeof(q[i].texto), "%s", SUENAN[i]);
            snprintf(q[i].hora, sizeof(q[i].hora), "%s", k == 2 && i == 0 ? "09:15" : "09:30");
        }
        n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
        if (k == 0)
            for (int c = 0; c < n0_alarma_cuadros(n0_tema(g_gustos_falsos[N0_GUSTO_TEMA])); c++) {
                n0_alarma_cuadro(&lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]), c, q, n, CUANTOS[k], AHORA[k]);
                snprintf(ruta, sizeof(ruta), "%s/82-salta-%d.pbm", dir, c);
                if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
            }
        n0_alarma_cartel(&lz, n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]), q, n, CUANTOS[k], AHORA[k]);
        snprintf(ruta, sizeof(ruta), "%s/81-alarma-%d%s.pbm", dir, CUANTOS[k], COMO[k]);
        if (n0_pbm_escribir(&lz, ruta) == 0) escritas++;
    }

    printf("%d fotogramas escritos en %s\n", escritas, dir);
    printf("registro de salida del aparato: %zu bytes, %d entidades fusionadas\n",
           g_almacen.n, g_almacen.fus.n);
    printf("peor tiempo por gancho (us): ");
    for (int i = 0; i < l.n_apps; i++) {
        uint32_t peor = 0;
        for (int g = 0; g < 6; g++)
            if (l.apps[i].us_peor[g] > peor) peor = l.apps[i].us_peor[g];
        printf("%s=%u ", l.apps[i].app->id, peor);
    }
    printf("\n");

    // Y el invariante que manda: desenrollar no pregunta, y el árbitro queda
    // en condiciones de dormir.
    n0_desenrollar(&l);
    if (l.n_pila != 0 || n0_cerrojos_vivos(&g_arbitro) != 0) {
        fprintf(stderr, "desenrollar no dejó el sistema listo para dormir\n");
        return 1;
    }
    n0_decision_t d = n0_arbitro_evaluar(&g_arbitro);
    printf("al terminar, el árbitro decide: %s\n", n0_decision_str(d));
    if (d == N0_SEGUIR) {
        fprintf(stderr, "el árbitro no puede dormir al terminar\n");
        return 1;
    }
    n0_arbitro_dormir(&g_arbitro, d);
    printf("contabilidad: %u despertares por botón, %u ms despierto, %u sueños forzados\n",
           g_contab.despertares[N0_DESPERTAR_BOTON], g_contab.ms_despierto_total,
           g_contab.suenos_forzados);
    return 0;
}

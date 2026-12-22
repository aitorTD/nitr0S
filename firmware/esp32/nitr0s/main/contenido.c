// contenido — bajar y cachear los bytes de un banco. Ver contenido.h.
#include "contenido.h"

#include <stdio.h>
#include <dirent.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_heap_caps.h"
#include "esp_log.h"

#include "../../../nucleo/almacen.h"
#include "../../../nucleo/app.h"
#include "../../../nucleo/sha256.h"
#include "red.h"
#include "tarjeta.h"

static const char *ETQ = "contenido";

#define CACHE_DIR TARJETA_RAIZ "/nitr0s/cache"

// Todo lo que se baja por hash: los bancos de TAI, los de Psicología y la edición de
// noticias. Se recorren todos, y no solo el de la pantalla en la que se está, para que
// una sincronización lo deje todo al día.
static const uint32_t DS_CONTENIDO[] = {1003u, 1004u, 1005u};
#define N_DS (sizeof(DS_CONTENIDO) / sizeof(DS_CONTENIDO[0]))

static bool g_hay_cache;
static char *g_buf;          // PSRAM, CONTENIDO_MAX; compartido, ver abajo
static size_t g_buf_n;
static char g_cargado[65];   // qué hash tiene dentro g_buf, "" si ninguno
static char g_por_que[96] = "";

static void porque(const char *s) {
    snprintf(g_por_que, sizeof(g_por_que), "%s", s);
}

const char *contenido_por_que(void) { return g_por_que; }

// UN HASH ES SESENTA Y CUATRO DÍGITOS HEXADECIMALES EN MINÚSCULA, y se
// comprueba antes de meterlo en una ruta. No es formalismo: el hash llega
// DENTRO DE UNA OPERACIÓN SINCRONIZADA, o sea de fuera del aparato, y una
// cadena de fuera concatenada a una ruta es como se escribe donde no se debe.
// Un «../../» en ese campo no tiene que llegar a fopen para que esto se note,
// y el sitio de pararlo es el único por el que pasan todos.
static bool hash_valido(const char *h) {
    if (!h) return false;
    size_t i = 0;
    for (; h[i]; i++) {
        if (i >= 64) return false;
        char c = h[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return i == 64;
}

static void ruta_de(const char *h, char *out, size_t cap) {
    // Un hash y nada más largo: quien llama ya lo ha comprobado, y aquí consta.
    snprintf(out, cap, "%s/%.64s", CACHE_DIR, h);
}

// El resumen de lo que hay en el buffer, en hexadecimal, para compararlo con el
// nombre. Se hace SIEMPRE, también al leer de la cache: una tarjeta es un
// trozo de plástico en un bolsillo y un sector que se estropea no avisa.
// Comprobarlo cuesta unos milisegundos y pintar la pantalla cuesta 600.
static bool resumen_cuadra(const char *datos, size_t n, const char *h) {
    uint8_t res[N0_SHA256_LEN];
    char hex[65];
    n0_sha256((const uint8_t *)datos, n, res);
    for (int i = 0; i < N0_SHA256_LEN; i++) snprintf(hex + i * 2, 3, "%02x", res[i]);
    return strcmp(hex, h) == 0;
}

static bool reservar(void) {
    if (g_buf) return true;
    // PSRAM a propósito: 96 KB de la RAM interna son la mitad de lo que le
    // queda al aparato con la radio encendida, y el lienzo de la pantalla ya
    // vive ahí al lado.
    g_buf = heap_caps_malloc(CONTENIDO_MAX, MALLOC_CAP_SPIRAM);
    if (!g_buf) g_buf = heap_caps_malloc(CONTENIDO_MAX, MALLOC_CAP_8BIT);
    if (!g_buf) {
        ESP_LOGE(ETQ, "no caben %u bytes para un banco", (unsigned)CONTENIDO_MAX);
        porque("no hay memoria para el banco");
        return false;
    }
    return true;
}

bool contenido_init(void) {
    g_hay_cache = false;
    if (!tarjeta_montada()) {
        ESP_LOGW(ETQ, "sin tarjeta: los bancos no se pueden guardar");
        porque("no hay tarjeta");
        return false;
    }
    // Los dos niveles, uno a uno: mkdir no crea padres y FAT no se queja de
    // que ya exista más que con EEXIST, que es exactamente lo que se quiere.
    mkdir(TARJETA_RAIZ "/nitr0s", 0777);
    if (mkdir(CACHE_DIR, 0777) != 0) {
        struct stat st;
        if (stat(CACHE_DIR, &st) != 0) {
            ESP_LOGE(ETQ, "no se pudo crear %s", CACHE_DIR);
            porque("no se pudo escribir en la tarjeta");
            return false;
        }
    }
    g_hay_cache = true;
    ESP_LOGI(ETQ, "cache de contenido en %s", CACHE_DIR);
    return true;
}

static bool esta_en_cache(const char *h) {
    if (!g_hay_cache) return false;
    char ruta[160];
    ruta_de(h, ruta, sizeof(ruta));
    struct stat st;
    return stat(ruta, &st) == 0 && st.st_size > 0;
}

void contenido_cerrar(void) {
    if (g_buf) {
        heap_caps_free(g_buf);
        g_buf = NULL;
    }
    g_buf_n = 0;
    g_cargado[0] = 0;
}

const char *contenido_abrir(const char *hash64, size_t *n) {
    if (!hash_valido(hash64)) {
        porque("ese banco no tiene un hash válido");
        return NULL;
    }
    if (g_buf && strcmp(g_cargado, hash64) == 0) {
        if (n) *n = g_buf_n;
        return g_buf;
    }
    if (!g_hay_cache) {
        porque("no hay tarjeta donde guardar los bancos");
        return NULL;
    }
    if (!reservar()) return NULL;

    char ruta[160];
    ruta_de(hash64, ruta, sizeof(ruta));
    FILE *f = fopen(ruta, "rb");
    if (!f) {
        ESP_LOGW(ETQ, "%s no está en la cache", hash64);
        porque("Aún no se ha bajado. Sincroniza.");
        g_cargado[0] = 0;
        return NULL;
    }
    size_t leido = fread(g_buf, 1, CONTENIDO_MAX, f);
    bool entero = feof(f) != 0;
    fclose(f);
    if (!entero) {
        // No cabe: es un banco más grande que el tope, no un fichero roto.
        ESP_LOGE(ETQ, "el banco %s no cabe en %u bytes", hash64, (unsigned)CONTENIDO_MAX);
        porque("este banco es demasiado grande para el aparato");
        g_cargado[0] = 0;
        return NULL;
    }
    if (!resumen_cuadra(g_buf, leido, hash64)) {
        // El nombre ES el resumen, así que esto solo puede ser la tarjeta
        // estropeada. Se borra: la copia mala no sirve de nada y dejarla haría
        // que el banco no se volviera a bajar nunca.
        ESP_LOGE(ETQ, "el fichero %s no cuadra con su hash: se tira", hash64);
        remove(ruta);
        porque("la copia guardada estaba estropeada: sincroniza");
        g_cargado[0] = 0;
        return NULL;
    }
    g_buf_n = leido;
    snprintf(g_cargado, sizeof(g_cargado), "%s", hash64);
    if (n) *n = leido;
    return g_buf;
}

// Bajar uno. Se escribe a un nombre temporal y se renombra al final: un corte
// de red a mitad de la escritura dejaría si no un fichero con el nombre de un
// hash y un contenido que no es ese, y la comprobación de arriba lo tiraría,
// pero tirándolo CADA VEZ que se abre, bajándolo otra vez en cada
// sincronización y sin que nadie entienda por qué.
static bool bajar_uno(const char *h) {
    if (!reservar()) return false;
    char ruta[160];
    snprintf(ruta, sizeof(ruta), "/v1/content/%s", h);

    size_t n = 0;
    int http = 0;
    if (red_bajar(ruta, (uint8_t *)g_buf, CONTENIDO_MAX, &n, &http) != 0) {
        porque("no se pudo hablar con el servidor");
        return false;
    }
    if (http != 200) {
        ESP_LOGW(ETQ, "el banco %s dio HTTP %d", h, http);
        porque("el servidor no tiene ese banco");
        return false;
    }
    if (!resumen_cuadra(g_buf, n, h)) {
        // LO QUE LLEGÓ NO ES LO QUE SE PIDIÓ, y aquí no hace falta averiguar
        // si fue un proxy, un corte o alguien por el camino: se pidió un
        // resumen concreto y no es ese, así que no se guarda. Esta
        // comprobación es la que hace que el canal pueda ir sin firmar.
        ESP_LOGE(ETQ, "el banco %s llegó con otro resumen (%u bytes): no se guarda", h,
                 (unsigned)n);
        porque("lo que mandó el servidor no cuadra con su hash");
        return false;
    }

    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s/bajando.tmp", CACHE_DIR);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        porque("no se pudo escribir en la tarjeta");
        return false;
    }
    size_t puesto = fwrite(g_buf, 1, n, f);
    bool ok = (fclose(f) == 0) && puesto == n;
    if (!ok) {
        remove(tmp);
        ESP_LOGE(ETQ, "se escribieron %u de %u bytes del banco %s", (unsigned)puesto,
                 (unsigned)n, h);
        porque("no cupo en la tarjeta");
        return false;
    }
    char destino[160];
    ruta_de(h, destino, sizeof(destino));
    remove(destino);  // FAT no renombra encima de lo que ya hay
    if (rename(tmp, destino) != 0) {
        remove(tmp);
        porque("no se pudo guardar en la tarjeta");
        return false;
    }
    ESP_LOGI(ETQ, "banco %.8s… bajado, %u bytes", h, (unsigned)n);
    return true;
}

// Un ctx de usar y tirar: los servicios del almacén hablan con el almacén activo, no
// con uno que venga por aquí, así que esto es solo la forma de la llamada. Sin arena
// porque no se reserva nada.
static n0_ctx_t g_ctx = {"contenido", N0_CAP_STORE, &N0_SERVICIOS_ALMACEN, NULL, NULL, 0, 0};

// ¿Lo apunta alguien?
static bool vigente(const char *h) {
    bool si = false;
    for (size_t d = 0; d < N_DS && !si; d++) {
        void *it = NULL;
        // Si no se puede mirar, se da por vigente: borrar de más es lo caro.
        if (N0_SERVICIOS_ALMACEN.lista_abrir(&g_ctx, DS_CONTENIDO[d], &it) != N0_OK) return true;
        const char *texto, *hash;
        n0_id_t id;
        uint8_t marca;
        while (!si && N0_SERVICIOS_ALMACEN.lista_siguiente(&g_ctx, it, &texto, &hash, &id, &marca) == N0_OK)
            si = hash && strcmp(hash, h) == 0;
        N0_SERVICIOS_ALMACEN.lista_cerrar(&g_ctx, it);
    }
    return si;
}

// Tira de la cache los contenidos que ya no apunta nadie. Una edición de noticias al
// día son otras tantas que no se van a volver a abrir. Solo se mira lo que tiene
// nombre de hash: en la misma carpeta están los libros convertidos.
static void limpiar(void) {
    DIR *d = opendir(CACHE_DIR);
    if (!d) return;
    int quitados = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (!hash_valido(de->d_name) || vigente(de->d_name)) continue;
        char ruta[160];
        ruta_de(de->d_name, ruta, sizeof(ruta));
        if (remove(ruta) == 0) quitados++;
    }
    closedir(d);
    if (quitados > 0) ESP_LOGI(ETQ, "%d contenido(s) viejos fuera de la cache", quitados);
}

int contenido_bajar_pendientes(void) {
    if (!g_hay_cache) return 0;
    int bajados = 0;
    bool todo = true;  // ¿ha bajado todo lo que se apunta?
    for (size_t d = 0; d < N_DS; d++) {
        void *it = NULL;
        if (N0_SERVICIOS_ALMACEN.lista_abrir(&g_ctx, DS_CONTENIDO[d], &it) != N0_OK) {
            todo = false;
            continue;
        }
        for (;;) {
            const char *texto = NULL, *hash = NULL;
            n0_id_t id = {0, 0};
            uint8_t marca = 0;
            if (N0_SERVICIOS_ALMACEN.lista_siguiente(&g_ctx, it, &texto, &hash, &id, &marca) !=
                N0_OK)
                break;
            if (!hash || !hash_valido(hash)) {
                // Un contenido apuntado con un hash que no lo es se queda fuera y se
                // dice: es un fallo del lado del servidor y callarlo haría que la
                // pantalla enseñase una fila que no se puede abrir.
                ESP_LOGW(ETQ, "un contenido del conjunto %u viene sin hash válido",
                         (unsigned)DS_CONTENIDO[d]);
                todo = false;
                continue;
            }
            if (esta_en_cache(hash)) continue;
            if (bajar_uno(hash)) bajados++;
            else todo = false;
        }
        N0_SERVICIOS_ALMACEN.lista_cerrar(&g_ctx, it);
    }
    if (bajados > 0) {
        // El buffer queda con lo último que se bajó, que no es lo que nadie va a
        // abrir. Se marca como vacío para que contenido_abrir() no se crea que ya
        // lo tiene cargado.
        ESP_LOGI(ETQ, "%d contenido(s) nuevos en la cache", bajados);
        // Se limpia solo si ha ido todo bien: con algo a medias, lo viejo es lo
        // único que hay para leer.
        if (todo) limpiar();
    }
    g_cargado[0] = 0;
    return bajados;
}

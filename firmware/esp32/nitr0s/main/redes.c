// redes — ver redes.h.
#include "redes.h"

#include <stdio.h>
#include <string.h>

#include "ajustes.h"
#include "red.h"

// Buscar redes y entrar en una son las DOS cosas más lentas que puede pedir
// una app: la primera son unos segundos con la radio encendida y la segunda
// hasta doce. Un manejador de evento tiene cincuenta milisegundos, así que
// aquí solo se anota y lo hace el bucle.
static bool g_buscar;
static bool g_conectar;
static char g_ssid[N0_WIFI_SSID];
// LA CONTRASEÑA, el único sitio de todo el firmware donde está en claro fuera
// de la NVS, y durante el tiempo que tarda el bucle en recogerla: en cuanto
// red_conectar_a() vuelve, esto se pone a cero. No se registra, no se enseña
// y no se guarda aquí.
static char g_clave[N0_WIFI_CLAVE + 1];
static int g_ultimo;  // 0 nada todavía, 1 entró, -1 no entró

static n0_err_t estado(n0_ctx_t *c, n0_wifi_estado_t *out, char *ssid, int16_t cap) {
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

static n0_err_t permitir(n0_ctx_t *c, bool si) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!si) red_apagar();  // apagarlo es apagarlo ahora, no a partir de luego
    return ajustes_fijar_wifi_permitido(si) ? N0_OK : N0_ERR_ALMACEN;
}

static n0_err_t buscar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!ajustes_wifi_permitido()) return N0_ERR_ESTADO;
    g_buscar = true;
    return N0_OK;
}

// Solo los nombres. Al día desde el último cuantas().
static char g_apuntadas[AJUSTES_REDES][AJUSTES_MAX_SSID + 1];

static bool se_oye(const char *ssid) {
    n0_wifi_red_t h;
    for (int i = 0; red_hallada(i, &h); i++)
        if (!strcmp(h.ssid, ssid)) return true;
    return false;
}

static n0_err_t olvidar(n0_ctx_t *c, const char *ssid) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    return ajustes_olvidar_red(ssid) ? N0_OK : N0_ERR_ALMACEN;
}

static n0_err_t cuantas(n0_ctx_t *c, int *n) {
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

static n0_err_t info(n0_ctx_t *c, int i, n0_wifi_red_t *out) {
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

static n0_err_t conectar(n0_ctx_t *c, const char *ssid, const char *clave) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!ssid || !ssid[0]) return N0_ERR_ARG;
    if (!ajustes_wifi_permitido()) return N0_ERR_ESTADO;
    snprintf(g_ssid, sizeof(g_ssid), "%s", ssid);
    snprintf(g_clave, sizeof(g_clave), "%s", clave ? clave : "");
    g_conectar = true;
    return N0_OK;
}

static n0_err_t ultimo(n0_ctx_t *c, int *resultado) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (!resultado) return N0_ERR_ARG;
    *resultado = g_ultimo;
    return N0_OK;
}

void redes_servicios(n0_servicios_t *sv) {
    sv->wifi_estado = estado;
    sv->wifi_permitir = permitir;
    sv->wifi_buscar = buscar;
    sv->wifi_n = cuantas;
    sv->wifi_info = info;
    sv->wifi_conectar = conectar;
    sv->wifi_olvidar = olvidar;
    sv->wifi_ultimo = ultimo;
}

bool redes_pendiente(void) { return g_buscar || g_conectar; }

void redes_desistir(void) { g_buscar = g_conectar = false; }

void redes_atender(void) {
    const bool entrar = g_conectar;
    redes_desistir();
    if (!entrar) {
        red_explorar();
        return;
    }
    g_ultimo = red_conectar_a(g_ssid, g_clave) ? 1 : -1;
    // La contraseña se va de la RAM en cuanto el driver la tiene. A partir de aquí solo existe
    // en la NVS.
    memset(g_clave, 0, sizeof(g_clave));
}

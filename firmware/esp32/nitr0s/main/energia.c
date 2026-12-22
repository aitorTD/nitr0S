// energia — el CW2017 del I2C y la línea STAT del cargador.
#include "energia.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "patas.h"

static const char *ETQ = "energia";

// Los registros del CW2017. Solo se leen, nunca se escriben.
//
//   0x00  VERSION
//   0x02  VCELL alto (6 bits útiles), 0x03 VCELL bajo
//   0x04  SOC entero (porcentaje), 0x05 SOC fracción (/256)
//
// La tensión es de 14 bits con 312,5 µV por cuenta. 312,5 µV son 5/16 de
// milivoltio, así que mv = crudo * 5 / 16 y no hace falta coma flotante ni
// redondear a mano: con 14 bits el numerador no pasa de 81 915.
#define CW_REG_VERSION 0x00
#define CW_REG_VCELL_H 0x02
#define CW_UV_NUM 5
#define CW_UV_DEN 16

// El medidor contesta en 0x63 según el perfil de la placa. El 0x62 es el del
// CW2015, que es el mismo chip una generación antes y se monta en placas
// parecidas; se prueban los dos porque probar cuesta dos milisegundos y
// equivocarse cuesta otra sesión con el aparato delante.
static const uint8_t DIRECCIONES[] = {I2C_BATERIA, 0x62};

static i2c_master_bus_handle_t g_bus;
static i2c_master_dev_handle_t g_medidor;
static bool g_pata_carga;

// Una batería de litio de una celda, en reposo. Pares (mV, %), de más lleno a
// más vacío. No pretende ser exacta: es el respaldo para cuando el medidor no
// da un porcentaje creíble, y entre dos puntos se interpola recto.
//
// Y MIENTRAS CARGA SOBRA SIEMPRE, porque el cargador sube la tensión por
// encima de lo que la celda tiene de verdad. Por eso lo estimado se marca como
// estimado y quien lo pinta puede decirlo.
static const struct {
    int16_t mv;
    int8_t pct;
} CURVA[] = {
    {4200, 100}, {4100, 90}, {4000, 77}, {3950, 65}, {3900, 55}, {3850, 45},
    {3800, 37},  {3750, 30}, {3700, 23}, {3650, 15}, {3600, 9},  {3500, 4},
    {3400, 1},   {3300, 0},
};

static int pct_de_mv(int mv) {
    const int n = (int)(sizeof(CURVA) / sizeof(CURVA[0]));
    if (mv >= CURVA[0].mv) return 100;
    if (mv <= CURVA[n - 1].mv) return 0;
    for (int i = 1; i < n; i++) {
        if (mv >= CURVA[i].mv) {
            int tramo = CURVA[i - 1].mv - CURVA[i].mv;
            int salto = CURVA[i - 1].pct - CURVA[i].pct;
            return CURVA[i].pct + (mv - CURVA[i].mv) * salto / tramo;
        }
    }
    return 0;
}

static bool leer_reg(uint8_t reg, uint8_t *dst, size_t n) {
    if (!g_medidor) return false;
    return i2c_master_transmit_receive(g_medidor, &reg, 1, dst, n, 50) == ESP_OK;
}

// El bus se abre la primera vez que alguien lo pide. Son dos inquilinos, el
// medidor y el chip de reloj, y el del reloj pregunta antes.
i2c_master_bus_handle_t energia_bus(void) {
    if (g_bus) return g_bus;
    i2c_master_bus_config_t cfg = {
        .i2c_port = -1,
        .sda_io_num = PATA_I2C_SDA,
        .scl_io_num = PATA_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&cfg, &g_bus) != ESP_OK) {
        ESP_LOGW(ETQ, "sin bus I2C en SDA=%d SCL=%d", PATA_I2C_SDA, PATA_I2C_SCL);
        g_bus = NULL;
    }
    return g_bus;
}

bool energia_init(void) {
    // La pata del cargador primero: no depende del I2C y vale aunque el
    // medidor no conteste. Saber que está enchufado ya es la mitad del dato.
    gpio_config_t gc = {
        .pin_bit_mask = 1ULL << PATA_CARGA,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    g_pata_carga = (gpio_config(&gc) == ESP_OK);
    if (!g_pata_carga) ESP_LOGW(ETQ, "no pude abrir la pata del cargador");

    if (g_medidor) return true;
    if (!energia_bus()) return false;

    for (size_t i = 0; i < sizeof(DIRECCIONES); i++) {
        uint8_t dir = DIRECCIONES[i];
        if (i2c_master_probe(g_bus, dir, 50) != ESP_OK) continue;
        i2c_device_config_t dc = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = dir,
            .scl_speed_hz = I2C_HZ,
        };
        if (i2c_master_bus_add_device(g_bus, &dc, &g_medidor) != ESP_OK) {
            g_medidor = NULL;
            continue;
        }
        uint8_t v = 0;
        leer_reg(CW_REG_VERSION, &v, 1);
        ESP_LOGI(ETQ, "medidor en 0x%02x, versión 0x%02x", dir, v);
        return true;
    }

    ESP_LOGW(ETQ, "no contesta ningún medidor de batería en el bus");
    return false;
}

bool energia_enchufado(void) { return g_pata_carga && gpio_get_level(PATA_CARGA) != 0; }

bool energia_crudo(uint8_t out[4]) { return leer_reg(CW_REG_VCELL_H, out, 4); }

bool energia_leer(energia_t *out) {
    if (!out) return false;
    out->pct = 0;
    out->mv = 0;
    out->estimado = false;
    // ALTA MIENTRAS CARGA, dice el perfil de la placa. Si no se pudo abrir la
    // pata se da por no cargando, que es el caso que no promete nada.
    out->cargando = g_pata_carga && gpio_get_level(PATA_CARGA) != 0;

    uint8_t r[4];
    if (!leer_reg(CW_REG_VCELL_H, r, sizeof(r))) return false;

    int crudo = ((r[0] & 0x3F) << 8) | r[1];
    int mv = crudo * CW_UV_NUM / CW_UV_DEN;
    // Una celda de litio fuera de este margen no es una lectura, es un bus mal
    // leído o un medidor sin arrancar. Devolver 0% porque el registro dice 0
    // sería dar por vacía una batería llena.
    if (mv < 2500 || mv > 4500) {
        ESP_LOGW(ETQ, "tensión fuera de rango: %d mV (crudo 0x%04x)", mv, crudo);
        return false;
    }
    out->mv = mv;

    int soc = r[2];
    if (soc >= 0 && soc <= 100) {
        out->pct = soc;
    } else {
        // El medidor no tiene un porcentaje que dar —le falta el perfil, o
        // acaba de arrancar—. La tensión sí la mide siempre, porque eso es un
        // conversor y no una estimación.
        out->pct = pct_de_mv(mv);
        out->estimado = true;
    }
    return true;
}

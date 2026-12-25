// LA SONDA DEL PANEL, solo en el banco de medidas (medir.h): ¿cuenta el controlador los datos por la
// ventana, o espera siempre el plano entero? Lo dice él, en `data_flag`: «he recibido todos los de
// una imagen». Lo incluye panel.c, y deja el panel por abrir.
static int sonda_leer(uint8_t c) {
    if (!orden(c)) return -1;
    gpio_set_level(PATA_PANEL_DC, 1);
    spi_transaction_t t = {0};
    t.flags = SPI_TRANS_USE_RXDATA;
    t.rxlength = 8;
    return spi_device_polling_transmit(g_spi, &t) == ESP_OK ? t.rx_data[0] : -1;
}

// Con `bytes` mandados, ¿los da por completos?
static bool sonda_completo(const panel_caja_t *v, uint8_t cual, int bytes) {
    if (v) ventana(v);
    orden(cual);
    for (int n = bytes; n > 0; n -= (int)sizeof(g_lote)) enviar(false, g_lote, n < (int)sizeof(g_lote) ? (size_t)n : sizeof(g_lote));
    const int estado = sonda_leer(0x71);
    if (v) orden(CMD_PTOUT);
    return estado >= 0 && (estado & 0x08);
}

static void sonda_probar(const char *que, const panel_caja_t *v, uint8_t cual) {
    memset(g_lote, 0xFF, sizeof(g_lote));
    int no = 0, si = 65536;
    while (si - no > 1) {
        const int n = (no + si) / 2;
        if (sonda_completo(v, cual, n)) si = n;
        else no = n;
    }
    printf("MEDIR sonda %s orden %02x espera %d\n", que, cual, si);
}

void panel_sonda(void) {
    if (!g_listo) return;
    preparar();
    spi_bus_remove_device(g_spi);
    spi_device_interface_config_t dev = {0};
    dev.clock_speed_hz = 5000000;
    dev.spics_io_num = PATA_PANEL_CS;
    dev.queue_size = 1;
    dev.flags = SPI_DEVICE_3WIRE | SPI_DEVICE_HALFDUPLEX;
    if (spi_bus_add_device(SPI2_HOST, &dev, &g_spi) != ESP_OK) return;
    printf("MEDIR sonda revision %02x estado %02x\n", (unsigned)sonda_leer(0x70), (unsigned)sonda_leer(0x71));
    static const struct { const char *que; panel_caja_t v; } V[] = {
        {"104x96", {200, 304, 96, 192}}, {"104x800", {200, 304, 0, 800}}, {"480x96", {0, 480, 96, 192}},
        {"480x800", {0, 480, 0, 800}}, {"8x8", {200, 208, 96, 104}}, {"16x8", {200, 216, 96, 104}},
    };
    sonda_probar("entero", NULL, CMD_DTM2);
    for (size_t i = 0; i < sizeof(V) / sizeof(V[0]); i++) sonda_probar(V[i].que, &V[i].v, CMD_DTM2);
    sonda_probar(V[0].que, &V[0].v, CMD_DTM1);
    spi_bus_remove_device(g_spi);
    dev.clock_speed_hz = PANEL_SPI_HZ;
    dev.flags = 0;
    spi_bus_add_device(SPI2_HOST, &dev, &g_spi);
    g_listo = false;
    g_plano_vale = false;
}

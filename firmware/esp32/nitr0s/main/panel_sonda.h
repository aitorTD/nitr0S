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

static void sonda_probar(const char *que, const panel_caja_t *v, int bytes) {
    if (v) ventana(v);
    orden(CMD_DTM2);
    memset(g_lote, 0xFF, sizeof(g_lote));
    for (int n = bytes; n > 0; n -= (int)sizeof(g_lote)) enviar(false, g_lote, n < (int)sizeof(g_lote) ? (size_t)n : sizeof(g_lote));
    const int estado = sonda_leer(0x71), fin = sonda_leer(0x11);
    if (v) orden(CMD_PTOUT);
    printf("MEDIR sonda %s bytes %d estado %02x fin %02x\n", que, bytes, (unsigned)estado, (unsigned)fin);
    ocupado_esperar();
}

void panel_sonda(void) {
    if (!g_listo) return;
    preparar();
    spi_bus_remove_device(g_spi);
    spi_device_interface_config_t dev = {0};
    dev.clock_speed_hz = 1000000;
    dev.spics_io_num = PATA_PANEL_CS;
    dev.queue_size = 1;
    dev.flags = SPI_DEVICE_3WIRE | SPI_DEVICE_HALFDUPLEX;
    if (spi_bus_add_device(SPI2_HOST, &dev, &g_spi) != ESP_OK) return;
    printf("MEDIR sonda revision %02x estado %02x\n", (unsigned)sonda_leer(0x70), (unsigned)sonda_leer(0x71));
    const panel_caja_t v = {200, 304, 96, 192};
    const int entero = PANEL_PUERTAS_DIR * PANEL_FILA_BYTES, trozo = 104 * 12;
    sonda_probar("medio_plano", NULL, entero / 2);
    sonda_probar("plano", NULL, entero);
    sonda_probar("media_ventana", &v, trozo / 2);
    sonda_probar("ventana", &v, trozo);
    sonda_probar("ventana_menos_uno", &v, trozo - 1);
    spi_bus_remove_device(g_spi);
    dev.clock_speed_hz = PANEL_SPI_HZ;
    dev.flags = 0;
    spi_bus_add_device(SPI2_HOST, &dev, &g_spi);
    g_listo = false;
    g_plano_vale = false;
}

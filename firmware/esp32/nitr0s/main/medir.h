// EL BANCO DE MEDIDAS: el aparato se pulsa solo y dice por la consola cuánto tarda en todo.
//
// No va en ningún nitr0S que se use: solo si se compila con -DNITR0S_MEDIR=1. No guarda nada, no
// cambia ningún ajuste y acaba en el inicio. Lo incluye nitr0s.c, que es quien tiene pintar().
//
//   herramientas/aparato.sh medir
static void medir_mover(n0_accion_t a, int veces, const char *que) {
    int64_t total = 0, peor = 0;
    for (int i = 0; i < veces; i++) {
        const n0_evento_t ev = {N0_EV_ACCION, (uint8_t)a, 1, 0};
        const int64_t t = esp_timer_get_time();
        n0_evento(&S.lanz, &ev);
        pintar(PINTA_RAPIDA);
        const int64_t us = esp_timer_get_time() - t;
        total += us;
        if (us > peor) peor = us;
    }
    printf("MEDIR pulsar %s media_ms %d peor_ms %d\n", que, (int)(total / veces / 1000), (int)(peor / 1000));
}

static void medir(void) {
    static const char *const APPS[] = {"", "listas", "tareas", "noticias", "clima", "horario", "calendario", "tests", "libros", "notas", "estado", "tienda"};
    const int tema = g_tema;
    n0_lienzo_t lz;
    printf("MEDIR version %s\n", NITR0S_VERSION);
    printf("MEDIR interna_libre %u hueco %u minimo %u psram_libre %u\n",
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    for (g_tema = 0; g_tema < N0_TEMAS; g_tema++) {
        for (size_t a = 0; a < sizeof(APPS) / sizeof(APPS[0]); a++) {
            n0_desenrollar(&S.lanz);
            if (APPS[a][0] && n0_abrir(&S.lanz, APPS[a], true) != N0_OK) continue;
            int64_t us[4];
            for (int k = 0; k < 4; k++) {
                n0_lienzo_init(&lz, g_lienzo, N0_PANEL_ANCHO, N0_PANEL_ALTO);
                const int64_t t = esp_timer_get_time();
                n0_pintar(&S.lanz, &lz, n0_tema(g_tema));
                us[k] = esp_timer_get_time() - t;
            }
            int64_t menor = us[1] < us[2] ? us[1] : us[2];
            if (us[3] < menor) menor = us[3];
            printf("MEDIR dibujo %d %s primera_us %d us %d\n", g_tema, a ? APPS[a] : "inicio", (int)us[0], (int)menor);
            vTaskDelay(1);
        }
    }
    g_tema = tema;
    {
        int64_t t = esp_timer_get_time();
        int16_t x, w;
        que_cambio(g_lienzo, &x, &w);
        printf("MEDIR firmas_us %d\n", (int)(esp_timer_get_time() - t));
    }
    n0_desenrollar(&S.lanz);
    int64_t t = esp_timer_get_time();
    pintar(PINTA_LIMPIEZA);
    printf("MEDIR limpieza_ms %d\n", (int)((esp_timer_get_time() - t) / 1000));
    medir_mover(N0_ACT_SIGUIENTE, 6, "inicio");
    n0_abrir(&S.lanz, "estado", true);
    t = esp_timer_get_time();
    pintar(PINTA_RAPIDA);
    printf("MEDIR abrir_ms %d\n", (int)((esp_timer_get_time() - t) / 1000));
    medir_mover(N0_ACT_SIGUIENTE, 8, "lista");
    n0_desenrollar(&S.lanz);
    pintar(PINTA_LIMPIEZA);
    printf("MEDIR fin\n");
}

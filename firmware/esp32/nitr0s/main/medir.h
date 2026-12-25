// EL BANCO DE MEDIDAS: el aparato se pulsa solo y dice por la consola cuánto tarda en todo.
//
// No va en ningún nitr0S que se use: solo si se compila con -DNITR0S_MEDIR=1. No guarda nada, no
// cambia ningún ajuste y acaba en el inicio. Lo incluye nitr0s.c, que es quien tiene pintar().
//
//   herramientas/aparato.sh medir
void panel_sonda(void);

// `antes`, hasta que el cristal empieza a cambiar; `total`, hasta que acaba. Con `seguido`, una
// pulsación detrás de otra sin esperar a que acabe la anterior.
static void medir_mover(n0_accion_t a, int veces, bool seguido, const char *que) {
    int64_t antes = 0;
    const int64_t t0 = esp_timer_get_time();
    for (int i = 0; i < veces; i++) {
        const n0_evento_t ev = {N0_EV_ACCION, (uint8_t)a, 1, 0};
        const int64_t t = esp_timer_get_time();
        n0_evento(&S.lanz, &ev);
        pintar_sin_esperar(PINTA_RAPIDA);
        antes += esp_timer_get_time() - t;
        if (!seguido) panel_esperar();
    }
    panel_esperar();
    printf("MEDIR pulsar %s antes_ms %d total_ms %d\n", que, (int)(antes / veces / 1000),
           (int)((esp_timer_get_time() - t0) / veces / 1000));
    panel_reposar(0);
}

static void medir(void) {
    static const char *const APPS[] = {"", "listas", "tareas", "noticias", "clima", "horario", "calendario", "tests", "libros", "notas", "estado", "tienda"};
    const int tema = g_tema;
    n0_lienzo_t lz;
    printf("MEDIR version %s\n", NITR0S_VERSION);
#ifdef MEDIR_SONDA
    panel_sonda();
    panel_init();
    pintar(PINTA_LIMPIEZA);
    printf("MEDIR fin\n");
    return;
#endif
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
        n0_ventana(&g_firmas, g_lienzo, &x, &w);
        printf("MEDIR firmas_us %d\n", (int)(esp_timer_get_time() - t));
    }
    n0_desenrollar(&S.lanz);
    int64_t t = esp_timer_get_time();
    pintar(PINTA_LIMPIEZA);
    printf("MEDIR limpieza_ms %d\n", (int)((esp_timer_get_time() - t) / 1000));
    medir_mover(N0_ACT_SIGUIENTE, 6, false, "inicio");
    medir_mover(N0_ACT_SIGUIENTE, 6, true, "inicio_seguido");
    n0_abrir(&S.lanz, "estado", true);
    t = esp_timer_get_time();
    pintar(PINTA_RAPIDA);
    printf("MEDIR abrir_ms %d\n", (int)((esp_timer_get_time() - t) / 1000));
    n0_desenrollar(&S.lanz);
    n0_abrir(&S.lanz, "tienda", true);
    pintar(PINTA_LIMPIEZA);
    medir_mover(N0_ACT_SIGUIENTE, 6, false, "lista");
    medir_mover(N0_ACT_SIGUIENTE, 6, true, "lista_seguida");
    n0_desenrollar(&S.lanz);
    // El diccionario del teclado: la primera de cada tira la abre.
    for (int k = 0; k < 4; k++) {
        static char op[N0_PAL_OPCIONES][N0_PAL_MAX];
        static const char *const QUE[] = {"c", "c", "pa", "mana"};
        t = esp_timer_get_time();
        n0_pal_buscar(QUE[k], op);
        printf("MEDIR buscar %s us %d (%s)\n", QUE[k], (int)(esp_timer_get_time() - t), op[0]);
    }
    printf("MEDIR psram_libre %u\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    // La radio. La última, tras un rato apagada: hay routers que entonces tardan más.
    for (int k = 0; k < 3; k++) {
        if (k == 2) vTaskDelay(pdMS_TO_TICKS(40000));
        t = esp_timer_get_time();
        const bool si = red_encender();
        const int ms = (int)((esp_timer_get_time() - t) / 1000);
        red_apagar();
        printf("MEDIR red %s ms %d minimo %u\n", si ? "dentro" : "no", ms, (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
    }
    panel_sonda();
    panel_init();
    pintar(PINTA_LIMPIEZA);
    printf("MEDIR fin\n");
}

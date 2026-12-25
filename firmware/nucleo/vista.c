#include "vista.h"

#include <string.h>

void n0_vista_init(n0_vista_t *v) {
    v->n = 0;
    v->desbordado = false;
    v->n_imagenes = 0;
}


static int16_t nuevo(n0_vista_t *v, int16_t padre, n0_nodo_tipo_t t) {
    if (v->n >= N0_MAX_NODOS) {
        v->desbordado = true;
        return -1;
    }
    int16_t i = v->n++;
    n0_nodo_t *n = &v->nodos[i];
    memset(n, 0, sizeof(*n));
    n->tipo = (uint8_t)t;
    n->hijo = -1;
    n->hermano = -1;
    n->sel = -1;
    if (padre >= 0 && padre < v->n) {
        n0_nodo_t *p = &v->nodos[padre];
        if (p->hijo < 0) {
            p->hijo = i;
        } else {
            int16_t h = p->hijo;
            while (v->nodos[h].hermano >= 0) h = v->nodos[h].hermano;
            v->nodos[h].hermano = i;
        }
    }
    return i;
}

int16_t n0_pantalla(n0_vista_t *v, const char *titulo) {
    int16_t i = nuevo(v, -1, N0_NODO_PANTALLA);
    if (i >= 0) v->nodos[i].a = titulo;
    return i;
}

int16_t n0_lista(n0_vista_t *v, int16_t padre, int16_t sel, int16_t pagina, int16_t paginas,
                 n0_lista_modo_t modo) {
    int16_t i = nuevo(v, padre, N0_NODO_LISTA);
    if (i >= 0) {
        v->nodos[i].sel = sel;
        v->nodos[i].pagina = pagina;
        v->nodos[i].paginas = paginas;
        v->nodos[i].modo = (uint8_t)modo;
    }
    return i;
}

void n0_lista_rotulo(n0_vista_t *v, int16_t lista, const char *rotulo) {
    if (lista >= 0 && lista < v->n && v->nodos[lista].tipo == N0_NODO_LISTA)
        v->nodos[lista].a = rotulo;
}

void n0_lista_contador(n0_vista_t *v, int16_t lista, const char *contador) {
    if (lista >= 0 && lista < v->n && v->nodos[lista].tipo == N0_NODO_LISTA)
        v->nodos[lista].b = contador;
}

int16_t n0_tablero(n0_vista_t *v, const char *marca, const char *estado,
                   const char *bateria, const char *pie) {
    int16_t i = nuevo(v, -1, N0_NODO_TABLERO);
    if (i >= 0) {
        v->nodos[i].a = marca;
        v->nodos[i].b = estado;
        v->nodos[i].c = bateria;
        v->nodos[i].d = pie;
        v->nodos[i].sel = -1;  // sin nivel: el dibujo de la pila sale vacío
    }
    return i;
}

void n0_tablero_nivel(n0_vista_t *v, int16_t tablero, int16_t pct, bool cargando) {
    if (tablero < 0 || tablero >= v->n) return;
    if (v->nodos[tablero].tipo != N0_NODO_TABLERO) return;
    if (pct < 0) pct = -1;
    if (pct > 100) pct = 100;
    v->nodos[tablero].sel = pct;
    v->nodos[tablero].cargando = cargando ? 1 : 0;
}

void n0_pantalla_bateria(n0_vista_t *v, const char *texto, int16_t pct, bool cargando) {
    if (v->n == 0 || v->nodos[0].tipo != N0_NODO_PANTALLA) return;
    if (pct < 0) pct = -1;
    if (pct > 100) pct = 100;
    v->nodos[0].c = texto;
    v->nodos[0].sel = pct;
    v->nodos[0].cargando = cargando ? 1 : 0;
}

int16_t n0_reloj_vista(n0_vista_t *v, int16_t padre, const char *hora,
                       const char *lugar, const char *fecha) {
    int16_t i = nuevo(v, padre, N0_NODO_RELOJ);
    if (i >= 0) {
        v->nodos[i].a = hora;
        v->nodos[i].b = lugar;
        v->nodos[i].c = fecha;
    }
    return i;
}

int16_t n0_tiempo(n0_vista_t *v, int16_t padre, const char *temp, const char *cielo,
                  const char *icono) {
    int16_t i = nuevo(v, padre, N0_NODO_TIEMPO);
    if (i >= 0) {
        v->nodos[i].a = temp;
        v->nodos[i].b = cielo;
        v->nodos[i].c = icono;
    }
    return i;
}

int16_t n0_panel(n0_vista_t *v, int16_t padre, const char *titulo,
                 const char *contador, const char *pie) {
    int16_t i = nuevo(v, padre, N0_NODO_PANEL);
    if (i >= 0) {
        v->nodos[i].a = titulo;
        v->nodos[i].b = contador;
        v->nodos[i].c = pie;
    }
    return i;
}

void n0_panel_sin_casillas(n0_vista_t *v, int16_t panel) {
    if (panel >= 0 && panel < v->n && v->nodos[panel].tipo == N0_NODO_PANEL) v->nodos[panel].modo = 1;
}

int16_t n0_rejilla(n0_vista_t *v, int16_t padre, const char *titulo,
                   const char *contador, int16_t sel) {
    int16_t i = nuevo(v, padre, N0_NODO_REJILLA);
    if (i >= 0) {
        v->nodos[i].a = titulo;
        v->nodos[i].b = contador;
        v->nodos[i].sel = sel;
    }
    return i;
}

void n0_rejilla_mueve(n0_vista_t *v, int16_t rejilla, bool mueve) {
    if (rejilla >= 0) v->nodos[rejilla].modo = mueve;
}

int16_t n0_celda(n0_vista_t *v, int16_t rejilla, const char *nombre,
                 const char *id, const char *nota, n0_marca_t m) {
    int16_t i = n0_fila(v, rejilla, nombre, nota, m);
    if (i >= 0) v->nodos[i].d = id;
    return i;
}

int16_t n0_libro(n0_vista_t *v, int16_t padre, const char *titulo, const char *autor,
                 int16_t pct, const uint8_t *portada) {
    int16_t i = nuevo(v, padre, N0_NODO_LIBRO);
    if (i < 0) return i;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    v->nodos[i].a = titulo;
    v->nodos[i].b = autor;
    v->nodos[i].pagina = pct;
    // Sin portada, o si ya no caben más en esta pantalla, el nodo se queda con
    // -1 y el renderizador pinta un lomo. Quedarse sin hueco NO es un error
    // del árbol: es una pantalla con más libros de los que se pueden adornar,
    // y lo que no puede pasar es que por eso no se vea el libro.
    v->nodos[i].sel = -1;
    if (portada && v->n_imagenes < N0_VISTA_IMAGENES) {
        v->imagenes[v->n_imagenes] = portada;
        v->nodos[i].sel = v->n_imagenes;
        v->n_imagenes++;
    }
    return i;
}

// Los nodos del clima y los del horario son cuatro cadenas y un número.
static int16_t de_clima(n0_vista_t *v, int16_t padre, n0_nodo_tipo_t t, const char *a,
                        const char *b, const char *c, const char *d, int16_t num) {
    int16_t i = nuevo(v, padre, t);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->a = a;
    n->b = b;
    n->c = c;
    n->d = d;
    if (t == N0_NODO_CLIMA) n->sel = num;
    else n->pagina = num;
    return i;
}

int16_t n0_clima(n0_vista_t *v, int16_t padre, int16_t sel, const char *titulo,
                 const char *temp, const char *cielo, const char *icono) {
    return de_clima(v, padre, N0_NODO_CLIMA, temp, cielo, icono, titulo, sel);
}

int16_t n0_clima_dato(n0_vista_t *v, int16_t clima, const char *nombre, const char *valor,
                      const char *icono) {
    return de_clima(v, clima, N0_NODO_KV, nombre, valor, icono, NULL, 0);
}

int16_t n0_tramo(n0_vista_t *v, int16_t clima, const char *hora, const char *temp,
                 const char *icono, int16_t prob) {
    return de_clima(v, clima, N0_NODO_TRAMO, hora, temp, icono, NULL, prob);
}

void n0_medio_dia(n0_vista_t *v, int16_t clima, const char *cual, const char *cielo,
                  const char *icono, int16_t prob) {
    int16_t i = n0_tramo(v, clima, cual, cielo, icono, prob);
    if (i >= 0) v->nodos[i].modo = 1;
}

int16_t n0_dia(n0_vista_t *v, int16_t clima, const char *nombre, const char *max,
               const char *min, const char *icono, int16_t prob) {
    return de_clima(v, clima, N0_NODO_DIA, nombre, max, icono, min, prob);
}

int16_t n0_horario(n0_vista_t *v, int16_t padre, const char *dia, const char *cuanto,
                   int16_t minuto, int16_t semana, int16_t semanas) {
    int16_t i = de_clima(v, padre, N0_NODO_HORARIO, dia, cuanto, NULL, NULL, semana);
    if (i < 0) return i;
    v->nodos[i].sel = minuto;
    v->nodos[i].paginas = semanas;
    return i;
}

void n0_horario_ahora_vista(n0_vista_t *v, int16_t horario, const char *que, const char *detalle,
                            const char *queda, int16_t va_mil, const char *luego_cuando,
                            const char *luego) {
    int16_t i = de_clima(v, horario, N0_NODO_AHORA, que, detalle, queda, NULL, va_mil);
    if (i >= 0 && luego) de_clima(v, i, N0_NODO_KV, luego_cuando, luego, NULL, NULL, 0);
}

int16_t n0_bloque(n0_vista_t *v, int16_t padre, const char *que, const char *horas,
                  const char *donde, int16_t ini, int16_t fin, n0_bloque_cuando_t cuando) {
    int16_t i = de_clima(v, padre, N0_NODO_BLOQUE, que, horas, donde, NULL, ini);
    if (i < 0) return i;
    v->nodos[i].paginas = fin;
    v->nodos[i].modo = (uint8_t)cuando;
    return i;
}

int16_t n0_semana(n0_vista_t *v, int16_t padre, const char *titulo, int16_t sel, int16_t semana,
                  int16_t semanas) {
    int16_t i = de_clima(v, padre, N0_NODO_SEMANA, titulo, NULL, NULL, NULL, semana);
    if (i < 0) return i;
    v->nodos[i].sel = sel;
    v->nodos[i].paginas = semanas;
    return i;
}

int16_t n0_semana_dia(n0_vista_t *v, int16_t semana, const char *corto, const char *largo,
                      const char *cuanto, bool hoy) {
    int16_t i = de_clima(v, semana, N0_NODO_DIA, corto, largo, cuanto, NULL, 0);
    if (i >= 0) v->nodos[i].modo = hoy ? 1 : 0;
    return i;
}

int16_t n0_mes(n0_vista_t *v, int16_t padre, const char *mes, const char *anyo, const char *dia,
               const char *puntos, int16_t columna, int16_t sel, int16_t hoy, int16_t quedan) {
    int16_t i = de_clima(v, padre, N0_NODO_CALENDARIO, mes, anyo, dia, puntos, columna);
    if (i < 0) return i;
    v->nodos[i].sel = sel;
    v->nodos[i].modo = (uint8_t)hoy;
    v->nodos[i].paginas = quedan;
    return i;
}

int16_t n0_esfera_hora(n0_vista_t *v, int16_t padre, const char *horas, const char *minutos,
                       const char *pie, int16_t parte) {
    const int16_t i = de_clima(v, padre, N0_NODO_ESFERA, horas, minutos, pie, NULL, 0);
    if (i >= 0) v->nodos[i].sel = parte;
    return i;
}

int16_t n0_cita(n0_vista_t *v, int16_t mes, const char *que, const char *cuando, const char *donde,
                const char *hasta) {
    return de_clima(v, mes, N0_NODO_CITA, que, cuando, donde, hasta, 0);
}

int16_t n0_cita_aviso(n0_vista_t *v, int16_t mes, const char *que, const char *cuando, const char *detalle) {
    const int16_t i = n0_cita(v, mes, que, cuando, detalle, NULL);
    if (i >= 0) v->nodos[i].modo = 1;
    return i;
}

int16_t n0_lectura(n0_vista_t *v, int16_t padre, const char *texto, const char *titulo,
                   int16_t pct, int16_t letra, bool menu) {
    int16_t i = nuevo(v, padre, N0_NODO_LECTURA);
    if (i >= 0) {
        v->nodos[i].a = texto;
        v->nodos[i].b = titulo;
        v->nodos[i].pagina = pct;
        v->nodos[i].sel = letra;
        v->nodos[i].modo = menu ? 1 : 0;
    }
    return i;
}

void n0_lectura_noticia(n0_vista_t *v, int16_t lectura, const char *titular, const char *detalle) {
    if (lectura < 0) return;
    v->nodos[lectura].c = titular;
    v->nodos[lectura].d = detalle;
}

int16_t n0_fila(n0_vista_t *v, int16_t padre, const char *texto, const char *secundario, n0_marca_t m) {
    int16_t i = nuevo(v, padre, N0_NODO_FILA);
    if (i >= 0) {
        v->nodos[i].a = texto;
        v->nodos[i].b = secundario;
        v->nodos[i].marca = (uint8_t)m;
    }
    return i;
}

void n0_fila_resumen(n0_vista_t *v, int16_t fila, const char *resumen) {
    if (fila >= 0 && resumen && resumen[0]) v->nodos[fila].c = resumen;
}

int16_t n0_fila_icono(n0_vista_t *v, int16_t padre, const char *icono, const char *texto, const char *secundario) {
    int16_t i = n0_fila(v, padre, texto, secundario, N0_MARCA_NINGUNA);
    if (i >= 0) v->nodos[i].d = icono;
    return i;
}

int16_t n0_fila_app(n0_vista_t *v, int16_t lista, const char *seccion, const char *icono, const char *nombre,
                    const char *subtitulo, bool puesta) {
    int16_t i = n0_fila(v, lista, nombre, subtitulo, puesta ? N0_MARCA_HECHO : N0_MARCA_NINGUNA);
    if (i >= 0) {
        v->nodos[i].c = seccion;
        v->nodos[i].d = icono;
    }
    return i;
}

int16_t n0_ficha(n0_vista_t *v, int16_t padre, const char *icono, const char *nombre, const char *subtitulo,
                 const char *texto, bool puesta, const uint8_t *captura) {
    int16_t i = nuevo(v, padre, N0_NODO_FICHA);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->a = nombre;
    n->b = subtitulo;
    n->c = texto;
    n->d = icono;
    n->marca = puesta ? N0_MARCA_HECHO : N0_MARCA_NINGUNA;
    if (captura && v->n_imagenes < N0_VISTA_IMAGENES) {
        n->sel = v->n_imagenes;
        v->imagenes[v->n_imagenes++] = captura;
    }
    return i;
}

int16_t n0_tarjeta(n0_vista_t *v, int16_t padre, const char *anverso, const char *reverso, const char *pie) {
    int16_t i = nuevo(v, padre, N0_NODO_TARJETA);
    if (i >= 0) {
        v->nodos[i].a = anverso;
        v->nodos[i].b = reverso;
        v->nodos[i].c = pie;
    }
    return i;
}

int16_t n0_nota(n0_vista_t *v, int16_t padre, const char *cifra, const char *dice, int16_t pct) {
    int16_t i = nuevo(v, padre, N0_NODO_NOTA);
    if (i >= 0) {
        v->nodos[i].a = cifra;
        v->nodos[i].b = dice;
        v->nodos[i].sel = pct;
    }
    return i;
}

int16_t n0_kv(n0_vista_t *v, int16_t padre, const char *etiqueta, const char *valor) {
    int16_t i = nuevo(v, padre, N0_NODO_KV);
    if (i >= 0) {
        v->nodos[i].a = etiqueta;
        v->nodos[i].b = valor;
    }
    return i;
}

int16_t n0_texto(n0_vista_t *v, int16_t padre, const char *contenido, int16_t pagina, int16_t paginas) {
    int16_t i = nuevo(v, padre, N0_NODO_TEXTO);
    if (i >= 0) {
        v->nodos[i].a = contenido;
        v->nodos[i].pagina = pagina;
        v->nodos[i].paginas = paginas;
    }
    return i;
}

void n0_texto_titulo(n0_vista_t *v, int16_t texto, const char *titulo) {
    if (texto >= 0) v->nodos[texto].b = titulo;
}

int16_t n0_pregunta(n0_vista_t *v, int16_t padre, const char *enunciado, int16_t sel) {
    int16_t i = nuevo(v, padre, N0_NODO_PREGUNTA);
    if (i >= 0) {
        v->nodos[i].a = enunciado;
        v->nodos[i].sel = sel;
    }
    return i;
}

void n0_pregunta_veredicto(n0_vista_t *v, int16_t pregunta, n0_marca_t m, const char *texto) {
    if (pregunta < 0) return;
    v->nodos[pregunta].marca = (uint8_t)m;
    v->nodos[pregunta].b = texto;
}

int16_t n0_vacio(n0_vista_t *v, int16_t padre, const char *que_falta, const char *que_hacer) {
    int16_t i = nuevo(v, padre, N0_NODO_VACIO);
    if (i >= 0) {
        v->nodos[i].a = que_falta;
        v->nodos[i].c = que_hacer;
    }
    return i;
}

int16_t n0_ocupado(n0_vista_t *v, int16_t padre, const char *haciendo, int16_t paso, int16_t total) {
    int16_t i = nuevo(v, padre, N0_NODO_OCUPADO);
    if (i >= 0) {
        v->nodos[i].a = haciendo;
        v->nodos[i].pagina = paso;
        v->nodos[i].paginas = total;
    }
    return i;
}

int16_t n0_error(n0_vista_t *v, int16_t padre, const char *codigo, const char *frase, const char *que_hacer) {
    int16_t i = nuevo(v, padre, N0_NODO_ERROR);
    if (i >= 0) {
        v->nodos[i].a = codigo;
        v->nodos[i].b = frase;
        v->nodos[i].c = que_hacer;
    }
    return i;
}

int16_t n0_barra(n0_vista_t *v, int16_t padre) {
    return nuevo(v, padre, N0_NODO_BARRA);
}

int16_t n0_accion(n0_vista_t *v, int16_t barra, n0_accion_t a, const char *etiqueta) {
    int16_t i = nuevo(v, barra, N0_NODO_ACCION);
    if (i >= 0) {
        v->nodos[i].accion = (uint8_t)a;
        v->nodos[i].a = etiqueta;
    }
    return i;
}

int16_t n0_entrada_nodo(n0_vista_t *v, int16_t padre, const char *etiqueta,
                        const char *texto, int16_t celda, int16_t usados, int16_t tope) {
    int16_t i = nuevo(v, padre, N0_NODO_ENTRADA);
    if (i >= 0) {
        v->nodos[i].a = etiqueta;
        v->nodos[i].b = texto;
        v->nodos[i].sel = celda;
        v->nodos[i].pagina = usados;
        v->nodos[i].paginas = tope;
    }
    return i;
}

void n0_entrada_sugiere(n0_vista_t *v, int16_t i) {
    if (i >= 0) v->nodos[i].modo = 1;
}

static bool vacio_str(const char *s) { return s == NULL || s[0] == '\0'; }

int16_t n0_pomodoro(n0_vista_t *v, int16_t padre, n0_pomo_vista_t estado, int16_t fase,
                    const char *minutos, const char *linea, int16_t queda_mil, int16_t plan_min) {
    int16_t i = nuevo(v, padre, N0_NODO_POMODORO);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->modo = (uint8_t)estado;
    n->sel = fase;
    n->a = minutos;
    n->b = linea;
    n->pagina = queda_mil;
    n->paginas = plan_min;
    return i;
}

int16_t n0_pomo_ciclo(n0_vista_t *v, int16_t pomodoro, const char *texto, int16_t hechos,
                      int16_t bloques, bool en_uno) {
    int16_t i = nuevo(v, pomodoro, N0_NODO_POMO_CICLO);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->a = texto;
    n->sel = hechos;
    n->paginas = bloques;
    n->marca = en_uno ? N0_MARCA_PENDIENTE : N0_MARCA_NINGUNA;
    return i;
}

int16_t n0_pomo_datos(n0_vista_t *v, int16_t padre, int16_t sel, const char *total,
                      const char *fecha, int16_t hechos, int16_t objetivo) {
    int16_t i = nuevo(v, padre, N0_NODO_POMO_DATOS);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->sel = sel;
    n->a = total;
    n->b = fecha;
    n->pagina = hechos;
    n->paginas = objetivo;
    return i;
}

void n0_pomo_datos_titulo(n0_vista_t *v, int16_t datos, const char *app, const char *titulo) {
    if (datos < 0 || datos >= v->n) return;
    v->nodos[datos].c = titulo;
    v->nodos[datos].d = app;
}

int16_t n0_pomo_grafica(n0_vista_t *v, int16_t datos, const char *titulo, const char *escala) {
    int16_t i = nuevo(v, datos, N0_NODO_POMO_GRAFICA);
    if (i < 0) return i;
    v->nodos[i].a = titulo;
    v->nodos[i].b = escala;
    return i;
}

int16_t n0_pomo_barra(n0_vista_t *v, int16_t datos, const char *nombre, int16_t pct, bool ahora) {
    int16_t i = nuevo(v, datos, N0_NODO_POMO_BARRA);
    if (i < 0) return i;
    n0_nodo_t *n = &v->nodos[i];
    n->a = nombre;
    n->pagina = (int16_t)(pct < 0 ? 0 : pct > 100 ? 100 : pct);
    n->marca = ahora ? N0_MARCA_PENDIENTE : N0_MARCA_NINGUNA;
    return i;
}

n0_vista_err_t n0_vista_validar(const n0_vista_t *v) {
    if (v->desbordado) return N0_VISTA_DESBORDADA;
    if (v->n == 0) return N0_VISTA_SIN_PANTALLA;
    // Dos raíces válidas: la pantalla normal y el tablero de inicio.
    if (v->nodos[0].tipo != N0_NODO_PANTALLA && v->nodos[0].tipo != N0_NODO_TABLERO)
        return N0_VISTA_SIN_PANTALLA;

    int acciones = 0;
    bool hay_atras = false;
    for (int16_t i = 0; i < v->n; i++) {
        const n0_nodo_t *n = &v->nodos[i];
        switch (n->tipo) {
            case N0_NODO_VACIO:
                // Un vacío sin "qué hacer" no es un estado vacío diseñado, es
                // una pantalla muerta.
                if (vacio_str(n->c)) return N0_VISTA_VACIO_SIN_SALIDA;
                break;
            case N0_NODO_ERROR:
                if (vacio_str(n->c)) return N0_VISTA_ERROR_SIN_SALIDA;
                break;
            case N0_NODO_ACCION:
                acciones++;
                if (n->accion == N0_ACT_ATRAS || n->accion == N0_ACT_ATRAS_LARGO) hay_atras = true;
                break;
            default:
                break;
        }
    }
    // Ninguna pantalla puede presentar cero acciones posibles.
    if (acciones == 0) return N0_VISTA_SIN_ACCIONES;
    if (!hay_atras) return N0_VISTA_SIN_VUELTA;
    return N0_VISTA_OK;
}

const char *n0_vista_err_str(n0_vista_err_t e) {
    switch (e) {
        case N0_VISTA_OK: return "ok";
        case N0_VISTA_DESBORDADA: return "el árbol pasa de 256 nodos";
        case N0_VISTA_SIN_PANTALLA: return "el árbol no empieza por una pantalla";
        case N0_VISTA_SIN_ACCIONES: return "la pantalla no ofrece ninguna acción";
        case N0_VISTA_VACIO_SIN_SALIDA: return "un estado vacío no dice qué hacer";
        case N0_VISTA_ERROR_SIN_SALIDA: return "un error no dice qué puede hacer el usuario";
        case N0_VISTA_SIN_VUELTA: return "la pantalla no tiene vuelta atrás";
    }
    return "desconocido";
}

int16_t n0_bateria(n0_vista_t *v, int16_t padre, const char *nivel, const char *dice,
                   const char *puntos) {
    int16_t i = nuevo(v, padre, N0_NODO_BATERIA);
    if (i < 0) return i;
    v->nodos[i].a = nivel;
    v->nodos[i].b = puntos;
    v->nodos[i].d = dice;
    return i;
}

void n0_bateria_dato(n0_vista_t *v, int16_t bateria, const char *nombre, const char *valor) {
    int16_t i = nuevo(v, bateria, N0_NODO_KV);
    if (i < 0) return;
    v->nodos[i].a = nombre;
    v->nodos[i].b = valor;
}

void n0_bateria_dia(n0_vista_t *v, int16_t bateria, const char *rotulo, int16_t milesimas) {
    int16_t i = nuevo(v, bateria, N0_NODO_DIA);
    if (i < 0) return;
    v->nodos[i].a = rotulo;
    v->nodos[i].pagina = milesimas;
}

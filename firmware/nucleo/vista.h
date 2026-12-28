// vista — el árbol de vista, conjunto CERRADO de nodos.
//
// Especificado en diseno/api-del-nucleo.md §5. Una app devuelve una
// DESCRIPCIÓN, nunca dibujo: de la comparación de dos árboles sale la
// diferencia de rectángulos sucios, y así no se ejecuta código de app en el
// camino crítico del refresco.
//
// Ningún nodo lleva píxeles, fuente ni color. Si los llevara, la fase visual
// quedaría decidida por omisión aquí, que es lo que la corrección 8 prohíbe.
#ifndef NITR0S_VISTA_H
#define NITR0S_VISTA_H

#include <stdbool.h>
#include <stdint.h>

#define N0_MAX_NODOS 256  // tope del árbol: acota la memoria de render (§8)

typedef enum {
    N0_NODO_PANTALLA = 0,
    N0_NODO_LISTA,
    N0_NODO_FILA,
    N0_NODO_KV,
    N0_NODO_TEXTO,
    N0_NODO_PREGUNTA,
    N0_NODO_VACIO,
    N0_NODO_OCUPADO,
    N0_NODO_ERROR,
    N0_NODO_BARRA,   // barra de acciones; su forma es decisión visual
    N0_NODO_ACCION,
    // La pantalla de inicio. NO encaja en el esquema cabecera/cuerpo/barra del
    // resto: es un tablero, con su reloj, su panel y su rejilla de apps. Por
    // eso es una RAÍZ alternativa a N0_NODO_PANTALLA y no un nodo más dentro.
    N0_NODO_TABLERO,
    N0_NODO_RELOJ,    // hora grande, lugar y fecha
    N0_NODO_TIEMPO,   // temperatura y cielo; con a=NULL sale «sin datos»
    N0_NODO_PANEL,    // caja de borde discontinuo con título, contador y pie
    N0_NODO_REJILLA,  // cuadrícula de apps; la enfocada invierte sus colores
    // ESCRIBIR. Dice QUÉ se está escribiendo, cuánto cabe y por dónde va el
    // cursor; NO dice que haya una rejilla de teclas, porque eso es cosa del
    // renderizador: en el aparato es una rejilla y en el móvil es un <input>
    // con el teclado del sistema. Es justo el caso para el que se separó el
    // árbol del dibujo.
    N0_NODO_ENTRADA,
    // Un libro de la tarjeta: portada, título y por dónde vas. Es un nodo
    // propio y no una fila con adornos porque lleva una IMAGEN, y una fila no
    // puede llevar imágenes sin que todas las listas del aparato paguen el
    // sitio.
    N0_NODO_LIBRO,
    // Una página de un libro, a pantalla entera: sin cabecera y sin botones, que
    // en una pantalla de este tamaño son seis renglones de texto. `sel` es el
    // tamaño de letra y `modo` dice si está abierto el menú del lector.
    N0_NODO_LECTURA,
    // La app Clima: el día elegido (temperatura, cielo, dibujo y título), y dentro sus
    // datos (KV con icono), sus tramos de tres horas y los días de la semana.
    N0_NODO_CLIMA,
    N0_NODO_TRAMO,  // hora, grados y dibujo; `pagina` es la probabilidad de lluvia; `modo`, si es medio día
    N0_NODO_DIA,    // «MAR 22», máxima, mínima y dibujo; `pagina`, lo mismo
    N0_NODO_POMODORO,    // el temporizador, a pantalla entera
    N0_NODO_POMO_DATOS,  // sus cuentas: dentro, las cifras (KV) y las barras
    N0_NODO_POMO_BARRA,
    N0_NODO_POMO_CICLO,
    N0_NODO_POMO_GRAFICA,
    // La batería: el nivel (`a`), qué dice de él (`d`) y la gráfica (`b`, dos cifras por punto,
    // los de autonomia.h entre 16 y su resto: de 0 a 9 y de la a en adelante). Dentro, los datos (KV) y las
    // medianoches (DIA: `a` el rótulo, `pagina` dónde cae, en milésimas).
    N0_NODO_BATERIA,
    // El horario de un día: `a` cuál es, `b` cuánto hay, `sel` el minuto de ahora (-1 si
    // no es hoy) y `pagina` de `paginas` la semana. Dentro, AHORA y los bloques.
    N0_NODO_HORARIO,
    N0_NODO_AHORA,   // `a` qué toca, `b` detalle, `c` cuánto queda; `pagina`, por dónde va
    N0_NODO_BLOQUE,  // `a` qué, `b` de qué hora a cuál, `c` dónde; de `pagina` a `paginas`
    // La semana en una rejilla. Dentro, siete DIA (`modo` a 1, el de hoy) con sus bloques.
    N0_NODO_SEMANA,
    // Un mes: `a` cuál, `b` el año, `c` el día elegido y `d` una cifra por día con cuántos
    // eventos tiene, hasta 3. `sel` es el elegido y `modo` hoy (0, no es este mes), los dos
    // desde 1; `pagina`, en qué columna cae el 1 y `paginas`, los eventos del día que no
    // salen. Dentro, los que sí.
    N0_NODO_CALENDARIO,
    N0_NODO_NOTA,  // `a` la cifra, `b` qué dice y `sel` el tanto por ciento. Dentro, KV
    N0_NODO_CITA,  // `a` qué, `b` cuándo, `c` dónde y `d` hasta cuándo
    N0_NODO_FICHA,    // una app de la App Store: ver n0_ficha
    N0_NODO_ESFERA,   // elegir una hora: `a` las horas, `b` los minutos, `c` el pie y `sel` cuál de las dos
    N0_NODO_TARJETA,  // una tarjeta de estudio: `a` el anverso, `b` el reverso y `c` el pie
} n0_nodo_tipo_t;

// Estado de una fila. Semántico, no visual: "qué significa", no "cómo se pinta".
typedef enum {
    N0_MARCA_NINGUNA = 0,
    N0_MARCA_HECHO,
    N0_MARCA_PENDIENTE,
    N0_MARCA_VENCIDO,
    N0_MARCA_SIN_ENTREGAR,
    N0_MARCA_MAL,  // la respuesta fallada de un test: una cruz
} n0_marca_t;

// Qué pasa al elegir una fila de una lista. No es una decisión visual: es lo
// que la fila SIGNIFICA, y hasta ahora no estaba dicho en ninguna parte, así
// que cada renderizador tenía que adivinarlo. En el aparato apenas se nota
// —hay un botón y su etiqueta lo dice—, pero en una pantalla táctil la
// diferencia entre "esto te lleva a otro sitio" y "esto cambia aquí mismo" es
// justo lo que el dedo necesita saber ANTES de tocar.
typedef enum {
    N0_LISTA_ABRE = 0,   // elegir una fila lleva a otra pantalla
    N0_LISTA_MARCA,      // elegir una fila cambia su estado sin ir a ningún sitio
    N0_LISTA_TITULARES,  // tarjetas altas: el texto entero y su detalle debajo
    N0_LISTA_NOCHE,      // en negro y a pantalla entera, con el estilo del Pomodoro
    N0_LISTA_APPS,       // las de la App Store. Solo se cuelgan las de esta página
} n0_lista_modo_t;

// Acciones semánticas. Una app nunca ve un código de botón: el número y la
// posición de los botones están sin confirmar (Q7), y usar códigos crudos
// congelaría un hecho de hardware sin verificar dentro de la ABI.
typedef enum {
    N0_ACT_SIGUIENTE = 0,
    N0_ACT_ANTERIOR,
    N0_ACT_ELEGIR,
    N0_ACT_ATRAS,
    N0_ACT_MENU,
    N0_ACT_1,
    N0_ACT_2,
    N0_ACT_3,
    N0_ACT_4,
    N0_ACT_ELEGIR_LARGO,
    N0_ACT_ATRAS_LARGO,
    // Sincronizar ahora, estés donde estés. Es la primera acción que NO es de
    // navegación, y por eso no la ve ninguna app: la atiende el lanzador antes
    // de repartir el evento, igual que «atrás». Una app no tiene por qué saber
    // que existe una radio para que el usuario pueda encenderla.
    //
    // Las acciones nuevas van SIEMPRE al final. El valor de cada una se
    // guarda en la NVS dentro del mapa de teclas, así que meter una en medio
    // cambia el significado de lo ya guardado sin cambiar un solo bit.
    N0_ACT_SINCRONIZAR,
    // Las dos DIRECCIONES que faltaban. SIGUIENTE y ANTERIOR mueven por el eje
    // vertical y, de fábrica, las producen las dos teclas de abajo a la
    // derecha; estas dos mueven por el horizontal, y las producen las dos
    // laterales, una a cada lado. Qué significa «a la derecha» lo decide
    // la pantalla, igual que con las otras dos: en una lista es la página
    // siguiente, y en el teclado será la columna de al lado.
    //
    // No son «página anterior» y «página siguiente» a propósito. Llamarlas así
    // habría metido la paginación —que es cómo se ve una lista— dentro del
    // nombre de una tecla, y entonces el teclado habría necesitado otras dos.
    N0_ACT_IZQUIERDA,
    N0_ACT_DERECHA,
    // Apagar. Como SINCRONIZAR, no la ve ninguna app: la atiende el lanzador.
    // Existe como acción, y no solo como el botón de encendido, por dos
    // razones. Una es que el botón de encendido de esta placa NO está
    // comprobado que el firmware pueda leerlo (diseno/botones-del-aparato.md);
    // si resulta que no, esto es la única forma de apagar desde el firmware.
    // La otra es que así se puede poner en una combinación desde Ajustes, que
    // es lo que alguien va a querer hacer de todas formas.
    N0_ACT_APAGAR,
    // Poner a punto: sincronizar Y calibrar la pantalla, en ese orden y de una
    // vez. Son las dos cosas que uno hace cuando algo «se ve raro» o «está
    // desactualizado», y hasta ahora vivían en sitios distintos: una en una
    // combinación de teclas y la otra enterrada en Ajustes. Pedido por el
    // autor el 17-12-2026, y confirmado el 20-12-2026 al mudar la combinación
    // a las dos teclas laterales: calibrar es un barrido que de todas formas
    // hay que pagar, y pagarlo con la radio encendida es pagarlo gratis.
    //
    // Calibrar al final no es casualidad: deja el cristal blanco y obliga a un
    // pintado completo, así que lo que se haya traído la sincronización ya
    // está dentro cuando se repinta.
    N0_ACT_PONER_A_PUNTO,
    N0_ACT__MAX,
} n0_accion_t;

typedef struct {
    uint8_t tipo;         // n0_nodo_tipo_t
    uint8_t marca;        // n0_marca_t, en N0_NODO_FILA
    uint8_t modo;         // n0_lista_modo_t, en N0_NODO_LISTA
    uint8_t accion;       // n0_accion_t, en N0_NODO_ACCION
    // Si está entrando corriente, en N0_NODO_TABLERO. Es un campo propio y no
    // un valor escondido en otro: los cuatro uint8_t de arriba ocupaban cuatro
    // bytes y el relleno hasta el primer int16_t se comía el quinto, así que
    // este no agranda el nodo ni un byte. Reaprovechar `marca` habría costado
    // lo mismo y habría dejado el acoplamiento escondido del que avisa el
    // comentario de abajo.
    uint8_t cargando;
    int16_t hijo;         // índice del primer hijo, -1 si no hay
    int16_t hermano;      // índice del siguiente hermano, -1 si no hay
    int16_t sel;          // índice seleccionado, en lista y pregunta
    int16_t pagina;       // página actual, en lista y texto
    int16_t paginas;      // páginas totales
    const char *a;        // texto principal / etiqueta / código de error
    const char *b;        // texto secundario / valor / frase humana
    const char *c;        // QUÉ HACER: obligatorio en vacío y en error
    // Cuarta cadena. La usa el tablero para su pie. Cuesta 1 KB sobre los 256
    // nodos y se paga a gusto: la alternativa era reaprovechar un campo libre
    // de otro nodo, que es justo el acoplamiento escondido del que avisan los
    // comentarios de este fichero.
    const char *d;
} n0_nodo_t;

// LAS PORTADAS SON TODAS DEL MISMO TAMAÑO, y lo fija el núcleo.
//
// No es pereza: quien convierte la imagen es la plataforma, que es la que
// tiene el fichero delante, y para convertirla necesita saber a qué tamaño.
// Dejarlo abierto obligaría a llevar el ancho y el alto en cada nodo y a que
// el renderizador se defendiera de una portada de 4000 píxeles.
//
// 72 × 96 son 9 bytes por fila y 864 por portada. Con cuatro libros visibles
// son 3,4 KB, que en un aparato con unas decenas de KB libres es lo máximo
// que se puede gastar en adornos.
#define N0_PORTADA_ANCHO 128
#define N0_PORTADA_ALTO 176
#define N0_PORTADA_BYTES (((N0_PORTADA_ANCHO + 7) / 8) * N0_PORTADA_ALTO)

// Cuántas imágenes caben en una pantalla. Van en un array aparte y el nodo
// guarda un índice, en vez de llevar cada nodo un puntero: un puntero en cada
// uno de los 256 nodos son 2 KB para que lo usen cuatro.
#define N0_VISTA_IMAGENES 8

// Lo que mide la captura de una ficha: media pantalla.
#define N0_CAPTURA_ANCHO 240
#define N0_CAPTURA_ALTO 400

typedef struct {
    n0_nodo_t nodos[N0_MAX_NODOS];
    int16_t n;
    bool desbordado;  // se intentó pasar del tope: el árbol no vale
    const uint8_t *imagenes[N0_VISTA_IMAGENES];
    int16_t n_imagenes;
} n0_vista_t;

void n0_vista_init(n0_vista_t *v);

// Cada constructor devuelve el índice del nodo, o -1 si se desbordó.
int16_t n0_pantalla(n0_vista_t *v, const char *titulo);
int16_t n0_lista(n0_vista_t *v, int16_t padre, int16_t sel, int16_t pagina, int16_t paginas,
                 n0_lista_modo_t modo);
// Cómo se llama lo que hay en la lista, en plural: «Artículos»,
// «Recordatorios». Lo dice la APP y no el renderizador, que es el arreglo de
// un fallo pequeño y feo: el armazón del móvil llevaba «Artículos» escrito a
// mano, así que la app de Tareas enseñaba sus recordatorios bajo un rótulo que
// hablaba de la compra. Quien sabe qué hay dentro de una lista es quien la
// llena.
//
// Opcional: sin rótulo, el renderizador decide, y una lista informativa no
// necesita ninguno.
void n0_lista_rotulo(n0_vista_t *v, int16_t lista, const char *rotulo);
// El dato que va al otro lado de la etiqueta: «PENDIENTES: 6/7». Los corchetes
// los pone el renderizador, que es quien sabe cómo se ve un dato de sistema.
// El texto no se copia: tiene que vivir lo que viva la vista.
void n0_lista_contador(n0_vista_t *v, int16_t lista, const char *contador);

// Las etiquetas de pasar página. El renderizador las reconoce y les pone su
// triángulo; con «Arriba» o «Abajo» en las mismas teclas no lo hace.
#define N0_ETQ_PAG_ANT "Ant"
#define N0_ETQ_PAG_SIG "Sig"

int16_t n0_fila(n0_vista_t *v, int16_t padre, const char *texto, const char *secundario, n0_marca_t m);
// Lo mismo con un dibujo delante, de los de iconos.h.
int16_t n0_fila_icono(n0_vista_t *v, int16_t padre, const char *icono, const char *texto, const char *secundario);
// Cómo empieza lo que dice una fila. Solo se pinta en N0_LISTA_TITULARES.
void n0_fila_resumen(n0_vista_t *v, int16_t fila, const char *resumen);
// Cómo ha ido un test: el tanto por ciento (-1, no se sabe) y qué dice de él. Dentro, KV.
int16_t n0_nota(n0_vista_t *v, int16_t padre, const char *cifra, const char *dice, int16_t pct);
// Una app en la lista de la tienda. Con `seccion` empieza una categoría. `puesta`: está en el
// inicio, y su botón dice «Abrir» en vez de «Obtener».
int16_t n0_fila_app(n0_vista_t *v, int16_t lista, const char *seccion, const char *icono, const char *nombre,
                    const char *subtitulo, bool puesta);
// Su ficha. `captura` es una pantalla suya a la mitad, de las de apps/capturas.c, o NULL. De
// lo que cuelga dentro (KV), lo primero son las novedades y lo demás, sus datos.
int16_t n0_ficha(n0_vista_t *v, int16_t padre, const char *icono, const char *nombre, const char *subtitulo,
                 const char *texto, bool puesta, const uint8_t *captura);
// Una tarjeta de estudio. Con `reverso` a NULL aún no se le ha dado la vuelta.
int16_t n0_tarjeta(n0_vista_t *v, int16_t padre, const char *anverso, const char *reverso, const char *pie);
int16_t n0_kv(n0_vista_t *v, int16_t padre, const char *etiqueta, const char *valor);
int16_t n0_texto(n0_vista_t *v, int16_t padre, const char *contenido, int16_t pagina, int16_t paginas);
// Con un título encima, que va en la primera página: ver n0_texto_pagina en render.h.
void n0_texto_titulo(n0_vista_t *v, int16_t texto, const char *titulo);
int16_t n0_pregunta(n0_vista_t *v, int16_t padre, const char *enunciado, int16_t sel);
// Ya corregida: una banda con el visto (HECHO) o la cruz (MAL) y lo que ha pasado. Con el
// texto vacío se guarda su sitio sin pintarla: así la pregunta no se mueve al contestar.
void n0_pregunta_veredicto(n0_vista_t *v, int16_t pregunta, n0_marca_t m, const char *texto);
int16_t n0_vacio(n0_vista_t *v, int16_t padre, const char *que_falta, const char *que_hacer);
int16_t n0_ocupado(n0_vista_t *v, int16_t padre, const char *haciendo, int16_t paso, int16_t total);
int16_t n0_error(n0_vista_t *v, int16_t padre, const char *codigo, const char *frase, const char *que_hacer);
// Un campo que se está escribiendo. `etiqueta` es de qué campo se trata,
// `texto` lo que lleva escrito, `celda` dónde está el cursor en la rejilla
// —un número que solo entiende el renderizador del aparato—, y `usados` y
// `tope` el contador de caracteres, que se enseña porque el tope es bajo a
// propósito y un tope invisible es una pared en la oscuridad.
int16_t n0_entrada_nodo(n0_vista_t *v, int16_t padre, const char *etiqueta,
                        const char *texto, int16_t celda, int16_t usados, int16_t tope);
// Con sitio para las palabras sugeridas encima de la rejilla, que se cuelgan como filas. La k es
// la celda N0_TECLADO_CELDAS + k.
void n0_entrada_sugiere(n0_vista_t *v, int16_t entrada);
int16_t n0_barra(n0_vista_t *v, int16_t padre);
int16_t n0_accion(n0_vista_t *v, int16_t barra, n0_accion_t a, const char *etiqueta);

// --- El tablero de inicio ----------------------------------------------------
//
// Todo lo que puede faltar se pasa como NULL, y el renderizador dibuja un hueco
// marcado en vez de inventarse un valor. Es deliberado: un aparato que enseña
// 13 °C porque alguien puso 13 en una maqueta miente, y se tarda semanas en
// descubrirlo.
int16_t n0_tablero(n0_vista_t *v, const char *marca, const char *estado,
                   const char *bateria, const char *pie);
// Cuánta batería queda, 0..100, para el dibujo de la pila. Va aparte del texto
// porque el dibujo necesita el NÚMERO: mientras solo hubo texto, la pila se
// pintaba llena en cuanto hubiera cualquier lectura, y una pila llena con un
// «12%» al lado es peor que no pintar nada. Sin llamar a esto, la pila sale
// vacía, que es lo que dice «no lo sé».
void n0_tablero_nivel(n0_vista_t *v, int16_t tablero, int16_t pct, bool cargando);
// La batería en la cabecera de una app. La pone el LANZADOR después de que la
// app pinte: es un dato del sistema, y ninguna app tiene que pedir permiso
// para leer el medidor solo porque su cabecera lo enseñe.
void n0_pantalla_bateria(n0_vista_t *v, const char *texto, int16_t pct, bool cargando);

int16_t n0_reloj_vista(n0_vista_t *v, int16_t padre, const char *hora,
                       const char *lugar, const char *fecha);
// El parte del tiempo. `icono` es el id de un dibujo de iconos.c
// —«tiempo-sol», «tiempo-nube», «tiempo-lluvia»— y va en el nodo y no se
// deduce del texto a propósito: el texto es para leer y el icono es para
// reconocer de un vistazo, y sacar el segundo del primero ataría el dibujo al
// idioma. Con NULL no se pinta icono y queda solo la temperatura.
int16_t n0_tiempo(n0_vista_t *v, int16_t padre, const char *temp, const char *cielo,
                  const char *icono);
int16_t n0_panel(n0_vista_t *v, int16_t padre, const char *titulo,
                 const char *contador, const char *pie);
// Las filas de este panel no se marcan: van sin casilla, y con su dibujo si lo tienen.
void n0_panel_sin_casillas(n0_vista_t *v, int16_t panel);
// CUÁNTAS COLUMNAS TIENE LA REJILLA. Está aquí y no en el renderizador porque
// no es un detalle de dibujo: es lo que hace que «derecha» signifique la celda
// de al lado y «abajo» la de la fila siguiente. Mientras el número vivió solo
// en render.c, el lanzador movía la selección de una en una por una lista
// plana y las teclas de izquierda y derecha no hacían NADA en el inicio.
#define N0_REJILLA_COLS 4

int16_t n0_rejilla(n0_vista_t *v, int16_t padre, const char *titulo,
                   const char *contador, int16_t sel);
// Una celda de la rejilla. Lleva el ID DE LA APP además de su nombre porque el
// icono se elige por el id: cambiarle el rótulo o el sitio no le cambia el dibujo.
// `mueve`: la elegida está cogida y se mueve ella, no el cursor. Una celda con la marca
// N0_MARCA_PENDIENTE sale apagada: es una app que en el inicio no se ve.
void n0_rejilla_mueve(n0_vista_t *v, int16_t rejilla, bool mueve);
int16_t n0_celda(n0_vista_t *v, int16_t rejilla, const char *nombre,
                 const char *id, const char *nota, n0_marca_t m);

// UN LIBRO. `portada` son N0_PORTADA_BYTES ya en un bit, o NULL si el libro no
// trae ninguna —y entonces se pinta un lomo con el título, que dice «esto es
// un libro sin portada» y no «aquí falta algo»—. `pct` es por dónde vas, 0..100.
//
// La vista NO copia la portada: guarda el puntero, así que los bits tienen que
// seguir vivos mientras se pinta. Es lo mismo que ya pasa con todas las
// cadenas de esta estructura.
int16_t n0_libro(n0_vista_t *v, int16_t padre, const char *titulo, const char *autor,
                 int16_t pct, const uint8_t *portada);

int16_t n0_bateria(n0_vista_t *v, int16_t padre, const char *nivel, const char *dice,
                   const char *puntos);
void n0_bateria_dato(n0_vista_t *v, int16_t bateria, const char *nombre, const char *valor);
void n0_bateria_dia(n0_vista_t *v, int16_t bateria, const char *rotulo, int16_t milesimas);

// UNA PÁGINA DE LIBRO. `texto` empieza donde empieza la página y trae las marcas
// de nucleo/lectura.h; `letra` es el tamaño; `menu`, si se ve el menú del lector.
int16_t n0_clima(n0_vista_t *v, int16_t padre, int16_t sel, const char *titulo,
                 const char *temp, const char *cielo, const char *icono);
// Con `icono` a NULL el dato va junto al número grande; con «» es la nota de la cabecera
// (de quién y de cuándo son los datos). `prob` es un tanto por ciento, o -1 si no se sabe.
int16_t n0_clima_dato(n0_vista_t *v, int16_t clima, const char *nombre, const char *valor,
                      const char *icono);
int16_t n0_tramo(n0_vista_t *v, int16_t clima, const char *hora, const char *temp,
                 const char *icono, int16_t prob);
// Lo que va en vez de los tramos el día que no los tiene: la mañana y la tarde.
void n0_medio_dia(n0_vista_t *v, int16_t clima, const char *cual, const char *cielo,
                  const char *icono, int16_t prob);
int16_t n0_dia(n0_vista_t *v, int16_t clima, const char *nombre, const char *max,
               const char *min, const char *icono, int16_t prob);

// EL HORARIO. Las horas van en minutos desde medianoche. `minuto` a -1 si el día no es hoy.
typedef enum { N0_BLOQUE_LUEGO = 0, N0_BLOQUE_AHORA, N0_BLOQUE_PASADO } n0_bloque_cuando_t;
int16_t n0_horario(n0_vista_t *v, int16_t padre, const char *dia, const char *cuanto,
                   int16_t minuto, int16_t semana, int16_t semanas);
// La tarjeta de arriba. `va_mil` es lo que lleva, de 0 a 1000, o -1 si ahora no toca nada.
// `luego` puede ser nulo; `luego_cuando` es «DESPUÉS 11:00».
void n0_horario_ahora_vista(n0_vista_t *v, int16_t horario, const char *que, const char *detalle,
                            const char *queda, int16_t va_mil, const char *luego_cuando,
                            const char *luego);
// Cuelga de un HORARIO o de un DIA de la semana.
int16_t n0_bloque(n0_vista_t *v, int16_t padre, const char *que, const char *horas,
                  const char *donde, int16_t ini, int16_t fin, n0_bloque_cuando_t cuando);
int16_t n0_semana(n0_vista_t *v, int16_t padre, const char *titulo, int16_t sel, int16_t semana,
                  int16_t semanas);
// `corto` es «LUN 21»; `largo`, el nombre entero para cuando está elegido.
int16_t n0_semana_dia(n0_vista_t *v, int16_t semana, const char *corto, const char *largo,
                      const char *cuanto, bool hoy);

// EL CALENDARIO. En `puntos`, una cifra por día: cuántos eventos, hasta 3, y 4 más si hay
// recordatorios. `quedan` son los del día que no se han colgado. En una cita solo
// son obligatorios `que` y `cuando`.
int16_t n0_mes(n0_vista_t *v, int16_t padre, const char *mes, const char *anyo, const char *dia,
               const char *puntos, int16_t columna, int16_t sel, int16_t hoy, int16_t quedan);
#define N0_MES_ELEGIR (-1)  // en `quedan`: es para elegir un día, y no se habla de eventos
// El reloj de elegir una hora, con agujas y con cifras. `parte`: 0, la hora; 1, los minutos.
int16_t n0_esfera_hora(n0_vista_t *v, int16_t padre, const char *horas, const char *minutos,
                       const char *pie, int16_t parte);
// Un recordatorio entre los eventos: se pinta distinto.
int16_t n0_cita_aviso(n0_vista_t *v, int16_t mes, const char *que, const char *cuando, const char *detalle);
int16_t n0_cita(n0_vista_t *v, int16_t mes, const char *que, const char *cuando, const char *donde,
                const char *hasta);

int16_t n0_lectura(n0_vista_t *v, int16_t padre, const char *texto, const char *titulo,
                   int16_t pct, int16_t letra, bool menu);
// La primera página de una noticia lleva además su cabeza.
void n0_lectura_noticia(n0_vista_t *v, int16_t lectura, const char *titular, const char *detalle);

// EL POMODORO. `minutos` ya escrito («25», o «+3» cuando se pasa); `linea` va debajo.
// `queda_mil` es lo que falta de 0 a 1000 y `plan_min` lo que dura entero, que son las
// marcas de la esfera. `fase` es la pestaña de N0_POMO_FASES.
typedef enum { N0_POMO_V_LISTO = 0, N0_POMO_V_CORRE, N0_POMO_V_PAUSA, N0_POMO_V_FIN } n0_pomo_vista_t;
int16_t n0_pomodoro(n0_vista_t *v, int16_t padre, n0_pomo_vista_t estado, int16_t fase,
                    const char *minutos, const char *linea, int16_t queda_mil, int16_t plan_min);
// Los círculos del ciclo, dentro del nodo de arriba. `en_uno`: se está en el siguiente.
int16_t n0_pomo_ciclo(n0_vista_t *v, int16_t pomodoro, const char *texto, int16_t hechos,
                      int16_t bloques, bool en_uno);
// `sel` es el periodo: hoy, semana, mes o todo. Con `objetivo` se pintan sus casillas.
#define N0_POMO_PESTANAS 4
int16_t n0_pomo_datos(n0_vista_t *v, int16_t padre, int16_t sel, const char *total,
                      const char *fecha, int16_t hechos, int16_t objetivo);
// Para las cuentas de otra cosa: de quién son, que es la barra de título de los temas que la
// tienen, y de qué. `fecha` pasa a ser qué periodo es.
void n0_pomo_datos_titulo(n0_vista_t *v, int16_t datos, const char *app, const char *titulo);
// El título de la gráfica y lo que vale su barra más alta. Va delante de las barras.
int16_t n0_pomo_grafica(n0_vista_t *v, int16_t datos, const char *titulo, const char *escala);
int16_t n0_pomo_barra(n0_vista_t *v, int16_t datos, const char *nombre, int16_t pct, bool ahora);

// Resultado de validar un árbol. El núcleo lo exige ANTES de pintar, que es lo
// que convierte el cuidado de la sección 13 del brief en algo comprobable en
// vez de en algo que cada sesión tiene que recordar.
typedef enum {
    N0_VISTA_OK = 0,
    N0_VISTA_DESBORDADA,
    N0_VISTA_SIN_PANTALLA,
    N0_VISTA_SIN_ACCIONES,   // ninguna pantalla puede presentar cero acciones
    N0_VISTA_VACIO_SIN_SALIDA,  // un vacío tiene que decir QUÉ HACER
    N0_VISTA_ERROR_SIN_SALIDA,  // y un error también
    N0_VISTA_SIN_VUELTA,        // siempre hay vuelta atrás
} n0_vista_err_t;

n0_vista_err_t n0_vista_validar(const n0_vista_t *v);
const char *n0_vista_err_str(n0_vista_err_t e);

#endif

# Las apps

Esta es la lista de apps del proyecto, y el orden es el de fábrica de la rejilla de la
pantalla principal: se lee de izquierda a derecha y de arriba abajo.

|   | App | Icono | Estado |
| - | --- | ----- | ------ |
| 1 | **Test** | birrete | Existe (`apps/tests.c`), con dos puertas: Test TAI y Test Psicología |
| 2 | **Compra** | carrito | Existe (`apps/listas.c`, id `listas`) |
| 3 | **Recordatorios** | casilla marcada | Existe (`apps/tareas.c`, id `tareas`) |
| 4 | **Noticias** | periódico | Existe (`apps/noticias.c`, id `noticias`) |
| 5 | **Horario** | el día por horas | Existe (`apps/horario.c`, id `horario`): el día hora a hora y la semana |
| 6 | **Clima** | sol tras nube | Existe (`apps/clima.c`, id `clima`): la semana que baja la Pi |
| 7 | **Ajustes** | controles | Existe (`apps/estado.c`, id `estado`) |
| 8 | **Pomodoro** | cronómetro | Existe (`apps/pomodoro.c`, id `pomodoro`); ver [Pomodoro](pomodoro.md) |
| 9 | **Libros** | libro abierto | Existe (`apps/libros.c`, id `libros`) |
| 10 | **Calendario** | calendario | Existe (`apps/calendario.c`, id `calendario`): el mes y lo de cada día |
| 11 | **App Store** | bolsa | Existe (`apps/tienda.c`, id `tienda`): poner y quitar las demás. Se abre desde Ajustes |
| 12 | **Tarjetas** | dos tarjetas | Existe (`apps/tarjetas.c`, id `tarjetas`). No sale hasta que se obtiene |
| 13 | **Notas** | hoja y lápiz | Existe (`apps/notas.c`, id `notas`). No sale hasta que se obtiene |
| 14 | **Estadísticas** | barras | Existe (`apps/estadisticas.c`, id `estadisticas`): cuánto se lee, qué se termina y todo lo demás. Se abre desde Ajustes |

**Dos son apartados de Ajustes** desde la 0.9.29, porque así lo pidió el autor: la App Store y
Estadísticas. Por dentro siguen siendo apps, con su sitio en el registro, y `en_ajustes` es lo
que las saca del inicio y de la tienda. Al cerrarlas se vuelve a Ajustes.

La lista vive en **un solo sitio**: `firmware/apps/registro.c`. De ahí salen la
pantalla de inicio, el orden de los iconos y el simulador. Antes estaba repetida y
esa clase de duplicado no falla el día que se escribe: falla meses después,
cuando una se queda atrás.

**Para escribir una nueva:** se crea su fichero y se añade **su línea** en
`registro.c`, **al final**: el orden que se elige en Ajustes se guarda por ese número (ver
[la pantalla de inicio](pantalla-de-inicio.md)). Caben 16. Y su **ficha** (`n0_ficha_t`),
que es lo que enseña la App Store: categoría, frase, texto, novedades y de dónde salen sus
datos. La captura la hace `herramientas/capturas.py` desde el simulador.

## App Store: ponerlas y quitarlas

Las apps vienen **dentro del firmware**. La tienda no baja nada: obtener una es enseñarla en
el inicio y quitarla es dejar de enseñarla. Por eso va al momento y sin wifi, y por eso
quitar no pregunta: sus datos siguen donde estaban y al volver a obtenerla se continúa.

Se pensó en que cada app se bajara suelta de la Pi y se dejó. Todas juntas ocupan menos de
2 MB en una partición de 8, y un código que se carga aparte habría que firmarlo, comprobarlo
y mantenerlo acorde con el sistema, para ahorrar un sitio que sobra.

Desde el 23-12-2026 está también en el panel web (`/apps`), con las mismas fichas: salen del
firmware con `herramientas/catalogo.py`, que hay que volver a pasar al cambiar una ficha o una
pantalla (`make catalogo` avisa). Lo que se cambia allí llega al sincronizar, y al revés.

**Ajustes** no se puede quitar: dentro está la tienda. Una app nueva puede nacer fuera
del inicio (`a_demanda` en su ficha): se anuncia en la tienda y no le mueve los iconos a nadie.

## Tarjetas: un banco de una sola opción

Un mazo es un banco de preguntas con **una sola opción** por pregunta: el enunciado es el
anverso y la opción, el reverso. Así lo que ya había sirve entero —publicarlo, bajarlo por
su hash, el planificador de repasos, los resultados del panel—. Lleva la categoría
`tarjetas`, y el servidor no deja pasar un banco de test a mazo ni al revés.

Una sesión son las que tocan hoy y las nuevas, veinte como mucho. La que no se sabe vuelve
al final hasta que se sabe, y esa segunda vuelta **no se apunta**: para el planificador
cuenta lo que se sabía al empezar, no lo que se acaba de leer.

En el panel se crean pegando una por renglón, `anverso | reverso`; también vale lo que sale
de una hoja de cálculo.

## Notas: se escriben en los dos sitios

Un texto cuyo primer renglón es el título. Lo largo se escribe en el panel; en el aparato se
leen, se crean y se les añade por el final, renglón a renglón. Lo que ya hay no se corrige
ahí: con cuatro teclas es más fácil estropearlo que arreglarlo.

Es la entidad de tipo **13**, compartida, y si los dos la cambian sin verse gana el aparato y
lo otro queda en Conflictos. Campo 1, el texto; campo 2, cuándo se tocó, en segundos y ocho
bytes. Una llega a 1 999 bytes, y entre todas 60 notas y 24 KB: en el aparato comparten
sitio con el resto del registro, y el panel y la API avisan en vez de mandar lo que no cabe.

## Horario: una semana que se repite, y días encima

Se abre por hoy. Arriba, qué toca **ahora**, cuánto le queda y qué viene después;
debajo, el día en una línea de horas donde cada cosa ocupa lo que dura. Lo pasado
sale a puntos y lo de ahora en negro. **OK** cambia a la semana entera en una
rejilla. En las dos vistas, las laterales pasan de día y el pulgar de semana.

Se escribe en el panel web o lo rellena el agente (ver
[la API](api-del-agente.md)), en dos sitios:

- **La semana**: lo que se repite cada lunes, cada martes…
- **Una fecha**: lo de ese día. Va **encima** de la semana, y donde se pisan gana la
  fecha: con clase de 9 a 11 y médico a las 10, quedan clase, médico y clase. Un
  día puede además no seguir la semana (un festivo).

La mezcla la hace la Pi (`servidor/internal/horario`) y el aparato recibe días ya
resueltos: la semana tipo y, de aquí a cuatro semanas, los que se salen de ella.
Son dos campos de **una sola** entidad del registro, como mucho 4 096 bytes cada
uno. Va por el registro y no por el canal de contenido, como las noticias, porque
el contenido se baja sin firmar y esto dice dónde va a estar alguien a cada hora.

## Calendario: el del iPhone, en tinta

Lo pidió así el autor, con una captura: el mes arriba, **un punto** bajo los días que
tienen algo (más largo cuantas más cosas) y, debajo, lo del día elegido con su hora.
Hoy va en un círculo negro y el elegido, rodeado. Por eso esta pantalla no lleva las
cajas con sombra de las demás, y sus números son de Inter.

Las laterales pasan de día y el pulgar de semana, que es una fila. **OK** salta al siguiente
día que tenga algo y, tras el último, vuelve a hoy; manteniéndolo se vuelve siempre.

Un evento dura todo el día o tiene hora, y puede ocupar varios días: el primero dice
desde qué hora, el último hasta cuál y los de en medio, todo el día. Se escriben en el
panel web o los pone el agente ([la API](api-del-agente.md)).

Viaja como el horario: una sola entidad del registro (`servidor/internal/calendario`),
en tres campos de hasta 4 096 bytes. Son unos doscientos eventos con títulos normales,
desde el mes pasado hasta dentro de un año. Si no caben, se deja antes lo ya pasado y
luego lo más lejano, y ni el aparato ni el panel hacen como que ese tramo está libre.

**Los recordatorios también salen**, desde la 0.9.28, en el día que les toca y en los que se
repitan. **Los diarios no**: llenarían el mes. Para que no se confundan con los eventos, llevan
un aro en vez del punto y una campana en vez de la inicial. En el panel, igual.

## La alarma de los recordatorios

A su hora, un recordatorio llena la pantalla con su texto, dibujado con el tema, y **no se va
hasta que se pulsa algo**. Si a esa hora hay varios, salen todos juntos. No marca nada como
hecho: solo avisa.

* **Cada tema cuenta una historia y acaba en su cartel** (`nucleo/aviso.c`):

  | Tema | Animación | Cartel |
  | --- | --- | --- |
  | nitr0S | Una campana de píxeles que da la vuelta a la pantalla a cada golpe | Tarjeta con sombra dura |
  | Limpio | Su marca crece hasta ocupar la pantalla | El texto arriba y la hora abajo |
  | Papel | Un periódico que llega girando | La primera plana, con la hora de cabecera |
  | Clásico | Un despertador que marca la hora de verdad | La ventana que se abre desde él |
  | Cupertino | Una cápsula que se despliega | La pantalla de bloqueo con sus notificaciones |
  | Windows 95 | Una ventana que deja rastro | El cuadro de diálogo sobre la cascada |
  | Outer Wilds | El sol se hincha, se encoge y estalla | La hoguera bajo el sol |
  | Abisal | Una ballena que salta de noche | La hora reflejada en el agua |
  | Vinilo | El disco sale de la funda y gira | La hora en la galleta y el texto en la funda |
  | Alhambra | Un farol que llena la pared de estrellas | La estrella de ocho y una cartela |
  | Menhir | Una cazoleta que se abre desde la luna | La piedra, con todo tallado |

* **Se lee por el recordatorio**, que es lo que hay que hacer, y no por la hora. El texto va con la
  letra más grande con la que quepan todos, y en renglones parecidos.
* **Cada estampa se distingue de la anterior desde lejos**: un refresco rápido tarda seis décimas,
  así que casi todas dan la vuelta a la pantalla entera.
* **La animación sale una vez.** Mientras el aviso sigue puesto, su reloj avanza como el del
  inicio; si ya no coincide con la del recordatorio, esa se dice junto al texto. Otro que llegue
  mientras tanto se suma y sí se anima.
* Suena también dormido o apagado, porque la hora la pone el reloj del aparato. **Apagado**, se
  anima y se vuelve a apagar con el recordatorio en la pantalla, que dice «Apagado»; ahí la hora
  es la del recordatorio, porque ya no avanza nada. Al encenderlo se da por visto.
* Los de más de un cuarto de hora de retraso no suenan, y sin una hora de fiar no suena ninguno.
* Lo escrito en el panel suena cuando el aparato ya se lo ha bajado, no antes.
* La primera tecla, si aún parpadea, solo lo para: así no se quita sin haberlo leído.

## Estadísticas: lo que se hace cada día

Empezó por «minutos al día leídos» y «libros leídos», y cuenta además páginas, enfoque del
Pomodoro, preguntas y aciertos, tarjetas, recordatorios hechos, noticias leídas y artículos
comprados. En *Ajustes › Estadísticas* se ve la semana de un vistazo y la gráfica de cada cosa por día, semana, mes o
desde siempre. El panel lo enseña todo a la vez en *Estadísticas*, por semana, mes y año.

* **Leer es pasar páginas.** Cuenta el rato entre una y la siguiente: menos de tres segundos es
  hojear y no cuenta, y más de cinco minutos es haberse ido, y cuenta uno.
* **Un libro se termina al llegar a la última página**, y volver a ella ese mes o el siguiente no
  lo apunta otra vez.
* **Se cuenta desde que se instala.** Lo leído antes no está en ninguna parte. El Pomodoro sí trae
  su último mes.

Las cuentas se guardan en el aparato (`nucleo/diario.c`) y suben al sincronizar, en una entidad
por mes con el total de cada día. Al registro solo llegan entonces, así que una semana sin wifi
no lo llena, y repetir un envío no suma dos veces.

## Dos nombres que no son el id

| Se ve | id | Por qué |
| --- | --- | --- |
| Compra | `listas` | El nombre es de la pantalla, el id es de los datos. Cambiar el id obligaría a migrar el almacén por una palabra. |
| Ajustes | `estado` | Lo que esa app enseña —batería, sincronización, reloj, último fallo— es lo que se busca al abrir los ajustes de un aparato. |

## Los iconos

Viven en `firmware/nucleo/iconos.c`, como mapas de un bit. Una app nombra el suyo y el
renderizador lo busca; si no existe, la baldosa sale solo con el nombre.

## Completados: Compra y Recordatorios se miran por los dos lados

Lo marcado como hecho deja de salir en la lista y sale en **Completados**, que
se abre manteniendo «Atrás» (en Recordatorios, después de Próximos). No es una lista nueva ni un conjunto de datos
nuevo: es el mismo, filtrado por la marca, y por eso la lógica vive en
`apps/completar.c` y las dos apps la comparten. Entre marcar y desaparecer hay
cinco segundos para arrepentirse. Lo que se decidió y por qué, incluido por qué
«Atrás» a secas sigue saliendo de la app:
[completados-y-el-margen.md](completados-y-el-margen.md).

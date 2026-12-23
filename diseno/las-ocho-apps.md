# Las apps

Esta es la lista de apps del proyecto, y el orden es el de fábrica de la rejilla de la
pantalla principal: se lee de izquierda a derecha y de arriba abajo.

|   | App | Icono | Estado |
| - | --- | ----- | ------ |
| 1 | **Test** | birrete | Existe (`apps/tests.c`), con dos puertas: Test TAI y Test Psicología |
| 2 | **Compra** | carrito | Existe (`apps/listas.c`, id `listas`) |
| 3 | **Tareas** | casilla marcada | Existe (`apps/tareas.c`, id `tareas`) |
| 4 | **Noticias** | periódico | Existe (`apps/noticias.c`, id `noticias`) |
| 5 | **Horario** | el día por horas | Existe (`apps/horario.c`, id `horario`): el día hora a hora y la semana |
| 6 | **Clima** | sol tras nube | Existe (`apps/clima.c`, id `clima`): la semana que baja la Pi |
| 7 | **Ajustes** | controles | Existe (`apps/estado.c`, id `estado`) |
| 8 | **Pomodoro** | cronómetro | Existe (`apps/pomodoro.c`, id `pomodoro`); ver [Pomodoro](pomodoro.md) |
| 9 | **Libros** | libro abierto | Existe (`apps/libros.c`, id `libros`) |
| 10 | **Calendario** | calendario | Existe (`apps/calendario.c`, id `calendario`): el mes y lo de cada día |

La lista vive en **un solo sitio**: `firmware/apps/registro.c`. De ahí salen la
pantalla de inicio, el orden de los iconos y el simulador. Antes estaba repetida y
esa clase de duplicado no falla el día que se escribe: falla meses después,
cuando una se queda atrás.

**Para escribir una nueva:** se crea su fichero y se añade **su línea** en
`registro.c`, **al final**: el orden que se elige en Ajustes se guarda por ese número (ver
[la pantalla de inicio](pantalla-de-inicio.md)). Ni la pantalla de inicio ni el icono.

## Horario: una semana que se repite, y días encima

Se abre por hoy. Arriba, qué toca **ahora**, cuánto le queda y qué viene después;
debajo, el día en una línea de horas donde cada cosa ocupa lo que dura. Lo pasado
sale a puntos y lo de ahora en negro. **OK** cambia a la semana entera en una
rejilla. En las dos vistas, el canto pasa de día y el pulgar de semana.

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

El canto pasa de día y el pulgar de semana, que es una fila. **OK** salta al siguiente
día que tenga algo y, tras el último, vuelve a hoy; manteniéndolo se vuelve siempre.

Un evento dura todo el día o tiene hora, y puede ocupar varios días: el primero dice
desde qué hora, el último hasta cuál y los de en medio, todo el día. Se escriben en el
panel web o los pone el agente ([la API](api-del-agente.md)).

Viaja como el horario: una sola entidad del registro (`servidor/internal/calendario`),
en tres campos de hasta 4 096 bytes. Son unos doscientos eventos con títulos normales,
desde el mes pasado hasta dentro de un año. Si no caben, se deja antes lo ya pasado y
luego lo más lejano, y ni el aparato ni el panel hacen como que ese tramo está libre.

## Dos nombres que no son el id

| Se ve | id | Por qué |
| --- | --- | --- |
| Compra | `listas` | El nombre es de la pantalla, el id es de los datos. Cambiar el id obligaría a migrar el almacén por una palabra. |
| Ajustes | `estado` | Lo que esa app enseña —batería, sincronización, reloj, último fallo— es lo que se busca al abrir los ajustes de un aparato. |

## Los iconos

Viven en `firmware/nucleo/iconos.c`, como mapas de un bit. Una app nombra el suyo y el
renderizador lo busca; si no existe, la baldosa sale solo con el nombre.

## Completados: Compra y Tareas se miran por los dos lados

Lo marcado como hecho deja de salir en la lista y sale en **Completados**, que
se abre manteniendo «Atrás». No es una lista nueva ni un conjunto de datos
nuevo: es el mismo, filtrado por la marca, y por eso la lógica vive en
`apps/completar.c` y las dos apps la comparten. Entre marcar y desaparecer hay
cinco segundos para arrepentirse. Lo que se decidió y por qué, incluido por qué
«Atrás» a secas sigue saliendo de la app:
[completados-y-el-margen.md](completados-y-el-margen.md).

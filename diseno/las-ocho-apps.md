# Las ocho apps

Esta es la lista de apps del proyecto, y el orden es el de la rejilla de la
pantalla principal: se lee de izquierda a derecha y de arriba abajo.

|   | App | Icono | Estado |
| - | --- | ----- | ------ |
| 1 | **Test** | birrete | Existe (`apps/tests.c`), con dos puertas: Test TAI y Test Psicología |
| 2 | **Compra** | carrito | Existe (`apps/listas.c`, id `listas`) |
| 3 | **Tareas** | casilla marcada | Existe (`apps/tareas.c`, id `tareas`) |
| 4 | **Noticias** | periódico | Existe (`apps/noticias.c`, id `noticias`) |
| 5 | **Horario** | calendario | Prevista |
| 6 | **Clima** | sol tras nube | Existe (`apps/clima.c`, id `clima`): la semana que baja la Pi |
| 7 | **Ajustes** | controles | Existe (`apps/estado.c`, id `estado`) |
| 8 | **Pomodoro** | cronómetro | Existe (`apps/pomodoro.c`, id `pomodoro`); ver [Pomodoro](pomodoro.md) |

La lista vive en **un solo sitio**: `firmware/apps/registro.c`. De ahí salen la
pantalla de inicio del aparato, la rejilla del móvil y el orden de los iconos.
Antes estaba escrita tres veces —en el wasm, en el simulador y en el guion— y
esa clase de duplicado no falla el día que se escribe: falla meses después,
cuando una se queda atrás.

## Qué es una «app prevista»

Una app de verdad, registrada como las demás, que al abrirse dice **qué va a
ser** y que **todavía no está**. Viven en `firmware/apps/prevista.c`.

No es un icono muerto. Las tres maneras de hacer esto eran:

1. Ocho iconos y que cinco no hagan nada al pulsarlos. Es una maqueta metida
   dentro de un sistema que funciona, y el aparato pasa a mentir sobre lo que
   sabe hacer.
2. Enseñar solo las que existen. Honesto, pero entonces el diseño de la
   pantalla principal no se puede ver hasta que estén las ocho, que es justo
   cuando ya no hace falta verlo.
3. Que cada una sea una app de verdad que dice lo que es. **Esta.**

No hay concepto nuevo en el lanzador: una prevista tiene los mismos ganchos, el
mismo presupuesto de reloj y el mismo sitio en la pila. Pide **cero
capacidades**, porque una app que no hace nada no necesita nada y los permisos
«para luego» son como se acaba con permisos que nadie recuerda por qué están.

**Para escribir una de verdad:** se crea su fichero y se cambia **su línea** en
`registro.c`. Ni la pantalla de inicio, ni el icono, ni el orden.

## Dos nombres que no son el id

| Se ve | id | Por qué |
| --- | --- | --- |
| Compra | `listas` | El nombre es de la pantalla, el id es de los datos. Cambiar el id obligaría a migrar el almacén por una palabra. |
| Ajustes | `estado` | Lo que esa app enseña —batería, sincronización, reloj, último fallo— es lo que se busca al abrir los ajustes de un aparato. |

## Ajustes es la única baldosa con dos destinos

En el **aparato** abre la app de estado y diagnóstico. En el **móvil** abre el
panel del armazón: identidad de esta copia, caché, versión. No son la misma
pantalla porque no son la misma cosa — los ajustes del móvil tratan del
navegador, que en el Xteink no existe.

## Los iconos

Viven en `firmware/wasm/aparato.html` como símbolos SVG (`#a-<nombre>`), y el
mapa de nombre a icono es `ICONO_APP`. Todos comparten el trazo: 1,8 px,
`stroke-linecap: square`, `stroke-linejoin: miter`, sin relleno.

La maqueta redondea las esquinas del periódico de Noticias; aquí va a escuadra,
porque el propio sistema de diseño prohíbe los radios y ocho baldosas tienen
que parecer un juego, no siete y una.

En el **aparato** no hay iconos: la misma pantalla es una lista de ocho filas
con sus nombres. Es el árbol de vista haciendo lo que tiene que hacer — una
descripción, dos renderizadores.

## Completados: Compra y Tareas se miran por los dos lados

Lo marcado como hecho deja de salir en la lista y sale en **Completados**, que
se abre manteniendo «Atrás». No es una lista nueva ni un conjunto de datos
nuevo: es el mismo, filtrado por la marca, y por eso la lógica vive en
`apps/completar.c` y las dos apps la comparten. Entre marcar y desaparecer hay
cinco segundos para arrepentirse. Lo que se decidió y por qué, incluido por qué
«Atrás» a secas sigue saliendo de la app:
[completados-y-el-margen.md](completados-y-el-margen.md).

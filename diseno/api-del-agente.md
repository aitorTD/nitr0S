# La API del agente

Por aquí escriben los **escritores de fuera**: un asistente, un script, lo que tenga un token. En los
ejemplos se llama Instinct.

Entra **como un cliente más y nunca como dependencia**:

* **Cliente más**: entra por donde entra todo el mundo —el registro de
  operaciones— y no tiene ningún privilegio. En la lista de la compra manda el
  aparato, también contra él.
* **Nunca dependencia**: si esto no existe, o se cae, el aparato y la consola
  siguen funcionando enteros. Nada del sistema espera a un agente.

---

## Por qué un token y no el HMAC del aparato

El Xteink firma cada sobre con un secreto que guarda en NVS, y lo hace porque
**el diseño no se fía del TLS**: lo termina Tailscale Funnel, no la Pi.

Pedirle eso a un asistente de fuera sería pedirle que implemente el formato de
operación y el sobre entero. Y lo que de verdad hace falta aquí es más
sencillo: saber quién escribe y poder quitarle el permiso. Un token sobre el
TLS de Funnel da las dos cosas.

Es un modelo **más débil** —quien tenga el token, escribe— y es una decisión
tomada a sabiendas. Lo que lo acota:

* Cada agente tiene **su propio `author_id`**, así que todo lo que escriba
  queda atribuido para siempre.
* **Revocar corta en el acto**, y es lo único que se puede hacer cuando un
  token se escapa.
* No puede tocar los ajustes del aparato.

## No hay un segundo camino de escritura

Esto **no acepta operaciones ya hechas**. Recibe intenciones —«añade esto»,
«marca aquello»— y las convierte en operaciones aquí dentro, igual que lleva
haciendo la consola desde el principio. El autor, el reloj lógico y la versión
de campo los pone el servidor: un agente no puede firmar en nombre de otro ni
inventarse una versión.

---

## Permisos

**Todos los tokens pueden lo mismo**: leer, añadir, editar y borrar, en todas
las apps. No se elige al dar de alta, porque no era una decisión: era un trámite
con una respuesta casi siempre igual, y el que venía marcado —solo leer— era
justo el que no sirve para lo que se da de alta un agente. Un ajuste que todo el
mundo pone en el mismo sitio no es un ajuste, es una pregunta de más.

Debajo sigue habiendo un mecanismo de ámbitos, y se queda:

| Ámbito | Qué alcanza |
| --- | --- |
| `leer` | Ver la lista y `salud`. |
| `escribir` | Y añadir y cambiar. |
| `borrar` | Y borrar. **Es el que se da a todos.** |

Se **acumulan**: cada uno incluye al anterior. Cada ruta sigue diciendo qué
ámbito pide, en la tabla de rutas y no escondido dentro de cada función, así que
la comprobación se hace igual en cada petición. Lo que desapareció es la
pregunta, no la defensa: el día que haga falta un token corto —uno de solo
leer para algo que solo mira—, el mecanismo ya está y lo que hay que añadir es
una decisión en la consola, no un sistema de permisos.

Con todos los tokens al máximo, esa comprobación no rechaza nunca. Es a
propósito: una red que no se usa sigue siendo una red, y quitarla porque hoy no
hace falta es tener que volver a tenderla el día que sí.

Quedarse corto sería **403, no 401**: el token vale, lo que no alcanza es el
permiso. Dicho así, al otro lado se sabe que reintentar no sirve.

```json
{"error": {"codigo": "SIN-AMBITO",
           "mensaje": "este token es de ámbito «escribir» y esto pide «borrar»",
           "ayuda": "se cambia dando de alta otro agente en Ajustes de la consola"}}
```

Y `salud` enseña **lo que este token puede**, con todas las rutas, los bancos
incluidos. Hay una prueba que lo ata: monta las rutas sobre un enrutador que
apunta los patrones en vez de servirlos y compara las dos listas, porque esa
grieta ya se abrió una vez —los bancos se registraron a mano y se quedaron
fuera de lo que `salud` contaba, así que se podían publicar y nadie lo decía.

## Por dónde se entra

El agente entra desde fuera, así que su puerta tiene que ser pública. Lo que no tiene que serlo es lo
demás, y por eso en internet se publican rutas sueltas y no el servidor: esta y las del aparato, por
el puerto 8443. El panel va por el 443, y abrirlo o no a internet se decide aparte. Los comandos, en
[el documento de despliegue](../despliegue/README.md#3-abrirlo-con-tailscale).

Para el agente, la URL base es entonces:

```
https://<tu-nombre>.ts.net:8443/v1/agente
```

El puerto importa: si el 443 es solo para tus dispositivos, por ahí no se llega desde fuera.

## El token

Se da de alta en **Ajustes › Escritores de fuera**: se escribe el nombre y se
da de alta. Nada más que elegir. El token se
enseña **una sola vez**: de él solo se guarda un SHA-256, así que si se pierde
no hay forma de recuperarlo y hay que hacer otro.

**Revocar** apaga el token y deja la fila. **Borrar** quita la fila, y solo se
ofrece de uno ya revocado: son dos cosas distintas y el orden importa, porque
borrar primero haría creer que se ha quitado un acceso cuando lo que se ha
quitado es el nombre.

Lo que escribió un agente borrado **sigue en el registro**. Son hechos, y un
hecho no se borra porque se borre quien lo contó. Lo que se pierde es el nombre:
la auditoría los enseña con su identificador y dice que el agente está borrado,
porque un hueco en blanco no se lee como «no se sabe», se lee como un fallo. Por
eso la lista de agentes dice cuántas escrituras lleva cada uno antes de que lo
borres.

> SHA-256 a secas, y no PBKDF2 como las contraseñas de persona. Una contraseña
> se elige con la cabeza y hay que encarecer el probarla una a una; un token de
> estos son 32 bytes de aleatoriedad, no hay diccionario que recorrer, y
> estirarlo solo costaría medio segundo de CPU en **cada** petición.

Va en cada petición:

```
Authorization: Bearer nitr0s_…
```

Un agente revocado **sigue en la lista**, marcado. Lo que escribió lleva su
identificador y hace falta poder decir de quién era.

---

## Las rutas

Todas bajo `/v1/agente/`, todas JSON.

### `GET /salud`

Lo primero que debería llamar un asistente. Dice quién es, qué puede hacer y
—esto es lo que no se puede averiguar probando sin hacer destrozos— **qué no**.

```json
{
  "agente": "Instinct",
  "author_id": 167772160,
  "puedo": ["GET    /v1/agente/items", "POST   /v1/agente/items", "…"],
  "no_puedo": {
    "ajustes del aparato": "el tema, las apps puestas, cuándo se sincroniza y lo demás los elige una persona, en el aparato o en el panel"
  },
  "ojo": "lo que escribas vive en la Pi hasta que el aparato sincronice…"
}
```

Las aplicaciones que se escriben igual —compra, recordatorios y notas— comparten
rutas y forma. Lo que cambia es la ruta y los campos:

| Aplicación | Ruta | Campos |
| --- | --- | --- |
| Lista de la compra | `/items` | `texto`, `hecho`, `lista` |
| Recordatorios | `/recordatorios` | `texto`, `hecho`, `cuando`, `repetir` |
| Notas | `/notas` | `texto`; `tocada` se lee pero no se manda |

El primer renglón de una nota es su título. Una llega a 1 999 bytes, y entre todas caben 60 y
24 KB; si no cabe, se dice y no se guarda. Al cambiar una se manda el texto entero, así que
antes hay que leerla.

`repetir` es `diario`, `semanal`, `mensual` o vacío, y necesita `cuando`: la hora de la
primera vez. Uno que se repite no se queda hecho: con `{"hecho": true}` su `cuando` pasa
a la vez siguiente, que es lo que devuelve la respuesta.

Los campos propios van agrupados en `campos`, no sueltos en la raíz, para que
añadir una app no cambie la forma de la respuesta de las otras.

`cuando` es una hora en RFC 3339. Viaja por dentro como **entero** de ocho
bytes, porque el documento del planificador fija que la aritmética con fechas
sea entera para que el C del aparato y el Go del servidor den el mismo
resultado; dos parseadores de texto distintos acaban discrepando en el borde.

### `GET /{aplicación}`

Parámetros: `?pendientes=1` para dejar fuera lo hecho, `?borrados=1` para
incluir lo borrado. Cada artículo trae `mio`, que dice si lo escribió este
agente.

### `POST /{aplicación}`

```json
{"texto": "pilas AAA", "lista": "Compra"}
{"texto": "Medicamento", "cuando": "2026-12-24T09:00:00Z"}
```

`lista` es opcional. Devuelve `201` con la `clave` del artículo, que es
`creador-número` y es lo que hace falta para editarlo después.

### `PATCH /{aplicación}/{clave}`

```json
{"texto": "pilas AAA recargables", "hecho": true}
```

Los tres campos —`texto`, `hecho`, `lista`— son opcionales, pero hay que pedir
al menos uno.

### `DELETE /{aplicación}/{clave}`

Un borrado es un **valor**, no una ausencia: se queda en el registro para
siempre, porque sin él los dos lados no convergen. Borrar lo ya borrado
devuelve `200`: el resultado es el que se pedía.

### `/noticias`

Lo que se lee en la app Noticias del aparato, sin red. Una noticia es:

| Campo | |
| --- | --- |
| `titular` | Obligatorio, hasta 160 bytes. **Es la identidad**: mandar otra vez el mismo actualiza la que hay, y si ya estaba leída lo sigue estando. |
| `contenido` | Obligatorio, hasta 12 000 bytes. El texto entero que se va a leer; un enlace no sirve. Admite Markdown sencillo: los `#` salen como títulos y lo demás se limpia. |
| `fuente` | Opcional, hasta 40 bytes: «El País». |
| `fecha` | Opcional: un día (`2026-12-24`) o una hora en RFC 3339. Sin ella, ahora. |

**Para actualizar todos los días, una sola petición.** `PUT` pone la edición de
hoy y borra lo que no venga en la lista:

```
PUT /v1/agente/noticias
[
  {"titular": "Nieva por encima de mil metros",
   "contenido": "La cota baja esta noche…",
   "fuente": "AEMET", "fecha": "2026-12-22"},
  {"titular": "…", "contenido": "…"}
]
```

| Ruta | Qué hace |
| --- | --- |
| `GET /noticias` | Las que hay, con su `clave` y si están leídas (`leida`). `?pendientes=1`, solo las no leídas. |
| `POST /noticias` | Añade una, o una lista. No borra nada. |
| `PUT /noticias` | Deja exactamente las de la lista. Pide el ámbito `borrar`. Una lista vacía se rechaza. |
| `PATCH /noticias/{clave}` | Cambia los campos que vengan. |
| `DELETE /noticias/{clave}` | Borra una. |
| `DELETE /noticias?cuales=leidas` | Borra las leídas. |
| `DELETE /noticias?cuales=todas` | Las borra todas. Sin `cuales` da `400`. |

Caben **40 noticias** y 90 000 bytes entre todas. Si no caben, `409` con
`NO-CABE` y no se cambia nada: ni se añaden unas cuantas ni se borran las viejas.

`leida` la pone el aparato al llegar a la última página, y aquí se ve después de
la sincronización siguiente.

Por dentro no son entidades sueltas como la compra. El aparato tiene sitio para
96 entidades y las borradas siguen ocupando el suyo, así que diez noticias
diarias lo llenarían en una semana. Van todas en un documento por el canal de
contenido, como un banco, con una sola entidad que dice cuál es el vigente y
cuáles se han leído.

### `/horario`

Lo que toca a cada hora. Hay una **semana** que se repite y, encima, lo que tenga
cada **fecha**: donde se pisan gana la fecha, y la clase se recorta. Así que para
rellenar un día basta con mandar lo de ese día.

| Campo | |
| --- | --- |
| `titulo` | Obligatorio, hasta 60 bytes. |
| `inicio`, `fin` | Obligatorios: `09:30`. Para acabar a medianoche, `00:00` o `24:00`. Lo que la cruza se parte en dos días. |
| `lugar` | Opcional, hasta 40 bytes. |

**Para rellenarlo todos los días, una sola petición.** Repetirla deja lo mismo:

```
PUT /v1/agente/horario/mañana
[
  {"inicio": "09:00", "fin": "10:30", "titulo": "Repaso: tema 4", "lugar": "Biblioteca"},
  {"inicio": "17:00", "fin": "17:30", "titulo": "Llamar al dentista"}
]
```

Y la semana, una vez, cuando cambie:

```
PUT /v1/agente/horario/semana
{"lunes":  [{"inicio": "09:00", "fin": "11:00", "titulo": "Estadística", "lugar": "Aula 12"}],
 "martes": []}
```

| Ruta | Qué hace |
| --- | --- |
| `GET /horario` | Los próximos siete días, ya mezclados. `?desde=2026-12-24&dias=14`, otros (hasta 31). Cada cosa dice si es `de` la `semana` o del `dia`. |
| `GET /horario/{fecha}` | Un día. La fecha es `2026-12-24`, `hoy` o `mañana`. |
| `PUT /horario/{fecha}` | Deja lo propio de ese día exactamente así. Pide el ámbito `borrar`. |
| `POST /horario/{fecha}` | Añade una cosa, o una lista, a lo que ya tuviera. |
| `DELETE /horario/{fecha}` | Quita lo propio: vuelve a ser el de la semana. |
| `GET /horario/semana` | Lo que se repite. |
| `PUT /horario/semana` | Cambia **solo los días que vengan**. Con la lista vacía, ese día se queda libre. Pide el ámbito `borrar`. |

- **Un festivo** es `PUT` con `{"bloques": [], "sin_semana": true}`. Una lista vacía
  a secas se rechaza con `LISTA-VACIA`, como en noticias.
- **Dos cosas a la vez** en la misma lista dan `409` con `SE-PISAN` y dicen cuáles.
  Caben 16 por día. Si algo no vale, no se cambia nada.
- «Hoy» y «mañana» son los de la Pi, con su hora local.
- El aparato ve esta semana y las tres siguientes; se puede escribir hasta a un año.

### `/calendario`

Eventos con fecha: un cumpleaños, un examen, unas vacaciones.

| Campo | |
| --- | --- |
| `titulo` | Obligatorio, hasta 60 bytes. |
| `dia` | Obligatorio: `2026-12-24`, `hoy` o `mañana`. |
| `hasta` | El último día, si dura varios (hasta 250). |
| `inicio`, `fin` | `10:00`. Sin `inicio` dura **todo el día**; `fin` puede faltar. Si hay `hasta`, `fin` es la hora de ese último día. |
| `lugar` | Opcional, hasta 40 bytes. |

```
POST /v1/agente/calendario
[
  {"titulo": "Examen de Estadística", "dia": "2027-01-18", "inicio": "10:00", "fin": "12:00", "lugar": "Aula magna"},
  {"titulo": "Vacaciones", "dia": "2027-01-25", "hasta": "2027-01-31"}
]
```

| Ruta | Qué hace |
| --- | --- |
| `GET /calendario` | Los eventos de los próximos 31 días, con su `id`. `?desde=2027-01-01&dias=90`, otros (hasta 366). |
| `POST /calendario` | Añade uno o una lista (hasta 200). Entran todos o ninguno. |
| `GET /calendario/{id}` | Uno. |
| `PATCH /calendario/{id}` | Cambia solo lo que venga. `"inicio": ""` le quita la hora. Cambiar `dia` lo mueve sin acortarlo. |
| `DELETE /calendario/{id}` | Lo borra. Pide el ámbito `borrar`. |

- **Repetir una petición no duplica**: un evento igual a otro devuelve el que había.
- Lo que cruza la medianoche se dice con `hasta`: de 22:00 a 02:00 es `hasta` el día
  siguiente.
- El aparato ve desde el mes pasado hasta dentro de un año.

### `POST /bancos` y `GET /bancos`

Los bancos de preguntas **no van por las rutas de arriba**, y no es un
capricho: el documento de sincronización los pone en otra clase. Son
«versionado, direccionado por hash, se reemplaza entero, **sin fusión**».
Fusionar dos versiones campo a campo daría un banco que nadie escribió, con la
pregunta 3 de una y la 7 de otra.

Así que se parte en dos: los **bytes** van al almacén de contenido y se
identifican por su hash; el **puntero** va al registro de operaciones y dice
«el banco 1001 está ahora en el hash H». Eso sí se fusiona bien, porque es un
solo campo.

El cuerpo de `POST /bancos` es el JSON del banco **tal cual** — el mismo
fichero que se pega en la consola, para que no haya dos formatos que mantener
de acuerdo. Antes de publicarse pasa por el validador, y si no pasa se
devuelve `422` con **todos** los errores, no el primero: quien tiene que
arreglar un banco de doscientas preguntas no puede hacerlo de uno en uno.

La regla es la del manifiesto §6.4 y vale igual para un agente que para la
consola: **nunca aceptar datos que el aparato rechazaría**. El banco es del
servidor, así que un dato que aquí pasara y allí no se quedaría publicado y
roto, que es peor que no publicarlo.

Un banco **nuevo necesita su categoría en la dirección**:
`POST /bancos?categoria=tai`, `?categoria=psicologia` o `?categoria=tarjetas`. Es la puerta por la que
sale en el aparato, y sin ella no sale por ninguna; por eso falta y se devuelve
`422 CATEGORIA` en vez de publicarlo. Al subir otra versión se puede omitir y
conserva la que tenía. `GET /bancos` la devuelve, junto con `vigente`: `false`
es una versión vieja que ya nadie usa.

Un **mazo de tarjetas** (`tarjetas`) es el mismo JSON con una sola opción por pregunta: el
`enunciado` es el anverso, hasta 319 bytes, y la opción el reverso, hasta 767. `correcta`
sobra.

El JSON no puede pasar de **96 KB**, que es lo que le cabe al aparato de una
vez. Uno más grande se parte en varios, cada uno con su `bank_id`. Ese número
solo distingue unos bancos de otros: puede ser cualquiera, también el 1.

Publicar lo mismo dos veces da el mismo hash y no duplica: el contenido **es**
la identidad. Y los bytes se bajan en `GET /v1/content/{hash}`, sin firma,
porque el hash es la comprobación: quien se lo baja puede verificar que lo que
recibió es lo que pidió.

---

## El tiempo

| Ruta | |
| --- | --- |
| `GET /clima` | De qué sitio es y el tiempo que hace ahora |
| `GET /clima/lugares?q=Jaén` | Los municipios que se llaman así, hasta ocho |
| `PUT /clima/lugar` | Cambia de sitio. Necesita el permiso de escribir |

La previsión es la de AEMET, así que el sitio es siempre un municipio de España. Se dice de una de
estas tres maneras:

```json
{"nombre": "Jaén"}
{"codigo": "23050"}
{"latitud": 37.77, "longitud": -3.79}
```

Con el nombre busca y se queda con el primero, el que mejor encaja o, si empatan, el más grande; los demás
vuelven en `otros_con_ese_nombre` por si no era ese. Vale en cualquiera de sus lenguas y con la provincia
detrás: «Alacant», «Villanueva de la Reina, Jaén». El código es el del INE, el que trae cada resultado de
`/clima/lugares`. Y con un punto pone el municipio más cercano.

Si a uno no se le encuentra por su nombre, `encontrado_por` dice por cuál: buscando «Torrenueva» sale
Motril, con `"encontrado_por": "Torrenueva Costa"`.

Hay un solo sitio para el aparato y el panel. El aparato lo enseña en su siguiente sincronización.
En su pantalla caben 23 octetos de nombre; uno más largo sale recortado.

---

## Lo que hay que entender para no llevarse sorpresas

**Lo que escribas vive en la Pi hasta que el aparato sincronice.** No hay forma
de despertarlo desde aquí: se conecta él cuando puede. Un artículo dictado al
reloj en casa llega al aparato en su siguiente sincronización, no antes.

**En la lista de la compra manda el aparato.** Si los dos tocáis el mismo campo
de la misma entidad, gana lo suyo y lo del agente queda en el **registro de
conflictos** de la consola. Eso no es un fallo: es la regla del brief, y es lo
que hace que el aparato sea usable sin red.

**Un rechazo siempre se explica.** Todos los errores traen `codigo` y
`mensaje`, y un campo que no existe en el cuerpo es un error, no algo que se
traga en silencio: al otro lado hay un asistente que no puede preguntar por qué
no pasó nada.

---

## Lo que todavía no se puede, y por qué

| | |
| --- | --- |
| Escribir ajustes del aparato | El tema, las apps puestas y cuándo se sincroniza los elige una persona, en el aparato o en el panel. Los demás ni salen del aparato. El lugar del tiempo sí se puede: es del servidor. |
| Crear listas | El tipo de entidad «lista» está en la tabla de propiedad pero no lo usa nadie todavía; hoy un artículo lleva el nombre de su lista en un campo. |

---

## Auditoría

**Consola › Agentes** enseña cada escritura: cuándo, quién, qué hizo, sobre qué
artículo y qué escribió. Se puede filtrar por agente.

Sale del **registro de operaciones**, que es lo único que escribe en este
sistema: no es un diario aparte que alguien pueda olvidarse de rellenar, y no
puede desincronizarse de lo que de verdad pasó.

La acción se enseña en palabras —«cambió el texto», «lo marcó como hecho»— y no
como números. Una pantalla que ponga `kind=2 field=2 value=01` no la lee nadie,
y lo que no se lee no se revisa.

Y dice también **qué fue de ello**. En la lista de la compra manda el aparato,
así que parte de lo que escriba un agente puede haber perdido; esos apuntes
salen marcados, con el valor que se quedó el sistema. Enseñar lo escrito sin
decir que perdió sería media verdad.

Un agente revocado sigue apareciendo: lo que escribió lleva su identificador y
hace falta poder decir de quién era.

---

## El criterio de aceptación del brief

> «…y un ítem escrito por Instinct que sobrevive o aparece en el registro de
> conflictos.»

Las dos mitades están probadas en `servidor/internal/agente/agente_test.go`:
lo que no choca sobrevive con su creador intacto, y lo que choca con el aparato
pierde **pero deja constancia**. Perder en silencio sería lo único inaceptable.

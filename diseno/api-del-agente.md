# La API del agente

Por aquí escriben los **escritores de fuera**. Hoy, Instinct: el asistente que
el autor ya lleva en el reloj.

El brief lo fija en una línea que marca los dos límites: «puede escribir por la
misma API, **como cliente más y nunca como dependencia**».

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
* No puede tocar los ajustes del aparato ni publicar bancos de preguntas.

## No hay un segundo camino de escritura

Esto **no acepta operaciones ya hechas**. Recibe intenciones —«añade esto»,
«marca aquello»— y las convierte en operaciones aquí dentro, igual que lleva
haciendo la consola desde el principio. El autor, el reloj lógico y la versión
de campo los pone el servidor: un agente no puede firmar en nombre de otro ni
inventarse una versión.

---

## Ámbitos

Al dar de alta un agente se elige **hasta dónde llega**. Lista cerrada, como
las capacidades del manifiesto de app: un conjunto abierto no se puede revisar
de un vistazo, y lo que no se puede revisar no protege de nada.

| Ámbito | Qué alcanza |
| --- | --- |
| `leer` | Ver la lista y `salud`. |
| `escribir` | Y añadir y cambiar. |
| `borrar` | Y borrar. |

Se **acumulan**: cada uno incluye al anterior. Las combinaciones sueltas
—borrar sin poder leer— no significan nada y solo dan sitio a equivocarse al
darlo de alta.

Cada ruta dice qué ámbito pide, en la tabla de rutas y no escondido dentro de
cada función, para que se lea de un vistazo qué puede hacer un token.

Quedarse corto es **403, no 401**: el token vale, lo que no alcanza es el
permiso. Dicho así, al otro lado se sabe que reintentar no sirve y que lo que
hace falta es otro token.

```json
{"error": {"codigo": "SIN-AMBITO",
           "mensaje": "este token es de ámbito «escribir» y esto pide «borrar»",
           "ayuda": "se cambia dando de alta otro agente en Ajustes de la consola"}}
```

Y `salud` enseña **lo que este token puede**, no la lista de rutas que existen:
un asistente que lee una ruta que luego le dan con un 403 la intentará igual.

## El token

Se da de alta en **Ajustes › Escritores de fuera**, con un nombre y un ámbito. El token se
enseña **una sola vez**: de él solo se guarda un SHA-256, así que si se pierde
no hay forma de recuperarlo y hay que hacer otro.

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
    "bancos de preguntas": "nadie puede publicarlos todavía: el canal de contenido no existe",
    "ajustes del aparato": "son del aparato; lo que escribiera aquí lo pisaría él"
  },
  "ojo": "lo que escribas vive en la Pi hasta que el aparato sincronice…"
}
```

### `GET /items`

Parámetros: `?pendientes=1` para dejar fuera lo hecho, `?borrados=1` para
incluir lo borrado. Cada artículo trae `mio`, que dice si lo escribió este
agente.

### `POST /items`

```json
{"texto": "pilas AAA", "lista": "Compra"}
```

`lista` es opcional. Devuelve `201` con la `clave` del artículo, que es
`creador-número` y es lo que hace falta para editarlo después.

### `PATCH /items/{clave}`

```json
{"texto": "pilas AAA recargables", "hecho": true}
```

Los tres campos —`texto`, `hecho`, `lista`— son opcionales, pero hay que pedir
al menos uno.

### `DELETE /items/{clave}`

Un borrado es un **valor**, no una ausencia: se queda en el registro para
siempre, porque sin él los dos lados no convergen. Borrar lo ya borrado
devuelve `200`: el resultado es el que se pedía.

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
| Publicar bancos de preguntas | **Nadie** puede: el canal de contenido no existe todavía. Ni el agente ni la consola, que solo valida el JSON. |
| Escribir ajustes del aparato | Son suyos (`owner: device`). Lo que escribiera un agente lo pisaría el aparato en la siguiente sincronización, así que ofrecerlo sería prometer algo que no pasa. |
| Recordatorios | No existe el conjunto de datos ni la app, aunque sean objetivo de v1. |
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

# nitr0sd, el servidor

Un solo programa en Go con SQLite dentro y **sin cgo**: guarda los datos, se sincroniza con el
aparato, sirve el panel web y atiende a los agentes. Está pensado para una Raspberry Pi 3, y se
compila en otro ordenador, nunca en ella.

Para instalarlo, [`despliegue/README.md`](../despliegue/README.md).

## Probarlo en tu ordenador

Con Go 1.24 o posterior, desde esta carpeta:

```sh
go run ./cmd/nitr0sd -db /tmp/nitr0s.db -add-user tu-nombre     # pide una contraseña de doce o más
go run ./cmd/nitr0sd -db /tmp/nitr0s.db                         # http://127.0.0.1:8080
```

```sh
go test ./...
go vet ./...
```

## Qué escucha

| | |
| --- | --- |
| `127.0.0.1:8080` | Todo, sin cifrar. Hacia fuera lo publica Tailscale, que pone el TLS |
| `0.0.0.0:9443` | Lo mismo con el certificado propio de la Pi, para el aparato cuando está en casa (`-listen-tls`) |

| Rutas | Para quién | Qué las protege |
| --- | --- | --- |
| `/` | El panel | Usuario, contraseña y, si se activa, verificación en dos pasos, con tope de intentos |
| `/v1/agente/…` | [Los agentes](../diseno/api-del-agente.md) | Un token por agente |
| `/v1/sync/ops`, `/v1/sync/events` | El aparato | Firma HMAC y un contador que no admite repeticiones |
| `/v1/content/{hash}` | El aparato | Nada: el nombre es el SHA-256 de lo que hay. Ahí no va nada secreto |
| `/hello`, `/update` | Quien pregunte | Nada: dicen la hora y qué versiones hay |

`/hello` y `/update` no llevan versión en la ruta y no se cambian nunca: son lo que necesita un
aparato que se haya quedado atrás para ponerse al día.

## Opciones

| | |
| --- | --- |
| `-db` | La base de datos. Por defecto, `nitr0s.db` |
| `-listen` | Por defecto, `127.0.0.1:8080` |
| `-listen-tls`, `-tls-cert`, `-tls-key` | La segunda puerta, con certificado propio |
| `-add-user <nombre>` | Crea un usuario del panel o le cambia la contraseña, y cierra sus sesiones |
| `-quitar-dos-pasos <nombre>` | Le quita la verificación en dos pasos y cierra sus sesiones, por si pierde el teléfono y los códigos |
| `-provision <n>` | Da de alta el aparato *n* con un secreto nuevo y escribe `provision.json`. Lo usa `herramientas/aprovisionar.py` |
| `-baja <n>` | Deja de aceptar al aparato *n*, por si se pierde |
| `-provision-out`, `-provision-url` | Dónde dejar ese fichero y qué dirección lleva |
| `-firmware <fichero>` | Publica una versión para el aparato; `-` la lee de la entrada estándar |
| `-copia <fichero>` | Una copia de la base sin secretos |
| `-status` | Dice qué hay dentro y sale |
| `-device-id` | De qué aparato habla el panel. Por defecto, el último que se conectó |
| `-secure-cookie` | Marca siempre la sesión como `Secure`. Entrando por HTTPS ya lo hace solo |
| `-server-id`, `-dataset` | Quién es este servidor y qué conjunto de datos acepta. No hace falta tocarlos |

## Por dentro

| `internal/` | |
| --- | --- |
| `store` | SQLite: operaciones, conflictos, usuarios, aparatos, contenido |
| `opfmt`, `merge` | El formato del registro y la fusión por campo. Hacen lo mismo, byte a byte, que `opfmt.c` y `fusion.c` |
| `wire`, `api` | El sobre firmado y las rutas del aparato |
| `consola` | El panel: páginas, temas, entrada y avisos en directo |
| `dospasos` | Los códigos de la app de autenticación, su QR y los de recuperación |
| `agente` | La API de los agentes |
| `banco`, `bancos`, `repasos` | Validar y publicar preguntas, y sus resultados |
| `calendario`, `horario`, `repetir` | Lo que tiene fecha |
| `libros` | Los EPUB y los textos que se suben, la lista de los que tiene que haber en la tarjeta y lo que el aparato dice de los que hay |
| `diario` | Lo que se hace cada día con el aparato, para las estadísticas. Solo lo lee: lo cuenta él |
| `noticias`, `notas`, `ajustes` | Lo de esas apps, y el tema, las apps puestas y cuándo se sincroniza solo |
| `tiempo`, `parte` | Baja la previsión de AEMET y la pasa al aparato |
| `bateria`, `firmware`, `versiones`, `cambios`, `unica` | La gráfica de batería, publicar una versión, lo que trajo cada una, avisar de lo nuevo y publicar lo que es una sola cosa |

**El tiempo es la previsión de AEMET**, de las dos hojas XML que publica de cada municipio: la de los siete
días y la de las horas, que llega hasta mañana. Son abiertas y no piden clave. A cambio hay que citar a AEMET
y decir de cuándo es la previsión, y eso se hace en el panel y en el aparato.

**El municipio se elige en el panel** (*Tiempo › Ubicación*) o por la API de los agentes. Se guarda en la
base de datos y, mientras nadie lo cambie, es Granada. La lista va dentro del programa
(`internal/tiempo/municipios.tsv`, que escribe `herramientas/municipios.py`): buscar en ella no pregunta a nadie.

Con el interruptor de *Ajustes › Ubicación*, el navegador manda dónde está al abrir el panel, redondeado a un
kilómetro, y la Pi pone el municipio más cercano. La posición no sale de ella, ni se guarda ni se apunta en el
registro. Elegir un municipio a mano lo desactiva. Los navegadores solo dan la ubicación por `https`.

### El panel, por dentro

Las páginas las hace Go con sus plantillas, y **todo funciona sin JavaScript**: formularios y enlaces. Encima,
`estatico/consola.js` hace que se comporte como una aplicación, sin ninguna dependencia:

* **Pide las páginas antes de que hagan falta**, al acercarse a un enlace, y las tiene en memoria mientras
  la Pi no avise por `/cambios` de que algo ha cambiado.
* **Cambia solo lo que es distinto.** No se pierden el teclado, lo desplegado ni lo que se está escribiendo.
* **Los cambios se mandan de uno en uno.** Se ven al momento y, si no se guardan, se deshacen y se dice.
* **Se abre con el armazón guardado** (`instalable.go`): el menú y el tema, sin ningún dato. Las páginas,
  con lo que hay dentro, no se guardan nunca en el navegador.

La política de contenido solo deja correr los guiones de `estatico/` y uno, el del tema, que va dentro de la
página y pasa por su huella. Un guion escrito en una plantilla no se ejecuta: tiene que ir en `consola.js`.

### Lo que hace a propósito

* **No ordena por la hora del reloj**, que en el aparato puede estar mal. Ordena por un contador.
* **No descarta nada en silencio.** Lo que pierde contra otro cambio va a *Conflictos*.
* **No distingue un aparato desconocido de una firma mala.** Los dos reciben el mismo 401, con la
  hora del servidor dentro para que el aparato pueda ponerse en hora y volver a probar.

El porqué de la sincronización está en
[su documento](../diseno/registro-de-operaciones-y-sincronizacion.md).

## Compilar para la Pi a mano

`desplegar.sh` ya lo hace. Si lo quieres aparte:

```sh
CGO_ENABLED=0 GOOS=linux GOARCH=arm64 go build -trimpath -ldflags="-s -w" -o nitr0sd-arm64 ./cmd/nitr0sd
CGO_ENABLED=0 GOOS=linux GOARCH=arm GOARM=7 go build -trimpath -ldflags="-s -w" -o nitr0sd-armv7 ./cmd/nitr0sd
```

Son unos 14 MB, sin dependencias. `modernc.org/sqlite` está fijado en la v1.34.5 porque las
siguientes piden un Go más nuevo y se lo bajarían solas la primera vez.

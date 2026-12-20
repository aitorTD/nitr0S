# El wifi desde el aparato

**Pedido el 20-12-2026**: «añadir en ajustes una opción de wifi, para encenderlo
o apagarlo y cuando entras en la opción que salga una lista con las redes wifi
que detecta el aparato, cuando le pulsas a 1 sale el teclado para escribir la
contraseña y conectarse a esa red».

## El problema que resuelve

Hasta ahora la red de casa solo se podía poner **por la consola USB**, con el
aparato enchufado a un ordenador y con el ESP-IDF cargado
(`ajustes_pedir_por_consola`). Llevarse el aparato a otro sitio —a casa de
alguien, a la biblioteca— significaba llevarse el portátil y el cable, o
quedarse sin sincronizar.

Y no es solo comodidad: la contraseña entraba tecleada en una consola serie.
Ahora entra por la pantalla, pasa por una variable y acaba en la NVS, sin tocar
el ordenador de nadie. Lo que **no** cambia es dónde vive: NVS, nunca la
tarjeta, nunca la imagen, nunca el registro de operaciones. La razón sigue
siendo el dossier F-19: el firmware de fábrica guardaba el SSID y la contraseña
en claro en una FAT que se monta en cualquier ordenador.

## Las tres pantallas

**En Ajustes** aparece una fila nueva, `Wifi`, cuyo valor a la derecha es el
nombre de la red apuntada. Saber a qué red va el aparato es media pregunta
resuelta antes de entrar.

**Al entrar** salen el interruptor, `Buscar redes` y las redes que se oyen, con
lo que hace falta para elegir una: si es la que ya está apuntada, si va a pedir
contraseña y cómo se oye. Entrar busca: es a lo que se entra.

**Al elegir una red con clave** se abre el teclado de siempre
([teclado-en-el-aparato.md](teclado-en-el-aparato.md)), con el nombre de la red
en el título. Una red abierta no abre teclado, porque no hay nada que escribir.

## Las decisiones

**No existe el estado «conectado».** Este aparato no está conectado casi nunca:
la radio se enciende para un ciclo de sincronización y se apaga al acabarlo, y
eso es lo que hace que la batería dure meses. Enseñar «conectado» sería mentir
en la pantalla. Los tres estados son **apagado**, **encendido sin red** y
**encendido con una red apuntada**, y después de entrar en una red la radio se
vuelve a apagar: lo que se quería era dejarla apuntada, no quedarse dentro.

**Apagado quiere decir apagado.** El interruptor no es una preferencia: con él
en «apagado» no se enciende la radio para nada, tampoco para sincronizar. Es el
modo avión de este aparato, y vale para dejarlo semanas en un cajón. Se mira en
`sincronizar_ahora` **antes** que al árbitro, a propósito: contarlo como un
fallo de red haría que el árbitro espaciara los reintentos cada vez más para no
hacer nada.

**Buscar y conectar solo se PIDEN.** Mirar quién hay son unos segundos y entrar
en una red hasta doce; un manejador de evento tiene cincuenta milisegundos. Es
el mismo caso que calibrar la pantalla y que convertir un `.epub`, y se resuelve
igual: la app pide, el bucle lo hace fuera del plazo y vuelve a entregar el
mismo evento. La app lo recoge entonces. En el simulador no hay bucle, así que
el guion hace de segundo reparto a mano: ahí se ve la costura.

**Una pulsación, un intento.** Lo que la app pueda volver a pedir al recoger el
resultado no se hace. Un fallo de red que se reintenta solo es la forma más
rápida que tiene este aparato de vaciar la batería.

**Después de la contraseña, un barrido completo.** La pantalla cambia entera y
un refresco rápido deja resquicios de lo anterior; y lo anterior podía ser la
contraseña del wifi escrita en grande, que es lo último que debe quedarse
marcado en un cristal de tinta electrónica.

**Diez redes como mucho**, las que mejor se oyen, deduplicadas por nombre: un
repetidor saca el mismo SSID por varios puntos y en la pantalla es una red. Las
ocultas no salen: no se puede elegir de una lista lo que no se anuncia.

**Las redes abiertas lo dicen en la fila**, con mayúsculas. Conectarse a una red
sin clave no es lo mismo que conectarse a la de casa, y el aparato no lo va a
hacer sin que se vea.

## Lo que esto obligó a arreglar por debajo

**«Atrás» no llegaba a ninguna app.** El shell la interceptaba siempre para
garantizar que hay vuelta atrás, así que en el teclado no se podía borrar una
letra —cerraba la app y tiraba lo escrito— y en el editor de teclas «Guardar»
tiraba el borrador en silencio, aunque las dos barras lo prometieran. Con una
contraseña de veinte caracteres eso no es una molestia, es que no se puede
escribir. Ahora una app puede retener atrás mientras tenga un campo abierto
(`retiene_atras`, en `app.h`), y una prueba comprueba desde fuera que ninguna se
queda con ella para siempre.

**No se podían escribir `A`, `E`, `I`, `O` ni `U`.** La cara larga de esas
celdas era la tilde. La clave de fábrica de casi cualquier router son mayúsculas
y dígitos. Se quitaron las tildes; la historia está en
[teclado-en-el-aparato.md](teclado-en-el-aparato.md).

**`red_init` se rendía sin URL de servidor.** Tenía sentido cuando lo único que
hacía la radio era sincronizar. Un aparato recién flasheado no tiene servidor
todavía, y no poder ni mirar qué redes hay por eso es dejarlo sin la pantalla
que lo arregla. Ahora lo exige `post`, que es donde la URL hace falta.

## Dónde está

| Fichero | Qué pone |
|---|---|
| `firmware/nucleo/app.h` | `n0_wifi_red_t`, `n0_wifi_estado_t` y los siete servicios |
| `firmware/apps/estado.c` | la pantalla: lista, interruptor y teclado |
| `firmware/esp32/nitr0s/main/red.c` | `red_explorar`, `red_conectar_a` |
| `firmware/esp32/nitr0s/main/ajustes.c` | `wifi_on` en NVS |
| `firmware/esp32/nitr0s/main/nitr0s.c` | los servicios y el trabajo lento del bucle |
| `firmware/sim/almacen_falso.c` | el wifi de mentira, para poder probarlo sin radio |

## Lo que falta

* **Olvidar una red.** Hoy se cambia de red entrando en otra, que es lo que se
  quiere el 99 % de las veces. Borrar la apuntada sin poner otra no tiene
  pantalla.
* **Redes ocultas y WPA3-only.** El suelo que se exige es WPA2; una red solo
  WPA3 no entraría. No se ha probado contra ninguna.
* **Empresariales (WPA2-Enterprise).** No, y no se va a: piden usuario,
  certificado y un formulario que no cabe aquí.

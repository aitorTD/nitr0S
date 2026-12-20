# El aparato se dormía a media palabra

* **Autor:** aitorTD
* **Fecha:** 20-12-2026
* **Estado:** escrito, probado y **compilado**. Pendiente de verse en el cristal.

Tres informes de uso, el mismo día, que resultaron ser **el mismo fallo**:

1. *«Cuando añado un ítem desde el aparato no se guarda, mantengo pulsado para
   guardar y vuelve a la pantalla de inicio sin guardar el elemento.»*
2. *«Cuando hace el barrido de los 4 segundos vuelve a la pantalla principal y
   borra el progreso que se estuviera haciendo.»*
3. *«Cuando estoy 4 segundos sin usarlo y ocurre el barrido, al darle a algún
   botón para usar el dispositivo no reacciona, tengo que darle otra vez.»*

El primero se atribuyó a otra cosa —el lanzador se quedaba con «Atrás», que era
verdad y estaba arreglado— y por eso el informe volvió. Los tres son esto.

## Lo que pasaba

El árbitro de sueño tenía dos números:

* el cerrojo de la entrada duraba **3 000 ms**,
* y el techo de despierto eran **15 000 ms desde el despertar**, pulsaras lo que
  pulsaras.

Un refresco del panel cuesta **602 ms medidos**. Así que tres segundos sin
pulsar son cuatro refrescos, y quince segundos de vigilia son unas
veinticinco pulsaciones **en total**. Escribir «leche» en el teclado de la
pantalla son muchas más, y pararse a mirar dónde está la siguiente letra son
más de tres segundos.

Cumplido cualquiera de los dos, el árbitro dormía. Y dormir, en este firmware,
hace tres cosas seguidas:

1. `n0_desenrollar()` desenrolla la pila de apps, o sea **cierra la app**;
2. si se debe limpieza, barre la pantalla entera —**el «barrido de los 4
   segundos»** del informe—;
3. entra en sueño profundo, que **se lleva la RAM**.

De ahí «vuelve a la pantalla principal y borra el progreso»: no es que no
guardara, es que la app se cerró con el borrador dentro.

Y de ahí también la tercera queja. Del sueño profundo se vuelve **reiniciando**,
y arrancar lleva más de un segundo. Para cuando el muestreo de botones empieza a
mirar las patas, la tecla ya está suelta: **esa pulsación se gastaba entera en
encender** y no llegaba a ninguna app.

Estos números no estaban mal elegidos: estaban elegidos para un panel que
pintara en 100 ms. Lo que los invalidó fue medir el refresco de verdad.

## El arreglo, en tres piezas

### El techo pasa a ser de inactividad

El techo existe para cazar **a quien se quedó un cerrojo**, no a quien está
usando el aparato. Una persona pulsando botones no es una fuga; es la razón de
ser de la pantalla.

Así que ahora el reloj del techo lo reinicia cada pulsación de verdad
(`n0_arbitro_actividad`, en `nucleo/arbitro.h`). Y para que eso no abra la
puerta a un aparato que no duerme nunca —que es el fallo que ese fichero existe
para impedir— hay un **techo absoluto de cinco minutos que no reinicia nada**.
Una tecla atascada en un bolso cuesta cinco minutos de vigilia, no un día.

`n0_arbitro_actividad` solo la llama la entrada de verdad. Que la llamara el
firmware por su trabajo interno —pintar, sincronizar, un temporizador—
convertiría el techo en un cerrojo eterno con otro nombre.

La contabilidad de batería pasa a usar la **vigilia** y no el tiempo desde la
última tecla, porque lo que gasta es haber estado encendido. Y
`veces_sobre_techo` se cuenta contra el absoluto: una sesión de uso normal pasa
de los quince segundos a propósito y no es culpa de nadie.

### El cerrojo de la entrada, de 3 s a 10 s, y uno solo

Diez segundos son dieciséis pulsaciones de margen para pensar, y siguen siendo
un plazo acotado que caduca solo.

De paso se arregla algo que funcionaba de casualidad: se pedía un cerrojo nuevo
por pulsación y no se soltaba nunca. Hay ocho ranuras; de la novena en adelante
`n0_cerrojo_pedir` devolvía −1, y aquello seguía en pie solo porque los
anteriores iban caducando. Ahora hay **uno** y se renueva.

### La tecla del despertar se entrega como tecla

`sueno_patas_que_despertaron()` da la máscara de patas que causó el despertar, y
`botones_encolar_despertar()` la convierte en la pulsación que fue. Se entrega
**antes del primer pintado**, no en el bucle: dejándosela al bucle se pintaría
dos veces —la pantalla de antes de la tecla y, 600 ms después, la de después—,
dos barridos para enseñar un paso.

Se entrega la acción **corta**, nunca la larga: lo único que se sabe es qué pata
causó el despertar, no cuánto se mantuvo, y las largas de este aparato borran y
guardan. De un **apagado** no se entrega nada: de ahí solo se vuelve manteniendo
el botón de encendido, y encender no es una orden para la app que haya debajo.

## Lo que lo sostiene

En `pruebas/test_arbitro.c`, y son pruebas del invariante, no del arreglo:

* `test_pulsar_aplaza_el_techo` — pulsar a un segundo del techo lo reinicia, y
  dejar de pulsar lo vuelve a cumplir.
* `test_pulsar_sin_parar_no_hace_eterno_el_despertar` — señal de vida cada
  segundo para siempre: se duerme igual, dentro del techo absoluto, con la
  vigilia entera apuntada.
* `test_una_sesion_normal_no_cuenta_como_sobre_el_techo` — treinta segundos de
  uso no son el fallo de nadie.

Deshaciendo el reinicio del reloj, las tres fallan y además fallan quince de las
treinta pulsaciones de la tercera. La exhaustiva de 4 000 secuencias sigue
pasando sin cambios, porque no inyecta actividad: ahí el techo de inactividad se
comporta igual que el viejo.

## Segunda vuelta: no bastaba (20-12-2026, más tarde)

Con los diez segundos y el techo de inactividad puestos, el informe volvió:
*«estaba intentando escribir la contraseña de una red wifi y he perdido el
progreso a la mitad»*, y *«los barridos ahora mismo molestan más que aportan,
no son funcionales»*.

Tenía razón, y el error fue de fondo: **estirar el plazo no arregla una tarea
que no se puede interrumpir, solo la hace fallar más tarde.** Una contraseña son
veinte caracteres cazados de uno en uno en un teclado de pantalla con un
refresco de 602 ms, y pararse a buscar la siguiente pasa de diez segundos sin
esfuerzo. Diez, veinte o treinta: la cuenta siempre se puede agotar a mitad de
palabra.

### El árbitro aprende qué es «a medias»

`n0_arbitro_sin_interrumpir(a, si)`. Mientras está puesto, el techo de
inactividad no se cumple y el árbitro no duerme aunque no haya ningún cerrojo
vivo. Lo único que lo vence es el techo absoluto.

La diferencia con un cerrojo es la que importa, y por eso no se reutilizó uno:

* un **cerrojo** dice *«tengo trabajo que hacer»*, y el techo de inactividad lo
  tumba a los quince segundos porque un cerrojo olvidado es indistinguible de
  uno vivo;
* esto dice otra cosa: *«si duermes ahora, se PIERDE algo que la persona ya ha
  hecho»*. Eso no deja de ser verdad porque nadie pulse.

Y lo que lo hace seguro es **de dónde sale**: no de una decisión que alguien
pueda olvidarse de deshacer, sino de **lo que hay en la pantalla**. En cada
pintado se recorre el árbol de vista buscando un `N0_NODO_ENTRADA`; si lo hay,
se pone, y si deja de haberlo, se quita. No existe el caso de «se quedó puesto
para siempre», y el orden de `n0_arbitro_evaluar` —absoluto, luego esto, luego
inactividad, luego cerrojos— está escrito como una jerarquía de quién manda
sobre quién precisamente para que se lea así.

### Y el barrido se va al único sitio donde no estorba

Es la tercera vez que este barrido se mueve, y van tres informes que dicen lo
mismo con palabras distintas: «la pantalla entera invierte colores y se pierde
esa pulsación», «el barrido vuelve a la pantalla principal y borra el
progreso», «los barridos molestan más que aportan».

Moverlo del tope al reposo no bastó, porque **seis segundos quieto no quiere
decir que hayas terminado**. Así que se ha quitado el barrido de reposo entero.
El único momento en que limpiar no interrumpe a nadie es **justo antes de
dormir**: nadie está pulsando, la pantalla se va a quedar quieta un buen rato, y
la deuda de `rapidos` vive en memoria RTC, así que no se pierde por esperar. Ese
barrido ya existía y ahora es el único ordinario; de red de seguridad queda el
tope `RAPIDOS_SEGUIDOS` para quien navega sin parar y nunca llega a dormirse.

Con un campo de texto abierto tampoco repinta el reloj. Una hora un minuto vieja
mientras escribes una contraseña no le importa a nadie; un refresco de 602 ms en
medio, o el barrido de 1339 ms que toca cada treinta tics, sí.

### Lo que lo sostiene

`test_sin_interrumpir_no_vence_al_absoluto` y
`test_sin_interrumpir_no_se_hereda`, en `pruebas/test_arbitro.c`: con el campo
abierto no se duerme por inactividad ni por falta de cerrojos, pero el techo
absoluto manda igual; al cerrarse el campo el techo vuelve a valer en el acto; y
un despertar nuevo no hereda la bandera.

### Un fallo de la red de seguridad, de paso

`ESP_LOGI(ETQ, cond ? "a" : "b")` pasó el comprobador de sintaxis y reventó la
compilación de verdad: los `ESP_LOGx` son macros que **concatenan** el formato,
así que el primer argumento tiene que ser un literal. La cabecera de mentira lo
dejaba colar porque allí era un `printf` normal. Ahora pega un `""` delante,
reproduce la concatenación y lo caza donde se escribe. Comprobado metiendo el
error a mano en otro fichero.

## El reloj, y por qué no se ha arreglado

Informe del 20-12-2026: *«en el aparato son las 20:51 y realmente son las 20:35,
si le doy un solo click al botón de apagar adelanta o retrasa 1 minuto».*

Dormido, la hora la lleva el temporizador RTC con el **oscilador RC interno**
(`CONFIG_RTC_CLK_SRC_INT_RC`, calibrado con 1024 ciclos al arrancar). Ese
oscilador se mueve con la temperatura, y esa es la hipótesis obvia. Pero las
cuentas no cuadran del todo: 16 minutos sobre unas tres horas y media son un 7 %
de error, y eso es **más** que la tolerancia sin calibrar del RC. O sea que puede
haber además una cuenta mal hecha, y no se sabe cuál.

Así que **no se ha corregido nada**. Una corrección inventada encima de un error
que nadie ha medido es peor que el error, porque lo esconde.

### Dónde se puede medir, y dónde no

El primer intento fue apuntar la hora justo antes de dormirse y justo al
despertar. **No sirve, y el motivo es bonito:** con el cable puesto el aparato no
duerme —a propósito, para que el puerto serie no desaparezca a mitad de un
flasheo—, así que un registro tomado alrededor del sueño es un registro que
nunca se imprime con alguien delante. Se escribió y se quitó en el acto; queda el
comentario en su sitio para que no se vuelva a intentar.

La medida buena está en `reloj.c`, al **recibir la hora del servidor**: cuántos
segundos le sobraban al reloj del aparato y sobre cuánto tiempo, en ppm. Esa es
la única referencia que existe, porque un reloj no puede medir su propio error, y
se puede leer por consola porque **sincronizar sí funciona con el cable puesto**.
`g_puesta_en_s` vive en memoria RTC, así que el lapso cuenta aunque por medio
haya habido veinte sueños.

Para tomarla: usar el aparato unas horas sin cable, enchufarlo al ordenador,
abrir la consola y pulsar los dos botones laterales.

### Y SNTP, que estaba descartado y vuelve

`reloj.h` decía que no hacía falta: *«sale gratis, el servidor del proyecto la
manda en cada sincronización, así que no hace falta ni SNTP ni otro agujero en
el cortafuegos»*. El argumento era bueno. **La premisa era falsa**: el aparato
no sincroniza solo, y con la Pi en casa y su dueño en Jaén puede pasar días sin
ver una cabecera `Date`. No se puede sincronizar desde otra red —la Pi vive en
una dirección local y su certificado solo cubre los nombres de casa—, así que el
reloj no tenía ninguna forma de corregirse.

Pedido y concedido el 20-12-2026: con cualquier red que tenga internet, la hora
se pone sola, una vez por despertar, en cuanto hay IP. Cuatro segundos de tope y
**no falla nada si no contesta**: la hora de antes se queda y la sincronización
sigue. Una hora es una comodidad, no un requisito, y bloquear la pantalla por
ella sería pagarla con lo único que de verdad se nota.

Lo que cuesta, dicho sin adornos y sabiéndolo el autor: **el aparato habla con
un servidor de hora público**, o sea un sitio más al que se conecta. No va
firmado —SNTP no lo va— y lo peor que puede hacer quien lo falsifique es enseñar
una hora equivocada, que es el mismo riesgo que ya se aceptaba con la cabecera
`Date`, que también viaja fuera del sobre con HMAC.

La cabecera `Date` sigue siendo la hora **buena**, la del servidor del proyecto;
SNTP es la de respaldo. Y las dos pasan por el mismo `anotar_deriva()`, que dice
de cuál viene: si las dos dieran derivas distintas, el problema no sería el
reloj.

### El reloj, y la causa que resultó no ser la que se decía

Arriba quedó escrito que el reloj se iba por el oscilador RC mientras el aparato
duerme. **Medido el 20-12-2026, es falso.** Con el cable puesto el aparato no
duerme ni una vez, y aun así cuatro reinicios con siete segundos entre uno y otro
dieron la hora a +366 s, +387 s, +374 s y +398 s de la real, y en uno de los pasos
fue hacia **atrás** trece segundos. Ninguna deriva va hacia atrás, y ganar seis
minutos en seis no es un oscilador: es un error del cien por cien.

La causa está en cómo compone ESP-IDF la hora de pared
(`esp_timer/src/system_time.c`):

```c
s_correction_us = esp_rtc_get_time_us() - g_startup_time - esp_timer_impl_get_time();
```

En **cada arranque** la hora se vuelve a anclar a `esp_rtc_get_time_us()`, que es
el tiempo acumulado desde el primer encendido contado con el RC. O sea que las
horas que el aparato pasa despierto —contadas bien, con el cristal de 40 MHz— se
tiran al arrancar y se sustituyen por lo que el RC cree que duraron. El error no
crece despacio: **salta al encender**, con el tamaño del error del RC sobre todo
el tiempo transcurrido. De ahí los dieciséis minutos tras un día de encendidos, y
de ahí que «un clic al botón de apagar adelanta o retrasa un minuto».

No es un fallo de ESP-IDF. Es razonable: el RTC es lo único que cuenta mientras
el chip está apagado. Lo que no vale es que mida también lo que el cristal ya
había medido mejor.

**El arreglo no necesita red**, que es como se pidió. La hora se ancla aparte: en
memoria RTC va la pareja (hora de pared, contador del RTC en ese instante), se
refresca cada cinco segundos de vigilia y justo antes de dormir, y al arrancar se
repone sumando **solo el hueco** desde la última ancla. El RC pasa de medir días a
medir el rato que el aparato no pudo contar. Su error deja de acumularse, que es
lo que lo hacía intolerable.

Comprobado en el aparato, apagando y encendiendo con el botón:

```
I (1994) nitr0s: encendido a propósito
I (3874) reloj: hora repuesta del ancla: 1797803711 (ESP-IDF traía 1797803711,
                o sea 0 s de salto); hueco de 47 s medido con el RC
```

**Y una trampa de medición que costó dos intentos, por si vuelve a hacer falta:**
reiniciar por el cable es `rst:0x15 (USB_UART_CHIP_RESET)` y **borra la memoria
RTC**, o sea el ancla. Medir el ancla reiniciando así es destruir lo que se mide:
salía `sin ancla` cinco veces seguidas. La única línea que dice la hora sale en el
arranque, así que hay que **escuchar** un apagado y encendido de verdad, no
provocar uno.

Los «0 s de salto» de ahí arriba tampoco son todavía la prueba del ahorro: grabar
por OTA hace que ESP-IDF ponga a cero su memoria de retención, así que el
acumulado empezaba de nuevo y no había salto que evitar. Ese número es ahora el
instrumento: crecerá con las horas de uso, y lo que mida es exactamente lo que el
firmware viejo se tragaba sin enterarse.

## Lo que falta

* **Verlo en el aparato.** Hay que grabar con cable y probar sin cable, porque
  con el cable puesto el aparato no duerme a propósito (la ventana del puerto
  serie desaparece al dormirse).
* **Pasados los cinco minutos del techo absoluto, con un campo abierto, se
  duerme igual y el borrador se pierde.** Es el único agujero que queda y es
  deliberado: el techo absoluto es lo que sostiene el invariante, así que no se
  negocia. Taparlo del todo es guardar el borrador en memoria RTC y restaurarlo
  al despertar, que es trabajo de otro día.
* **Pasados los cinco minutos del techo absoluto** se duerme en medio de lo que
  estuvieras haciendo, con la app cerrada. Es el caso raro, pero existe y es el
  mismo agujero que el anterior.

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

## Lo que falta

* **Verlo en el aparato.** Hay que grabar con cable y probar sin cable, porque
  con el cable puesto el aparato no duerme a propósito (la ventana del puerto
  serie desaparece al dormirse).
* **Una pausa de más de diez segundos a media palabra sigue perdiendo el
  borrador.** El dato no se pierde —lo guardado está guardado— pero lo tecleado
  y sin guardar vive en la RAM, y el sueño profundo se la lleva. Arreglarlo de
  verdad es guardar el borrador, no estirar más el plazo.
* **Pasados los cinco minutos del techo absoluto** se duerme en medio de lo que
  estuvieras haciendo, con la app cerrada. Es el caso raro, pero existe y es el
  mismo agujero que el anterior.

# Completados, y los cinco segundos para arrepentirse

* **Autor:** aitorTD
* **Fecha:** 20-12-2026
* **Estado:** escrito y probado en el ordenador. **Sin ver en el aparato.**

Pedido así: *«cuando marque algo como hecho debería irse a otra lista que sea
completados, que se acceda manteniendo pulsado algún botón, así cuando quito
elementos de la compra o de los recordatorios se va limpiando la lista. Que
cuando se complete haya un retardo de 5 segundos por si lo he marcado sin
querer, y si no se cancela el haberlo marcado que se vaya a esa lista de
completados.»*

## No hay lista nueva

«Completados» no es un sitio donde se guarde nada. Es **la misma lista mirada
por el otro lado**: el mismo conjunto de datos, filtrado por la marca. Lo
pendiente es lo que no está marcado y lo completado es lo que sí.

Esa decisión se lleva por delante casi todo el trabajo que parecía haber. No
hay conjunto nuevo que declarar, ni migración, ni fusión propia, ni la
posibilidad de que las dos mitades se contradigan. Devolver algo a la lista es
quitarle la marca, no moverlo de sitio. Y la consola, el agente y la
sincronización siguen viendo exactamente lo que veían: una lista con sus
marcas.

Vale igual para Compra y para Tareas, y por eso la lógica vive en un sitio
solo, `apps/completar.c`, y las dos apps la usan.

## El margen: lo que se retrasa no es la escritura

Marcar **escribe en el acto**. Un dato que espera cinco segundos en memoria es
un dato que se pierde si el aparato se duerme, se apaga o se queda sin batería
en medio, y esta es una lista de la compra: lo que se marca en el súper tiene
que estar marcado aunque el aparato se apague en el bolsillo dos segundos
después.

Lo que se retrasa es que la fila **desaparezca de la lista**. Durante el
margen sigue ahí, con su marca puesta, y la barra cambia «Marcar» por
«Deshacer»: la misma tecla que la marcó la devuelve. Cumplido el plazo, deja
de salir aquí y sale en Completados.

Solo hay **un** margen a la vez. Marcar otra cosa cierra el de la anterior,
que es lo que uno espera: el arrepentimiento es sobre lo último que has hecho.

Y hay una consecuencia que costó una captura descubrir: al cerrarse un margen
desaparece una fila, así que **todo lo de debajo sube un puesto**. El cursor
no puede quedarse en su número —acabaría encima de otra cosa, y la pulsación
siguiente marcaría lo que no era—, así que sigue a la fila sobre la que
actuaste.

## Lo que se repite no se completa: pasa a la siguiente

Un recordatorio puede repetirse **cada día, cada semana o cada mes**. Al marcarlo no
se va a Completados: su hora pasa a la siguiente vez que esté por venir. Durante el
margen sale tachado y con la hora nueva, y «Deshacer» le devuelve la que tenía.

- La cuenta es de calendario y en hora de aquí: las nueve son las nueve aunque esa
  noche cambie la hora. Si lleva días olvidado, no hay que marcarlo uno a uno.
- Un mensual del **31** cae en 28 en febrero y en marzo vuelve al 31: el día pedido
  se guarda aparte, en el campo 5, junto al modo.
- La echan igual el aparato (`nucleo/repetir.c`) y la Pi (`internal/repetir`), con los
  mismos casos de prueba, por si se completa en los dos sitios sin verse.
- Se elige en el panel web o por la API. En el aparato se ve y se completa.

## Cómo se llega, y por qué atrás no vuelve

* **Mantener «Atrás»** alterna entre las dos listas. Es el único botón largo
  libre: el mapa de fábrica solo tiene dos, y el otro —mantener «Elegir»— es
  añadir.
* **«Atrás» a secas sale de la app**, se esté en la lista que se esté.

Lo segundo parece un descuido y es justo lo contrario. El brief exige que
siempre haya vuelta atrás, y `test_nadie_se_queda_con_atras_para_siempre` lo
comprueba desde fuera dándole a cada app seis «atrás» alternando la corta y la
larga. Una pantalla que se queda con la corta para volver a otra suya convierte
esa alternancia en un bucle infinito: es exactamente el laberinto que el
invariante prohíbe, y la prueba lo encontró al primer intento.

En la barra pone **«Hechos»** y no «Completados» porque la barra son cuatro
huecos en 480 px y la palabra larga sale cortada —se vio en la captura:
«·Completa…»—. Una etiqueta a medias no dice qué hace el botón. La pantalla a
la que lleva sí se titula «Completados», que es donde hay sitio.

## La pieza que faltaba en el núcleo: `avisar_en`

Para que el margen exista hacía falta algo que no había: que una app pueda
pedir **«vuelve a llamarme dentro de N milisegundos»**. Es el servicio
`avisar_en` y el evento `N0_EV_PLAZO`, en `nucleo/app.h`.

Quien lo implementa tiene dos obligaciones, y la segunda es la que lo hace
servir de algo:

1. Entregar el evento cuando toque.
2. **Mantener el aparato despierto hasta entonces**, pidiendo un cerrojo al
   árbitro. Sin esto el árbitro duerme el aparato a los pocos segundos de la
   última tecla —que es exactamente el caso que nos ocupa— y el plazo no se
   cumple nunca.

Y una prohibición: el cerrojo caduca, como todos los del árbitro. El plazo se
acota a diez segundos y el cerrojo se pide por medio segundo más. Un cerrojo
eterno es un aparato que no duerme, y «se quedó sin batería en el bolsillo» es
el fallo más caro que puede tener esto.

El plazo se mira en el bucle principal y no con un temporizador aparte: lo que
hay que hacer al cumplirse es entregar un evento y repintar, y las dos cosas
son del hilo del bucle. Un temporizador que las hiciera desde otro estaría
pintando mientras el bucle pinta.

**Si el plazo no llega nunca** —no hay servicio, como en el navegador, o el
aparato se durmió antes— la fila se va antes de tiempo y se recupera desde
Completados, que es adonde iba de todas formas. Ningún camino pierde el dato,
y eso es lo que permite que el servicio sea opcional.

## Lo que lo sostiene

En `pruebas/test_nucleo.c`:

* `test_lo_marcado_se_va_a_completados_tras_su_margen` — la cadena entera:
  marcar escribe ya, la fila sigue saliendo, la barra ofrece deshacerlo, la
  misma tecla lo deshace, cumplido el plazo desaparece de una lista y aparece
  en la otra, y desde allí se devuelve.
* `test_sin_plazo_lo_marcado_se_va_en_el_acto` — el caso sin servicio.
* `test_nadie_se_queda_con_atras_para_siempre` — el invariante de salida, que
  es lo que decidió cómo se navega entre las dos listas.

Y en el guion del simulador, los fotogramas 05 a 08: el margen puesto, el
margen cumplido, Completados y la vuelta.

## Lo que falta

* **Verlo en el aparato.** Nada de esto se ha visto en el cristal.
* **Completados no se pagina más allá de 24 filas**, que es el tope de filas
  que una de estas apps tiene en memoria. Con el tiempo esa lista crece y la
  de pendientes no: cuando empiece a notarse hará falta una poda, y la poda
  es una conversación sobre borrar de verdad, que no es esta.
* **El margen no se ve correr.** La fila dice que está marcada y la barra dice
  que se puede deshacer, pero no hay cuenta atrás en pantalla. Pintar un
  número que baja cada segundo en tinta electrónica son cinco refrescos
  seguidos para no decir nada que no se sepa.

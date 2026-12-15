# Cabeceras de mentira

Lo justo de ESP-IDF para que `cc -fsyntax-only` lea `diagnostico.c` sin tener
ESP-IDF instalado.

**No sirven para compilar nada que funcione**, y no lo pretenden. Sirven para
una cosa concreta: que una errata no llegue al aparato.

El diagnóstico solo se compila de verdad en el Mac del autor, con el entorno
de ESP-IDF cargado. El resto del trabajo pasa en un contenedor sin ESP-IDF, y
sin esto cualquier cambio en el diagnóstico salía de ahí sin que nadie lo
hubiera leído más que con los ojos. El 15 de diciembre eso costó dos viajes al
aparato por cosas que un compilador caza en un segundo.

Las firmas se copiaron de las cabeceras de ESP-IDF v6.1. Si alguna se queda
vieja, la comprobación fallará con un error raro: eso es ruido, no un hallazgo
sobre el aparato. Lo que SÍ caza es lo que tiene que cazar: puntos y comas,
llaves, nombres de variable, tipos que no cuadran, parámetros de más o de
menos.

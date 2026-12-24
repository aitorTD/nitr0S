# Cabeceras de mentira

Lo justo de ESP-IDF para leer el firmware con un compilador normal, sin tener ESP-IDF. Se usan en
dos sitios:

- `../comprobar-sintaxis.sh`, que mira si cada fichero es C válido y si las llamadas cuadran.
- `make botones` y `make epub`, que compilan esos dos módulos de verdad para probarlos en el
  ordenador.

**No sirven para grabar nada.** Las firmas están copiadas de ESP-IDF v6.1. Si alguna se queda vieja,
la comprobación fallará con un error raro que no dice nada del aparato: se corrige aquí.

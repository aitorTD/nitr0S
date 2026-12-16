// version — la versión de nitr0S, en un solo sitio y puesta por quien compila.
//
// No se escribe a mano aquí: la ponen los dos sistemas de compilación con
// -DNITR0S_VERSION, sacándola de git. Lo que hay aquí es solo el valor de
// emergencia para que un `cc fichero.c` suelto compile.
//
// El formato es `MAYOR.MENOR.PARCHE+<hash corto>`, y el hash no es adorno: es
// lo único que contesta «¿qué tiene grabado el aparato?» cuando el aparato
// está delante y la respuesta importa. Sale en la pantalla de apagado, que es
// la pantalla que se queda puesta cuando el aparato no hace nada, así que la
// pregunta se contesta mirándolo.
#ifndef NITR0S_VERSION_H
#define NITR0S_VERSION_H

#ifndef NITR0S_VERSION
#define NITR0S_VERSION "0.1.0+sin-git"
#endif

#endif

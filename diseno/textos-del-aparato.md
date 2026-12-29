# Los textos del aparato

<!-- Hecho por herramientas/textos.py: no se toca a mano. -->

Los 807 textos que puede enseñar el firmware, sacados del código con
`python3 herramientas/textos.py`. No se corrige aquí: se corrige en el fichero y la línea que
dice «Dónde», dentro de `firmware/`, y se vuelve a sacar.

`%s`, `%d` y parecidos son huecos: ahí va un nombre, un número o una hora. `⏎` es un salto de
renglón. Los temas nitr0S, Papel, Clásico y Outer Wilds pasan algunos rótulos a mayúsculas. Las
notas de cada versión no están aquí: se escriben en `servidor/internal/versiones/versiones.json`.
Tampoco los códigos de error (`APP-04`, `STORE-01`…), que salen tal cual, ni lo que solo se ve por
el cable.

## Inicio y pantallas comunes

| Texto | Dónde |
|---|---|
| OK | nucleo/lanzador.c:26 |
| «%s» se ha cerrado por un error (%s). | nucleo/lanzador.c:433 |
| Error | nucleo/lanzador.c:435 |
| Ábrela de nuevo. Si el error se repite, la aplicación se desactivará. | nucleo/lanzador.c:436 |
| Inicio | nucleo/lanzador.c:438 |
| AHORA MISMO | nucleo/lanzador.c:458 |
| HACE %d MIN | nucleo/lanzador.c:459 |
| HACE %d H | nucleo/lanzador.c:460 |
| HACE %d DÍAS | nucleo/lanzador.c:461 |
| ERROR AL SINCRONIZAR | nucleo/lanzador.c:568 |
| nitr0S | nucleo/lanzador.c:585, 710 |
| DESPEJADO | nucleo/lanzador.c:619 |
| NUBES | nucleo/lanzador.c:619 |
| LLUVIA | nucleo/lanzador.c:619 |
| Sin aplicaciones | nucleo/lanzador.c:660 |
| Vuelve a instalar nitr0S. | nucleo/lanzador.c:661 |
| +%d min | nucleo/lanzador.c:671 |
| %d min | nucleo/lanzador.c:671 |
| Anterior | nucleo/lanzador.c:686 |
| Siguiente | nucleo/lanzador.c:687 |
| Fila - | nucleo/lanzador.c:688 |
| Fila + | nucleo/lanzador.c:689 |
| Abrir | nucleo/lanzador.c:690 |
| Suspender | nucleo/lanzador.c:691 |
| %s · A LAS %s | nucleo/lanzador.c:705 |
| APAGADO | nucleo/lanzador.c:710 |
| Encender | nucleo/lanzador.c:713 |
| Ninguno | nucleo/trozos.c:10 |
| Recordatorios | nucleo/trozos.c:10 |
| Horario | nucleo/trozos.c:10 |
| Compra | nucleo/trozos.c:10 |
| Calendario | nucleo/trozos.c:10 |
| Tiempo | nucleo/trozos.c:10 |
| mañana %s | nucleo/trozos.c:80 |
| HORARIO DE MAÑANA | nucleo/trozos.c:87 |
| hoy | nucleo/trozos.c:112 |
| mañana | nucleo/trozos.c:112 |
| Hoy | nucleo/trozos.c:132 |
| Mañana | nucleo/trozos.c:132 |
| HORARIO DE HOY | nucleo/trozos.c:145 |
| COMPRA | nucleo/trozos.c:145 |
| CALENDARIO | nucleo/trozos.c:145 |
| TIEMPO | nucleo/trozos.c:145 |
| PENDIENTES: %d | nucleo/trozos.c:165 |
| El dispositivo | nucleo/portada.c:151 |
| está apagado. | nucleo/portada.c:152 |
| Página | nucleo/render.c:1077 |
| PÁGINA | nucleo/render.c:1077 |
| App | nucleo/render.c:1079 |
| Día | nucleo/render.c:1080 |
| DÍA | nucleo/render.c:1080 |
| Semana | nucleo/render.c:1082, 4049 |
| SEMANA | nucleo/render.c:1082 |
| SIN EMPEZAR | nucleo/render.c:1295 |
| TERMINADO | nucleo/render.c:1296 |
| LEÍDO %d%% | nucleo/render.c:1297 |
| Las palabras sugeridas aparecen aquí. | nucleo/render.c:1979 |
| Para elegir una, pulsa Arriba. | nucleo/render.c:1980 |
|   sin datos todavía | nucleo/render.c:2153 |
| Sin datos meteorológicos | nucleo/render.c:2269 |
| SIN DATOS METEOROLÓGICOS | nucleo/render.c:2511 |
| Inicio | nucleo/render.c:2629 |
|   SIN SINCRONIZAR | nucleo/render.c:2634, 2639 |
| Durante el día | nucleo/render.c:2760 |
| Por horas | nucleo/render.c:2760 |
| Sin previsión por horas | nucleo/render.c:2765 |
| La semana | nucleo/render.c:2785 |
| Ahora | nucleo/render.c:2845 |
| Sin actividades. | nucleo/render.c:3134 |
| Y %d MÁS | nucleo/render.c:3142, 3318 |
| Sin eventos. | nucleo/render.c:3307 |
| Últimos días | nucleo/render.c:3403 |
| En carga | nucleo/render.c:3464 |
| Apagado | nucleo/render.c:3468 |
| Tamaño de letra | nucleo/render.c:3618 |
| Aa | nucleo/render.c:3626, 3628 |
| Enfoque | nucleo/render.c:3948 |
| Descanso | nucleo/render.c:3948 |
| Descanso largo | nucleo/render.c:3948 |
| Pomodoro | nucleo/render.c:3959, 4054 |
| Pulsa cualquier botón | nucleo/render.c:4029 |
| Hoy | nucleo/render.c:4049, 4050 |
| Mes | nucleo/render.c:4049 |
| Todo | nucleo/render.c:4049 |
| Esta semana | nucleo/render.c:4050 |
| Este mes | nucleo/render.c:4050 |
| Total | nucleo/render.c:4050 |
| Abrir | nucleo/render.c:4285 |
| Añadir | nucleo/render.c:4285 |
| %d de %d | nucleo/render.c:4696 |
| Ant | nucleo/vista.h:250 |
| Sig | nucleo/vista.h:251 |

## Ajustes

| Texto | Dónde |
|---|---|
| Nunca | apps/estado.c:184 |
| Sincronizado | apps/estado.c:185, 809 |
| Pendiente | apps/estado.c:186 |
| Error | apps/estado.c:187 |
| %d días | apps/estado.c:193 |
| %d h | apps/estado.c:194 |
| Cargando | apps/estado.c:206, 1410 |
| No disponible | apps/estado.c:208, 525 |
| En hora | apps/estado.c:217 |
| Sin ajustar | apps/estado.c:217 |
| Sin registro | apps/estado.c:222 |
| %s · %u reinicio%s | apps/estado.c:225 |
| Ninguno | apps/estado.c:225, 228, 954 |
|  (repetición) | apps/estado.c:308 |
| Identificar botón | apps/estado.c:357 |
| Pulsa el botón | apps/estado.c:359 |
| Pulsa OK | apps/estado.c:361, 399 |
| Combinación %d | apps/estado.c:374 |
| Pulsa dos a la vez | apps/estado.c:376 |
| Mantén OK | apps/estado.c:382 |
| Valores de fábrica | apps/estado.c:389 |
| Restaurar | apps/estado.c:390, 830 |
| Pulsa un solo botón | apps/estado.c:405 |
| Pulsa dos botones a la vez. Se han detectado %d. | apps/estado.c:420 |
| Ningún botón tiene la función «%s». | apps/estado.c:442 |
| No se ha podido guardar. | apps/estado.c:447 |
| Señal buena | apps/estado.c:458 |
| Señal media | apps/estado.c:459 |
| Señal débil | apps/estado.c:460 |
| Mantén pulsado para borrar | apps/estado.c:471 |
| Guardada | apps/estado.c:473 |
| Guardada · %s | apps/estado.c:475 |
| Abierta · %s | apps/estado.c:480 |
| Buscando redes… | apps/estado.c:521 |
| Ninguna | apps/estado.c:539 |
| %d encontrada | apps/estado.c:541 |
| %d encontradas | apps/estado.c:541 |
| Conectado | apps/estado.c:556 |
| Contraseña incorrecta | apps/estado.c:558 |
| Conectando a %s… | apps/estado.c:592, 613 |
| Contraseña de %s | apps/estado.c:596 |
| Red borrada | apps/estado.c:640 |
| Error al borrar | apps/estado.c:640 |
| Notas de la versión | apps/estado.c:713, 819 |
| %.*s · Sin instalar | apps/estado.c:718 |
| Más reciente | apps/estado.c:722 |
| Más antigua | apps/estado.c:722 |
| Atrás | apps/estado.c:723, 831, 905, 1015, 1056, 1130, 1390, 1451, 1499 |
| Instalando %s | apps/estado.c:772 |
| Error al instalar | apps/estado.c:787 |
| Versión | apps/estado.c:799, 1489 |
| En curso | apps/estado.c:802, 1353 |
| nitr0S | apps/estado.c:806 |
| Versión actual | apps/estado.c:807 |
| Pulsa OK para confirmar | apps/estado.c:808, 822 |
| Batería baja | apps/estado.c:808, 822 |
| Descargando %d %% | apps/estado.c:813 |
| Sincroniza para descargarla | apps/estado.c:814 |
| Error al iniciar | apps/estado.c:815 |
| Actualización | apps/estado.c:817, 1490 |
| Versión anterior | apps/estado.c:821 |
| Último error | apps/estado.c:824, 1492 |
| Subir | apps/estado.c:828, 1013, 1053, 1128, 1387, 1497 |
| Bajar | apps/estado.c:828, 1013, 1053, 1128, 1387, 1497 |
| Leer | apps/estado.c:829 |
| Instalar | apps/estado.c:830 |
| Mover  | apps/estado.c:891 |
| Aplicaciones | apps/estado.c:892, 1481 |
| Izq. | apps/estado.c:900 |
| Der. | apps/estado.c:900 |
| Arriba | apps/estado.c:901, 971, 971, 1327 |
| Abajo | apps/estado.c:902, 971, 971, 1328 |
| Soltar | apps/estado.c:903 |
| Mover | apps/estado.c:903 |
| Quitar | apps/estado.c:904, 1007, 1102 |
| Cancelar | apps/estado.c:905 |
| Logotipo | apps/estado.c:954 |
| %s y %d más | apps/estado.c:960 |
| En uso | apps/estado.c:971, 996, 1002 |
| Centro | apps/estado.c:971 |
| Pantalla | apps/estado.c:972, 1479 |
| Temas | apps/estado.c:972, 983 |
| Widgets | apps/estado.c:972 |
| Pantalla de apagado | apps/estado.c:972, 986 |
| Aspecto | apps/estado.c:973, 973 |
| Elige hasta dos | apps/estado.c:973 |
| Elige hasta tres | apps/estado.c:973 |
| Elegir | apps/estado.c:979, 1388, 1498 |
| Widgets de inicio | apps/estado.c:986 |
| Aplicaciones de inicio | apps/estado.c:989 |
| Calibrar pantalla | apps/estado.c:992 |
| Aplicar | apps/estado.c:997 |
| Añadir | apps/estado.c:1008 |
| Teclado | apps/estado.c:1048, 1486 |
| Sugerir palabras | apps/estado.c:1049 |
| Sí | apps/estado.c:1049 |
| No | apps/estado.c:1049 |
| Palabras aprendidas | apps/estado.c:1051 |
| Pulsa OK para borrar | apps/estado.c:1051 |
| Cambiar | apps/estado.c:1054, 1129, 1330, 1388 |
| Borrar | apps/estado.c:1055, 1389 |
| Sincronizar | apps/estado.c:1102, 1120, 1476 |
| Todos los días, aunque esté apagado | apps/estado.c:1102 |
| Automática | apps/estado.c:1118 |
| En casa | apps/estado.c:1118 |
| Fuera de casa | apps/estado.c:1118 |
| Todos los días | apps/estado.c:1118 |
| Servidor | apps/estado.c:1121 |
| Sincronizar ahora | apps/estado.c:1122 |
| Ahora | apps/estado.c:1129 |
| Botones | apps/estado.c:1303, 1484 |
| Asigna esa función a un botón. | apps/estado.c:1304 |
| Funciones | apps/estado.c:1318 |
| Anterior | apps/estado.c:1329 |
| Siguiente | apps/estado.c:1329 |
| Guardar | apps/estado.c:1331 |
| Conectar | apps/estado.c:1340 |
| Wifi | apps/estado.c:1344, 1373, 1473 |
| Redes | apps/estado.c:1365 |
| Desactivado | apps/estado.c:1370, 1473 |
| Activado | apps/estado.c:1371 |
| Sin conexión | apps/estado.c:1372, 1474 |
| Buscar redes | apps/estado.c:1381 |
| Batería | apps/estado.c:1395, 1477 |
| Batería no disponible | apps/estado.c:1401 |
| Reinicia el dispositivo. | apps/estado.c:1401 |
| %s %s de uso | apps/estado.c:1408 |
| Queda | apps/estado.c:1408 |
| Quedan | apps/estado.c:1408 |
| Calculando | apps/estado.c:1437, 1443 |
| %d,%d %% al día | apps/estado.c:1438 |
| %d,%d días de uso | apps/estado.c:1442 |
| %d mV | apps/estado.c:1444 |
| Consumo encendido | apps/estado.c:1445 |
| Consumo apagado | apps/estado.c:1446 |
| Autonomía | apps/estado.c:1447 |
| Tensión | apps/estado.c:1448 |
| Ajustes | apps/estado.c:1465, 1512 |
| Dispositivo | apps/estado.c:1467 |
| Estadísticas | apps/estado.c:1482 |
| Reloj | apps/estado.c:1483 |
| Con sugerencias | apps/estado.c:1486 |
| Lateral izquierdo | nucleo/teclas.c:138 |
| Lateral derecho | nucleo/teclas.c:139 |
| Inferior 1 | nucleo/teclas.c:140 |
| Inferior 2 | nucleo/teclas.c:141 |
| Inferior 3 | nucleo/teclas.c:142 |
| Inferior 4 | nucleo/teclas.c:143 |
| Lat.izq | nucleo/teclas.c:152 |
| Lat.der | nucleo/teclas.c:153 |
| Inf 1 | nucleo/teclas.c:154 |
| Inf 2 | nucleo/teclas.c:155 |
| Inf 3 | nucleo/teclas.c:156 |
| Inf 4 | nucleo/teclas.c:157 |
| Abajo | nucleo/teclas.c:164 |
| Arriba | nucleo/teclas.c:165 |
| Elegir | nucleo/teclas.c:166 |
| Atrás | nucleo/teclas.c:167 |
| Menú | nucleo/teclas.c:168 |
| Atajo 1 | nucleo/teclas.c:169 |
| Atajo 2 | nucleo/teclas.c:170 |
| Atajo 3 | nucleo/teclas.c:171 |
| Atajo 4 | nucleo/teclas.c:172 |
| Elegir (mantener) | nucleo/teclas.c:173 |
| Atrás (mantener) | nucleo/teclas.c:174 |
| Sincronizar | nucleo/teclas.c:175 |
| Calibrar pantalla | nucleo/teclas.c:176 |
| Izquierda | nucleo/teclas.c:177 |
| Derecha | nucleo/teclas.c:178 |
| Apagar | nucleo/teclas.c:179 |
| Sin asignar | nucleo/teclas.c:180 |
| nitr0S | nucleo/maquetas.c:47 |
| Limpio | nucleo/maquetas.c:74 |
| Papel | nucleo/maquetas.c:101 |
| Clásico | nucleo/maquetas.c:127 |
| Cupertino | nucleo/maquetas.c:157 |
| Windows 95 | nucleo/maquetas.c:184 |
| Outer Wilds | nucleo/maquetas.c:213 |
| Abisal | nucleo/maquetas.c:244 |
| Vinilo | nucleo/maquetas.c:272 |
| Alhambra | nucleo/maquetas.c:302 |

## App Store

| Texto | Dónde |
|---|---|
| Estudio | apps/tienda.c:26 |
| Lectura | apps/tienda.c:26 |
| Uso diario | apps/tienda.c:26 |
| Aplicaciones | apps/tienda.c:107, 143 |
| Novedades | apps/tienda.c:114 |
| Versión | apps/tienda.c:115 |
| Origen de los datos | apps/tienda.c:116 |
| Subir | apps/tienda.c:130 |
| Bajar | apps/tienda.c:130 |
| Ver | apps/tienda.c:134 |
| Abrir | apps/tienda.c:134 |
| Añadir | apps/tienda.c:134 |
| Quitar | apps/tienda.c:135 |
| Atrás | apps/tienda.c:136 |

## Estadísticas

| Texto | Dónde |
|---|---|
| Lectura | apps/estadisticas.c:30 |
| Páginas | apps/estadisticas.c:30 |
| Libros leídos | apps/estadisticas.c:31, 243 |
| Enfoque | apps/estadisticas.c:32 |
| Sesiones | apps/estadisticas.c:32 |
| Preguntas de test | apps/estadisticas.c:33 |
| Aciertos | apps/estadisticas.c:33 |
| Tarjetas | apps/estadisticas.c:34 |
| Recordatorios | apps/estadisticas.c:35 |
| Noticias leídas | apps/estadisticas.c:36 |
| Compra | apps/estadisticas.c:37 |
| Total: %u | apps/estadisticas.c:81 |
| Total | apps/estadisticas.c:106 |
| Este mes | apps/estadisticas.c:124 |
| Esta semana | apps/estadisticas.c:124, 230, 263 |
| %d día | apps/estadisticas.c:136 |
| %d días | apps/estadisticas.c:136 |
| máx. %s | apps/estadisticas.c:142 |
| TOTAL: %d | apps/estadisticas.c:159 |
| Estadísticas | apps/estadisticas.c:225, 243, 279 |
| Mejor día | apps/estadisticas.c:227 |
| Media diaria | apps/estadisticas.c:227, 227 |
| Mejor mes | apps/estadisticas.c:227 |
| Racha | apps/estadisticas.c:229 |
| Por días | apps/estadisticas.c:230, 230 |
| Por meses | apps/estadisticas.c:230 |
| Atrás | apps/estadisticas.c:234, 246, 256, 272 |
| Cambiar | apps/estadisticas.c:235 |
| Dato anterior | apps/estadisticas.c:236 |
| Dato siguiente | apps/estadisticas.c:236 |
| Anterior | apps/estadisticas.c:237 |
| Siguiente | apps/estadisticas.c:238 |
| Hora sin ajustar | apps/estadisticas.c:245 |
| Sincroniza para ajustar la hora. | apps/estadisticas.c:245 |
| Sin libros leídos | apps/estadisticas.c:255 |
| Los libros se añaden al llegar a la última página. | apps/estadisticas.c:255 |
| Terminados | apps/estadisticas.c:263 |
| Subir | apps/estadisticas.c:270 |
| Bajar | apps/estadisticas.c:270 |
| Abrir | apps/estadisticas.c:271 |

## Test

| Texto | Dónde |
|---|---|
| Test Psicología | apps/tests.c:211 |
| Test TAI | apps/tests.c:211 |
| Test | apps/tests.c:548, 736 |
| Materias | apps/tests.c:550 |
| Sin preguntas | apps/tests.c:556, 592 |
| 1 banco de preguntas | apps/tests.c:557 |
| %d bancos de preguntas | apps/tests.c:558 |
| Subir | apps/tests.c:563, 604, 630, 669 |
| Bajar | apps/tests.c:563, 604, 630, 669 |
| Entrar | apps/tests.c:564 |
| Atrás | apps/tests.c:565, 578, 606, 632, 644, 683, 713 |
| Sin bancos de preguntas | apps/tests.c:575 |
| Añade preguntas en el panel y sincroniza el dispositivo. | apps/tests.c:576 |
| Materia | apps/tests.c:579, 607 |
| Bancos de preguntas | apps/tests.c:586 |
| Sin descargar | apps/tests.c:590 |
| %d para hoy | apps/tests.c:594 |
| %d pregunta | apps/tests.c:596 |
| %d preguntas | apps/tests.c:596 |
| Elegir | apps/tests.c:605 |
| Opciones | apps/tests.c:616 |
| Fallos | apps/tests.c:620 |
| Orden aleatorio | apps/tests.c:620 |
| Pendientes | apps/tests.c:620 |
| Repasar | apps/tests.c:623 |
| Todas (%d) | apps/tests.c:624 |
| %d de %d | apps/tests.c:625, 694, 699 |
| Preguntas | apps/tests.c:626 |
| Modo examen | apps/tests.c:627 |
| Sí | apps/tests.c:627 |
| No | apps/tests.c:627 |
| Empezar | apps/tests.c:628, 631 |
| Cambiar | apps/tests.c:631 |
| No se ha podido abrir | apps/tests.c:640 |
| Sincroniza para volver a descargarlo. | apps/tests.c:641 |
| Volver | apps/tests.c:643 |
| Pregunta %d de %d | apps/tests.c:650 |
| Sin respuesta correcta | apps/tests.c:657 |
| Correcta | apps/tests.c:657 |
| Incorrecta | apps/tests.c:657 |
| Siguiente | apps/tests.c:659, 682 |
| Resultado | apps/tests.c:659, 684, 691 |
| Salir | apps/tests.c:660, 671 |
| Bancos | apps/tests.c:661, 672, 714 |
| Responder | apps/tests.c:670 |
| Fallo %d de %d | apps/tests.c:678 |
| Finalizar | apps/tests.c:682 |
| Sin nota | apps/tests.c:693 |
| Aciertos | apps/tests.c:696 |
| Preguntas vistas | apps/tests.c:700 |
| Para mañana | apps/tests.c:704 |
| Sin guardar | apps/tests.c:709 |
| Ver fallos | apps/tests.c:712 |
| Otro banco | apps/tests.c:712 |
| Oposiciones y universidad | apps/tests.c:720 |
| Bancos de preguntas de TAI y Psicología, con corrección y repaso de los fallos. | apps/tests.c:721 |
| Repetición espaciada: las preguntas falladas se repiten antes. | apps/tests.c:722 |
| Panel web | apps/tests.c:724 |

## Compra

| Texto | Dónde |
|---|---|
| Editar | apps/listas.c:116 |
| Nuevo artículo | apps/listas.c:118 |
| COMPLETADOS: %d/%d | apps/listas.c:252 |
| PENDIENTES: %d/%d | apps/listas.c:254 |
| Artículos | apps/listas.c:255 |
| Completados | apps/listas.c:262 |
| Lista de la compra | apps/listas.c:262, 327 |
| Guardar | apps/listas.c:272 |
| Sin completados | apps/listas.c:281 |
| Los artículos completados aparecerán aquí. | apps/listas.c:282 |
| Atrás | apps/listas.c:284, 293, 303 |
| Lista vacía | apps/listas.c:288 |
| Mantén pulsado OK para añadir. | apps/listas.c:288 |
| Añadir | apps/listas.c:292, 311 |
| Hechos | apps/listas.c:294, 316 |
| Subir | apps/listas.c:300 |
| Bajar | apps/listas.c:300 |
| Volver | apps/listas.c:308 |
| Añade artículos y márcalos al comprarlos. | apps/listas.c:328 |
| El teclado sugiere palabras. | apps/listas.c:329 |
| Panel y dispositivo | apps/listas.c:331 |
| Compra | apps/listas.c:343 |

## Recordatorios

| Texto | Dónde |
|---|---|
| Editar | apps/tareas.c:165, 468, 481 |
| Nuevo recordatorio | apps/tareas.c:165 |
| Hora | apps/tareas.c:244, 471 |
| Día | apps/tareas.c:285, 470 |
| Sin fecha | apps/tareas.c:285, 457 |
| Hoy | apps/tareas.c:430, 463, 494 |
| Próximos días | apps/tareas.c:430 |
| Todos | apps/tareas.c:430, 432 |
| TOTAL | apps/tareas.c:431 |
| PENDIENTES | apps/tareas.c:431 |
| Subir | apps/tareas.c:444, 533 |
| Bajar | apps/tareas.c:444, 533 |
| No | apps/tareas.c:455 |
| Cada día | apps/tareas.c:455 |
| Cada semana | apps/tareas.c:455 |
| Cada mes | apps/tareas.c:455 |
| Hora sin ajustar | apps/tareas.c:457 |
| Mañana | apps/tareas.c:463 |
| Recordatorio | apps/tareas.c:467 |
| Nuevo | apps/tareas.c:468 |
| Repetición | apps/tareas.c:472 |
| Cambiar | apps/tareas.c:473 |
| Guardar | apps/tareas.c:473, 501 |
| Descartar | apps/tareas.c:473 |
| Recordatorios | apps/tareas.c:478, 491, 560 |
| Añadir | apps/tareas.c:480, 525 |
| Borrar | apps/tareas.c:482, 483 |
| Pulsa OK para borrar | apps/tareas.c:482 |
| Elegir | apps/tareas.c:483 |
| Atrás | apps/tareas.c:483, 514, 526, 536 |
| Próximos | apps/tareas.c:491, 494 |
| Completados | apps/tareas.c:491 |
| Hechos | apps/tareas.c:494 |
| Volver | apps/tareas.c:495 |
| Sin completados | apps/tareas.c:511 |
| Los recordatorios completados aparecerán aquí. | apps/tareas.c:512 |
| Sin próximos recordatorios | apps/tareas.c:519 |
| Mantén pulsado OK para añadir. | apps/tareas.c:519, 521 |
| Sin recordatorios para hoy | apps/tareas.c:520 |
| Mantén pulsado Atrás para ver los próximos. | apps/tareas.c:520 |
| Todo completado | apps/tareas.c:521 |
| Sin recordatorios | apps/tareas.c:521 |
| Opciones | apps/tareas.c:537 |
| Avisos con fecha y hora | apps/tareas.c:549 |
| Recordatorios de hoy y de los próximos días, con repetición diaria, semanal o mensual. | apps/tareas.c:550 |
| Muestra primero los recordatorios de hoy. | apps/tareas.c:551 |
| Panel y dispositivo | apps/tareas.c:553 |
| cada día | nucleo/repetir.c:11 |
| cada semana | nucleo/repetir.c:11 |
| cada mes | nucleo/repetir.c:11 |
| Activada | nucleo/agenda.c:53 |
| Desactivada | nucleo/agenda.c:53 |
| A la%s %d:%02d | nucleo/agenda.c:56 |
| No | nucleo/agenda.c:57 |
| Cada %d min | nucleo/agenda.c:60 |
| Cada hora | nucleo/agenda.c:61 |
| Una vez al día | nucleo/agenda.c:62 |
| Cada %d horas | nucleo/agenda.c:63 |

## Noticias

| Texto | Dónde |
|---|---|
| Sincroniza para descargarlas. | apps/noticias.c:165, 358 |
| Actualiza el servidor y sincroniza. | apps/noticias.c:170 |
| Anterior | apps/noticias.c:345 |
| Finalizar | apps/noticias.c:345 |
| Siguiente | apps/noticias.c:345 |
| Cerrar | apps/noticias.c:346 |
| Noticias | apps/noticias.c:350, 415 |
| No disponible | apps/noticias.c:353 |
| Las noticias se leen en el dispositivo. | apps/noticias.c:354 |
| Sin descargar | apps/noticias.c:356 |
| Sin noticias | apps/noticias.c:358 |
| Atrás | apps/noticias.c:360, 379 |
| SIN LEER: %d/%d | apps/noticias.c:365 |
| Titulares | apps/noticias.c:366 |
| Subir | apps/noticias.c:376 |
| Bajar | apps/noticias.c:376 |
| Leer | apps/noticias.c:377 |
| Sin leer | apps/noticias.c:378 |
| Leída | apps/noticias.c:378 |
| Titulares y artículos | apps/noticias.c:404 |
| Artículos disponibles para leer sin conexión. | apps/noticias.c:405 |
| Titulares con entradilla. | apps/noticias.c:406 |
| Panel web | apps/noticias.c:408 |

## Horario

| Texto | Dónde |
|---|---|
| %s%d min | apps/horario.c:129 |
| %s%d h | apps/horario.c:130 |
| %s%d h %02d | apps/horario.c:131 |
| Hoy ·  | apps/horario.c:165 |
| Mañana ·  | apps/horario.c:165 |
| Hoy | apps/horario.c:176 |
| LIBRE | apps/horario.c:179 |
| ACTIVIDAD | apps/horario.c:180 |
| ACTIVIDADES | apps/horario.c:180 |
| Libre | apps/horario.c:186 |
| Queda  | apps/horario.c:197 |
| Quedan  | apps/horario.c:197 |
| Hasta las %s | apps/horario.c:203 |
| Sin más actividades | apps/horario.c:206 |
| Mañana, sin actividades | apps/horario.c:207 |
| Después %s | apps/horario.c:212 |
| Mañana %s | apps/horario.c:217 |
| Mañana a las %s | apps/horario.c:219 |
| Horario | apps/horario.c:232, 290 |
| Sin fecha | apps/horario.c:233 |
| Sin horario | apps/horario.c:233 |
| Sincroniza para ajustar la hora. | apps/horario.c:235 |
| Añádelo en el panel web y sincroniza el dispositivo. | apps/horario.c:236 |
| Atrás | apps/horario.c:238, 273 |
| Del %d al %d %s | apps/horario.c:250 |
| Del %d %s al %d %s | apps/horario.c:251 |
| Día libre | apps/horario.c:266 |
| Sin actividades. | apps/horario.c:267 |
| Día anterior | apps/horario.c:271 |
| Día siguiente | apps/horario.c:271 |
| Día | apps/horario.c:272 |
| Semana | apps/horario.c:272 |
| Agenda diaria y semanal | apps/horario.c:279 |
| Actividad actual, tiempo restante y actividad siguiente. Incluye una vista semanal. | apps/horario.c:280 |
| Vista semanal y días con horario propio. | apps/horario.c:281 |
| Panel web | apps/horario.c:283 |

## Clima

| Texto | Dónde |
|---|---|
| Sin datos | apps/clima.c:105 |
| Sincroniza para descargar la previsión. | apps/clima.c:105 |
| Sin previsión | apps/clima.c:107 |
| Actualiza el servidor y sincroniza. | apps/clima.c:107 |
| Previsión desactualizada | apps/clima.c:109 |
| Sincroniza para actualizarla. | apps/clima.c:109 |
| Atrás | apps/clima.c:111, 220 |
| Tiempo · %s | apps/clima.c:116 |
| Tiempo | apps/clima.c:117, 237 |
| Hoy | apps/clima.c:130, 219 |
| Mañana | apps/clima.c:130, 186 |
| AEMET | apps/clima.c:154, 230 |
| DATOS | apps/clima.c:154 |
| MÁX | apps/clima.c:159 |
| MÍN | apps/clima.c:160 |
| %d,%d mm | apps/clima.c:163 |
| %d km/h | apps/clima.c:165 |
| Lluvia | apps/clima.c:170 |
| Cantidad | apps/clima.c:171 |
| Viento | apps/clima.c:172 |
| Humedad | apps/clima.c:173 |
| Amanece | apps/clima.c:174 |
| Anochece | apps/clima.c:175 |
| Tarde | apps/clima.c:186 |
| YA | apps/clima.c:192 |
| %02d H | apps/clima.c:193 |
| Día anterior | apps/clima.c:218 |
| Día siguiente | apps/clima.c:218 |
| Primero | apps/clima.c:219 |
| Previsión semanal | apps/clima.c:226 |
| Temperatura, lluvia, viento y humedad para los próximos siete días, con la previsión de AEMET. | apps/clima.c:227 |
| Previsión de AEMET, con un icono para cada estado del cielo. | apps/clima.c:228 |
| Despejado | nucleo/clima.c:55 |
| Nubes y claros | nucleo/clima.c:55 |
| Nublado | nucleo/clima.c:55, 59 |
| Niebla | nucleo/clima.c:56 |
| Llovizna | nucleo/clima.c:56 |
| Lluvia | nucleo/clima.c:56 |
| Chubascos | nucleo/clima.c:57 |
| Nieve | nucleo/clima.c:57 |
| Tormenta | nucleo/clima.c:57 |
| Calima | nucleo/clima.c:58 |
| Domingo | nucleo/clima.c:68 |
| Lunes | nucleo/clima.c:68 |
| Martes | nucleo/clima.c:68 |
| Miércoles | nucleo/clima.c:68 |
| Jueves | nucleo/clima.c:69 |
| Viernes | nucleo/clima.c:69 |
| Sábado | nucleo/clima.c:69 |
| ene | nucleo/clima.c:70 |
| feb | nucleo/clima.c:70 |
| mar | nucleo/clima.c:70 |
| abr | nucleo/clima.c:70 |
| may | nucleo/clima.c:70 |
| jun | nucleo/clima.c:70 |
| jul | nucleo/clima.c:71 |
| ago | nucleo/clima.c:71 |
| sep | nucleo/clima.c:71 |
| oct | nucleo/clima.c:71 |
| nov | nucleo/clima.c:71 |
| dic | nucleo/clima.c:71 |

## Pomodoro

| Texto | Dónde |
|---|---|
| enfoque | apps/pomodoro.c:131 |
| descanso | apps/pomodoro.c:131 |
| %d min de %s | apps/pomodoro.c:137 |
| hasta las %02d:%02d | apps/pomodoro.c:141 |
| en pausa | apps/pomodoro.c:144 |
| min de %s | apps/pomodoro.c:146 |
| %d de %d hasta el descanso largo | apps/pomodoro.c:149 |
| Ciclo completo | apps/pomodoro.c:151 |
| Salir | apps/pomodoro.c:154 |
| Iniciar | apps/pomodoro.c:155 |
| Pausar | apps/pomodoro.c:156 |
| Reanudar | apps/pomodoro.c:156 |
| Historial | apps/pomodoro.c:157 |
| Ajustes | apps/pomodoro.c:158, 257 |
| Omitir | apps/pomodoro.c:159 |
| Reiniciar | apps/pomodoro.c:160 |
| Esta semana | apps/pomodoro.c:164 |
| Por días | apps/pomodoro.c:164, 164 |
| Por meses | apps/pomodoro.c:164 |
| %d de %d sesión | apps/pomodoro.c:215 |
| %d de %d sesiones | apps/pomodoro.c:215 |
| Enfoque | apps/pomodoro.c:221, 253 |
| Sesiones | apps/pomodoro.c:224 |
| Descanso | apps/pomodoro.c:227, 253 |
| Media diaria | apps/pomodoro.c:230 |
| %d día | apps/pomodoro.c:233 |
| %d días | apps/pomodoro.c:233 |
| Racha | apps/pomodoro.c:234 |
| máx. %s | apps/pomodoro.c:240 |
| Atrás | apps/pomodoro.c:247, 268, 285 |
| Anterior | apps/pomodoro.c:248 |
| Siguiente | apps/pomodoro.c:249 |
| Descanso largo | apps/pomodoro.c:253 |
| Sesiones por ciclo | apps/pomodoro.c:254 |
| Objetivo diario | apps/pomodoro.c:254 |
| Aviso al finalizar | apps/pomodoro.c:254 |
| Corto | apps/pomodoro.c:255 |
| Normal | apps/pomodoro.c:255 |
| Largo | apps/pomodoro.c:255 |
| %d min | apps/pomodoro.c:260 |
| Ninguno | apps/pomodoro.c:262 |
| %d sesión | apps/pomodoro.c:263 |
| %d sesiones | apps/pomodoro.c:263 |
| Reiniciar ciclo | apps/pomodoro.c:266 |
| Elegir | apps/pomodoro.c:270 |
| Menos | apps/pomodoro.c:272 |
| Más | apps/pomodoro.c:273 |
| Pomodoro | apps/pomodoro.c:281, 312 |
| Hora sin ajustar | apps/pomodoro.c:283 |
| Sincroniza para ajustar la hora. | apps/pomodoro.c:284 |
| Temporizador de estudio | apps/pomodoro.c:301 |
| Periodos de enfoque y descanso, con objetivo diario e historial. Continúa activo con la aplicación cerrada. | apps/pomodoro.c:302 |
| Diseño adaptado a cada tema. | apps/pomodoro.c:303 |
| Este dispositivo | apps/pomodoro.c:305 |

## Libros

| Texto | Dónde |
|---|---|
| Preparando el libro… | apps/libros.c:407 |
| Este paso solo es necesario la primera vez. | apps/libros.c:408 |
| Atrás | apps/libros.c:410, 431, 451, 458, 474 |
| Letra menor | apps/libros.c:427 |
| Letra mayor | apps/libros.c:427 |
| Reducir | apps/libros.c:428 |
| Ampliar | apps/libros.c:429 |
| Aceptar | apps/libros.c:430 |
| Anterior | apps/libros.c:436 |
| Siguiente | apps/libros.c:436 |
| Letra | apps/libros.c:437 |
| Cerrar | apps/libros.c:438 |
| Libros | apps/libros.c:442, 548 |
| Sin tarjeta SD | apps/libros.c:448 |
| Los libros se leen en el dispositivo. | apps/libros.c:449 |
| Sin libros | apps/libros.c:455 |
| Súbelos en el panel web y sincroniza el dispositivo. | apps/libros.c:456 |
| Biblioteca | apps/libros.c:466 |
| Subir | apps/libros.c:472 |
| Bajar | apps/libros.c:472 |
| Leer | apps/libros.c:473 |
| Libros de la tarjeta SD | apps/libros.c:537 |
| Lectura de libros en formato EPUB o TXT, sin conexión. | apps/libros.c:538 |
| Hasta 400 libros en la tarjeta SD, ordenados por título. | apps/libros.c:539 |
| Tarjeta SD | apps/libros.c:541 |

## Calendario

| Texto | Dónde |
|---|---|
| Recordatorio%s%s | apps/calendario.c:123 |
| HASTA  | apps/calendario.c:130 |
| TODO EL DÍA | apps/calendario.c:132 |
| Hasta %d %s | apps/calendario.c:138 |
| Calendario | apps/calendario.c:150, 196 |
| Sin fecha | apps/calendario.c:152 |
| Sincroniza para ajustar la hora. | apps/calendario.c:152 |
| Atrás | apps/calendario.c:153, 179 |
| Hoy ·  | apps/calendario.c:164 |
| Mañana ·  | apps/calendario.c:164 |
| Día anterior | apps/calendario.c:174 |
| Día siguiente | apps/calendario.c:174 |
| Sem - | apps/calendario.c:175 |
| Sem + | apps/calendario.c:176 |
| Próximo | apps/calendario.c:177 |
| Hoy | apps/calendario.c:177, 178 |
| Eventos y recordatorios | apps/calendario.c:185 |
| Consulta el mes y los eventos de cada día. | apps/calendario.c:186 |
| Incluye los recordatorios, excepto los diarios. | apps/calendario.c:187 |
| Panel web | apps/calendario.c:189 |
| Enero | nucleo/calendario.c:69 |
| Febrero | nucleo/calendario.c:69 |
| Marzo | nucleo/calendario.c:69 |
| Abril | nucleo/calendario.c:69 |
| Mayo | nucleo/calendario.c:69 |
| Junio | nucleo/calendario.c:69 |
| Julio | nucleo/calendario.c:70 |
| Agosto | nucleo/calendario.c:70 |
| Septiembre | nucleo/calendario.c:70 |
| Octubre | nucleo/calendario.c:70 |
| Noviembre | nucleo/calendario.c:70 |
| Diciembre | nucleo/calendario.c:70 |

## Tarjetas

| Texto | Dónde |
|---|---|
| Tarjetas | apps/tarjetas.c:161, 252 |
| Sin tarjetas | apps/tarjetas.c:163, 173 |
| Crea un mazo en el panel y sincroniza el dispositivo. | apps/tarjetas.c:163 |
| Atrás | apps/tarjetas.c:164, 183, 213, 222 |
| Mazos | apps/tarjetas.c:168, 212 |
| Sin descargar | apps/tarjetas.c:172 |
| %d para hoy | apps/tarjetas.c:174 |
| %d nueva | apps/tarjetas.c:175 |
| %d nuevas | apps/tarjetas.c:175 |
| Al día | apps/tarjetas.c:176 |
| Subir | apps/tarjetas.c:181 |
| Bajar | apps/tarjetas.c:181 |
| Estudiar | apps/tarjetas.c:182 |
| Repaso completado | apps/tarjetas.c:194 |
| %d de %d | apps/tarjetas.c:196 |
| Aciertos | apps/tarjetas.c:198 |
| Nuevas | apps/tarjetas.c:201 |
| Para mañana | apps/tarjetas.c:205 |
| Sin guardar | apps/tarjetas.c:209 |
| Tarjeta %d de %d | apps/tarjetas.c:216 |
| Queda %d | apps/tarjetas.c:217 |
| Quedan %d | apps/tarjetas.c:217 |
| No se ha podido abrir | apps/tarjetas.c:221 |
| Sincroniza para volver a descargarlo. | apps/tarjetas.c:221 |
| ¿Has acertado? | apps/tarjetas.c:226 |
| No | apps/tarjetas.c:229 |
| Sí | apps/tarjetas.c:230 |
| Reverso | apps/tarjetas.c:232 |
| Salir | apps/tarjetas.c:234 |
| Tarjetas de estudio | apps/tarjetas.c:241 |
| Repaso con tarjetas de dos caras. Las falladas se repiten hasta acertarlas. | apps/tarjetas.c:242 |
| Versión inicial. | apps/tarjetas.c:243 |
| Panel web | apps/tarjetas.c:245 |
| (sin nombre) | apps/estudio.c:70 |

## Notas

| Texto | Dónde |
|---|---|
| Título | apps/notas.c:126 |
| Añadir | apps/notas.c:126, 229 |
| Nueva nota | apps/notas.c:208 |
| Notas | apps/notas.c:208, 274 |
| Nota | apps/notas.c:208 |
| ¿Borrar esta nota? | apps/notas.c:210 |
| También se borrará en el panel web. | apps/notas.c:210 |
| Borrar | apps/notas.c:212, 230 |
| No | apps/notas.c:213 |
| Guardar | apps/notas.c:221, 247 |
| Atrás | apps/notas.c:231, 256 |
| TOTAL: %d | apps/notas.c:236 |
| Todas | apps/notas.c:237 |
| Sin título | apps/notas.c:240 |
| Sin notas | apps/notas.c:243 |
| Mantén pulsado OK para escribir una. | apps/notas.c:243 |
| Subir | apps/notas.c:252 |
| Bajar | apps/notas.c:252 |
| Leer | apps/notas.c:253 |
| Nueva | apps/notas.c:255 |
| Notas personales | apps/notas.c:263 |
| Consulta y amplía las notas del panel web o crea otras nuevas. | apps/notas.c:264 |
| El teclado sugiere palabras. | apps/notas.c:265 |
| Panel y dispositivo | apps/notas.c:267 |

## Teclado

| Texto | Dónde |
|---|---|
| Izq. | nucleo/teclado.c:384 |
| Der. | nucleo/teclado.c:385 |
| Arriba | nucleo/teclado.c:386 |
| Abajo | nucleo/teclado.c:387 |
| Escribir | nucleo/teclado.c:388 |
| Mayúscula | nucleo/teclado.c:389 |
| Borrar | nucleo/teclado.c:390 |
| Hoy ·  | nucleo/elegir.c:80 |
| Mañana ·  | nucleo/elegir.c:80 |
| Menos | nucleo/elegir.c:96 |
| Más | nucleo/elegir.c:97 |
| Sem - | nucleo/elegir.c:98 |
| -10 min | nucleo/elegir.c:98 |
| -6 h | nucleo/elegir.c:98 |
| Sem + | nucleo/elegir.c:99 |
| +10 min | nucleo/elegir.c:99 |
| +6 h | nucleo/elegir.c:99 |
| Listo | nucleo/elegir.c:100 |
| Minutos | nucleo/elegir.c:100 |
| Atrás | nucleo/elegir.c:102 |
| Restaurar | apps/completar.c:56 |
| Deshacer | apps/completar.c:57 |
| Desmarcar | apps/completar.c:58 |
| Marcar | apps/completar.c:58 |

## Encendido, tarjeta SD y avisos

| Texto | Dónde |
|---|---|
| %u min | apps/comun.c:18 |
| %u h %02u | apps/comun.c:19 |
| %u h | apps/comun.c:20 |
| y %d más | nucleo/aviso.c:155, 523 |
| Apagado | nucleo/aviso.c:165, 574 |
| Pulsa cualquier botón | nucleo/aviso.c:165, 574 |
| Última hora | nucleo/aviso.c:361 |
| Recordatorios | nucleo/aviso.c:516, 885 |
| Inicio | nucleo/aviso.c:538, 543 |
| Recordatorio | nucleo/aviso.c:885 |
| Pulsa cualquier botón para continuar | nucleo/final.c:46 |
| Pomodoro | nucleo/final.c:314, 316, 443 |
| nitr0S | nucleo/final.c:451, 453 |
| Memoria insuficiente. | esp32/nitr0s/main/contenido.c:83 |
| Inserta la tarjeta SD. | esp32/nitr0s/main/contenido.c:93, 130 |
| Error al escribir en la tarjeta SD. | esp32/nitr0s/main/contenido.c:103, 206, 223 |
| Sincroniza para descargarlo. | esp32/nitr0s/main/contenido.c:122, 140 |
| El archivo es demasiado grande. | esp32/nitr0s/main/contenido.c:150 |
| El archivo está dañado. Sincroniza de nuevo. | esp32/nitr0s/main/contenido.c:160 |
| Sin conexión con el servidor. | esp32/nitr0s/main/contenido.c:183 |
| No disponible en el servidor. | esp32/nitr0s/main/contenido.c:188 |
| La descarga está dañada. Sincroniza de nuevo. | esp32/nitr0s/main/contenido.c:198 |
| Tarjeta SD llena. | esp32/nitr0s/main/contenido.c:215 |
| Libro | esp32/nitr0s/main/librospi.c:73 |
| Fin del enfoque | esp32/nitr0s/main/nitr0s.c:1386 |
| Fin del descanso | esp32/nitr0s/main/nitr0s.c:1386 |
| APAGADO | esp32/nitr0s/main/nitr0s.c:1640, 1669, 1702, 1967 |
| ENCENDIENDO | esp32/nitr0s/main/nitr0s.c:1702, 1967, 2350 |
| Redes guardadas: %d | esp32/nitr0s/main/redes.c:37 |

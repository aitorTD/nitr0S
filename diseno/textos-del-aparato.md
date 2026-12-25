# Los textos del aparato

<!-- Hecho por herramientas/textos.py: no se toca a mano. -->

Los 817 textos que puede enseñar el firmware, sacados del código con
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
| «%s» se ha cerrado (%s). | nucleo/lanzador.c:433 |
| Error | nucleo/lanzador.c:435 |
| Vuelve a abrirla. Si se repite, se desactivará. | nucleo/lanzador.c:436 |
| Inicio | nucleo/lanzador.c:438 |
| AHORA MISMO | nucleo/lanzador.c:458 |
| HACE %d MIN | nucleo/lanzador.c:459 |
| HACE %d H | nucleo/lanzador.c:460 |
| HACE %d DÍAS | nucleo/lanzador.c:461 |
| PENDIENTE | nucleo/lanzador.c:567 |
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
| Clima | nucleo/trozos.c:10 |
| mañana %s | nucleo/trozos.c:80 |
| HORARIO DE MAÑANA | nucleo/trozos.c:87 |
| hoy | nucleo/trozos.c:112 |
| mañana | nucleo/trozos.c:112 |
| Hoy | nucleo/trozos.c:132 |
| Mañana | nucleo/trozos.c:132 |
| HORARIO DE HOY | nucleo/trozos.c:145 |
| COMPRA | nucleo/trozos.c:145 |
| CALENDARIO | nucleo/trozos.c:145 |
| CLIMA | nucleo/trozos.c:145 |
| PENDIENTES: %d | nucleo/trozos.c:165 |
| El dispositivo | nucleo/portada.c:151 |
| está apagado. | nucleo/portada.c:152 |
| Página | nucleo/render.c:1078 |
| PÁGINA | nucleo/render.c:1078 |
| App | nucleo/render.c:1080 |
| Día | nucleo/render.c:1081 |
| DÍA | nucleo/render.c:1081 |
| Semana | nucleo/render.c:1083, 4079 |
| SEMANA | nucleo/render.c:1083 |
| SIN EMPEZAR | nucleo/render.c:1301 |
| TERMINADO | nucleo/render.c:1302 |
| LEÍDO %d%% | nucleo/render.c:1303 |
|   sin datos todavía | nucleo/render.c:2163 |
| Sin datos de tiempo | nucleo/render.c:2279 |
| SIN DATOS DE TIEMPO | nucleo/render.c:2521 |
| Inicio | nucleo/render.c:2639 |
|   SIN SINCRONIZAR | nucleo/render.c:2644, 2649 |
| DATOS: %s | nucleo/render.c:2713 |
| Por horas | nucleo/render.c:2768 |
| La semana | nucleo/render.c:2787 |
| Ahora | nucleo/render.c:2847 |
| Sin actividades. | nucleo/render.c:3136 |
| Y %d MÁS | nucleo/render.c:3144, 3320 |
| Sin eventos. | nucleo/render.c:3309 |
| Últimos días | nucleo/render.c:3389 |
| GRIS: EN CARGA | nucleo/render.c:3389 |
| Tamaño de letra | nucleo/render.c:3598 |
| Aa | nucleo/render.c:3606, 3608 |
| Enfoque | nucleo/render.c:3939 |
| Descanso | nucleo/render.c:3939 |
| Descanso largo | nucleo/render.c:3939 |
| Pomodoro | nucleo/render.c:3950, 4084 |
| Pulsa cualquier botón | nucleo/render.c:4020 |
| Hoy | nucleo/render.c:4079, 4080 |
| Mes | nucleo/render.c:4079 |
| Todo | nucleo/render.c:4079 |
| Esta semana | nucleo/render.c:4080 |
| Este mes | nucleo/render.c:4080 |
| Total | nucleo/render.c:4080 |
| Abrir | nucleo/render.c:4315 |
| Obtener | nucleo/render.c:4315 |
| %d de %d | nucleo/render.c:4743 |
| Ant | nucleo/vista.h:250 |
| Sig | nucleo/vista.h:251 |

## Ajustes

| Texto | Dónde |
|---|---|
| Nunca | apps/estado.c:183 |
| Sincronizado | apps/estado.c:184, 812 |
| Pendiente | apps/estado.c:185 |
| Error | apps/estado.c:186 |
| %d días | apps/estado.c:192 |
| %d h | apps/estado.c:193 |
| Cargando | apps/estado.c:205, 1431 |
| No disponible | apps/estado.c:207, 525 |
| En hora | apps/estado.c:216 |
| Sin ajustar | apps/estado.c:216 |
| Sin registro | apps/estado.c:221 |
| %s · %u reinicio%s | apps/estado.c:224 |
| Ninguno | apps/estado.c:224, 227, 959 |
|  (repetición) | apps/estado.c:308 |
| Identificar botón | apps/estado.c:357 |
| Pulsa un botón | apps/estado.c:359 |
| Pulsa OK | apps/estado.c:361, 399 |
| Combinación %d | apps/estado.c:374 |
| Pulsa dos a la vez | apps/estado.c:376 |
| Mantén OK | apps/estado.c:382 |
| Valores de fábrica | apps/estado.c:389 |
| Restaurar | apps/estado.c:390, 834 |
| Pulsa solo uno | apps/estado.c:405 |
| Pulsa dos botones a la vez. Han llegado %d. | apps/estado.c:420 |
| Falta un botón para «%s». | apps/estado.c:442 |
| No se ha podido guardar. | apps/estado.c:447 |
| Señal buena | apps/estado.c:458 |
| Señal media | apps/estado.c:459 |
| Señal débil | apps/estado.c:460 |
| Mantén para borrar | apps/estado.c:471 |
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
| Notas del parche | apps/estado.c:713, 822 |
| %.*s · Sin instalar | apps/estado.c:718 |
| Más reciente | apps/estado.c:722 |
| Más antigua | apps/estado.c:723 |
| Atrás | apps/estado.c:726, 835, 910, 1025, 1074, 1149, 1411, 1464, 1516 |
| Instalando %s | apps/estado.c:775 |
| Error al instalar | apps/estado.c:790 |
| Versión | apps/estado.c:802, 1503 |
| Espera | apps/estado.c:805, 1373 |
| nitr0S | apps/estado.c:809 |
| Versión actual | apps/estado.c:810 |
| OK, confirmar | apps/estado.c:811, 825 |
| Batería baja | apps/estado.c:811, 825 |
| Descargando %d %% | apps/estado.c:816 |
| Sincroniza para descargar | apps/estado.c:817 |
| Error al iniciar | apps/estado.c:818 |
| Actualización | apps/estado.c:820, 1504 |
| Versión anterior | apps/estado.c:824 |
| Último error | apps/estado.c:827, 1506 |
| Subir | apps/estado.c:831, 1018, 1070, 1146, 1407, 1511 |
| Bajar | apps/estado.c:832, 1019, 1071, 1147, 1408, 1512 |
| Leer | apps/estado.c:833 |
| Instalar | apps/estado.c:834 |
| Mover  | apps/estado.c:895 |
| Aplicaciones | apps/estado.c:896 |
| Izq. | apps/estado.c:904 |
| Der. | apps/estado.c:905 |
| Arriba | apps/estado.c:906, 976, 976, 1346 |
| Abajo | apps/estado.c:907, 976, 976, 1347 |
| Soltar | apps/estado.c:908 |
| Mover | apps/estado.c:908 |
| Quitar | apps/estado.c:909, 1012, 1120 |
| Cancelar | apps/estado.c:910 |
| Logotipo | apps/estado.c:959 |
| %s y %d más | apps/estado.c:965 |
| En uso | apps/estado.c:976, 1001, 1007, 1065, 1066 |
| Centro | apps/estado.c:976 |
| Pantalla | apps/estado.c:977, 1492 |
| Temas | apps/estado.c:977, 988 |
| Widgets | apps/estado.c:977 |
| Pantalla de apagado | apps/estado.c:977, 991 |
| Aspecto | apps/estado.c:978, 978 |
| Escoge hasta dos | apps/estado.c:978 |
| Escoge hasta tres | apps/estado.c:978 |
| Elegir | apps/estado.c:984, 1409, 1515 |
| Widgets de inicio | apps/estado.c:991 |
| Aplicaciones de inicio | apps/estado.c:994 |
| Calibrar pantalla | apps/estado.c:997 |
| Aplicar | apps/estado.c:1002 |
| Añadir | apps/estado.c:1013 |
| Teclados | apps/estado.c:1063, 1499 |
| Método de escritura | apps/estado.c:1064 |
| Letra a letra | apps/estado.c:1065, 1500 |
| Rápido | apps/estado.c:1066, 1500 |
| Faltan botones | apps/estado.c:1066 |
| Palabras aprendidas | apps/estado.c:1068 |
| OK, borrar | apps/estado.c:1068 |
| Usar | apps/estado.c:1072 |
| Borrar | apps/estado.c:1073, 1410 |
| Sincronizar | apps/estado.c:1120, 1138, 1489 |
| Cada día, incluso apagado | apps/estado.c:1120 |
| Automática | apps/estado.c:1136 |
| En casa | apps/estado.c:1136 |
| Fuera de casa | apps/estado.c:1136 |
| Todos los días | apps/estado.c:1136 |
| Servidor | apps/estado.c:1139 |
| Sincronizar ahora | apps/estado.c:1140 |
| Cambiar | apps/estado.c:1148, 1350, 1409 |
| Ahora | apps/estado.c:1148 |
| Botones | apps/estado.c:1322, 1497 |
| Asígnala a otro botón. | apps/estado.c:1323 |
| Funciones | apps/estado.c:1337 |
| Anterior | apps/estado.c:1348 |
| Siguiente | apps/estado.c:1349 |
| Guardar | apps/estado.c:1351 |
| Conectar | apps/estado.c:1360 |
| Wifi | apps/estado.c:1364, 1393, 1486 |
| Redes | apps/estado.c:1385 |
| Desactivado | apps/estado.c:1390, 1486 |
| Activado | apps/estado.c:1391 |
| Sin conexión | apps/estado.c:1392, 1487 |
| Buscar redes | apps/estado.c:1401 |
| Batería | apps/estado.c:1416, 1490 |
| Batería no disponible | apps/estado.c:1422 |
| Reinicia el dispositivo. | apps/estado.c:1422 |
| Queda | apps/estado.c:1429 |
| Quedan | apps/estado.c:1429 |
| %d,%d días | apps/estado.c:1453 |
| Midiendo | apps/estado.c:1455, 1456 |
| %d mV | apps/estado.c:1458 |
| Consumo diario | apps/estado.c:1459 |
| Autonomía | apps/estado.c:1460 |
| Tensión | apps/estado.c:1461 |
| Ajustes | apps/estado.c:1478, 1529 |
| Dispositivo | apps/estado.c:1480 |
| App Store | apps/estado.c:1494 |
| Estadísticas | apps/estado.c:1495 |
| Reloj | apps/estado.c:1496 |
| Lateral izquierda | nucleo/teclas.c:138 |
| Lateral derecha | nucleo/teclas.c:139 |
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
| Estudio | apps/tienda.c:25 |
| Lectura | apps/tienda.c:25 |
| Día a día | apps/tienda.c:25 |
| App Store | apps/tienda.c:107, 144 |
| Novedades | apps/tienda.c:114 |
| Versión | apps/tienda.c:115 |
| Tus datos | apps/tienda.c:116 |
| Subir | apps/tienda.c:130 |
| Bajar | apps/tienda.c:131 |
| Ver | apps/tienda.c:135 |
| Abrir | apps/tienda.c:135 |
| Obtener | apps/tienda.c:135 |
| Quitar | apps/tienda.c:136 |
| Atrás | apps/tienda.c:137 |

## Estadísticas

| Texto | Dónde |
|---|---|
| Lectura | apps/estadisticas.c:29 |
| Páginas | apps/estadisticas.c:29 |
| Libros leídos | apps/estadisticas.c:30, 251 |
| Enfoque | apps/estadisticas.c:31 |
| Sesiones | apps/estadisticas.c:31 |
| Preguntas de test | apps/estadisticas.c:32 |
| Aciertos | apps/estadisticas.c:32 |
| Tarjetas | apps/estadisticas.c:33 |
| Recordatorios | apps/estadisticas.c:34 |
| Noticias leídas | apps/estadisticas.c:35 |
| Compra | apps/estadisticas.c:36 |
| %u min | apps/estadisticas.c:65 |
| %u h %02u | apps/estadisticas.c:66 |
| %u h | apps/estadisticas.c:67 |
| Total: %u | apps/estadisticas.c:87 |
| Total | apps/estadisticas.c:112 |
| Este mes | apps/estadisticas.c:130 |
| Esta semana | apps/estadisticas.c:130, 237, 271 |
| %d día | apps/estadisticas.c:142 |
| %d días | apps/estadisticas.c:142 |
| máx. %s | apps/estadisticas.c:148 |
| TOTAL: %d | apps/estadisticas.c:165 |
| Estadísticas | apps/estadisticas.c:232, 251, 292 |
| Mejor día | apps/estadisticas.c:234 |
| Media/día | apps/estadisticas.c:234, 234 |
| Mejor mes | apps/estadisticas.c:234 |
| Racha | apps/estadisticas.c:236 |
| Día a día | apps/estadisticas.c:237, 237 |
| Mes a mes | apps/estadisticas.c:237 |
| Atrás | apps/estadisticas.c:241, 254, 264, 285 |
| Cambiar | apps/estadisticas.c:242 |
| Dato anterior | apps/estadisticas.c:243 |
| Dato siguiente | apps/estadisticas.c:244 |
| Anterior | apps/estadisticas.c:245 |
| Siguiente | apps/estadisticas.c:246 |
| Sin hora | apps/estadisticas.c:253 |
| Sincroniza para ajustar la hora. | apps/estadisticas.c:253 |
| Sin libros leídos | apps/estadisticas.c:263 |
| Al llegar a la última página se añade aquí. | apps/estadisticas.c:263 |
| Terminados | apps/estadisticas.c:271 |
| Subir | apps/estadisticas.c:278 |
| Bajar | apps/estadisticas.c:279 |
| Abrir | apps/estadisticas.c:284 |

## Test

| Texto | Dónde |
|---|---|
| Test Psicología | apps/tests.c:210 |
| Test TAI | apps/tests.c:210 |
| Test | apps/tests.c:548, 740 |
| Materias | apps/tests.c:550 |
| Vacío | apps/tests.c:556, 593 |
| 1 banco de preguntas | apps/tests.c:557 |
| %d bancos de preguntas | apps/tests.c:558 |
| Subir | apps/tests.c:563, 605, 632, 672 |
| Bajar | apps/tests.c:564, 606, 633, 673 |
| Entrar | apps/tests.c:565 |
| Atrás | apps/tests.c:566, 579, 608, 635, 647, 687, 717 |
| Sin bancos de preguntas | apps/tests.c:576 |
| Añade preguntas en el panel y sincroniza el dispositivo. | apps/tests.c:577 |
| Materia | apps/tests.c:580, 609 |
| Bancos de preguntas | apps/tests.c:587 |
| Sin descargar | apps/tests.c:591 |
| %d para hoy | apps/tests.c:595 |
| %d pregunta | apps/tests.c:597 |
| %d preguntas | apps/tests.c:597 |
| Elegir | apps/tests.c:607 |
| Opciones | apps/tests.c:618 |
| Fallos | apps/tests.c:622 |
| Al azar | apps/tests.c:622 |
| Pendientes | apps/tests.c:622 |
| Repasar | apps/tests.c:625 |
| Todas (%d) | apps/tests.c:626 |
| %d de %d | apps/tests.c:627, 698, 703 |
| Preguntas | apps/tests.c:628 |
| Modo examen | apps/tests.c:629 |
| Sí | apps/tests.c:629 |
| No | apps/tests.c:629 |
| Empezar | apps/tests.c:630, 634 |
| Cambiar | apps/tests.c:634 |
| No se puede abrir | apps/tests.c:643 |
| Sincroniza para volver a descargarlo. | apps/tests.c:644 |
| Volver | apps/tests.c:646 |
| Pregunta %d de %d | apps/tests.c:653 |
| Sin solución | apps/tests.c:660 |
| Correcta | apps/tests.c:660 |
| Incorrecta | apps/tests.c:660 |
| Siguiente | apps/tests.c:662, 686 |
| Ver nota | apps/tests.c:662 |
| Salir | apps/tests.c:663, 675 |
| Bancos | apps/tests.c:664, 676, 718 |
| Responder | apps/tests.c:674 |
| Fallo %d de %d | apps/tests.c:682 |
| Finalizar | apps/tests.c:686 |
| Nota | apps/tests.c:688 |
| Resultado | apps/tests.c:695 |
| Sin nota | apps/tests.c:697 |
| Aciertos | apps/tests.c:700 |
| Preguntas vistas | apps/tests.c:704 |
| Para mañana | apps/tests.c:708 |
| Sin guardar | apps/tests.c:713 |
| Ver fallos | apps/tests.c:716 |
| Otro banco | apps/tests.c:716 |
| Oposiciones y carrera | apps/tests.c:724 |
| Practica con tus bancos de preguntas de TAI y Psicología, y repasa los fallos. | apps/tests.c:725 |
| Repaso espaciado: las preguntas falladas se repiten antes. | apps/tests.c:726 |
| Panel web | apps/tests.c:728 |

## Compra

| Texto | Dónde |
|---|---|
| Editar | apps/listas.c:115 |
| Nuevo artículo | apps/listas.c:117 |
| COMPLETADOS: %d/%d | apps/listas.c:250 |
| PENDIENTES: %d/%d | apps/listas.c:252 |
| Artículos | apps/listas.c:253 |
| Completados | apps/listas.c:259 |
| Lista de la compra | apps/listas.c:259 |
| Guardar | apps/listas.c:275 |
| Sin completados | apps/listas.c:284 |
| Aquí aparecerán los elementos completados. | apps/listas.c:285 |
| Atrás | apps/listas.c:287, 296, 321 |
| Lista vacía | apps/listas.c:291 |
| Mantén OK para añadir. | apps/listas.c:291 |
| Añadir | apps/listas.c:295, 329 |
| Hechos | apps/listas.c:297, 334 |
| Subir | apps/listas.c:312 |
| Bajar | apps/listas.c:313 |
| Volver | apps/listas.c:326 |
| La lista de la compra | apps/listas.c:345 |
| Añade elementos. | apps/listas.c:346 |
| Compatible con el teclado rápido. | apps/listas.c:347 |
| Panel y dispositivo | apps/listas.c:349 |
| Compra | apps/listas.c:361 |

## Recordatorios

| Texto | Dónde |
|---|---|
| Editar | apps/tareas.c:164, 461, 474 |
| Nuevo recordatorio | apps/tareas.c:164 |
| Hora | apps/tareas.c:243, 464 |
| Día | apps/tareas.c:284, 463 |
| Sin fecha | apps/tareas.c:284, 450 |
| Hoy | apps/tareas.c:428, 456, 487 |
| Próximos días | apps/tareas.c:428 |
| Todos | apps/tareas.c:428, 430 |
| TOTAL | apps/tareas.c:429 |
| PENDIENTES | apps/tareas.c:429 |
| Subir | apps/tareas.c:436, 548 |
| Bajar | apps/tareas.c:437, 549 |
| No | apps/tareas.c:448 |
| Cada día | apps/tareas.c:448 |
| Cada semana | apps/tareas.c:448 |
| Cada mes | apps/tareas.c:448 |
| Hora sin ajustar | apps/tareas.c:450 |
| Mañana | apps/tareas.c:456 |
| Recordatorio | apps/tareas.c:460 |
| Nuevo | apps/tareas.c:461 |
| Repetición | apps/tareas.c:465 |
| Cambiar | apps/tareas.c:466 |
| Guardar | apps/tareas.c:466, 502 |
| Descartar | apps/tareas.c:466 |
| Recordatorios | apps/tareas.c:471, 484, 581 |
| Añadir | apps/tareas.c:473, 526 |
| Borrar | apps/tareas.c:475, 476 |
| OK, borrar | apps/tareas.c:475 |
| Elegir | apps/tareas.c:476 |
| Atrás | apps/tareas.c:476, 515, 527, 557 |
| Próximos | apps/tareas.c:484, 487 |
| Completados | apps/tareas.c:484 |
| Hechos | apps/tareas.c:487 |
| Volver | apps/tareas.c:488 |
| Sin completados | apps/tareas.c:512 |
| Aquí aparecerán los elementos completados. | apps/tareas.c:513 |
| Sin próximos recordatorios | apps/tareas.c:520 |
| Mantén OK para añadir. | apps/tareas.c:520, 522 |
| Sin recordatorios para hoy | apps/tareas.c:521 |
| Mantén Atrás para ver los próximos. | apps/tareas.c:521 |
| Todo completado | apps/tareas.c:522 |
| Sin recordatorios | apps/tareas.c:522 |
| Opciones | apps/tareas.c:558 |
| Avisos con fecha y hora | apps/tareas.c:570 |
| Consulta los recordatorios de hoy y los próximos. Se pueden repetir cada día, semana o mes. | apps/tareas.c:571 |
| Muestra primero los recordatorios de hoy. | apps/tareas.c:572 |
| Panel y dispositivo | apps/tareas.c:574 |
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
| Sincroniza para descargarlas. | apps/noticias.c:164, 361 |
| Actualiza el servidor y sincroniza. | apps/noticias.c:169 |
| Anterior | apps/noticias.c:345 |
| Finalizar | apps/noticias.c:346 |
| Siguiente | apps/noticias.c:346 |
| Cerrar | apps/noticias.c:349 |
| Noticias | apps/noticias.c:353, 421 |
| No disponible | apps/noticias.c:356 |
| Las noticias se leen en el dispositivo. | apps/noticias.c:357 |
| Sin descargar | apps/noticias.c:359 |
| Sin noticias | apps/noticias.c:361 |
| Atrás | apps/noticias.c:363, 385 |
| SIN LEER: %d/%d | apps/noticias.c:368 |
| Titulares | apps/noticias.c:369 |
| Subir | apps/noticias.c:379 |
| Bajar | apps/noticias.c:380 |
| Leer | apps/noticias.c:383 |
| Sin leer | apps/noticias.c:384 |
| Leída | apps/noticias.c:384 |
| Titulares y artículos | apps/noticias.c:410 |
| Las noticias, listas para leer en cualquier lugar. | apps/noticias.c:411 |
| Titulares con entradilla. | apps/noticias.c:412 |
| Panel web | apps/noticias.c:414 |

## Horario

| Texto | Dónde |
|---|---|
| %s%d min | apps/horario.c:131 |
| %s%d h | apps/horario.c:132 |
| %s%d h %02d | apps/horario.c:133 |
| Hoy ·  | apps/horario.c:167 |
| Mañana ·  | apps/horario.c:167 |
| Hoy | apps/horario.c:178 |
| LIBRE | apps/horario.c:181 |
| ACTIVIDAD | apps/horario.c:182 |
| ACTIVIDADES | apps/horario.c:182 |
| Libre | apps/horario.c:188 |
| Queda  | apps/horario.c:199 |
| Quedan  | apps/horario.c:199 |
| Hasta las %s | apps/horario.c:205 |
| Sin más actividades | apps/horario.c:208 |
| Mañana libre | apps/horario.c:209 |
| Después %s | apps/horario.c:214 |
| Mañana %s | apps/horario.c:219 |
| Mañana a las %s | apps/horario.c:221 |
| Horario | apps/horario.c:234, 295 |
| Sin fecha | apps/horario.c:235 |
| Sin horario | apps/horario.c:235 |
| Sincroniza para ajustar la hora. | apps/horario.c:237 |
| Añádelo en el panel web y sincroniza el dispositivo. | apps/horario.c:238 |
| Atrás | apps/horario.c:240, 278 |
| Del %d al %d %s | apps/horario.c:252 |
| Del %d %s al %d %s | apps/horario.c:253 |
| Día libre | apps/horario.c:268 |
| Sin actividades. | apps/horario.c:269 |
| Día anterior | apps/horario.c:273 |
| Día siguiente | apps/horario.c:274 |
| Día | apps/horario.c:277 |
| Semana | apps/horario.c:277 |
| Agenda diaria y semanal | apps/horario.c:284 |
| Revisa de un vistazo tu horario, cuánto queda y lo que viene después. También se ve la semana entera. | apps/horario.c:285 |
| Vista semanal y días con horario propio. | apps/horario.c:286 |
| Panel web | apps/horario.c:288 |

## Clima

| Texto | Dónde |
|---|---|
| Sin datos | apps/clima.c:107 |
| Sincroniza para descargar la previsión. | apps/clima.c:107 |
| Sin previsión | apps/clima.c:109 |
| Actualiza el servidor y sincroniza. | apps/clima.c:109 |
| Previsión caducada | apps/clima.c:111 |
| Sincroniza para actualizarla. | apps/clima.c:111 |
| Atrás | apps/clima.c:113, 211 |
| Clima · %s | apps/clima.c:118 |
| Clima | apps/clima.c:119, 228 |
| Hoy | apps/clima.c:132, 210 |
| Mañana | apps/clima.c:132 |
| Datos | apps/clima.c:154 |
| MÁX | apps/clima.c:159 |
| MÍN | apps/clima.c:160 |
| %d,%d mm | apps/clima.c:162 |
| %d km/h | apps/clima.c:164 |
| Lluvia | apps/clima.c:169 |
| Cantidad | apps/clima.c:170 |
| Viento | apps/clima.c:171 |
| Humedad | apps/clima.c:172 |
| Amanece | apps/clima.c:173 |
| Anochece | apps/clima.c:174 |
| YA | apps/clima.c:180 |
| %02d H | apps/clima.c:181 |
| Día anterior | apps/clima.c:206 |
| Día siguiente | apps/clima.c:207 |
| Primero | apps/clima.c:210 |
| Previsión semanal | apps/clima.c:217 |
| Temperatura, lluvia, viento y humedad para los próximos siete días. | apps/clima.c:218 |
| Diseño adaptado a cada tema. | apps/clima.c:219 |
| Panel web | apps/clima.c:221 |
| Despejado | nucleo/clima.c:43 |
| Nubes y claros | nucleo/clima.c:43 |
| Nublado | nucleo/clima.c:43, 46 |
| Niebla | nucleo/clima.c:44 |
| Llovizna | nucleo/clima.c:44 |
| Lluvia | nucleo/clima.c:44 |
| Chubascos | nucleo/clima.c:45 |
| Nieve | nucleo/clima.c:45 |
| Tormenta | nucleo/clima.c:45 |
| Domingo | nucleo/clima.c:55 |
| Lunes | nucleo/clima.c:55 |
| Martes | nucleo/clima.c:55 |
| Miércoles | nucleo/clima.c:55 |
| Jueves | nucleo/clima.c:56 |
| Viernes | nucleo/clima.c:56 |
| Sábado | nucleo/clima.c:56 |
| ene | nucleo/clima.c:57 |
| feb | nucleo/clima.c:57 |
| mar | nucleo/clima.c:57 |
| abr | nucleo/clima.c:57 |
| may | nucleo/clima.c:57 |
| jun | nucleo/clima.c:57 |
| jul | nucleo/clima.c:58 |
| ago | nucleo/clima.c:58 |
| sep | nucleo/clima.c:58 |
| oct | nucleo/clima.c:58 |
| nov | nucleo/clima.c:58 |
| dic | nucleo/clima.c:58 |

## Pomodoro

| Texto | Dónde |
|---|---|
| enfoque | apps/pomodoro.c:132 |
| descanso | apps/pomodoro.c:132 |
| %d min de %s | apps/pomodoro.c:138 |
| hasta las %02d:%02d | apps/pomodoro.c:142 |
| en pausa | apps/pomodoro.c:145 |
| min de %s | apps/pomodoro.c:147 |
| %d de %d hasta el descanso largo | apps/pomodoro.c:150 |
| Ciclo completo | apps/pomodoro.c:152 |
| Salir | apps/pomodoro.c:155 |
| Iniciar | apps/pomodoro.c:156 |
| Pausar | apps/pomodoro.c:157 |
| Reanudar | apps/pomodoro.c:157 |
| Historial | apps/pomodoro.c:158 |
| Ajustes | apps/pomodoro.c:159, 265 |
| Saltar | apps/pomodoro.c:160 |
| Reiniciar | apps/pomodoro.c:161 |
| %u min | apps/pomodoro.c:166 |
| %u h %02u | apps/pomodoro.c:167 |
| %u h | apps/pomodoro.c:168 |
| Esta semana | apps/pomodoro.c:172 |
| Día a día | apps/pomodoro.c:172, 172 |
| Mes a mes | apps/pomodoro.c:172 |
| %d de %d sesión | apps/pomodoro.c:223 |
| %d de %d sesiones | apps/pomodoro.c:223 |
| Enfoque | apps/pomodoro.c:229, 261 |
| Sesiones | apps/pomodoro.c:232 |
| Descanso | apps/pomodoro.c:235, 261 |
| Media/día | apps/pomodoro.c:238 |
| %d día | apps/pomodoro.c:241 |
| %d días | apps/pomodoro.c:241 |
| Racha | apps/pomodoro.c:242 |
| máx. %s | apps/pomodoro.c:248 |
| Atrás | apps/pomodoro.c:255, 276, 293 |
| Anterior | apps/pomodoro.c:256 |
| Siguiente | apps/pomodoro.c:257 |
| Descanso largo | apps/pomodoro.c:261 |
| Sesiones por ciclo | apps/pomodoro.c:262 |
| Objetivo diario | apps/pomodoro.c:262 |
| Aviso al acabar | apps/pomodoro.c:262 |
| Corto | apps/pomodoro.c:263 |
| Normal | apps/pomodoro.c:263 |
| Largo | apps/pomodoro.c:263 |
| %d min | apps/pomodoro.c:268 |
| Ninguno | apps/pomodoro.c:270 |
| %d sesión | apps/pomodoro.c:271 |
| %d sesiones | apps/pomodoro.c:271 |
| Reiniciar ciclo | apps/pomodoro.c:274 |
| Elegir | apps/pomodoro.c:278 |
| Menos | apps/pomodoro.c:280 |
| Más | apps/pomodoro.c:281 |
| Pomodoro | apps/pomodoro.c:289, 320 |
| Sin hora | apps/pomodoro.c:291 |
| Sincroniza para ajustar la hora. | apps/pomodoro.c:292 |
| Temporizador de estudio | apps/pomodoro.c:309 |
| Alterna periodos de enfoque y descanso, con objetivo diario e historial. Sigue activo con la aplicación cerrada. | apps/pomodoro.c:310 |
| Diseño adaptado a cada tema. | apps/pomodoro.c:311 |
| Este dispositivo | apps/pomodoro.c:313 |

## Libros

| Texto | Dónde |
|---|---|
| Preparando el libro… | apps/libros.c:407 |
| Solo la primera vez. | apps/libros.c:408 |
| Atrás | apps/libros.c:410, 432, 455, 462, 481 |
| Letra menor | apps/libros.c:427 |
| Letra mayor | apps/libros.c:428 |
| Menor | apps/libros.c:429 |
| Mayor | apps/libros.c:430 |
| Listo | apps/libros.c:431 |
| Anterior | apps/libros.c:437 |
| Siguiente | apps/libros.c:438 |
| Letra | apps/libros.c:441 |
| Cerrar | apps/libros.c:442 |
| Libros | apps/libros.c:446, 555 |
| Sin tarjeta SD | apps/libros.c:452 |
| Los libros se leen en el dispositivo. | apps/libros.c:453 |
| Sin libros | apps/libros.c:459 |
| Súbelos en el panel web y sincroniza el dispositivo. | apps/libros.c:460 |
| Biblioteca | apps/libros.c:470 |
| Subir | apps/libros.c:476 |
| Bajar | apps/libros.c:477 |
| Leer | apps/libros.c:480 |
| Libros de tu tarjeta SD | apps/libros.c:544 |
| Lee tus libros allá donde estés, en formato .epub o .txt. | apps/libros.c:545 |
| Hasta 400 libros en la tarjeta SD, ordenados por título. | apps/libros.c:546 |
| Tarjeta SD | apps/libros.c:548 |

## Calendario

| Texto | Dónde |
|---|---|
| Recordatorio%s%s | apps/calendario.c:125 |
| HASTA  | apps/calendario.c:132 |
| TODO EL DÍA | apps/calendario.c:134 |
| Hasta %d %s | apps/calendario.c:140 |
| Calendario | apps/calendario.c:152, 199 |
| Sin fecha | apps/calendario.c:154 |
| Sincroniza para ajustar la hora. | apps/calendario.c:154 |
| Atrás | apps/calendario.c:155, 182 |
| Hoy ·  | apps/calendario.c:166 |
| Mañana ·  | apps/calendario.c:166 |
| Día anterior | apps/calendario.c:176 |
| Día siguiente | apps/calendario.c:177 |
| Sem - | apps/calendario.c:178 |
| Sem + | apps/calendario.c:179 |
| Próximo | apps/calendario.c:180 |
| Hoy | apps/calendario.c:180, 181 |
| Eventos y recordatorios | apps/calendario.c:188 |
| Echa un vistazo al mes y a tus eventos. | apps/calendario.c:189 |
| Incluye los recordatorios, excepto los diarios. | apps/calendario.c:190 |
| Panel web | apps/calendario.c:192 |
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
| Tarjetas | apps/tarjetas.c:161, 255 |
| Sin tarjetas | apps/tarjetas.c:163 |
| Crea un mazo en el panel y sincroniza el dispositivo. | apps/tarjetas.c:163 |
| Atrás | apps/tarjetas.c:164, 186, 216, 225 |
| Mazos | apps/tarjetas.c:168, 215 |
| Sin descargar | apps/tarjetas.c:172 |
| Vacío | apps/tarjetas.c:173 |
| %d para hoy | apps/tarjetas.c:174 |
| %d nueva | apps/tarjetas.c:175 |
| %d nuevas | apps/tarjetas.c:175 |
| Al día | apps/tarjetas.c:176 |
| Subir | apps/tarjetas.c:181 |
| Bajar | apps/tarjetas.c:182 |
| Estudiar | apps/tarjetas.c:185 |
| Repaso completado | apps/tarjetas.c:197 |
| %d de %d | apps/tarjetas.c:199 |
| Aciertos | apps/tarjetas.c:201 |
| Nuevas | apps/tarjetas.c:204 |
| Para mañana | apps/tarjetas.c:208 |
| Sin guardar | apps/tarjetas.c:212 |
| Tarjeta %d de %d | apps/tarjetas.c:219 |
| Queda %d | apps/tarjetas.c:220 |
| Quedan %d | apps/tarjetas.c:220 |
| No se puede abrir | apps/tarjetas.c:224 |
| Sincroniza para volver a descargarlo. | apps/tarjetas.c:224 |
| ¿La sabías? | apps/tarjetas.c:229 |
| No | apps/tarjetas.c:232 |
| Sí | apps/tarjetas.c:233 |
| Girar | apps/tarjetas.c:235 |
| Salir | apps/tarjetas.c:237 |
| Tarjetas de estudio | apps/tarjetas.c:244 |
| Repasa con tarjetas de dos caras. Las falladas se repiten hasta acertarlas. | apps/tarjetas.c:245 |
| Primera versión. | apps/tarjetas.c:246 |
| Panel web | apps/tarjetas.c:248 |
| (sin nombre) | apps/estudio.c:75 |

## Notas

| Texto | Dónde |
|---|---|
| Título | apps/notas.c:126 |
| Añadir | apps/notas.c:126, 229 |
| Nueva nota | apps/notas.c:208 |
| Notas | apps/notas.c:208, 277 |
| Nota | apps/notas.c:208 |
| ¿Borrar esta nota? | apps/notas.c:210 |
| También se borrará en el panel web. | apps/notas.c:210 |
| Borrar | apps/notas.c:212, 230 |
| No | apps/notas.c:213 |
| Guardar | apps/notas.c:221, 247 |
| Atrás | apps/notas.c:231, 259 |
| TOTAL: %d | apps/notas.c:236 |
| Todas | apps/notas.c:237 |
| Sin título | apps/notas.c:240 |
| Sin notas | apps/notas.c:243 |
| Mantén OK para escribir una. | apps/notas.c:243 |
| Subir | apps/notas.c:252 |
| Bajar | apps/notas.c:253 |
| Leer | apps/notas.c:256 |
| Nueva | apps/notas.c:258 |
| Notas personales | apps/notas.c:266 |
| Consulta las notas del panel web, amplíalas o crea otras. | apps/notas.c:267 |
| Líneas más largas y teclado rápido. | apps/notas.c:268 |
| Panel y dispositivo | apps/notas.c:270 |

## Teclados

| Texto | Dónde |
|---|---|
| Palabra desconocida. | nucleo/teclado.c:465 |
| Mantén el segundo botón y | nucleo/teclado.c:466 |
| elige Letras para escribirla. | nucleo/teclado.c:467 |
| Una pulsación por letra. | nucleo/teclado.c:469 |
| Lado derecho: aceptar o cambiar. | nucleo/teclado.c:470 |
| Lado izquierdo: borrar. | nucleo/teclado.c:471 |
| Punto | nucleo/teclado.c:479 |
| Coma | nucleo/teclado.c:479 |
| Letras | nucleo/teclado.c:479 |
| Borrar | nucleo/teclado.c:481, 495 |
| Palabra | nucleo/teclado.c:482 |
| Volver | nucleo/teclado.c:483, 496 |
| Signos | nucleo/teclado.c:483 |
| Izq. | nucleo/teclado.c:489 |
| Der. | nucleo/teclado.c:490 |
| Arriba | nucleo/teclado.c:491 |
| Abajo | nucleo/teclado.c:492 |
| Escribir | nucleo/teclado.c:493 |
| Mayúscula | nucleo/teclado.c:494 |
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
| Restaurar | apps/completar.c:58 |
| Deshacer | apps/completar.c:59 |
| Desmarcar | apps/completar.c:60 |
| Marcar | apps/completar.c:60 |

## Encendido, tarjeta SD y avisos

| Texto | Dónde |
|---|---|
| y %d más | nucleo/aviso.c:217, 583 |
| Apagado | nucleo/aviso.c:227, 652 |
| Pulsa cualquier botón | nucleo/aviso.c:227, 652 |
| Última hora | nucleo/aviso.c:421 |
| Recordatorios | nucleo/aviso.c:576, 963 |
| Inicio | nucleo/aviso.c:610, 615 |
| Recordatorio | nucleo/aviso.c:963 |
| Memoria insuficiente. | esp32/nitr0s/main/contenido.c:83 |
| Inserta la tarjeta SD. | esp32/nitr0s/main/contenido.c:93, 130 |
| Error al escribir en la tarjeta SD. | esp32/nitr0s/main/contenido.c:103, 206, 223 |
| Sincroniza para descargarlo. | esp32/nitr0s/main/contenido.c:122, 140 |
| El archivo es demasiado grande. | esp32/nitr0s/main/contenido.c:150 |
| Archivo dañado. Sincroniza otra vez. | esp32/nitr0s/main/contenido.c:160 |
| Sin conexión con el servidor. | esp32/nitr0s/main/contenido.c:183 |
| No disponible en el servidor. | esp32/nitr0s/main/contenido.c:188 |
| Descarga dañada. Sincroniza otra vez. | esp32/nitr0s/main/contenido.c:198 |
| Tarjeta SD llena. | esp32/nitr0s/main/contenido.c:215 |
| Libro | esp32/nitr0s/main/librospi.c:73 |
| Redes guardadas: %d | esp32/nitr0s/main/nitr0s.c:1221 |
| Fin del enfoque | esp32/nitr0s/main/nitr0s.c:1664 |
| Fin del descanso | esp32/nitr0s/main/nitr0s.c:1664 |
| APAGADO | esp32/nitr0s/main/nitr0s.c:1914, 1942, 1974, 2232 |
| ENCENDIENDO | esp32/nitr0s/main/nitr0s.c:1974, 2232, 2620 |

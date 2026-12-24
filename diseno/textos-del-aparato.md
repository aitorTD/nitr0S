# Los textos del aparato

<!-- Hecho por herramientas/textos.py: no se toca a mano. -->

Los 823 textos que puede enseñar el firmware, sacados del código con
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
| Al menú | nucleo/lanzador.c:438 |
| AHORA MISMO | nucleo/lanzador.c:458 |
| HACE %d MIN | nucleo/lanzador.c:459 |
| HACE %d H | nucleo/lanzador.c:460 |
| HACE %d DÍAS | nucleo/lanzador.c:461 |
| AL DÍA | nucleo/lanzador.c:566 |
| PENDIENTE | nucleo/lanzador.c:567 |
| ERROR AL SINCRONIZAR | nucleo/lanzador.c:568 |
| nitr0S | nucleo/lanzador.c:585, 710 |
| DESPEJADO | nucleo/lanzador.c:619 |
| NUBES | nucleo/lanzador.c:619 |
| LLUVIA | nucleo/lanzador.c:619 |
| Sin apps | nucleo/lanzador.c:660 |
| Vuelve a instalar nitr0S. | nucleo/lanzador.c:661 |
| +%d min | nucleo/lanzador.c:671 |
| %d min | nucleo/lanzador.c:671 |
| Anterior | nucleo/lanzador.c:686 |
| Siguiente | nucleo/lanzador.c:687 |
| Fila - | nucleo/lanzador.c:688 |
| Fila + | nucleo/lanzador.c:689 |
| Abrir | nucleo/lanzador.c:690 |
| Dormir | nucleo/lanzador.c:691 |
| %s · A LAS %s | nucleo/lanzador.c:705 |
| APAGADO | nucleo/lanzador.c:710 |
| Encender | nucleo/lanzador.c:713 |
| Nada | nucleo/trozos.c:10 |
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
| QUEDAN | nucleo/trozos.c:165 |
| PENDIENTES | nucleo/trozos.c:165 |
| El aparato | nucleo/portada.c:160 |
| está apagado. | nucleo/portada.c:161 |
| Página | nucleo/render.c:1107 |
| PÁGINA | nucleo/render.c:1107 |
| App | nucleo/render.c:1109 |
| Día | nucleo/render.c:1110 |
| DÍA | nucleo/render.c:1110 |
| Semana | nucleo/render.c:1112, 4409 |
| SEMANA | nucleo/render.c:1112 |
| SIN EMPEZAR | nucleo/render.c:1337 |
| TERMINADO | nucleo/render.c:1338 |
| LEÍDO %d%% | nucleo/render.c:1339 |
|   sin datos todavía | nucleo/render.c:2191 |
| Sin datos de tiempo | nucleo/render.c:2307 |
| SIN DATOS DE TIEMPO | nucleo/render.c:2550 |
| Inicio | nucleo/render.c:2674 |
|   SIN SINCRONIZAR | nucleo/render.c:2679, 2684 |
| DATOS: %s | nucleo/render.c:2748 |
| Por horas | nucleo/render.c:2806 |
| La semana | nucleo/render.c:2825 |
| Ahora | nucleo/render.c:2885 |
| Nada apuntado. | nucleo/render.c:3179 |
| Y %d MÁS | nucleo/render.c:3187, 3363 |
| Nada este día. | nucleo/render.c:3352 |
| Últimos días | nucleo/render.c:3432 |
| GRIS: CON CABLE | nucleo/render.c:3432 |
| Tamaño de letra | nucleo/render.c:3642 |
| Aa | nucleo/render.c:3650, 3652 |
| Enfoque | nucleo/render.c:3986 |
| Descanso | nucleo/render.c:3986 |
| Descanso largo | nucleo/render.c:3986 |
| Pomodoro | nucleo/render.c:3997, 4414 |
| Pulsa cualquier botón | nucleo/render.c:4079, 4209, 4233, 4274 |
| ¡Tiempo! | nucleo/render.c:4136 |
| Recordatorio | nucleo/render.c:4140, 4218 |
| y %d más | nucleo/render.c:4199, 4307 |
| Apagado | nucleo/render.c:4209, 4233, 4274 |
| Recordatorios | nucleo/render.c:4218 |
| Aceptar | nucleo/render.c:4272, 4272 |
| Hoy | nucleo/render.c:4409, 4410 |
| Mes | nucleo/render.c:4409 |
| Todo | nucleo/render.c:4409 |
| Esta semana | nucleo/render.c:4410 |
| Este mes | nucleo/render.c:4410 |
| Desde siempre | nucleo/render.c:4410 |
| Abrir | nucleo/render.c:4650 |
| Obtener | nucleo/render.c:4650 |
| %d de %d | nucleo/render.c:5082 |
| Ant | nucleo/vista.h:250 |
| Sig | nucleo/vista.h:251 |

## Ajustes

| Texto | Dónde |
|---|---|
| Nunca | apps/estado.c:183 |
| Al día | apps/estado.c:184, 812 |
| Pendiente | apps/estado.c:185 |
| Con errores | apps/estado.c:186 |
| %d días | apps/estado.c:192 |
| %d h | apps/estado.c:193 |
| Cargando | apps/estado.c:205, 1432 |
| Sin lectura | apps/estado.c:207 |
| En hora | apps/estado.c:216 |
| Sin ajustar | apps/estado.c:216 |
| Sin registro | apps/estado.c:221 |
| %s · %u reinicio%s | apps/estado.c:224 |
| Ninguno | apps/estado.c:224, 227 |
|  (repite) | apps/estado.c:308 |
| Identificar tecla | apps/estado.c:357 |
| Pulsa una | apps/estado.c:359 |
| Pulsa OK | apps/estado.c:361, 399 |
| Combinación %d | apps/estado.c:374 |
| Pulsa dos a la vez | apps/estado.c:376 |
| Mantén OK | apps/estado.c:382 |
| Valores de fábrica | apps/estado.c:389 |
| Restaurar | apps/estado.c:390 |
| Pulsa solo una | apps/estado.c:405 |
| Es «%s» | apps/estado.c:410 |
| Pulsa dos teclas a la vez. Han llegado %d. | apps/estado.c:420 |
| Falta una tecla para «%s». | apps/estado.c:442 |
| No se ha podido guardar. | apps/estado.c:447 |
| Señal buena | apps/estado.c:458 |
| Señal media | apps/estado.c:459 |
| Señal débil | apps/estado.c:460 |
| Mantén para olvidar | apps/estado.c:471 |
| Guardada | apps/estado.c:473 |
| Guardada · %s | apps/estado.c:475 |
| Abierta · %s | apps/estado.c:480 |
| Buscando redes… | apps/estado.c:521 |
| No disponible | apps/estado.c:525 |
| Ninguna | apps/estado.c:539 |
| %d encontradas | apps/estado.c:541 |
| Conectado | apps/estado.c:556 |
| Clave incorrecta | apps/estado.c:558 |
| Conectando a %s… | apps/estado.c:592, 613 |
| Clave de %s | apps/estado.c:596 |
| Red olvidada | apps/estado.c:640 |
| Error al olvidar | apps/estado.c:640 |
| Notas del parche | apps/estado.c:713, 822 |
| %.*s · Sin instalar | apps/estado.c:718 |
| Más nueva | apps/estado.c:722 |
| Más vieja | apps/estado.c:723 |
| Atrás | apps/estado.c:726, 836, 911, 1026, 1075, 1150, 1412, 1465, 1517 |
| Instalando %s | apps/estado.c:775 |
| Error al instalar | apps/estado.c:790 |
| Versión | apps/estado.c:802, 1504 |
| Espera | apps/estado.c:805, 1374 |
| nitr0S | apps/estado.c:809 |
| Versión actual | apps/estado.c:810 |
| OK para confirmar | apps/estado.c:811 |
| Batería baja | apps/estado.c:811, 826 |
| Descargando %d %% | apps/estado.c:816 |
| Sincroniza antes | apps/estado.c:817 |
| No arrancaba | apps/estado.c:818 |
| Actualización | apps/estado.c:820, 1505 |
| Versión anterior | apps/estado.c:824 |
| OK, confirmar | apps/estado.c:826 |
| Último fallo | apps/estado.c:828, 1507 |
| Subir | apps/estado.c:832, 1019, 1071, 1147, 1408, 1512 |
| Bajar | apps/estado.c:833, 1020, 1072, 1148, 1409, 1513 |
| Leer | apps/estado.c:834 |
| Volver | apps/estado.c:835 |
| Instalar | apps/estado.c:835 |
| Mover  | apps/estado.c:896 |
| Aplicaciones | apps/estado.c:897 |
| Izq. | apps/estado.c:905 |
| Der. | apps/estado.c:906 |
| Arriba | apps/estado.c:907, 977, 977, 1347 |
| Abajo | apps/estado.c:908, 977, 977, 1348 |
| Soltar | apps/estado.c:909 |
| Mover | apps/estado.c:909 |
| Quitar | apps/estado.c:910, 1013, 1121 |
| Cancelar | apps/estado.c:911 |
| Nada | apps/estado.c:960 |
| Logotipo | apps/estado.c:960 |
| %s y %d más | apps/estado.c:966 |
| En uso | apps/estado.c:977, 1002, 1008, 1066, 1067 |
| En medio | apps/estado.c:977 |
| Pantalla | apps/estado.c:978, 1493 |
| Temas | apps/estado.c:978, 989 |
| Widgets | apps/estado.c:978 |
| Al apagar | apps/estado.c:978 |
| Aspecto | apps/estado.c:979, 979 |
| Hasta dos | apps/estado.c:979 |
| Hasta tres | apps/estado.c:979 |
| Elegir | apps/estado.c:985, 1410, 1516 |
| Pantalla de apagado | apps/estado.c:992 |
| Widgets del inicio | apps/estado.c:992 |
| Aplicaciones del inicio | apps/estado.c:995 |
| Calibrar pantalla | apps/estado.c:998 |
| Aplicar | apps/estado.c:1003 |
| Poner | apps/estado.c:1014 |
| Teclados | apps/estado.c:1064, 1500 |
| Para escribir | apps/estado.c:1065 |
| Letra a letra | apps/estado.c:1066, 1501 |
| Rápido | apps/estado.c:1067, 1501 |
| Faltan teclas | apps/estado.c:1067 |
| Palabras aprendidas | apps/estado.c:1069 |
| OK, olvidar | apps/estado.c:1069 |
| Usar | apps/estado.c:1073 |
| Olvidar | apps/estado.c:1074, 1411 |
| Sincronizar | apps/estado.c:1121, 1139, 1490 |
| Todos los días, también apagado | apps/estado.c:1121 |
| Automática | apps/estado.c:1137 |
| En casa | apps/estado.c:1137 |
| Fuera de casa | apps/estado.c:1137 |
| Todos los días | apps/estado.c:1137 |
| Con la Pi | apps/estado.c:1140 |
| Sincronizar ahora | apps/estado.c:1141 |
| Cambiar | apps/estado.c:1149, 1351, 1410 |
| Ahora | apps/estado.c:1149 |
| Teclas | apps/estado.c:1323, 1498 |
| Asígnala a otra tecla. | apps/estado.c:1324 |
| Funciones | apps/estado.c:1338 |
| Antes | apps/estado.c:1349 |
| Después | apps/estado.c:1350 |
| Guardar | apps/estado.c:1352 |
| Conectar | apps/estado.c:1361 |
| Wifi | apps/estado.c:1365, 1394, 1487 |
| Redes | apps/estado.c:1386 |
| Desactivado | apps/estado.c:1391, 1487 |
| Activado | apps/estado.c:1392 |
| Sin conexión | apps/estado.c:1393, 1488 |
| Buscar redes | apps/estado.c:1402 |
| Batería | apps/estado.c:1417, 1491 |
| Batería sin lectura | apps/estado.c:1423 |
| Reinicia el aparato. | apps/estado.c:1423 |
| Quedan %s | apps/estado.c:1430 |
| %d,%d días | apps/estado.c:1454 |
| Midiendo | apps/estado.c:1456, 1457 |
| %d mV | apps/estado.c:1459 |
| Consumo diario | apps/estado.c:1460 |
| Duración | apps/estado.c:1461 |
| Tensión | apps/estado.c:1462 |
| Ajustes | apps/estado.c:1479, 1530 |
| Aparato | apps/estado.c:1481 |
| App Store | apps/estado.c:1495 |
| Estadísticas | apps/estado.c:1496 |
| Reloj | apps/estado.c:1497 |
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
| Elegir (largo) | nucleo/teclas.c:173 |
| Atrás (largo) | nucleo/teclas.c:174 |
| Sincronizar | nucleo/teclas.c:175 |
| Poner a punto | nucleo/teclas.c:176 |
| Izquierda | nucleo/teclas.c:177 |
| Derecha | nucleo/teclas.c:178 |
| Apagar | nucleo/teclas.c:179 |
| sin uso | nucleo/teclas.c:180 |
| nitr0S | nucleo/maquetas.c:45 |
| Limpio | nucleo/maquetas.c:71 |
| Papel | nucleo/maquetas.c:97 |
| Clásico | nucleo/maquetas.c:122 |
| Cupertino | nucleo/maquetas.c:151 |
| Windows 95 | nucleo/maquetas.c:177 |
| Outer Wilds | nucleo/maquetas.c:205 |
| Abisal | nucleo/maquetas.c:235 |
| Vinilo | nucleo/maquetas.c:262 |
| Alhambra | nucleo/maquetas.c:291 |
| Menhir | nucleo/maquetas.c:317 |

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
| %u en total | apps/estadisticas.c:87 |
| Desde siempre | apps/estadisticas.c:112 |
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
| Volver | apps/estadisticas.c:241 |
| Otra | apps/estadisticas.c:242, 244 |
| La de antes | apps/estadisticas.c:243 |
| Anterior | apps/estadisticas.c:245 |
| Siguiente | apps/estadisticas.c:246 |
| Sin hora | apps/estadisticas.c:253 |
| Sincroniza para ponerlo en hora. | apps/estadisticas.c:253 |
| Atrás | apps/estadisticas.c:254, 264, 285 |
| Ninguno todavía | apps/estadisticas.c:263 |
| Al llegar a la última página se apunta aquí. | apps/estadisticas.c:263 |
| Terminados | apps/estadisticas.c:271 |
| Subir | apps/estadisticas.c:278 |
| Bajar | apps/estadisticas.c:279 |
| Abrir | apps/estadisticas.c:284 |

## Test

| Texto | Dónde |
|---|---|
| Test Psicología | apps/tests.c:210 |
| Test TAI | apps/tests.c:210 |
| Test | apps/tests.c:548, 741 |
| Materias | apps/tests.c:550 |
| Vacío | apps/tests.c:556, 593 |
| 1 banco | apps/tests.c:557 |
| %d bancos | apps/tests.c:558 |
| Subir | apps/tests.c:563, 605, 632, 672 |
| Bajar | apps/tests.c:564, 606, 633, 673 |
| Entrar | apps/tests.c:565 |
| Atrás | apps/tests.c:566, 579, 608, 635, 647, 687, 717 |
| Sin bancos | apps/tests.c:576 |
| Añade preguntas en el panel y sincroniza. | apps/tests.c:577 |
| Materia | apps/tests.c:580, 609 |
| Bancos | apps/tests.c:587, 664, 676, 718 |
| Sin descargar | apps/tests.c:591 |
| %d para hoy | apps/tests.c:595 |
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
| Sincroniza para descargarlo otra vez. | apps/tests.c:644 |
| Volver | apps/tests.c:646 |
| Pregunta %d de %d | apps/tests.c:653 |
| Sin solución | apps/tests.c:660 |
| Correcta | apps/tests.c:660 |
| Incorrecta | apps/tests.c:660 |
| Siguiente | apps/tests.c:662 |
| Ver nota | apps/tests.c:662 |
| Dejarlo | apps/tests.c:663, 675 |
| Responder | apps/tests.c:674 |
| Fallo %d de %d | apps/tests.c:682 |
| Otro | apps/tests.c:686 |
| Acabar | apps/tests.c:686 |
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
| Haz tests de tus bancos de preguntas de TAI y de Psicología. Cada pregunta vuelve el día que toca para que no se te olvide, y puedes repasar solo los fallos. | apps/tests.c:725 |
| Las preguntas vuelven con el tiempo, y las que fallas, antes. | apps/tests.c:727 |
| Panel web | apps/tests.c:729 |

## Compra

| Texto | Dónde |
|---|---|
| Corregir | apps/listas.c:115 |
| Artículo nuevo | apps/listas.c:117 |
| HECHOS: %d/%d | apps/listas.c:250 |
| PENDIENTES: %d/%d | apps/listas.c:252 |
| Artículos | apps/listas.c:253 |
| Completados | apps/listas.c:259 |
| Lista de la compra | apps/listas.c:259 |
| Guardar | apps/listas.c:275 |
| Sin completados | apps/listas.c:284 |
| Lo que marques aparecerá aquí. | apps/listas.c:285 |
| Atrás | apps/listas.c:287, 296, 321 |
| Lista vacía | apps/listas.c:291 |
| Mantén OK para añadir. | apps/listas.c:291 |
| Añadir | apps/listas.c:295, 329 |
| Hechos | apps/listas.c:297, 334 |
| Subir | apps/listas.c:312 |
| Bajar | apps/listas.c:313 |
| Volver | apps/listas.c:326 |
| La lista de la compra | apps/listas.c:345 |
| Apunta lo que falta desde aquí o desde el panel y márcalo en la tienda. Lo comprado se guarda en Completados. | apps/listas.c:346 |
| Teclado rápido: se elige en Ajustes, en Teclados. | apps/listas.c:348 |
| Panel web y aparato | apps/listas.c:350 |
| Compra | apps/listas.c:362 |

## Recordatorios

| Texto | Dónde |
|---|---|
| Corregir | apps/tareas.c:164 |
| Recordatorio nuevo | apps/tareas.c:164 |
| Hora | apps/tareas.c:243, 464 |
| Día | apps/tareas.c:284, 463 |
| Sin fecha | apps/tareas.c:284, 450 |
| Hoy | apps/tareas.c:428, 456, 487 |
| Próximos días | apps/tareas.c:428 |
| Hechos | apps/tareas.c:428, 487 |
| HECHOS | apps/tareas.c:429 |
| PENDIENTES | apps/tareas.c:429 |
| Por hacer | apps/tareas.c:430 |
| Subir | apps/tareas.c:436, 548 |
| Bajar | apps/tareas.c:437, 549 |
| No | apps/tareas.c:448 |
| Cada día | apps/tareas.c:448 |
| Cada semana | apps/tareas.c:448 |
| Cada mes | apps/tareas.c:448 |
| El reloj no está en hora | apps/tareas.c:450 |
| Mañana | apps/tareas.c:456 |
| Recordatorio | apps/tareas.c:460 |
| Nuevo | apps/tareas.c:461 |
| Cambiar | apps/tareas.c:461, 466 |
| Se repite | apps/tareas.c:465 |
| Guardar | apps/tareas.c:466, 502 |
| Descartar | apps/tareas.c:466 |
| Recordatorios | apps/tareas.c:471, 484, 582 |
| Apuntar uno nuevo | apps/tareas.c:473 |
| Cambiar este | apps/tareas.c:474 |
| Borrar este | apps/tareas.c:475 |
| OK, borrar | apps/tareas.c:475 |
| Borrar | apps/tareas.c:476 |
| Elegir | apps/tareas.c:476 |
| Atrás | apps/tareas.c:476, 515, 527, 557 |
| Próximos | apps/tareas.c:484, 487 |
| Completados | apps/tareas.c:484 |
| Volver | apps/tareas.c:488 |
| Sin completados | apps/tareas.c:512 |
| Lo que marques aparecerá aquí. | apps/tareas.c:513 |
| Sin próximos | apps/tareas.c:520 |
| Mantén OK para añadir. | apps/tareas.c:520, 522 |
| Nada para hoy | apps/tareas.c:521 |
| Mantén Atrás para ver los próximos días. | apps/tareas.c:521 |
| Todo hecho | apps/tareas.c:522 |
| Sin recordatorios | apps/tareas.c:522 |
| Apuntar | apps/tareas.c:526 |
| Más | apps/tareas.c:558 |
| Recordatorios con su hora | apps/tareas.c:570 |
| Lo que tienes para hoy, y lo de otros días en Próximos. Los que se repiten vuelven solos el día que toca. | apps/tareas.c:571 |
| Al abrirla sale solo lo de hoy. Mantén Atrás para ver los próximos días. | apps/tareas.c:573 |
| Panel web y aparato | apps/tareas.c:575 |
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
| Actualiza la Pi y sincroniza. | apps/noticias.c:169 |
| Anterior | apps/noticias.c:345 |
| Terminar | apps/noticias.c:346 |
| Siguiente | apps/noticias.c:346 |
| Cerrar | apps/noticias.c:349 |
| Noticias | apps/noticias.c:353, 422 |
| No disponible | apps/noticias.c:356 |
| Las noticias se leen en el aparato. | apps/noticias.c:357 |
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
| El periódico de cada día | apps/noticias.c:410 |
| Los titulares de tus fuentes, con el texto entero para leerlo sin conexión. Lo que ya has leído se queda al final. | apps/noticias.c:411 |
| Los titulares, como en un periódico: con su entradilla. | apps/noticias.c:413 |
| Panel web | apps/noticias.c:415 |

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
| COSA | apps/horario.c:182 |
| COSAS | apps/horario.c:182 |
| Libre | apps/horario.c:188 |
| Quedan  | apps/horario.c:198 |
| Hasta las %s | apps/horario.c:204 |
| Nada más por hoy | apps/horario.c:207 |
| Mañana, libre | apps/horario.c:208 |
| Luego %s | apps/horario.c:213 |
| Mañana %s | apps/horario.c:218 |
| Mañana a las %s | apps/horario.c:220 |
| Horario | apps/horario.c:233, 295 |
| Sin fecha | apps/horario.c:234 |
| Sin horario | apps/horario.c:234 |
| Sincroniza para poner el reloj en hora. | apps/horario.c:236 |
| Créalo en el panel web y sincroniza. | apps/horario.c:237 |
| Atrás | apps/horario.c:239, 277 |
| Del %d al %d %s | apps/horario.c:251 |
| Del %d %s al %d %s | apps/horario.c:252 |
| Día libre | apps/horario.c:267 |
| Sin nada en el horario. | apps/horario.c:268 |
| Día anterior | apps/horario.c:272 |
| Día siguiente | apps/horario.c:273 |
| Día | apps/horario.c:276 |
| Semana | apps/horario.c:276 |
| Tu día, hora a hora | apps/horario.c:283 |
| Mira de un vistazo qué toca ahora, cuánto le queda y qué viene después. También se ve la semana entera. | apps/horario.c:284 |
| Vista de la semana, y días con un horario propio. | apps/horario.c:286 |
| Panel web | apps/horario.c:288 |

## Clima

| Texto | Dónde |
|---|---|
| Sin datos | apps/clima.c:107 |
| Sincroniza para descargar el tiempo. | apps/clima.c:107 |
| Sin previsión | apps/clima.c:109 |
| Actualiza la Pi y sincroniza. | apps/clima.c:109 |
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
| El tiempo de la semana | apps/clima.c:217 |
| Temperatura, lluvia, viento y humedad de hoy y de los próximos siete días, hora a hora. | apps/clima.c:218 |
| Cambia de aspecto con el tema que elijas. | apps/clima.c:219 |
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
| Seguir | apps/pomodoro.c:157 |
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
| %d de %d sesiones | apps/pomodoro.c:223 |
| Enfoque | apps/pomodoro.c:229, 261 |
| Sesiones | apps/pomodoro.c:232 |
| Descanso | apps/pomodoro.c:235, 261 |
| Media/día | apps/pomodoro.c:238 |
| %d día | apps/pomodoro.c:241 |
| %d días | apps/pomodoro.c:241 |
| Racha | apps/pomodoro.c:242 |
| máx. %s | apps/pomodoro.c:248 |
| Volver | apps/pomodoro.c:255, 276 |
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
| %d sesiones | apps/pomodoro.c:271 |
| Reiniciar ciclo | apps/pomodoro.c:274 |
| Elegir | apps/pomodoro.c:278 |
| Menos | apps/pomodoro.c:280 |
| Más | apps/pomodoro.c:281 |
| Pomodoro | apps/pomodoro.c:289, 321 |
| Sin hora | apps/pomodoro.c:291 |
| Sincroniza para poner el reloj en hora. | apps/pomodoro.c:292 |
| Atrás | apps/pomodoro.c:293 |
| Concentración por tramos | apps/pomodoro.c:309 |
| Un temporizador de estudio y descanso, con tus objetivos del día y las cuentas de la semana y del mes. Sigue contando con la app cerrada. | apps/pomodoro.c:310 |
| Cambia de aspecto con el tema que elijas. | apps/pomodoro.c:312 |
| Este aparato | apps/pomodoro.c:314 |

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
| Libros | apps/libros.c:446, 556 |
| Sin tarjeta | apps/libros.c:452 |
| Los libros se leen en el aparato. | apps/libros.c:453 |
| Sin libros | apps/libros.c:459 |
| Súbelos en el panel web y sincroniza. | apps/libros.c:460 |
| Biblioteca | apps/libros.c:470 |
| Subir | apps/libros.c:476 |
| Bajar | apps/libros.c:477 |
| Leer | apps/libros.c:480 |
| Los libros de tu tarjeta | apps/libros.c:544 |
| Lee los EPUB y TXT que subas al panel web o que tengas en la tarjeta SD, con sus portadas y cuatro tamaños de letra. Se abre por donde lo dejaste, y los empezados salen los primeros. | apps/libros.c:545 |
| Caben cientos de libros en la tarjeta SD, ordenados por título. | apps/libros.c:547 |
| Tarjeta SD | apps/libros.c:549 |

## Calendario

| Texto | Dónde |
|---|---|
| Recordatorio%s%s | apps/calendario.c:125 |
| HASTA  | apps/calendario.c:132 |
| TODO EL DÍA | apps/calendario.c:134 |
| Hasta %d %s | apps/calendario.c:140 |
| Calendario | apps/calendario.c:152, 199 |
| Sin fecha | apps/calendario.c:154 |
| Sincroniza para poner el reloj en hora. | apps/calendario.c:154 |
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
| Un mes entero con los días que tienen algo, y debajo lo del día que elijas. | apps/calendario.c:189 |
| Los recordatorios salen en su día, con un aro y una campana. Los diarios no. | apps/calendario.c:190 |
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
| Tarjetas | apps/tarjetas.c:161, 256 |
| Sin tarjetas | apps/tarjetas.c:163 |
| Crea un mazo en el panel y sincroniza. | apps/tarjetas.c:163 |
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
| Repaso hecho | apps/tarjetas.c:197 |
| %d de %d | apps/tarjetas.c:199 |
| Las sabías | apps/tarjetas.c:201 |
| Sin estrenar | apps/tarjetas.c:204 |
| Para mañana | apps/tarjetas.c:208 |
| Sin guardar | apps/tarjetas.c:212 |
| Tarjeta %d de %d | apps/tarjetas.c:219 |
| Queda %d | apps/tarjetas.c:220 |
| Quedan %d | apps/tarjetas.c:220 |
| No se puede abrir | apps/tarjetas.c:224 |
| Sincroniza para descargarlo otra vez. | apps/tarjetas.c:224 |
| ¿La sabías? | apps/tarjetas.c:229 |
| No | apps/tarjetas.c:232 |
| Sí | apps/tarjetas.c:233 |
| Girar | apps/tarjetas.c:235 |
| Dejarlo | apps/tarjetas.c:237 |
| Repaso a dos caras | apps/tarjetas.c:244 |
| Lee el anverso, piensa la respuesta y dale la vuelta. Las que no sabías vuelven hasta que salen, y las demás te las trae el día que toca. | apps/tarjetas.c:245 |
| Aplicación nueva. | apps/tarjetas.c:247 |
| Panel web | apps/tarjetas.c:249 |
| (sin nombre) | apps/estudio.c:75 |

## Notas

| Texto | Dónde |
|---|---|
| Título | apps/notas.c:126 |
| Añadir | apps/notas.c:126, 229 |
| Nota nueva | apps/notas.c:208 |
| Notas | apps/notas.c:208, 278 |
| Nota | apps/notas.c:208 |
| ¿Borrar esta nota? | apps/notas.c:210 |
| También se borra en el panel. | apps/notas.c:210 |
| Borrar | apps/notas.c:212, 230 |
| No | apps/notas.c:213 |
| Guardar | apps/notas.c:221, 247 |
| Atrás | apps/notas.c:231, 259 |
| TOTAL: %d | apps/notas.c:236 |
| Tus notas | apps/notas.c:237 |
| Sin título | apps/notas.c:240 |
| Sin notas | apps/notas.c:243 |
| Mantén OK para escribir una. | apps/notas.c:243 |
| Subir | apps/notas.c:252 |
| Bajar | apps/notas.c:253 |
| Leer | apps/notas.c:256 |
| Nueva | apps/notas.c:258 |
| Tus notas, a mano | apps/notas.c:266 |
| Lee aquí las notas que escribes en el panel, apunta otras y añade renglones a las que ya tienes. Las últimas que tocas salen las primeras. | apps/notas.c:267 |
| Renglones más largos y teclado rápido, que se elige en Ajustes. | apps/notas.c:269 |
| Panel web y aparato | apps/notas.c:271 |

## Teclados

| Texto | Dónde |
|---|---|
| No conozco esa palabra. | nucleo/teclado.c:465 |
| Mantén la segunda tecla y | nucleo/teclado.c:466 |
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
| Devolver | apps/completar.c:58 |
| Deshacer | apps/completar.c:59 |
| Desmarcar | apps/completar.c:60 |
| Marcar | apps/completar.c:60 |

## Encendido, tarjeta SD y avisos

| Texto | Dónde |
|---|---|
| Memoria insuficiente. | esp32/nitr0s/main/contenido.c:83 |
| Falta la tarjeta. | esp32/nitr0s/main/contenido.c:93, 130 |
| Error al escribir en la tarjeta. | esp32/nitr0s/main/contenido.c:103, 206, 223 |
| Sincroniza para descargarlo. | esp32/nitr0s/main/contenido.c:122, 140 |
| Demasiado grande. | esp32/nitr0s/main/contenido.c:150 |
| Archivo dañado. Sincroniza otra vez. | esp32/nitr0s/main/contenido.c:160 |
| Sin conexión con la Pi. | esp32/nitr0s/main/contenido.c:183 |
| No está en la Pi. | esp32/nitr0s/main/contenido.c:188 |
| Descarga dañada. Sincroniza otra vez. | esp32/nitr0s/main/contenido.c:198 |
| Tarjeta llena. | esp32/nitr0s/main/contenido.c:215 |
| Libro | esp32/nitr0s/main/librospi.c:73 |
| %d redes guardadas | esp32/nitr0s/main/nitr0s.c:1220 |
| Fin del enfoque | esp32/nitr0s/main/nitr0s.c:1661 |
| Fin del descanso | esp32/nitr0s/main/nitr0s.c:1661 |
| APAGADO | esp32/nitr0s/main/nitr0s.c:1911, 1939, 1971, 2229 |
| ENCENDIENDO | esp32/nitr0s/main/nitr0s.c:1971, 2229, 2617 |

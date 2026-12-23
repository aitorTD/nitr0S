const { chromium, devices } = require('playwright');
const P = process.env.PUERTO || '8089';
const CLAVE = process.env.CLAVE || 'contrasena-de-prueba';
const base = 'http://127.0.0.1:' + P;

(async () => {
  const b = await chromium.launch();
  // Un móvil DE VERDAD y en vertical, que es donde esto se usa. Antes la
  // ventana era apaisada y de escritorio, así que la prueba no veía ni el
  // reparto a pantalla completa ni los gestos tal y como salen en la mano.
  const ctx = await b.newContext({ ...devices['iPhone 13'] });
  const p = await ctx.newPage();
  const err = [];
  p.on('pageerror', e => err.push('pageerror: ' + e.message));
  p.on('console', m => { if (m.type() === 'error') err.push('console: ' + m.text()); });

  // Entrar en la consola: el aparato del móvil va detrás de la misma sesión.
  await p.goto(base + '/login');
  await p.fill('input[name=usuario]', 'aitor');
  await p.fill('input[name=clave]', CLAVE);
  await p.click('form[action="/login"] button[type=submit]');
  await p.waitForURL(base + '/');

  // Que estén TODAS las exportaciones. Una declaración `static` por delante
  // le quita el enlace externo a la definición y el enlazador tira la
  // exportación EN SILENCIO; pasó una vez y el síntoma fue una página en
  // blanco sin ningún error de compilación.
  let esperadasN = 0;
  const faltan = await p.evaluate(async (u) => {
    const r = await WebAssembly.instantiate(await (await fetch(u)).arrayBuffer(),
      { env: { js_ahora_us: () => 0n, js_ahora_s: () => 0n, js_desfase_s: () => 0, js_formato_instante: () => {} } });
    const esperadas = ['arrancar','pintar','pulsar','abrir','ancho','alto','pantalla',
      'pantalla_bytes','registro','registro_n','entidades','entrada','entrada_cap',
      'recibir','cargar_registro','salida','secreto','credenciales','sinc_preparar',
      'sinc_respuesta','sinc_pendiente','sinc_seq','sinc_fijar_seq','sinc_pedida',
      'barra_n','barra_accion','hay_app','memory',
      'fila_y','fila_alto','filas_por_pagina','filas_visibles','hay_lista','tocar_fila',
      'pagina','paginas','fijar_alto',
      // El árbol de vista, que es lo que pinta el renderizador de HTML.
      'v_n','v_tipo','v_marca','v_modo','v_accion','v_hijo','v_hermano','v_sel',
      'v_pagina','v_paginas','v_a','v_b','v_c',
      // Los recordatorios de la portada: el armazón los lee por el mismo
      // servicio y el mismo conjunto de datos que usa la app de Tareas.
      'recordatorios_releer','recordatorio_texto','recordatorio_cuando','recordatorio_hecho'];
    window.__esperadas = esperadas.length;
    return esperadas.filter(n => !(n in r.instance.exports));
  }, base + '/aparato/aparato.wasm');
  esperadasN = await p.evaluate(() => window.__esperadas);
  if (faltan.length) { console.log('  FALLO: faltan exportaciones:', faltan.join(', ')); process.exit(1); }
  console.log('  las ' + esperadasN + ' exportaciones del wasm están');

  await p.goto(base + '/aparato/');
  await p.waitForFunction(() => window.__listo === true, { timeout: 15000 });
  await p.waitForTimeout(1500);   // credenciales + primer ciclo

  const est = await p.evaluate(() => ({
    aviso: document.getElementById('aviso').textContent,
    id: localStorage.getItem('nitr0s_device_id'),
    seq: localStorage.getItem('nitr0s_seq'),
  }));
  console.log('  aviso:', JSON.stringify(est.aviso), '| device_id:', est.id, '| seq:', est.seq);
  if (!est.id || Number(est.id) < 0x01000000) { console.log('  FALLO: no recibió credenciales del servidor'); process.exit(1); }

  // Se comprueba la INTERFAZ, no los píxeles: ahora el móvil pinta HTML, así
  // que se puede afirmar sobre textos y estados de verdad en vez de contar
  // puntos negros y confiar en que signifiquen lo que parecen.
  const pantalla = async () => await p.evaluate(() => ({
    titulo: document.getElementById('titulo').textContent,
    atras: !document.getElementById('atras').hidden,
    principal: document.getElementById('pie').hidden ||
               document.getElementById('principal').hidden
      ? null : document.getElementById('principal').textContent,
    // El pie de una lista es el paginador, no un botón de acción.
    pagina: document.getElementById('paginador').hidden
      ? null : document.getElementById('pag-cuenta').textContent,
    filas: [...document.querySelectorAll('li.fila')].map(li => ({
      texto: li.querySelector('.principal').textContent,
      hecho: li.classList.contains('hecho'),
      pulsable: li.classList.contains('pulsable'),
    })),
    // En la portada, la lista del lanzador se pinta como rejilla de iconos.
    // Es la MISMA lista del árbol de vista con otra forma, así que se
    // comprueba igual: por el nombre de cada app.
    apps: [...document.querySelectorAll('nav.apps .app')]
      .map(b => b.querySelector('span').textContent),
    clima: document.getElementById('clima').hidden
      ? null : document.getElementById('grados').textContent,
    sinc: document.getElementById('sinc').hidden
      ? null : document.getElementById('sinc').textContent,
    // La tarjeta de recordatorios de la portada. La pinta el ARMAZÓN, no el
    // árbol de vista, pero sale del mismo conjunto de datos que la app de
    // Tareas: eso es justo lo que se comprueba aquí.
    rec: [...document.querySelectorAll('#rec-lista li')].map(li => ({
      que: li.querySelector('.que').textContent,
      hora: li.querySelector('.hora').textContent,
      pendiente: li.classList.contains('pendiente'),
    })),
    recContador: document.getElementById('rec-contador').textContent,
    recVacio: !document.getElementById('rec-vacio').hidden,
  }));

  const inicio = await pantalla();
  console.log('  inicio:', inicio.titulo, '|', inicio.apps.join(', '));
  // Las OCHO del diseño, en el orden del registro, que es el orden de la
  // rejilla. Si alguien mueve una línea del registro, se mueve un icono y esto
  // lo dice.
  const ORDEN = ['Test', 'Compra', 'Tareas', 'Noticias',
                 'Horario', 'Clima', 'Ajustes', 'Pomodoro'];
  if (inicio.apps.join('|') !== ORDEN.join('|')) {
    console.log('  FALLO: la rejilla no es la del diseño\n    esperado:', ORDEN.join(', '),
                '\n    sale:    ', inicio.apps.join(', '));
    process.exit(1);
  }
  if (inicio.atras) { console.log('  FALLO: la pantalla de inicio no debe ofrecer "atrás"'); process.exit(1); }
  // La portada enseña el clima que sirve la Pi y cuándo se sincronizó. Si
  // alguna de las dos cosas desaparece, la pantalla deja de decir lo que el
  // diseño exige que diga.
  if (inicio.sinc === null) { console.log('  FALLO: la portada no dice cuándo sincronizó'); process.exit(1); }
  console.log('  portada: clima', JSON.stringify(inicio.clima), '| sinc', JSON.stringify(inicio.sinc));

  // --- La tarjeta de recordatorios, con los datos que escribió la consola ---
  //
  // Durante un tiempo esta tarjeta enseñó siempre el estado vacío, porque el
  // núcleo no sabía listar ese tipo de entidad. Ahora sale de verdad, así que
  // se afirma de verdad: el que lleva hora la lleva, el que no, no.
  if (inicio.recVacio) { console.log('  FALLO: la tarjeta de recordatorios sigue vacía'); process.exit(1); }
  const conHora = inicio.rec.find(r => r.que === 'Llamar al medico');
  const sinHora = inicio.rec.find(r => r.que === 'Comprar el regalo');
  if (!conHora || !sinHora) {
    console.log('  FALLO: no bajaron los recordatorios de la consola:',
                JSON.stringify(inicio.rec));
    process.exit(1);
  }
  // La consola la escribe para MAÑANA a las 09:00, y el campo viaja como ocho
  // bytes de segundos Unix. Que aquí ponga «mañana 09:00» quiere decir que los
  // ocho bytes se decodificaron y que el huso del navegador se aplicó: pintar
  // el campo tal cual habría puesto cuatro caracteres de basura.
  if (conHora.hora !== 'mañana 09:00') {
    console.log('  FALLO: la hora del recordatorio sale como', JSON.stringify(conHora.hora),
                'y tenía que salir "mañana 09:00"');
    process.exit(1);
  }
  if (sinHora.hora !== '') {
    console.log('  FALLO: un recordatorio sin hora no puede enseñar una, enseña',
                JSON.stringify(sinHora.hora));
    process.exit(1);
  }
  if (inicio.recContador !== '2 pendientes') {
    console.log('  FALLO: el contador dice', JSON.stringify(inicio.recContador));
    process.exit(1);
  }
  console.log('  recordatorios en la portada:',
              inicio.rec.map(r => r.que + (r.hora ? ' (' + r.hora + ')' : ' (sin hora)')).join(', '));

  // --- Y la app de Tareas, que es la otra cara de los mismos datos ---
  //
  // La tarjeta de la portada la pinta el armazón y la app la pinta C. Que las
  // dos enseñen lo mismo no es casualidad ni copia: salen del mismo servicio
  // y del mismo conjunto de datos, y esta prueba es la que lo sostiene.
  await p.click('nav.apps .app:nth-child(3)');
  await p.waitForTimeout(400);
  const tareas = await pantalla();
  console.log('  tareas:', tareas.titulo, '|', tareas.filas.map(f => f.texto).join(', '));
  if (tareas.titulo !== 'Tareas') { console.log('  FALLO: la baldosa 3 no abre Tareas'); process.exit(1); }
  for (const t of ['Llamar al medico', 'Comprar el regalo']) {
    if (!tareas.filas.some(f => f.texto === t)) {
      console.log('  FALLO: Tareas no enseña', JSON.stringify(t)); process.exit(1);
    }
  }
  // Y lo que NO tiene que enseñar: la compra. Es el conjunto de datos de al
  // lado, y durante un tiempo el almacén devolvía artículos a quien pedía
  // recordatorios porque tiraba el número del conjunto.
  if (tareas.filas.some(f => f.texto === 'Leche entera')) {
    console.log('  FALLO: Tareas está enseñando la lista de la compra'); process.exit(1);
  }
  await p.evaluate(() => { const b = document.getElementById('atras');
                           while (!b.hidden) b.click(); });
  await p.waitForTimeout(300);

  await p.click('nav.apps .app:nth-child(2)');    // Compra
  await p.waitForTimeout(400);
  const lista = await pantalla();
  console.log('  lista:', lista.titulo, '| acción:', JSON.stringify(lista.principal),
              '|', lista.filas.map(f => f.texto).join(', '));
  if (!lista.atras) { console.log('  FALLO: dentro de una app tiene que haber "atrás"'); process.exit(1); }
  // En una lista no hay botón de acción: se marca tocando la fila, y el pie
  // lo ocupa el paginador. Un «Marcar» ahí repetiría el gesto que ya hace el
  // dedo, y no está en la maqueta.
  if (lista.principal !== null) {
    console.log('  FALLO: la lista no debe llevar botón de acción, lleva', lista.principal);
    process.exit(1);
  }
  if (lista.pagina === null) { console.log('  FALLO: la lista no enseña el paginador'); process.exit(1); }
  console.log('  lista paginada:', lista.pagina, '| sin botón de acción');

  // ¿Bajó lo que escribió la consola? Se mira por su NOMBRE.
  const esperados = ['Leche entera', 'Pan de centeno', 'Pilas AAA'];
  const faltantes = esperados.filter(t => !lista.filas.some(f => f.texto === t));
  if (faltantes.length) {
    console.log('  FALLO: no bajaron de la consola:', faltantes.join(', '));
    process.exit(1);
  }
  console.log('  los tres ítems de la consola están en el móvil, por su nombre');

  // Marcar el primero tocándolo, que es lo que haría cualquiera.
  if (lista.filas[0].hecho) { console.log('  FALLO: el primer ítem ya venía marcado'); process.exit(1); }
  await p.click('li.fila:nth-child(1)');
  await p.waitForTimeout(400);
  const marcada = await pantalla();
  if (!marcada.filas[0].hecho) {
    console.log('  FALLO: tocar la fila no la marcó');
    process.exit(1);
  }
  console.log('  tocar la fila la marca, y se ve marcada:', marcada.filas[0].texto);

  await p.evaluate(() => { const b = document.getElementById('atras');
                           while (!b.hidden) b.click(); });
  await p.waitForTimeout(300);

  // La baldosa de Ajustes es la única que NO abre su pantalla del árbol de
  // vista: en el móvil los ajustes son los de esta copia en el navegador
  // —identidad, caché, versión— y en el aparato son los del aparato. Que
  // abra el panel del armazón es la decisión, así que se comprueba.
  await p.click('nav.apps .app:nth-child(7)');
  await p.waitForTimeout(300);
  if (await p.evaluate(() => document.getElementById('ajustes').hidden)) {
    console.log('  FALLO: la baldosa de Ajustes tiene que abrir el panel del armazón');
    process.exit(1);
  }
  await p.evaluate(() => { document.getElementById('ajustes').hidden = true; });
  await p.waitForTimeout(200);
  console.log('  la baldosa de Ajustes abre el panel del navegador, no la app');

  // Y la pantalla de la app de Estado, que en el móvil no tiene baldosa pero
  // sigue existiendo: es la que lleva «Sincronizar», y ese botón es el único
  // camino por el que una app pide red en esta copia.
  await p.evaluate(() => { ap.abrir(6); refrescar(); });
  await p.waitForTimeout(400);
  const estadoApp = await pantalla();
  console.log('  estado:', estadoApp.titulo, '| acción:', JSON.stringify(estadoApp.principal));
  if (estadoApp.principal !== 'Sincronizar') { console.log('  FALLO: Estado tiene que ofrecer Sincronizar'); process.exit(1); }
  if (estadoApp.filas.some(f => f.pulsable)) {
    console.log('  FALLO: las filas de Estado son información, no botones');
    process.exit(1);
  }
  await p.click('#principal');
  await p.waitForTimeout(1500);

  // Ajustes y el reinicio simulado. Son del ARMAZÓN —no salen del árbol de
  // vista—, así que esta es la única prueba que los ve.
  await p.evaluate(() => { const b = document.getElementById('atras');
                           while (!b.hidden) b.click(); });
  await p.waitForTimeout(300);
  await p.click('nav.apps .app:nth-child(7)');
  await p.waitForTimeout(200);
  if (await p.evaluate(() => document.getElementById('ajustes').hidden)) {
    console.log('  FALLO: no se abrieron los ajustes'); process.exit(1);
  }
  await p.click('#aj-reinicio');
  await p.waitForTimeout(250);
  if (await p.evaluate(() => document.getElementById('reinicio').hidden)) {
    console.log('  FALLO: reiniciar no enseñó la pantalla de arranque'); process.exit(1);
  }
  console.log('  ajustes abren y reiniciar enseña el arranque');
  // Y recarga de verdad: lo que importa del botón es que el wasm vuelva a
  // arrancar, no que se vea un logo. Si solo pintara, esto fallaría.
  await p.waitForTimeout(2200);
  await p.waitForFunction(() => window.__listo === true, null, { timeout: 15000 });
  const tras = await pantalla();
  if (tras.apps.length !== 8) {
    console.log('  FALLO: tras el reinicio no se volvió a la portada'); process.exit(1);
  }
  console.log('  tras el reinicio, el aparato vuelve a su portada');

  console.log('  aviso final:', JSON.stringify(await p.textContent('#aviso')));
  console.log(err.length ? '  ERRORES:\n   ' + err.join('\n   ') : '  sin errores de JavaScript');
  await b.close();
  process.exit(err.length ? 1 : 0);
})();

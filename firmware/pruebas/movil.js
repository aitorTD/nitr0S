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
  const faltan = await p.evaluate(async (u) => {
    const r = await WebAssembly.instantiate(await (await fetch(u)).arrayBuffer(),
      { env: { js_ahora_us: () => 0n } });
    const esperadas = ['arrancar','pintar','pulsar','abrir','ancho','alto','pantalla',
      'pantalla_bytes','registro','registro_n','entidades','entrada','entrada_cap',
      'recibir','cargar_registro','salida','secreto','credenciales','sinc_preparar',
      'sinc_respuesta','sinc_pendiente','sinc_seq','sinc_fijar_seq','sinc_pedida',
      'barra_n','barra_accion','hay_app','memory',
      'fila_y','fila_alto','filas_por_pagina','filas_visibles','hay_lista','tocar_fila',
      'pagina','paginas','fijar_alto'];
    return esperadas.filter(n => !(n in r.instance.exports));
  }, base + '/aparato/aparato.wasm');
  if (faltan.length) { console.log('  FALLO: faltan exportaciones:', faltan.join(', ')); process.exit(1); }
  console.log('  las ' + 37 + ' exportaciones del wasm están');

  await p.goto(base + '/aparato/');
  await p.waitForFunction(() => window.__listo === true || document.getElementById('aviso'), { timeout: 10000 });
  await p.waitForTimeout(2500);   // credenciales + primer ciclo

  const est = await p.evaluate(() => ({
    aviso: document.getElementById('aviso').textContent,
    id: localStorage.getItem('nitr0s_device_id'),
    seq: localStorage.getItem('nitr0s_seq'),
  }));
  console.log('  aviso:', JSON.stringify(est.aviso), '| device_id:', est.id, '| seq:', est.seq);
  if (!est.id || Number(est.id) < 0x01000000) { console.log('  FALLO: no recibió credenciales del servidor'); process.exit(1); }

  // Todo con el dedo y sobre lo que se ve: en el móvil no hay barra de
  // acciones. La posición de cada fila la dice el firmware, no esta prueba.
  const puntoDeFila = async n => await p.evaluate(i => {
    const c = document.getElementById('pantalla');
    const r = c.getBoundingClientRect();
    const esc = r.width / c.width;
    const ap = window.__ap;
    return { x: r.x + r.width / 2,
             y: r.y + esc * (ap.fila_y() + (i + 0.5) * ap.fila_alto()) };
  }, n);
  const tocarFila = async n => { const q = await puntoDeFila(n); await p.touchscreen.tap(q.x, q.y); };
  const g = await p.evaluate(() => { const r = document.getElementById('pantalla').getBoundingClientRect();
    return { x: r.x, y: r.y, w: r.width, h: r.height }; });
  // Deslizar a la derecha es «atrás», igual que en cualquier aplicación.
  const volver = async () => {
    await p.touchscreen.tap(g.x + g.w * 0.2, g.y + g.h * 0.5);  // asegura el foco
    await p.mouse.move(g.x + g.w * 0.15, g.y + g.h * 0.5);
    await p.mouse.down();
    await p.mouse.move(g.x + g.w * 0.85, g.y + g.h * 0.5, { steps: 8 });
    await p.mouse.up();
  };

  await tocarFila(0);   // Listas
  await p.waitForTimeout(400);
  await p.screenshot({ path: 'movil-sinc-listas.png' });

  // ¿Bajó lo de la consola? Se mira en los píxeles, que es lo que ve el autor.
  const tinta = await p.evaluate(() => {
    const c = document.getElementById('pantalla');
    const d = c.getContext('2d').getImageData(0, 90, c.width, 200).data;
    let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] < 128) n++;
    return n;
  });
  console.log('  píxeles de tinta en la zona de la lista:', tinta);
  if (tinta < 500) { console.log('  FALLO: la lista parece vacía; no bajó nada'); process.exit(1); }

  // Marcar el primero tocándolo, que es lo que haría cualquiera.
  await tocarFila(0);
  await p.waitForTimeout(300);
  // Tocar la fila tiene que haber producido una operación pendiente de subir.
  // Se calculaba y no se comprobaba, así que un gesto que no hiciera nada
  // habría pasado la prueba.
  const pend = await p.evaluate(() => window.__ap.sinc_pendiente());
  console.log('  bytes de registro sin subir tras marcar con el dedo:', pend);
  if (!(pend > 0)) { console.log('  FALLO: tocar la fila no marcó nada'); process.exit(1); }
  await p.screenshot({ path: 'movil-sinc-marcado.png' });

  // Sincronizar desde la app de Estado: volver atrás y tocar su fila.
  await volver();
  await p.waitForTimeout(300);
  await tocarFila(2);                                       // Estado
  await p.waitForTimeout(400);
  await tocarFila(0);                                       // elegir = Sincronizar
  await p.waitForTimeout(1500);
  await p.screenshot({ path: 'movil-sinc-estado.png' });

  console.log('  aviso final:', JSON.stringify(await p.textContent('#aviso')));
  console.log(err.length ? '  ERRORES:\n   ' + err.join('\n   ') : '  sin errores de JavaScript');
  await b.close();
  process.exit(err.length ? 1 : 0);
})();

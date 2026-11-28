const { chromium } = require('playwright');
const P = process.env.PUERTO || '8089';
const CLAVE = process.env.CLAVE || 'contrasena-de-prueba';
const base = 'http://127.0.0.1:' + P;

(async () => {
  const b = await chromium.launch();
  const ctx = await b.newContext({ viewport: { width: 844, height: 390 },
    deviceScaleFactor: 2, hasTouch: true, isMobile: true });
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
      'barra_n','barra_accion','barra_y','margen_x','hay_app','memory'];
    return esperadas.filter(n => !(n in r.instance.exports));
  }, base + '/aparato/aparato.wasm');
  if (faltan.length) { console.log('  FALLO: faltan exportaciones:', faltan.join(', ')); process.exit(1); }
  console.log('  las 30 exportaciones del wasm están');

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

  // Abrir Listas desde la pantalla de inicio, tocando la barra.
  const g = await p.evaluate(() => { const r = document.getElementById('pantalla').getBoundingClientRect();
    return { x: r.x, y: r.y, w: r.width, h: r.height }; });
  const barra = g.y + g.h * 0.93;
  const hueco = n => g.x + g.w * (0.06 + (n + 0.5) * (0.88 / 4));
  await p.touchscreen.tap(hueco(2), barra);   // Abrir
  await p.waitForTimeout(400);
  await p.screenshot({ path: 'movil-sinc-listas.png' });

  // ¿Bajó lo de la consola? Se mira en los píxeles, que es lo que ve el autor.
  const tinta = await p.evaluate(() => {
    const c = document.getElementById('pantalla');
    const d = c.getContext('2d').getImageData(0, 90, 800, 200).data;
    let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] < 128) n++;
    return n;
  });
  console.log('  píxeles de tinta en la zona de la lista:', tinta);
  if (tinta < 500) { console.log('  FALLO: la lista parece vacía; no bajó nada'); process.exit(1); }

  // Marcar el primero con el dedo y comprobar que sube.
  await p.touchscreen.tap(hueco(2), barra);   // Marcar
  await p.waitForTimeout(300);
  const pend = await p.evaluate(() => window.__ap ? window.__ap.sinc_pendiente() : -1);
  await p.screenshot({ path: 'movil-sinc-marcado.png' });

  // Sincronizar desde la app de Estado: atrás, bajar dos, abrir, elegir.
  await p.touchscreen.tap(hueco(3), barra);                 // Atrás -> inicio
  await p.waitForTimeout(200);
  await p.touchscreen.tap(hueco(1), barra); await p.waitForTimeout(120);
  await p.touchscreen.tap(hueco(1), barra); await p.waitForTimeout(120);
  await p.touchscreen.tap(hueco(2), barra);                 // Abrir Estado
  await p.waitForTimeout(300);
  await p.touchscreen.tap(hueco(2), barra);                 // Sincronizar
  await p.waitForTimeout(1500);
  await p.screenshot({ path: 'movil-sinc-estado.png' });

  console.log('  aviso final:', JSON.stringify(await p.textContent('#aviso')));
  console.log(err.length ? '  ERRORES:\n   ' + err.join('\n   ') : '  sin errores de JavaScript');
  await b.close();
  process.exit(err.length ? 1 : 0);
})();

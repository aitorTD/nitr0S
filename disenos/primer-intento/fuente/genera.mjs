// node genera.mjs [tema[,tema]] — pinta cada pantalla en Chrome a 480 × 800 y la guarda a UN BIT
// en ../pantallas/<tema>/<pantalla>.png. No hace falta instalar nada: Node 22 o más y Chrome.
import fs from 'fs'; import os from 'os'; import path from 'path'; import zlib from 'zlib'; import { spawn } from 'child_process';
const aqui = path.dirname(new URL(import.meta.url).pathname), P = ['inicio', 'compra', 'enfoque', 'calendario', 'noticias', 'apagado'];
const temas = (process.argv[2] || 'nitro,limpio,papel,clasico,cupertino,windows-95,outer-wilds').split(',');
const chrome = process.env.CHROME || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
const perfil = fs.mkdtempSync(os.tmpdir() + '/disenos-');
const ch = spawn(chrome, ['--headless=new', '--remote-debugging-port=0', '--user-data-dir=' + perfil, '--hide-scrollbars', '--no-first-run', '--allow-file-access-from-files', '--force-color-profile=srgb', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const puerto = await new Promise(r => { let b = ''; ch.stderr.on('data', d => { b += d; const m = b.match(/ws:\/\/127\.0\.0\.1:(\d+)/); if (m) r(m[1]); }); });
const trozo = (t, d) => { const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4); l.writeUInt32BE(d.length); c.writeUInt32BE(zlib.crc32(b)); return Buffer.concat([l, b, c]); };
const png1 = bits => { const h = Buffer.alloc(13); h.writeUInt32BE(480, 0); h.writeUInt32BE(800, 4); h[8] = 1; const f = Buffer.alloc(800 * 61); for (let y = 0; y < 800; y++) bits.copy(f, y * 61 + 1, y * 60, y * 60 + 60);
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), trozo('IHDR', h), trozo('IDAT', zlib.deflateSync(f, { level: 9 })), trozo('IEND', Buffer.alloc(0))]); };
let mal = 0;
await Promise.all(temas.map(async t => {
  const p = await (await fetch(`http://127.0.0.1:${puerto}/json/new?about:blank`, { method: 'PUT' })).json();
  const ws = new WebSocket(p.webSocketDebuggerUrl); await new Promise(r => ws.onopen = r);
  let id = 0; const esp = new Map; let cargada;
  ws.onmessage = m => { m = JSON.parse(m.data); if (m.id) esp.get(m.id)(m.result || m); else if (m.method === 'Page.loadEventFired') cargada?.(); else if (m.method === 'Runtime.exceptionThrown') { mal++; console.log(t, m.params.exceptionDetails.exception?.description); } };
  const s = (method, params = {}) => new Promise(r => { esp.set(++id, r); ws.send(JSON.stringify({ id, method, params })); });
  const js = async e => (await s('Runtime.evaluate', { expression: e, returnByValue: true, awaitPromise: true })).result?.value;
  await s('Page.enable'); await s('Runtime.enable'); await s('Emulation.setDeviceMetricsOverride', { width: 480, height: 800, deviceScaleFactor: 1, mobile: false });
  fs.mkdirSync(`${aqui}/../pantallas/${t}`, { recursive: true });
  const c = new Promise(r => cargada = r); await s('Page.navigate', { url: `file://${aqui}/pantalla.html?t=${t}` }); await c;
  for (const q of P) {
    const aviso = await js(`pon('${q}')`); if (aviso) { mal++; console.log(t, q, aviso); }
    const f = await s('Page.captureScreenshot', { format: 'png' });
    const b = await js(`aUnBit('${f.data}')`);
    fs.writeFileSync(`${aqui}/../pantallas/${t}/${q}.png`, png1(Buffer.from(b, 'base64')));
  }
  ws.close();
}));
ch.kill(); await new Promise(r => ch.on('exit', r)); fs.rmSync(perfil, { recursive: true, force: true, maxRetries: 5 });
process.exit(mal ? 1 : 0);

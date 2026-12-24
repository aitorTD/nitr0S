// La página gira alrededor de un solo aparato, y dentro corre nitr0S de verdad: el núcleo en C
// compilado a WebAssembly (web/aparato). Al bajar, esto lo mueve, lo acerca y le pulsa las teclas.
const $ = (s, d = document) => d.querySelector(s);
const $$ = (s, d = document) => [...d.querySelectorAll(s)];
document.documentElement.classList.add('js');

const W = 480, H = 800, BYTES = 48000;
const TINTA = [13, 17, 16], PAPEL = [226, 231, 226];
const css = (c, a = 1) => `rgb(${c.join(' ')} / ${a})`;
const quieto = matchMedia('(prefers-reduced-motion: reduce)').matches;
const entre = (v, a, b) => Math.min(b, Math.max(a, v));
const tramo = (p, a, b) => entre((p - a) / (b - a), 0, 1);
const suave = t => t * t * (3 - 2 * t);
const mezcla = (a, b, t) => a + (b - a) * t;
const espera = ms => new Promise(r => setTimeout(r, ms));

// --- El cristal --------------------------------------------------------------
// Un lienzo de 480 × 800 que cambia como la tinta: los puntos que cambian pasan por el gris, y un
// cambio entero barre antes la pantalla en negro y en blanco.
const RAMPA = new Uint32Array(256);
for (let i = 0; i < 256; i++) {
  const c = k => Math.round(mezcla(TINTA[k], PAPEL[k], i / 255));
  RAMPA[i] = 0xff000000 | c(2) << 16 | c(1) << 8 | c(0);
}
class Cristal {
  constructor(lienzo) {
    this.c = lienzo.getContext('2d');
    this.im = this.c.createImageData(W, lienzo.height);
    this.px = new Uint32Array(this.im.data.buffer);
    this.ya = new Uint8Array(this.px.length);      // lo que hay
    this.va = new Uint8Array(this.px.length);      // a lo que va
    this.t0 = 0;
  }
  // `bits` es el lienzo del aparato: un bit por punto y el uno es tinta.
  cargar(bits, desde = 0) {
    const v = this.va;
    for (let i = 0, n = v.length >> 3; i < n; i++) {
      const b = bits[i + desde * 60];
      for (let k = 0; k < 8; k++) v[i * 8 + k] = b >> (7 - k) & 1 ? 0 : 255;
    }
  }
  poner(bits, modo = 'rapido', desde = 0) {
    if (this.t0) this.ya.set(this.va);
    this.cargar(bits, desde);
    if (modo === 'directo' || quieto) { this.ya.set(this.va); this.t0 = 0; this.pintar(1); return; }
    this.modo = modo;
    this.t0 = performance.now();
    despertar();
  }
  get cambiando() { return this.t0 > 0; }
  paso(ahora) {
    if (!this.t0) return;
    const t = (ahora - this.t0) / (this.modo === 'completo' ? 420 : 240);
    if (t >= 1) { this.ya.set(this.va); this.t0 = 0; this.pintar(1); return; }
    if (this.modo === 'completo') {
      if (t < .3) this.px.fill(RAMPA[0]);
      else if (t < .55) this.px.fill(RAMPA[255]);
      else return this.pintar(tramo(t, .55, 1));
      this.c.putImageData(this.im, 0, 0);
    } else this.pintar(t);
  }
  pintar(t) {
    const { px, ya, va } = this, q = t >= 1 ? 256 : t < .4 ? 90 : t < .75 ? 200 : 240;
    if (q === 256) for (let i = 0; i < px.length; i++) px[i] = RAMPA[va[i]];
    else for (let i = 0; i < px.length; i++) px[i] = RAMPA[ya[i] === va[i] ? va[i] : ya[i] + ((va[i] - ya[i]) * q >> 8)];
    this.c.putImageData(this.im, 0, 0);
  }
}

// --- nitr0S ------------------------------------------------------------------
let n0 = null, memoria, avisoEn = 0;
const APPS = {};
const leer = p => new Uint8Array(memoria.buffer, p, BYTES);
const hoja = () => { n0.pintar(); return leer(n0.lienzo()); };
async function cargar() {
  const env = {
    ahora_ms: () => Date.now() - new Date().getTimezoneOffset() * 60000,
    avisar: ms => { clearTimeout(avisoEn); avisoEn = setTimeout(() => { n0.plazo(); if (enNitro()) ver(); }, ms); },
  };
  const r = fetch('/nitr0s.wasm');
  let m;
  try { m = await WebAssembly.instantiateStreaming(r, { env }); }
  catch { m = await WebAssembly.instantiate(await (await fetch('/nitr0s.wasm')).arrayBuffer(), { env }); }
  const e = m.instance.exports;
  memoria = e.memory;
  const n = e.arrancar(7);
  const u = new Uint8Array(memoria.buffer);
  for (let i = 0; i < n; i++) {
    let p = e.nombre(i), s = '';
    while (u[p]) s += String.fromCharCode(u[p++]);
    APPS[s] = i;
  }
  n0 = e;
}
const NOMBRES = { listas: 'Compra', tareas: 'Recordatorios', horario: 'Horario', clima: 'Clima', tests: 'Test', libros: 'Libros', pomodoro: 'Pomodoro', notas: 'Notas', calendario: 'Calendario', noticias: 'Noticias', tarjetas: 'Tarjetas', tienda: 'App Store', estado: 'Ajustes' };
const aparato = $('#aparato'), lienzo = $('#cristal');
const cristal = new Cristal(lienzo);
function ver(modo) {
  cristal.poner(hoja(), modo);
  const a = Object.keys(APPS).find(k => APPS[k] === n0.activa());
  lienzo.setAttribute('aria-label', `La pantalla del dispositivo: ${n0.dormido() ? 'apagado' : NOMBRES[a] || 'inicio'}`);
}
function abrir(app, modo = 'rapido') { n0.abrir(app ? APPS[app] : -1); ver(modo); }
const TECLAS = $$('.tecla');
function hundir(k, ms = 170) {
  const b = TECLAS.find(x => x.dataset.tecla === String(k));
  b.classList.add('dentro');
  clearTimeout(b.suelta);
  b.suelta = setTimeout(() => b.classList.remove('dentro'), ms);
}
function pulsar(k, larga = false) {
  if (!n0) return;
  hundir(k, larga ? 420 : 170);
  const antes = n0.dormido();
  if (k === 'enc') n0.encendido();
  else if (n0.tecla(k, larga, 1)) setTimeout(() => { n0.recoger(); if (enNitro()) ver(); }, 1100);
  ver(antes !== n0.dormido() ? 'completo' : 'rapido');
}

// --- El recorrido ------------------------------------------------------------
// Cada parada dice dónde está el punto (fx, fy) de la pantalla del aparato y a qué tamaño.
const sec = Object.fromEntries($$('main > section').map(s => [s.id, s]));
let vw, vh, movil, paradas = [], tope = {}, reposo, revelado, quietud, suyo, sueltaLetras, altoLupa, finServidor, finMuneca;
const cielo = $('#cielo'), lupa = $('#lupa'), cl = lupa.getContext('2d');

// Dónde empieza y acaba algo dentro de su `.fijo`, sin contar lo que lo mueva una transición.
function arriba(x) { let y = 0; for (; x && !x.classList.contains('fijo'); x = x.offsetParent) y += x.offsetTop; return y; }
const abajoDe = x => arriba(x) + x.offsetHeight;
// En el teléfono el aparato va donde lo deja el texto. Con la carcasa mide 998 de alto, y 57 van por encima de la pantalla.
const encaja = (a, b, s) => { s = Math.min(s, (b - a - 24) / 998); return { s, X: vw / 2, Y: (a + b) / 2, fx: 240, fy: 442 }; };
const debajo = (a, s, X = vw / 2) => ({ s, X, Y: a + 16 + 57 * s, fx: 240, fy: 0 });

function medir() {
  vw = document.documentElement.clientWidth;
  vh = $('#mar .fijo').offsetHeight;
  movil = matchMedia('(max-width: 860px) and (min-height: 501px), (max-width: 560px)').matches;
  let bajoLista, bajoLetras;
  if (movil) {
    const s = Math.min(.7, (vw - 40) / 604), n = $('.necesidades');
    bajoLista = debajo(abajoDe(n) + 10 + Math.max(...$$('p', n).map(p => p.offsetHeight)), s);
    bajoLetras = debajo(abajoDe($('#cuenta')), s);
    finServidor = abajoDe(servidor);
    finMuneca = abajoDe(tramos[0].lastElementChild);
    suyo = debajo(finServidor, s * .8, vw * .6);
    // Lo que asoma por debajo de su sección lo deja libre la siguiente.
    const cuelga = d => `${Math.round(Math.max(0, d.Y + 941 * d.s - vh) + 72)}px`;
    sec.mas.style.paddingTop = cuelga(bajoLetras);
    sec.codigo.style.paddingTop = cuelga(suyo);
  } else sec.mas.style.paddingTop = sec.codigo.style.paddingTop = '';
  for (const k in sec) tope[k] = { y: sec[k].offsetTop, h: sec[k].offsetHeight };
  const fin = k => tope[k].y + tope[k].h - vh, en = (k, p) => mezcla(tope[k].y, fin(k), p);
  const cabe = Math.min(1, (vh - (movil ? 270 : vh < 501 ? 30 : 104)) / 984, (movil ? vw - 40 : vw * .335) / 604);
  reposo = { s: cabe, X: vw / 2, Y: vh / 2 + (movil ? 62 : 12), fx: 240, fy: 442 };
  revelado = movil ? encaja(abajoDe($('h2', revela)), arriba($('p', revela)), cabe) : reposo;
  quietud = movil ? encaja(abajoDe(pasos[0]), vh, cabe) : reposo;
  const toca = movil ? encaja(abajoDe($('p', izq)), arriba($('.atajos')), cabe) : reposo;
  const grande = Math.max(vw / W, vh / (movil ? 430 : 330));
  const mar = { s: grande, X: vw / 2, Y: vh / 2, fx: movil ? 168 : 240, fy: movil ? 446 : 268 + vh / grande / 2 - 32 };
  const lado = movil ? bajoLista : { ...reposo, X: vw * .765 };
  const letras = movil ? bajoLetras : { ...reposo, X: vw * .25 };
  const fuera = (d, k) => ({ ...d, Y: d.Y + k * vh * 1.25 });
  // Entra y sale pegado a su sección, a su mismo paso. Entre que sale y la parada siguiente no se ve.
  const llega = (d, a) => [a - vh, { ...d, llega: a }];
  const seVa = (d, desde, hasta = Infinity) => [Math.min(desde + d.Y + (934 - d.fy) * d.s + 40, hasta), { ...d, sale: desde }];
  // Mi caso: el reloj y el aparato, a la misma escala.
  if (!movil) suyo = { ...reposo, X: vw * .81 };
  const saleLetras = seVa(letras, fin('letras'), tope.yo.y - 2);
  sueltaLetras = saleLetras[0];
  paradas = [
    [0, mar], [en('mar', .07), mar], [en('mar', .6), revelado],
    // En el ordenador solo cambia de lado con la sección quieta: así ningún texto le pasa por encima.
    ...(movil ? [[fin('mar') + vh * .15, revelado]] : [[en('mar', .84), revelado], [fin('mar'), lado]]),
    [tope.lista.y, lado], ...(movil ? [[fin('lista') + vh * .1, lado], [tope.prueba.y, toca]] : [[tope.prueba.y, lado], [en('prueba', .45), toca]]),
    [fin('prueba'), toca], seVa(toca, fin('prueba')),
    llega(quietud, tope.polvo.y), [tope.polvo.y, quietud], [fin('polvo'), quietud], seVa(quietud, fin('polvo')),
    llega(letras, tope.letras.y), [tope.letras.y, letras], [fin('letras'), letras], saleLetras,
    [en('yo', .14), fuera(suyo, 1)], [en('yo', .27), suyo], [fin('yo'), suyo], seVa(suyo, fin('yo')),
  ];
  pintarCielo();
  const d = Math.min(devicePixelRatio || 1, 2);
  lupa.style.display = 'block';
  altoLupa = lupa.offsetHeight;
  lupa.width = vw * d; lupa.height = altoLupa * d;
  cl.setTransform(d, 0, 0, d, 0, 0);
}
function sitio(y) {
  let i = paradas.findIndex(p => p[0] > y);
  if (i < 0) return { ...paradas.at(-1)[1], oculto: true };
  if (i === 0) return paradas[0][1];
  const [ya, a] = paradas[i - 1], [yb, b] = paradas[i], salto = Math.abs(a.s - b.s) > .01 || a.X !== b.X;
  if (b.sale !== undefined) return { ...a, pega: b.sale };
  if (a.llega !== undefined) return { ...b, pega: a.llega };
  if (a.sale !== undefined) return { ...a, oculto: true };
  let t = (y - ya) / (yb - ya);
  if (salto) t = quieto ? Math.round(t) : suave(t);
  const s = Math.exp(mezcla(Math.log(a.s), Math.log(b.s), t));
  return { s, X: mezcla(a.X, b.X, t), Y: mezcla(a.Y, b.Y, t), fx: mezcla(a.fx, b.fx, t), fy: mezcla(a.fy, b.fy, t) };
}
const en = (k, y) => entre((y - tope[k].y) / (tope[k].h - vh), 0, 1);

// Un cielo de un bit: estrellas sueltas y la Vía Láctea en diagonal. Se pinta una vez.
function pintarCielo() {
  const c = 2, w = Math.ceil(vw / c), h = Math.ceil(vh * 1.12 / c);
  if (cielo.width === w && Math.abs(cielo.height - h) < 60) return;
  cielo.width = w; cielo.height = h;
  const x = cielo.getContext('2d'), im = x.createImageData(w, h), p = new Uint32Array(im.data.buffer);
  let s = 20261224;
  const azar = () => (s = Math.imul(s ^ s >>> 15, 0x2c1b3c6d) + 0x9e3779b9 | 0, (s >>> 0) / 4294967296);
  p.fill(RAMPA[0]);
  const punto = (a, b, v = 255) => { a |= 0; b |= 0; if (a >= 0 && a < w && b >= 0 && b < h) p[b * w + a] = RAMPA[v]; };
  const L = Math.hypot(w, h);
  for (let i = 0, n = w * h * .03; i < n; i++) {
    const t = azar() * 1.3 - .15, d = (azar() + azar() + azar() - 1.5) * h * .34;
    const grieta = d + Math.sin(t * 17) * h * .03;
    if (Math.abs(grieta) < h * .025 && azar() < .85) continue;
    punto(t * w + d * h / L, h * .98 - t * h * .92 + d * w / L, azar() < .3 ? 255 : 140);
  }
  for (let i = 0, n = w * h / 1500; i < n; i++) {
    const a = azar() * w, b = azar() * h;
    punto(a, b);
    if (azar() < .09) for (const k of [1, 2]) { punto(a + k, b); punto(a - k, b); punto(a, b + k); punto(a, b - k); }
  }
  x.putImageData(im, 0, 0);
}

// --- Dentro de un punto ------------------------------------------------------
let bitsLupa = null, foco = { x: 100, y: 190 };
const GRANOS = [];
{
  let s = 7;
  const azar = () => (s = s * 16807 % 2147483647) / 2147483647;
  for (let v = 0; v < 13; v++) GRANOS.push(Array.from({ length: 24 }, () => {
    const a = azar() * 6.283, r = Math.sqrt(azar()) * .43;
    return [Math.cos(a) * r, Math.sin(a) * r, .05 + azar() * .05, azar()];
  }));
}
function apagadoConCompra() {
  n0.abrir(-1);
  n0.apagado(3);
  if (!n0.dormido()) n0.encendido();
  bitsLupa = hoja().slice();
  // El foco: el borde de una letra, con tinta a un lado y papel al otro.
  const t = (x, y) => bitsLupa[y * 60 + (x >> 3)] >> (7 - (x & 7)) & 1;
  busca: for (let y = 186; y < 230; y++) for (let x = 200; x < 330; x++)
    if (t(x, y) && t(x, y - 1) && t(x, y + 1) && t(x - 1, y) && !t(x + 1, y) && !t(x + 2, y)) { foco = { x: x + 1, y: y + .5 }; break busca; }
}
const CERCA = [[.13, 0], [.42, 26], [.62, 42], [.84, 62], [1, 96]];
function aumento(p) {
  if (quieto) p = p < .3 ? .13 : p < .63 ? .55 : p < .86 ? .8 : 1;
  for (let i = 1; i < CERCA.length; i++) {
    const [a, x] = CERCA[i - 1], [b, y] = CERCA[i];
    if (p <= b) { const t = tramo(p, a, b); return Math.exp(mezcla(Math.log(x || quietud.s), Math.log(y), i === 1 ? t * t * (2 - t) : t)); }
  }
  return 96;
}
function pintarLupa(s, p) {
  const c = cl, X = vw / 2, Y = vh / 2, forma = tramo(s, 16, 27), apaga = tramo(p, .8, .97);
  c.globalAlpha = 1;
  c.fillStyle = css(TINTA);
  c.fillRect(0, 0, vw, altoLupa);
  const x0 = Math.floor(foco.x - X / s), x1 = Math.ceil(foco.x + X / s), y0 = Math.floor(foco.y - Y / s), y1 = Math.ceil(foco.y + (altoLupa - Y) / s);
  const blanco = (x, y) => x < 0 || y < 0 || x >= W || y >= H ? 0 : bitsLupa[y * 60 + (x >> 3)] >> (7 - (x & 7)) & 1 ^ 1;
  const claro = new Path2D(), oscuro = new Path2D(), aro = new Path2D(), lleno = new Path2D(), estrella = new Path2D();
  const vuelta = tramo(p, .62, .8), r = mezcla(.5, .46, forma) * s;
  for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++) {
    const h = (Math.imul(x, 73856093) ^ Math.imul(y, 19349663)) >>> 0, u = (h >>> 8 & 1023) / 1023;
    const cx = X + (x + .5 - foco.x) * s, cy = Y + (y + .5 - foco.y) * s, b = blanco(x, y);
    // El impulso recorre la pantalla: cada punto se da la vuelta y luego vuelve.
    const onda = Math.sin(Math.PI * tramo(vuelta, .55 * (x - x0) / (x1 - x0), .55 * (x - x0) / (x1 - x0) + .45));
    let v = b ? 1 - onda : onda;
    v *= 1 - tramo(apaga, u * .7, u * .7 + .3);
    if (forma < 1 && v > .5) lleno.rect(cx - s / 2 - .3, cy - s / 2 - .3, s + .6, s + .6);
    if (forma > 0) {
      aro.moveTo(cx + r, cy); aro.arc(cx, cy, r, 0, 6.283);
      const g = GRANOS[h % 13], n = s < 34 ? 12 : 24, gordo = s < 34 ? 1.5 : 1;
      for (let i = 0; i < n; i++) {
        const [gx, gy, gt, gu] = g[i], sube = tramo(v, gu * .5, gu * .5 + .5);
        const t = gt * 2 * s * gordo;
        if (sube > .02) claro.rect(cx + gx * s - t * sube / 2, cy + gy * s - t * sube / 2 + (1 - sube) * s * .16, t * sube, t * sube);
        if (i % 3 === 0 && sube > .5) oscuro.rect(cx - gy * s * .9, cy + gx * s * .9, t * .4, t * .4);
      }
      if (apaga > 0 && u < .5) {
        const [gx, gy] = g[1], t = (1 + (h >>> 20 & 3) * .8) * apaga;
        estrella.rect(cx + gx * s, cy + gy * s, t, t);
        if (u < .035) { estrella.rect(cx + gx * s - 5 * apaga, cy + gy * s, 12 * apaga, 1.5); estrella.rect(cx + gx * s, cy + gy * s - 5 * apaga, 1.5, 12 * apaga); }
      }
    }
  }
  c.fillStyle = c.strokeStyle = css(PAPEL);
  if (forma < 1) { c.globalAlpha = 1 - forma; c.fill(lleno); }
  if (forma > 0) {
    c.globalAlpha = .3 * forma * (1 - apaga); c.lineWidth = Math.max(1, s / 40); c.stroke(aro);
    c.globalAlpha = forma; c.fill(claro); c.fill(estrella);
    c.fillStyle = css(TINTA); c.fill(oscuro);
  }
}

// --- Qué pasa en cada parte --------------------------------------------------
const cabeza = $('.cabeza'), portada = $('.portada'), revela = $('.revela'), columna = $('#lista .columna'), izq = $('#prueba .izq'), der = $('#prueba .der'), items = $$('.necesidades li'), pasos = $$('.paso');
// Lo que hace el guion en cada aplicación: [a los cuántos milisegundos de abrirla, tecla, larga].
const GUION = {
  listas: [[600, 1], [1000, 1], [1500, 3]], tareas: [[800, 1]], horario: [], clima: [[900, 1]],
  tests: [[900, 5], [1700, 3]],
  libros: [[700, 3], [1800, 1]], pomodoro: [[800, 3]], notas: [[900, 3]],
};
let guion = [], tiraMano = false, sola = false;
let escena = '', necesidad = -1, tocado = false, ultimaY = -1, tema = 7;
const enNitro = () => escena && escena !== 'mar' && escena !== 'polvo' && escena !== 'temas';

// Un texto nunca se queda a medias por parar de bajar: aquí se dice si toca, y el CSS lo trae o se lo lleva.
const mostrar = (x, si) => x.classList.toggle('ve', si);

function cambiarEscena(e) {
  escena = e;
  necesidad = -1;
  guion.forEach(clearTimeout);
  tiraMano = sola = false;
  aparato.classList.toggle('vivo', e === 'prueba' || e === 'letras');
  aparato.tabIndex = e === 'prueba' ? 0 : -1;
  TECLAS.forEach(b => b.tabIndex = e === 'prueba' ? 0 : -1);
  if (!n0) return;
  clearTimeout(avisoEn);
  if (e !== 'polvo') n0.apagado(0);
  n0.teclado_rapido(e === 'letras' ? 1 : 0);
  if (e !== 'mar' && n0.dormido()) n0.encendido();
  if (e === 'prueba') abrir('', 'completo');
  if (e === 'polvo') { apagadoConCompra(); cristal.poner(bitsLupa, 'directo'); }
  if (e === 'yo') empezarYo();
  if (e === 'letras') empezarNota();
}
// Derecho a una pregunta: el banco, sus opciones y empezar.
function ponerPregunta() {
  n0.abrir(APPS.tests);
  for (const k of [3, 3, 5, 5, 5, 5, 3]) n0.tecla(k, 0, 1);
}
function lista(p) {
  const i = Math.min(7, Math.floor(p * 8.35));
  if (i === necesidad) return;
  items.forEach((li, k) => { li.classList.toggle('ahora', k === i); li.classList.toggle('hecha', k < i); });
  if (!n0) return;
  necesidad = i;
  const app = items[i].dataset.app;
  if (app === 'tests') { ponerPregunta(); ver(); } else abrir(app);
  guion.forEach(clearTimeout);
  guion = GUION[app].map(([ms, k, larga]) => setTimeout(() => pulsar(k, larga), ms));
}

let pintado = 0;
function montar(ahora) {
  const y = scrollY, m = vh * .5;
  // La escena manda mientras su sección tenga el aparato.
  const cual = y < tope.lista.y - m ? 'mar' : y < tope.prueba.y - m ? 'lista' : y < tope.prueba.y + tope.prueba.h - m ? 'prueba'
    : y < tope.polvo.y - vh ? 'temas' : y < tope.casa.y ? 'polvo'
      : y < tope.letras.y - vh * 1.05 ? 'nada' : y <= sueltaLetras ? 'letras' : y < tope.yo.y + tope.yo.h ? 'yo' : 'nada';
  if (cual !== escena) cambiarEscena(cual);

  const pm = en('mar', y);
  mostrar(portada, pm < (quieto ? .4 : .13));
  mostrar(revela, pm > (quieto ? .4 : .55) && pm < (movil ? .97 : .84));
  // El aparato cruza de una parte a otra: el texto que caería en su camino espera a que haya pasado.
  mostrar(columna, !movil || y > tope.lista.y - vh * .1);
  mostrar(izq, !movil || y > tope.prueba.y - vh * .1);
  mostrar(der, movil ? y > tope.prueba.y - vh * .1 : en('prueba', y) > .36);
  if (escena === 'lista') lista(en('lista', y));
  if (y > tope.temas.y - m && y < tope.polvo.y) llevarTira(en('temas', y));
  if (escena === 'yo') yo(en('yo', y));
  if (escena === 'letras' && n0 && !tocado && !sola && y > tope.letras.y - vh * .3) { sola = true; empezarNota(true); }

  const pp = en('polvo', y), pol = escena === 'polvo';
  for (const x of pasos) mostrar(x, (+x.dataset.de === 0 || pp >= +x.dataset.de) && pp < +x.dataset.a);
  const bajo = tope.casa.y - y;
  let l = sitio(y);
  const s = pp > .13 ? aumento(pp) : 0, dentro = bitsLupa && s >= 9 && bajo > 0;
  if (s && pp < 1) {
    const t = entre(Math.log(s / quietud.s) / Math.log(9 / quietud.s), 0, 1);
    l = { s, X: vw / 2, Y: mezcla(quietud.Y, vh / 2, t), fx: mezcla(240, foco.x, t), fy: mezcla(442, foco.y, t) };
    if (t === 1) { l.fx = foco.x; l.fy = foco.y; }
  }
  lupa.style.display = dentro ? 'block' : 'none';
  cabeza.classList.toggle('callada', !!dentro && pp < .97);
  if (dentro) {
    if (pp < 1 || !lupa.dibujada) pintarLupa(s, pp);
    lupa.dibujada = pp === 1;
  } else lupa.dibujada = false;

  // Al entrar y al irse va pegado a la página y lo mueve el navegador: si lo moviera esto, bailaría con lo de al lado.
  const pega = l.pega !== undefined, X = l.X - l.fx * l.s, Y = l.Y - l.fy * l.s, enVentana = pega ? Y + l.pega - y : Y;
  const visto = !dentro && !l.oculto && enVentana < vh + 60 && enVentana + 950 * l.s > -60;
  // Escondido vuelve a estar fijo: pegado a la página y con la escala de la lupa, la ensancharía en el teléfono.
  aparato.style.position = pega && visto ? 'absolute' : 'fixed';
  aparato.style.top = pega && visto ? `${l.pega}px` : 0;
  aparato.style.visibility = visto ? 'visible' : 'hidden';
  // Con la pantalla llenándolo todo, la carcasa no se ve: si no se quita, el navegador guarda una
  // capa enorme de ella y a veces ya no la vuelve a pintar.
  const llena = X < 0 && Y < 0 && X + W * l.s > vw && Y + H * l.s > vh;
  aparato.classList.toggle('llena', !visto || llena);
  if (visto) aparato.style.transform = `translate3d(${X.toFixed(2)}px, ${Y.toFixed(2)}px, 0) scale(${l.s.toFixed(4)})`;
  aparato.classList.toggle('cerca', l.s * (devicePixelRatio || 1) > 2);
  cielo.style.transform = `translate3d(0, ${(-vh * .1 * y / (document.documentElement.scrollHeight - vh)).toFixed(1)}px, 0)`;
  // Hacen falta unos puntos seguidos en el mismo sentido: con cada temblor del dedo parpadearía.
  if (Math.abs(y - ultimaY) > (y > ultimaY ? 12 : 40)) { cabeza.classList.toggle('fuera', y > ultimaY && y > vh * .3); ultimaY = y; }
  else if (cabeza.classList.contains('fuera') === y > ultimaY) ultimaY = y;

  // La noche se mueve a doce imágenes por segundo, y solo si se ve.
  const finVisto = y + vh > tope.fin.y;
  if (n0 && !quieto && ahora - pintado > 82 && (escena === 'mar' || finVisto)) {
    pintado = ahora;
    const b = leer(n0.noche(ahora / 100 | 0));
    if (escena === 'mar' && visto) cristal.poner(b, 'directo');
    if (finVisto) ponerFinal(b, ahora / 100 | 0);
  }
  return (escena === 'mar' || finVisto) && !quieto && n0;
}
// El mar del final. En el ordenador la ballena se sale, como en el aparato. En el teléfono va entera: el
// lienzo es más ancho y lo que falta de ella (herramientas/gencola.py) nada al mismo paso que en puente.c.
const final = $('#noche'), ENTERA = 744, COLA = 34 + 446;
let marFinal, cola = null;
const sen = g => { g = (g % 360 + 360) % 360; const x = g % 180, q = x * (180 - x); return (g >= 180 ? -1 : 1) * 4000 * q / (40500 - q) | 0; };
function ponerFinal(b, t) {
  const ancho = movil && cola ? ENTERA : W, h = final.height;
  if (final.width !== ancho) final.width = ancho;
  if (ancho === W) return marFinal.poner(b, 'directo', 240);
  const c = marFinal.c, im = c.createImageData(ancho, h), p = new Uint32Array(im.data.buffer);
  for (let y = 0; y < h; y++) for (let x = 0; x < ancho; x++)
    p[y * ancho + x] = RAMPA[x < W && !(b[(y + 240) * 60 + (x >> 3)] >> (7 - (x & 7)) & 1) ? 255 : 0];
  const luz = (x, y) => { if (y >= 0 && y < h) p[y * ancho + x] = RAMPA[255]; };
  for (let x = W; x < ancho; x++) {
    const y = 28 + ((sen(x * 2 + t * 5) * 3 + sen(x * 5 - t * 7) * 2) / 1000 | 0);
    luz(x, y); luz(x, y + 1);
  }
  const sube = sen(t * 3) * 3 / 1000 | 0;
  for (let x = 0; x < cola.width; x++) {
    const X = 446 + x, lomo = sen(t * 6 - (X * 2 / 5 | 0)) * (X * 9 / 446 | 0) / 1000 | 0;
    for (let y = 0; y < cola.height; y++) if (cola.data[(y * cola.width + x) * 4]) luz(COLA + x, 52 + y + sube + lomo);
  }
  c.putImageData(im, 0, 0);
}
let corriendo = false, sucio = true;
const vivos = new Set();
function tic(ahora) {
  const sigue = montar(ahora);
  sucio = false;
  cristal.paso(ahora);
  for (const c of vivos) { c.paso(ahora); if (!c.cambiando) vivos.delete(c); }
  if (sigue || cristal.cambiando || vivos.size || sucio) requestAnimationFrame(tic);
  else corriendo = false;
}
function despertar() { sucio = true; if (!corriendo) { corriendo = true; requestAnimationFrame(tic); } }

// --- Los ocho temas ----------------------------------------------------------
const TEMAS = ['nitr0S', 'Clean', 'Papel', 'Clásico', 'Cupertino', 'Windows 95', 'Outer Wilds', 'Abisal'];
const tira = $('.tira');
let tiras = [], viendo = '', vista = false;
function montarTira() {
  tiras = TEMAS.map((t, i) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.setAttribute('aria-pressed', i === tema);
    b.innerHTML = '<canvas width="480" height="800" aria-hidden="true"></canvas><span></span>';
    b.lastChild.textContent = t;
    b.title = `Poner ${t} en el dispositivo`;
    b.onclick = () => {
      tema = i;
      n0?.tema(i);
      tiras.forEach((c, k) => c.boton.setAttribute('aria-pressed', k === i));
    };
    tira.append(b);
    const c = new Cristal(b.firstChild);
    c.boton = b;
    return c;
  });
}
function pintarTiras() {
  if (!n0) return;
  n0.apagado(0);
  if (n0.dormido() !== (viendo === 'apagado' ? 1 : 0)) n0.encendido();
  if (viendo !== 'apagado') n0.abrir(viendo ? APPS[viendo] : -1);
  tiras.forEach((c, i) => {
    n0.tema(i);
    const b = hoja().slice();
    setTimeout(() => { c.poner(b, vista ? 'rapido' : 'completo'); if (c.cambiando) { vivos.add(c); despertar(); } }, quieto ? 0 : i * 70);
  });
  n0.tema(tema);
  setTimeout(() => vista = true, 700);
}
function llevarTira(p) {
  if (!vista && n0 && !tira.puesta) { tira.puesta = true; pintarTiras(); }
  if (!tiraMano) tira.scrollLeft = (tira.scrollWidth - tira.clientWidth) * tramo(p, .06, .94);
}
for (const ev of ['wheel', 'touchstart', 'pointerdown', 'focusin']) tira.addEventListener(ev, e => {
  if (ev !== 'wheel' || Math.abs(e.deltaX) > Math.abs(e.deltaY)) tiraMano = true;
}, { passive: true });
$$('[data-ver]').forEach(b => b.onclick = () => {
  viendo = b.dataset.ver;
  $$('[data-ver]').forEach(x => x.setAttribute('aria-pressed', x === b));
  pintarTiras();
});

// --- Tocarlo -----------------------------------------------------------------
function tecleo(el, k) {
  let t = 0, largo = false;
  const baja = e => { if (e.button) return; largo = false; el.classList.add('dentro'); t = setTimeout(() => { largo = true; pulsar(k, true); }, 600); };
  const sube = () => { clearTimeout(t); t = 0; el.classList.remove('dentro'); };
  el.addEventListener('pointerdown', baja);
  for (const ev of ['pointerup', 'pointerleave', 'pointercancel']) el.addEventListener(ev, sube);
  el.addEventListener('contextmenu', e => e.preventDefault());
  el.addEventListener('click', () => { if (!largo) pulsar(k); largo = false; });
}
TECLAS.forEach(b => tecleo(b, b.dataset.tecla === 'enc' ? 'enc' : +b.dataset.tecla));
lienzo.addEventListener('click', () => { if (escena === 'prueba') aparato.focus({ preventScroll: true }); });
const POR_TECLA = { ArrowLeft: 0, ArrowRight: 1, ArrowUp: 4, ArrowDown: 5, PageUp: 4, PageDown: 5, Escape: 2, Backspace: 2, Enter: 3, ' ': 3 };
let abajo = {};
aparato.addEventListener('keydown', e => {
  if (e.ctrlKey || e.metaKey || e.altKey || !(e.key in POR_TECLA) || !n0) return;
  const k = POR_TECLA[e.key], boton = e.target !== aparato && (e.key === 'Enter' || e.key === ' ');
  if (boton) return;
  e.preventDefault();
  if (k !== 2 && k !== 3) return pulsar(k);
  if (!abajo[k]) abajo[k] = { t: setTimeout(() => { abajo[k].larga = true; pulsar(k, true); }, 600) };
});
aparato.addEventListener('keyup', e => {
  const k = POR_TECLA[e.key], a = abajo[k];
  if (!a) return;
  clearTimeout(a.t);
  delete abajo[k];
  if (!a.larga) pulsar(k);
});
$$('[data-abrir]').forEach(b => b.onclick = () => { if (n0) abrir(b.dataset.abrir); });
items.forEach((li, i) => {
  const b = $('button', li);
  b.onclick = () => scrollTo({ top: tope.lista.y + (tope.lista.h - vh) * (i + .06) / 8.35 });
});

// --- Así lo uso yo -----------------------------------------------------------
// Todo sale del punto de la página en que se está: así da igual ir, volver o llegar de un salto.
const tramos = $$('.relato > div'), reloj = $('#reloj'), servidor = $('#servidor'), recados = $('#recados');
const RECADO = 'Quita el arroz, apunta hielo y pon pilas recargables';
const CAMBIOS = [['Sin arroz', () => n0.compra_quitar(8)], ['Hielo', () => { buzon('Hielo'); n0.anadir_compra(); }], ['Pilas recargables', () => { buzon('Pilas recargables'); n0.compra_cambiar(5); }]];
let marcada = false, puestos = 0;
function empezarYo() {
  marcada = false;
  puestos = 0;
  n0.arrancar(tema);
  abrir('listas', 'directo');
}
// Cuántos cambios se han cruzado ya: los tres que bajan y, el último, el que sube.
function cruzar(n) {
  if (n < puestos) { empezarYo(); n0.tecla(3, 0, 1); marcada = true; }
  for (; puestos < n; puestos++) CAMBIOS[puestos]?.[1]();
  ver();
}
function llenarServidor(n) {
  if (recados.dataset.n === String(n)) return;
  recados.dataset.n = n;
  // El que sube guarda su sitio desde el principio: así nada se mueve cuando llega.
  recados.replaceChildren(...[...CAMBIOS.map(c => c[0]), 'Leche entera'].map((t, i) => {
    const li = document.createElement('li');
    li.textContent = t;
    li.classList.toggle('dado', i < n);
    li.classList.toggle('hecho', i === CAMBIOS.length);
    if (i === CAMBIOS.length && i >= n) li.style.visibility = 'hidden';
    return li;
  }));
}
function yo(p) {
  for (const x of tramos) mostrar(x, (+x.dataset.de === 0 || p >= +x.dataset.de) && p < +x.dataset.a);
  // El reloj: primero solo y grande, luego al lado del aparato. En el móvil se aparta al final, que tapa la lista.
  const e = quieto ? +(p > .16) : suave(tramo(p, .12, .26)), va = !movil ? 0 : quieto ? +(p > .7) : suave(tramo(p, .67, .73));
  const lejos = movil ? { s: suyo.s * 1.25, X: vw / 2, Y: Math.max(vh * .7, finMuneca + 16 + 438 * suyo.s * 1.25) } : { s: suyo.s * 1.5, X: vw * .68, Y: vh / 2 };
  const cerca = movil ? { s: suyo.s, X: vw * .22, Y: Math.max(vh * .8, finServidor - 26 + 438 * suyo.s) } : { s: suyo.s, X: vw * .53, Y: vh / 2 };
  const s = mezcla(lejos.s, cerca.s, e), X = mezcla(lejos.X, cerca.X, e), Y = mezcla(lejos.Y, cerca.Y, e) + va * vh * .7;
  reloj.style.visibility = va < 1 ? 'visible' : 'hidden';
  reloj.style.transform = `translate(${X - 174 * s}px, ${Y - 210 * s}px) scale(${s})`;
  const escribe = p > .38;
  $('.hora', reloj).style.display = escribe ? 'none' : '';
  $('.chat', reloj).style.display = escribe ? '' : 'none';
  const dicho = quieto ? RECADO : RECADO.slice(0, Math.round(RECADO.length * tramo(p, .41, .56)));
  if ($('#recado').textContent !== dicho) $('#recado').textContent = dicho;
  $('.suya', reloj).style.visibility = p > .6 ? 'visible' : 'hidden';
  servidor.classList.toggle('hay', p > .62);
  const n = [.77, .82, .87, .92].filter(x => p > x).length;
  llenarServidor(n);
  if (!n0) return;
  if (p > .31 && !marcada) { marcada = true; pulsar(3); }
  if (n !== puestos) cruzar(n);
}
$('#hora').textContent = new Date().toLocaleTimeString('es', { hour: '2-digit', minute: '2-digit' });
$('#dia').textContent = new Date().toLocaleDateString('es', { weekday: 'short', day: 'numeric' }).replace(/[.,]/g, '').toUpperCase();

// --- Escribir con cuatro botones ---------------------------------------------
const TROZOS = ['abcdef', 'ghijkl', 'mnñopqr', 'stuvwxyz'];
const dicta = $('#dicta'), cuenta = $('#cuenta');
let escrito = '', turno = 0;
const pelada = s => s.toLowerCase().replace(/[áàä]/g, 'a').replace(/[éèë]/g, 'e').replace(/[íìï]/g, 'i').replace(/[óòö]/g, 'o').replace(/[úùü]/g, 'u');
const teclaDe = c => c === ' ' ? 1 : 2 + TROZOS.findIndex(t => t.includes(c));
function empezarNota(dictada) {
  const mio = ++turno;
  n0.abrir(APPS.notas);
  n0.tecla(3, 1, 1);
  ver('directo');
  escrito = rara = '';
  pulsadas = 0;
  if (dictada && !tocado) (async () => {
    await espera(500);
    for (const c of dicta.placeholder + ' ') {
      if (mio !== turno || escena !== 'letras') return;
      dictar(c);
      await espera(quieto ? 0 : 150);
    }
  })();
}
// Lo que se escribe en la página pasa al aparato por aquí, en UTF-8 y con un cero al final.
function buzon(texto) {
  const u = new Uint8Array(memoria.buffer), p = n0.buzon();
  u.fill(0, p, p + 64);
  u.set(new TextEncoder().encode(texto).slice(0, 62), p);
}
// En qué puesto de las seis opciones sale esta palabra, o -1.
function puesto(palabra) {
  buzon(palabra);
  const p = n0.opciones(), u = new Uint8Array(memoria.buffer), op = [];
  for (let i = 0; i < 6; i++) {
    const a = p + i * 48;
    op.push(new TextDecoder().decode(u.slice(a, u.indexOf(0, a))).toLowerCase());
  }
  const justa = op.indexOf(palabra);
  return justa >= 0 ? justa : op.findIndex(o => pelada(o) === pelada(palabra));
}
let pulsadas = 0, rara = '';
function dictar(c) {
  const k = teclaDe(pelada(c));
  if (k < 1 || k > 5) return;
  let veces = 1;
  if (k === 1) {
    const palabra = escrito.split(' ').at(-1), i = puesto(palabra);
    veces = Math.max(0, i) + 1;
    if (i < 0) rara = palabra;
  }
  for (let i = 0; i < veces; i++) pulsar(k);
  escrito += c;
  pulsadas += veces;
  cuenta.textContent = `${escrito.length} ${escrito.length === 1 ? 'letra' : 'letras y espacios'}, ${pulsadas} ${pulsadas === 1 ? 'pulsación' : 'pulsaciones'}.`
    + (rara ? ` «${rara}» no está en el diccionario: en el dispositivo se escribe con el otro teclado y se aprende.` : '');
}
dicta.oninput = () => {
  if (!n0) return;
  const v = dicta.value.toLowerCase().replace(/[^a-zñáéíóúü ]/g, '').replace(/ +/g, ' ').replace(/^ /, '');
  if (!tocado) { tocado = true; empezarNota(); }
  if (v.startsWith(escrito) && v !== escrito) for (const c of v.slice(escrito.length)) dictar(c);
  else if (v !== escrito) { empezarNota(); for (const c of v) dictar(c); if (!v) cuenta.textContent = ''; }
};

$('#copiar').onclick = async e => {
  const b = e.currentTarget;
  try { await navigator.clipboard.writeText($('.orden code').textContent); b.textContent = 'Copiado'; }
  catch { getSelection().selectAllChildren($('.orden code')); b.textContent = 'Seleccionado'; }
  setTimeout(() => b.textContent = 'Copiar', 1800);
};

// --- El titular llega como llega la tinta: de puntos gordos a finos -----------
async function titular() {
  const h = $('h1');
  if (quieto || scrollY > vh * .2) return;
  const r = document.createRange(), nodo = h.firstChild, caja = h.getBoundingClientRect(), palabras = [];
  for (const m of nodo.data.matchAll(/\S+/g)) {
    r.setStart(nodo, m.index); r.setEnd(nodo, m.index + m[0].length);
    const q = r.getBoundingClientRect();
    palabras.push([m[0], q.left - caja.left, q.top - caja.top + q.height * .775]);
  }
  const e = getComputedStyle(h), c = document.createElement('canvas'), x = c.getContext('2d', { willReadFrequently: true });
  c.setAttribute('aria-hidden', 'true');
  c.style.cssText = `position:absolute;left:${h.offsetLeft}px;top:${h.offsetTop}px;width:${caja.width}px;height:${caja.height * 1.15}px;image-rendering:pixelated;pointer-events:none`;
  h.after(c);
  h.style.color = 'transparent';
  for (const p of [22, 14, 9, 6, 4, 2.5]) {
    c.width = caja.width / p; c.height = caja.height * 1.15 / p;
    x.setTransform(1 / p, 0, 0, 1 / p, 0, 0);
    x.font = `${e.fontWeight} ${e.fontSize} ${e.fontFamily}`;
    x.letterSpacing = e.letterSpacing;
    x.fillStyle = css(PAPEL);
    for (const [t, a, b] of palabras) x.fillText(t, a, b);
    const im = x.getImageData(0, 0, c.width, c.height);
    for (let i = 3; i < im.data.length; i += 4) im.data[i] = im.data[i] > 105 ? 255 : 0;
    x.putImageData(im, 0, 0);
    await espera(95);
  }
  h.style.color = '';
  c.remove();
}

// --- En marcha ---------------------------------------------------------------
montarTira();
llenarServidor(0);
marFinal = new Cristal($('#noche'));
medir();
{
  // Mientras llega el programa, la noche quieta.
  const im = new Image();
  im.onload = () => { if (!n0 && escena === 'mar') lienzo.getContext('2d').drawImage(im, 0, 0); };
  im.src = '/img/noche.png';
  const co = new Image();
  co.onload = () => {
    const c = document.createElement('canvas');
    c.width = co.width; c.height = co.height;
    const x = c.getContext('2d');
    x.drawImage(co, 0, 0);
    cola = x.getImageData(0, 0, c.width, c.height);
    if (n0 && quieto) ponerFinal(leer(n0.noche(15)), 15);
  };
  co.src = '/img/cola.png';
}
despertar();
document.fonts.ready.then(() => {
  items.forEach(li => {
    const b = $('button', li), r = document.createRange();
    r.selectNodeContents(b);
    b.style.setProperty('--ancho', `${r.getBoundingClientRect().width}px`);
  });
  medir();
  titular();
});
addEventListener('scroll', despertar, { passive: true });
let ancho = innerWidth, alto = innerHeight;
const mide = new ResizeObserver(() => { medir(); lupa.dibujada = false; if (n0 && quieto) ponerFinal(leer(n0.noche(15)), 15); despertar(); });
mide.observe(document.body);
mide.observe(cuenta);
addEventListener('resize', () => {
  // En el teléfono la barra del navegador sube y baja: eso no es otro tamaño.
  if (innerWidth === ancho && Math.abs(innerHeight - alto) < 120 && movil) return;
  ancho = innerWidth; alto = innerHeight;
  medir(); lupa.dibujada = false; despertar();
});
document.addEventListener('visibilitychange', () => { if (!document.hidden) despertar(); });
cargar().then(() => {
  if (quieto) { const b = leer(n0.noche(15)); cristal.poner(b, 'directo'); ponerFinal(b, 15); }
  escena = '';
  despertar();
  // El reloj y el Pomodoro: una mirada por segundo, y solo se repinta si algo ha cambiado.
  let minuto = -1;
  setInterval(() => {
    if (document.hidden || !enNitro() || escena === 'nada') return;
    const fin = n0.pomodoro(), m = Date.now() / 60000 | 0;
    if (fin) ver('completo');
    else if (m !== minuto && minuto >= 0) ver();
    minuto = m;
  }, 1000);
}).catch(e => console.error('nitr0S no ha podido arrancar', e));

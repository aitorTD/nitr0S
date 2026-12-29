// La página gira alrededor de un solo aparato, y dentro corre nitr0S de verdad: el núcleo en C
// compilado a WebAssembly (web/aparato). Al bajar, esto lo mueve, lo acerca y le pulsa las teclas.
const $ = (s, d = document) => d.querySelector(s);
const $$ = (s, d = document) => [...d.querySelectorAll(s)];
document.documentElement.classList.add('js');
// Lo que más tarda en llegar, lo primero que se pide.
const programa = fetch('/nitr0s.wasm');
programa.catch(() => {});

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
// Guarda la pantalla como el aparato, a bit por punto y con el uno de tinta, y solo toca los puntos que
// cambian. Se mira de 32 en 32: quince palabras por fila, con los bytes en su orden y cada uno al revés.
class Cristal {
  constructor(lienzo) {
    const n = lienzo.height * 15;
    this.c = lienzo.getContext('2d');
    this.alto = lienzo.height;
    this.ya = new Uint32Array(n).fill(-1);  // lo que hay
    this.va = new Uint32Array(n);           // a lo que va
    this.entra = new Uint8Array(this.va.buffer);
    this.cambian = new Uint16Array(n);      // las palabras que no son iguales
    this.cuantas = 0;
    this.t0 = 0;
    this.todo = true;                       // hay que llevarlo entero al lienzo, y no solo la caja de lo que cambia
  }
  poner(bits, modo = 'rapido', desde = 0) {
    const { ya, va, cambian, alto } = this;
    if (!this.im) {
      this.im = new ImageData(W, alto);
      this.px = new Uint32Array(this.im.data.buffer).fill(RAMPA[0]);
    }
    if (this.t0) { this.mezclar(256); ya.set(va); this.todo = true; }
    this.entra.set(bits.subarray(desde * 60, (desde + alto) * 60));
    let n = 0, x0 = 15, x1 = -1;
    for (let i = 0; i < va.length; i++) if (va[i] !== ya[i]) {
      const x = i % 15;
      if (x < x0) x0 = x;
      if (x > x1) x1 = x;
      cambian[n++] = i;
    }
    this.cuantas = n;
    if (n) { const y0 = cambian[0] / 15 | 0; this.caja = [x0 * 32, y0, (x1 - x0 + 1) * 32, (cambian[n - 1] / 15 | 0) - y0 + 1]; }
    this.nivel = -1;
    if (modo === 'directo' || quieto) return this.acabar();
    this.modo = modo;
    this.t0 = performance.now();
    despertar(false);
  }
  acabar() { this.t0 = 0; this.pintar(256); this.ya.set(this.va); }
  get cambiando() { return this.t0 > 0; }
  paso(ahora) {
    if (!this.t0) return;
    let t = (ahora - this.t0) / (this.modo === 'completo' ? 420 : 240);
    if (t >= 1) return this.acabar();
    if (this.modo === 'completo') {
      if (t < .3) return this.llenar(TINTA);
      if (t < .55) return this.llenar(PAPEL);
      t = tramo(t, .55, 1);
    }
    this.pintar(t < .4 ? 90 : t < .75 ? 200 : 240);
  }
  llenar(color) {
    if (this.nivel === color) return;
    this.nivel = color;
    this.c.fillStyle = css(color);
    this.c.fillRect(0, 0, W, this.alto);
    this.todo = true;
  }
  // El gris no va cambiando: son tres escalones y el final. Con `q` a 256, lo que se queda.
  pintar(q) {
    if (this.nivel === q) return;
    this.nivel = q;
    this.mezclar(q);
    if (this.todo) this.c.putImageData(this.im, 0, 0);
    else if (this.cuantas) this.c.putImageData(this.im, 0, 0, ...this.caja);
    this.todo = false;
  }
  mezclar(q) {
    const { ya, va, px, cambian, cuantas } = this, sube = RAMPA[255 * q >> 8], baja = RAMPA[255 + (-255 * q >> 8)];
    for (let k = 0; k < cuantas; k++) {
      const i = cambian[k], b = va[i];
      for (let d = ya[i] ^ b; d;) {
        const h = 31 - Math.clz32(d);
        d ^= 1 << h;
        px[i * 32 + (h ^ 7)] = b >>> h & 1 ? baja : sube;
      }
    }
  }
}

// --- nitr0S ------------------------------------------------------------------
let n0 = null, memoria, avisoEn = 0;
const APPS = {};
const leer = p => new Uint8Array(memoria.buffer, p, BYTES);
// Con un aviso puesto, lo que se ve es el aviso.
const hoja = () => { if (avisando) { buzon(ejemplo(tema)); n0.aviso(tema, -1, minuto()); } else n0.pintar(); return leer(n0.lienzo()); };
async function cargar() {
  const env = {
    ahora_ms: () => Date.now() - new Date().getTimezoneOffset() * 60000,
    avisar: ms => { clearTimeout(avisoEn); avisoEn = setTimeout(() => { n0.plazo(); if (enNitro()) ver(); }, ms); },
  };
  let m;
  try { m = await WebAssembly.instantiateStreaming(programa, { env }); }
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
const NOMBRES = { listas: 'Compra', tareas: 'Recordatorios', horario: 'Horario', clima: 'Tiempo', tests: 'Test', libros: 'Libros', pomodoro: 'Pomodoro', notas: 'Notas', calendario: 'Calendario', noticias: 'Noticias', tarjetas: 'Tarjetas', tienda: 'Aplicaciones', estadisticas: 'Estadísticas', estado: 'Ajustes' };
const aparato = $('#aparato'), lienzo = $('#cristal');
const cristal = new Cristal(lienzo);
function ver(modo) {
  cristal.poner(hoja(), modo);
  const a = Object.keys(APPS).find(k => APPS[k] === n0.activa());
  lienzo.setAttribute('aria-label', `La pantalla del dispositivo: ${avisando ? `aviso, ${ejemplo(tema)}` : n0.dormido() ? 'apagado' : NOMBRES[a] || 'inicio'}`);
}
function abrir(app, modo = 'rapido') { n0.abrir(app ? APPS[app] : -1); ver(modo); }
const TECLAS = $$('.tecla'), ROTULOS = $$('.rotulos span');
function hundir(k, ms = 170) {
  const b = TECLAS.find(x => x.dataset.tecla === String(k)), r = ROTULOS.find(x => x.dataset.de === String(k));
  b.classList.add('dentro');
  r.classList.add('ahora');
  clearTimeout(b.suelta);
  b.suelta = setTimeout(() => { b.classList.remove('dentro'); r.classList.remove('ahora'); }, ms);
}
function pulsar(k, larga = false) {
  if (!n0) return;
  hundir(k, larga ? 420 : 170);
  if (avisando) { callarAviso(); return ver('completo'); }  // como en el de verdad, esa pulsación solo lo quita
  const antes = n0.dormido();
  if (k === 'enc') n0.encendido();
  else if (n0.tecla(k, larga, 1)) setTimeout(() => { n0.recoger(); if (enNitro()) ver(); }, 1100);
  ver(antes !== n0.dormido() ? 'completo' : 'rapido');
}

// --- El recorrido ------------------------------------------------------------
// Cada parada dice dónde está el punto (fx, fy) de la pantalla del aparato y a qué tamaño.
const sec = Object.fromEntries($$('main > section').map(s => [s.id, s]));
let vw, vh, movil, paradas = [], tope = {}, reposo, revelado, quietud, suyo, sueltaAviso, altoLupa, finServidor, finMuneca, bajada, largoTira, medido;
const cielo = $('#cielo'), lupa = $('#lupa'), cl = lupa.getContext('2d'), tira = $('.tira');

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
  let bajoLista, bajoAviso;
  if (movil) {
    const s = Math.min(.7, (vw - 40) / 604), n = $('.necesidades');
    bajoLista = debajo(abajoDe(n) + 10 + Math.max(...$$('p', n).map(p => p.offsetHeight)), s);
    bajoAviso = debajo(abajoDe($('.carteles')), s);
    finServidor = abajoDe(servidor);
    finMuneca = abajoDe(tramos[0].lastElementChild);
    suyo = debajo(finServidor, s * .8, vw * .6);
    // Lo que asoma por debajo de su sección lo deja libre la siguiente.
    const cuelga = d => `${Math.round(Math.max(0, d.Y + 941 * d.s - vh) + 72)}px`;
    sec.mas.style.paddingTop = cuelga(bajoAviso);
    sec.codigo.style.paddingTop = cuelga(suyo);
  } else sec.mas.style.paddingTop = sec.codigo.style.paddingTop = '';
  for (const k in sec) tope[k] = { y: sec[k].offsetTop, h: sec[k].offsetHeight };
  const fin = k => tope[k].y + tope[k].h - vh, en = (k, p) => mezcla(tope[k].y, fin(k), p);
  const cabe = Math.min(1, (vh - (movil ? 270 : vh < 501 ? 30 : 104)) / 984, (movil ? vw - 40 : vw * .335) / 604);
  reposo = { s: cabe, X: vw / 2, Y: vh / 2 + (movil ? 62 : 12), fx: 240, fy: 442 };
  revelado = movil ? encaja(abajoDe($('h2', revela)), arriba($('p', revela)), cabe) : reposo;
  quietud = movil ? encaja(abajoDe(pasos[0]), vh, cabe) : reposo;
  const toca = movil ? encaja(abajoDe($('p', izq)), arriba($('.atajos')) - 22, cabe) : vh < 501 ? { ...reposo, s: (vh - 56) / 984, Y: vh / 2 - 6 } : reposo;  // y debajo, sitio para la mano
  const grande = Math.max(vw / W, vh / (movil ? 430 : 330));
  const mar = { s: grande, X: vw / 2, Y: vh / 2, fx: movil ? 168 : 240, fy: movil ? 446 : 268 + vh / grande / 2 - 32 };
  const lado = movil ? bajoLista : { ...reposo, X: vw * .765 };
  const deAviso = movil ? bajoAviso : { ...reposo, X: vw * .25 };
  const fuera = (d, k) => ({ ...d, Y: d.Y + k * vh * 1.25 });
  // Entra y sale pegado a su sección, a su mismo paso. Entre que sale y la parada siguiente no se ve.
  const llega = (d, a) => [a - vh, { ...d, llega: a }];
  const seVa = (d, desde, hasta = Infinity) => [Math.min(desde + d.Y + (934 - d.fy) * d.s + 40, hasta), { ...d, sale: desde }];
  // Mi caso: el reloj y el aparato, a la misma escala.
  if (!movil) suyo = { ...reposo, X: vw * .81 };
  const saleAviso = seVa(deAviso, fin('avisos'), tope.yo.y - 2);
  sueltaAviso = saleAviso[0];
  paradas = [
    [0, mar], [en('mar', .07), mar], [en('mar', .6), revelado],
    // En el ordenador solo cambia de lado con la sección quieta: así ningún texto le pasa por encima.
    ...(movil ? [[fin('mar') + vh * .15, revelado]] : [[en('mar', .84), revelado], [fin('mar'), lado]]),
    [tope.lista.y, lado], ...(movil ? [[fin('lista') + vh * .1, lado], [tope.prueba.y, toca]] : [[tope.prueba.y, lado], [en('prueba', .45), toca]]),
    [fin('prueba'), toca], seVa(toca, fin('prueba')),
    llega(quietud, tope.polvo.y), [tope.polvo.y, quietud], [fin('polvo'), quietud], seVa(quietud, fin('polvo')),
    llega(deAviso, tope.avisos.y), [tope.avisos.y, deAviso], [fin('avisos'), deAviso], saleAviso,
    [en('yo', .14), fuera(suyo, 1)], [en('yo', .27), suyo], [fin('yo'), suyo], seVa(suyo, fin('yo')),
  ];
  pintarCielo();
  lupa.style.display = 'block';
  altoLupa = lupa.offsetHeight;
  lupa.dibujada = lupa.lista = false;
  // Lo que se mira en cada fotograma se mide aquí: preguntárselo entonces obligaría a colocar la página otra vez.
  bajada = document.documentElement.scrollHeight - vh;
  largoTira = tira.scrollWidth - tira.clientWidth;
  medido = tamano();
}
const tamano = () => `${document.body.offsetWidth} ${document.body.offsetHeight}`;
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
const LISTOS = GRANOS.map(g => g.map(() => [0, 0, 0, 0, 0, 0]));
// En una pantalla grande, al empezar a separarse hay miles de puntos y solo catorce distintos: el vacío y
// los trece dibujos de granos. Se hacen una vez por fotograma y se estampan. Cada uno, en los dieciséis
// sitios en los que puede caer entre un punto de la pantalla y el siguiente, para que no bailen.
const MUCHOS = 2000, HASTA = 34, moldes = document.createElement('canvas');
function estampar(c, s, r, n, forma, x0, x1, y0, y1, X, Y, blanco) {
  const d = c.getTransform().a, L = Math.ceil(d * (s + 3)) + 1, M = L >> 1, m = moldes.getContext('2d');
  const grande = Math.ceil(d * (HASTA + 3)) + 1;
  if (moldes.width !== grande * 14) { moldes.width = grande * 14; moldes.height = grande * 16; }
  else m.clearRect(0, 0, L * 14, L * 16);
  const aro = new Path2D(), claro = new Path2D(), oscuro = new Path2D();
  for (let k = 0; k < 14; k++) for (let f = 0; f < 16; f++) {
    const cx = k * L + M + (f & 3) / 4, cy = f * L + M + (f >> 2) / 4;
    aro.moveTo(cx + r * d, cy); aro.arc(cx, cy, r * d, 0, 6.283);
    if (k) for (let i = 0; i < n; i++) {
      const q = LISTOS[k - 1][i];
      claro.rect(cx + q[0] * d, cy + q[1] * d, q[2] * d, q[2] * d);
      if (i % 3 === 0) oscuro.rect(cx + q[3] * d, cy + q[4] * d, q[5] * d, q[5] * d);
    }
  }
  m.fillStyle = m.strokeStyle = css(PAPEL);
  m.globalAlpha = .3 * forma; m.lineWidth = d * Math.max(1, s / 40); m.stroke(aro);
  m.globalAlpha = forma; m.fill(claro);
  m.fillStyle = css(TINTA); m.fill(oscuro);
  c.save();
  c.setTransform(1, 0, 0, 1, 0, 0);
  c.globalAlpha = 1;
  for (let y = y0; y <= y1; y++) {
    const b = Math.round((Y + (y + .5 - foco.y) * s) * d * 4), fila = Math.imul(y, 19349663);
    for (let x = x0; x <= x1; x++) {
      const a = Math.round((X + (x + .5 - foco.x) * s) * d * 4);
      const k = blanco(x, y) ? 1 + ((Math.imul(x, 73856093) ^ fila) >>> 0) % 13 : 0;
      c.drawImage(moldes, k * L, ((b & 3) << 2 | a & 3) * L, L, L, (a >> 2) - M, (b >> 2) - M, L, L);
    }
  }
  c.restore();
}
function pintarLupa(s, p) {
  const c = cl, X = vw / 2, Y = vh / 2, forma = tramo(s, 16, 27), apaga = tramo(p, .8, .97);
  if (!lupa.lista) {
    lupa.lista = true;
    const d = Math.min(devicePixelRatio || 1, 2);
    lupa.width = vw * d; lupa.height = altoLupa * d;
    c.setTransform(d, 0, 0, d, 0, 0);
  }
  c.globalAlpha = 1;
  c.fillStyle = css(TINTA);
  c.fillRect(0, 0, vw, altoLupa);
  const x0 = Math.floor(foco.x - X / s), x1 = Math.ceil(foco.x + X / s), y0 = Math.floor(foco.y - Y / s), y1 = Math.ceil(foco.y + (altoLupa - Y) / s);
  const blanco = (x, y) => x < 0 || y < 0 || x >= W || y >= H ? 0 : bitsLupa[y * 60 + (x >> 3)] >> (7 - (x & 7)) & 1 ^ 1;
  const claro = new Path2D(), oscuro = new Path2D(), aro = new Path2D(), lleno = new Path2D(), estrella = new Path2D();
  const vuelta = tramo(p, .62, .8), r = mezcla(.5, .46, forma) * s;
  const aMolde = forma > 0 && s < HASTA && !vuelta && !apaga && (x1 - x0) * (y1 - y0) > MUCHOS;
  const n = s < 34 ? 12 : 24, gordo = s < 34 ? 1.5 : 1;
  // Los granos de un punto quieto, que son casi todos: se calculan una vez y valen para los que son iguales.
  if (forma > 0) GRANOS.forEach((g, v) => {
    for (let i = 0; i < n; i++) {
      const [gx, gy, gt] = g[i], t = gt * 2 * s * gordo, q = LISTOS[v][i];
      q[0] = gx * s - t / 2; q[1] = gy * s - t / 2; q[2] = t; q[3] = -gy * s * .9; q[4] = gx * s * .9; q[5] = t * .4;
    }
  });
  // El impulso recorre la pantalla: cada punto se da la vuelta y luego vuelve.
  const ondas = [];
  for (let x = x0; x <= x1; x++) { const a = .55 * (x - x0) / (x1 - x0); ondas.push(Math.sin(Math.PI * tramo(vuelta, a, a + .45))); }
  for (let y = y0; y <= y1; y++) for (let x = x0, seguidos = 0; x <= x1; x++) {
    const h = (Math.imul(x, 73856093) ^ Math.imul(y, 19349663)) >>> 0, u = (h >>> 8 & 1023) / 1023;
    const cx = X + (x + .5 - foco.x) * s, cy = Y + (y + .5 - foco.y) * s, onda = ondas[x - x0];
    let v = blanco(x, y) ? 1 - onda : onda;
    if (apaga > 0) v *= 1 - tramo(apaga, u * .7, u * .7 + .3);
    // Los que van seguidos, de una vez.
    if (forma < 1) {
      if (v > .5) seguidos++;
      if (seguidos && (v <= .5 || x === x1)) {
        const hasta = v > .5 ? cx + s / 2 + .3 : cx - s / 2 + .3, ancho = seguidos * s + .6;
        lleno.rect(hasta - ancho, cy - s / 2 - .3, ancho, s + .6);
        seguidos = 0;
      }
    }
    if (forma > 0 && !aMolde) {
      aro.moveTo(cx + r, cy); aro.arc(cx, cy, r, 0, 6.283);
      const g = GRANOS[h % 13];
      if (v > 1 - 1e-9) for (let i = 0, l = LISTOS[h % 13]; i < n; i++) {
        const q = l[i];
        claro.rect(cx + q[0], cy + q[1], q[2], q[2]);
        if (i % 3 === 0) oscuro.rect(cx + q[3], cy + q[4], q[5], q[5]);
      } else if (v > 1e-9) for (let i = 0; i < n; i++) {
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
  if (aMolde) return estampar(c, s, r, n, forma, x0, x1, y0, y1, X, Y, blanco);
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
let escena = '', necesidad = -1, ultimaY = -1, tema = 7;
const enNitro = () => escena && escena !== 'mar' && escena !== 'polvo' && escena !== 'temas';

// Un texto nunca se queda a medias por parar de bajar: aquí se dice si toca, y el CSS lo trae o se lo lleva.
const mostrar = (x, si) => x.classList.toggle('ve', si);

function cambiarEscena(e) {
  escena = e;
  necesidad = -1;
  guion.forEach(clearTimeout);
  tiraMano = sola = false;
  callarAviso();
  aparato.classList.toggle('vivo', e === 'prueba' || e === 'avisos');
  aparato.classList.toggle('probando', e === 'prueba');
  quitarMano();
  aparato.tabIndex = e === 'prueba' ? 0 : -1;
  TECLAS.forEach(b => b.tabIndex = e === 'prueba' ? 0 : -1);
  if (!n0) return;
  clearTimeout(avisoEn);
  if (e !== 'polvo') n0.apagado(0);
  if (e !== 'mar' && n0.dormido()) n0.encendido();
  if (e === 'prueba') abrir('', 'completo');
  if (e === 'polvo') { apagadoConCompra(); cristal.poner(bitsLupa, 'directo'); }
  if (e === 'yo') empezarYo();
  if (e === 'avisos') abrir('', 'directo');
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

let pintado = 0, montadoEn = -1;
function montar() {
  const y = montadoEn = scrollY, m = vh * .5;
  // La escena manda mientras su sección tenga el aparato.
  const cual = y < tope.lista.y - m ? 'mar' : y < tope.prueba.y - m ? 'lista' : y < tope.prueba.y + tope.prueba.h - m ? 'prueba'
    : y < tope.polvo.y - vh ? 'temas' : y < tope.casa.y ? 'polvo'
      : y < tope.avisos.y - vh * 1.05 ? 'nada' : y <= sueltaAviso ? 'avisos' : y < tope.yo.y + tope.yo.h ? 'yo' : 'nada';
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
  if (escena === 'prueba' && n0 && !mando && !manoFuera && (movil ? y > tope.prueba.y - vh * .1 : en('prueba', y) > .44)) ensenar();
  if (escena === 'avisos' && n0 && !sola && y > tope.avisos.y - vh * .3) { sola = true; pintarCarteles(); avisar(700); }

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
  cielo.style.transform = `translate3d(0, ${(-vh * .1 * y / bajada).toFixed(1)}px, 0)`;
  // Hacen falta unos puntos seguidos en el mismo sentido: con cada temblor del dedo parpadearía.
  if (Math.abs(y - ultimaY) > (y > ultimaY ? 12 : 40)) { cabeza.classList.toggle('fuera', y > ultimaY && y > vh * .3); ultimaY = y; }
  else if (cabeza.classList.contains('fuera') === y > ultimaY) ultimaY = y;

  nocheArriba = escena === 'mar' && visto;
  nocheAbajo = y + vh > tope.fin.y;
}
// La noche se mueve a doce imágenes por segundo, y solo si se ve.
let marFinal, nocheArriba = false, nocheAbajo = false;
const NOCHE = 82;
function moverNoche(ahora) {
  pintado = ahora;
  const b = leer(n0.noche(ahora / 100 | 0));
  if (nocheArriba) cristal.poner(b, 'directo');
  if (nocheAbajo) marFinal.poner(b, 'directo', 240);
}
// Cada fotograma, solo lo que toque: si no se ha bajado, no se vuelve a montar nada.
let cuadro = 0, siesta = 0, sucio = true;
const vivos = new Set();
function tic(ahora) {
  cuadro = 0;
  if (sucio || scrollY !== montadoEn) { montar(); sucio = false; }
  const noche = n0 && !quieto && (nocheArriba || nocheAbajo);
  if (noche && ahora - pintado > NOCHE) moverNoche(ahora);
  cristal.paso(ahora);
  for (const c of vivos) { c.paso(ahora); if (!c.cambiando) vivos.delete(c); }
  if (cristal.cambiando || vivos.size || sucio) despertar(false);
  // Con todo quieto menos la noche, se duerme hasta un poco antes de la imagen siguiente.
  else if (noche) siesta = setTimeout(despertar, pintado + NOCHE - 4 - performance.now(), false);
}
function despertar(todo = true) {
  if (todo) sucio = true;
  if (cuadro) return;
  clearTimeout(siesta);
  cuadro = requestAnimationFrame(tic);
}

// --- Los temas ---------------------------------------------------------------
// Seis, que con todos la tira se hace muy larga. El número es el que tienen en el firmware.
const TEMAS = [[0, 'nitr0S'], [5, 'Windows 95'], [6, 'Outer Wilds'], [7, 'Abisal'], [8, 'Vinilo'], [9, 'Alhambra']];
function ponerTema(i) {
  tema = i;
  n0?.tema(i);
  for (const cs of [tiras, carteles]) cs.forEach((c, k) => c.boton.setAttribute('aria-pressed', TEMAS[k][0] === i));
}
let tiras = [], viendo = '', vista = false;
function montarTira() {
  tiras = TEMAS.map(([i, t]) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.setAttribute('aria-pressed', i === tema);
    b.innerHTML = '<canvas width="480" height="800" aria-hidden="true"></canvas><span></span>';
    b.lastChild.textContent = t;
    b.title = `Poner ${t} en el dispositivo`;
    b.onclick = () => {
      ponerTema(i);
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
    n0.tema(TEMAS[i][0]);
    const b = hoja().slice();
    setTimeout(() => { c.poner(b, vista ? 'rapido' : 'completo'); if (c.cambiando) { vivos.add(c); despertar(); } }, quieto ? 0 : i * 70);
  });
  n0.tema(tema);
  setTimeout(() => vista = true, 700);
}
function llevarTira(p) {
  if (!vista && n0 && !tira.puesta) { tira.puesta = true; pintarTiras(); }
  if (!tiraMano) tira.scrollLeft = largoTira * tramo(p, .06, .94);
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
// Quien toca la pantalla espera que sea táctil: se le dice que no, y los botones se señalan.
let calla = 0;
lienzo.addEventListener('click', () => {
  if (!aparato.classList.contains('vivo')) return;
  if (escena === 'prueba') aparato.focus({ preventScroll: true });
  const dice = $('.no-tactil');
  dice.textContent = '';
  aparato.classList.remove('avisa');
  void aparato.offsetWidth;
  dice.textContent = 'La pantalla no es táctil. Usa los botones del marco.';
  aparato.classList.add('avisa');
  clearTimeout(calla);
  calla = setTimeout(() => aparato.classList.remove('avisa'), 2800);
});

// Una mano que enseña a manejarlo: se mueve, abre algo y vuelve. Pulsa de verdad, así que lo que se ve
// es lo que pasa. En cuanto alguien va a pulsar, se quita y ya no vuelve.
const mano = $('.mano');
// A qué botón va, dónde está, y cuánto se mira después lo que ha hecho.
const LECCION = [[1, 536, 262, 520], [1, 536, 262, 520], [3, 181, 906, 1500], [1, 536, 262, 900], [2, 97, 906, 1300]];
let mando = false, manoFuera = false, turnoMano = 0;
function quitarMano() { turnoMano++; manoFuera = false; aparato.classList.remove('ensena'); }
function tomarMando() { mando = true; aparato.classList.remove('avisa'); quitarMano(); }
async function ensenar() {
  manoFuera = true;
  if (quieto) return;
  const mio = ++turnoMano, sigue = async ms => { await espera(ms); return mio === turnoMano; };
  const llevar = (x, y) => { mano.classList.add('va'); mano.style.setProperty('--x', `${x}px`); mano.style.setProperty('--y', `${y}px`); };
  if (!await sigue(700)) return;
  aparato.classList.add('ensena');
  let antes = -1;
  for (let vuelta = 0; vuelta < 3; vuelta++) for (const [k, x, y, mira] of LECCION) {
    if (k !== antes) { llevar(x, y); if (!await sigue(680)) return; }
    antes = k;
    mano.classList.remove('va');
    mano.style.setProperty('--aprieta', .86);
    if (!await sigue(90)) return;
    pulsar(k);
    if (!await sigue(150)) return;
    mano.style.setProperty('--aprieta', 1);
    if (!await sigue(mira)) return;
  }
  llevar(640, 1000);
  aparato.classList.remove('ensena');
}
for (const ev of ['pointerdown', 'keydown']) aparato.addEventListener(ev, e => { if (escena === 'prueba' && e.key !== 'Tab') tomarMando(); }, true);
// Con el ratón basta con ponerse encima de un botón. Al bajar la página también «pasa» por encima, pero sin moverse.
TECLAS.forEach(b => b.addEventListener('pointermove', e => { if (escena === 'prueba' && (e.movementX || e.movementY)) tomarMando(); }));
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
$$('[data-abrir]').forEach(b => b.onclick = () => { tomarMando(); if (n0) abrir(b.dataset.abrir); });
items.forEach((li, i) => {
  const b = $('button', li);
  b.onclick = () => scrollTo({ top: tope.lista.y + (tope.lista.h - vh) * (i + .06) / 8.35 });
});

// --- Así lo uso yo -----------------------------------------------------------
// Todo sale del punto de la página en que se está: así da igual ir, volver o llegar de un salto.
const tramos = $$('.relato > div'), reloj = $('#reloj'), servidor = $('#servidor'), recados = $('#recados'), recado = $('#recado');
const esferaHora = $('.hora', reloj), esferaChat = $('.chat', reloj), respuesta = $('.suya', reloj);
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
  esferaHora.style.display = escribe ? 'none' : '';
  esferaChat.style.display = escribe ? '' : 'none';
  const dicho = quieto ? RECADO : RECADO.slice(0, Math.round(RECADO.length * tramo(p, .41, .56)));
  if (recado.textContent !== dicho) recado.textContent = dicho;
  // «inherit» y no «visible», que se vería aunque el reloj esté escondido.
  respuesta.style.visibility = p > .6 ? 'inherit' : 'hidden';
  servidor.classList.toggle('hay', p > .62);
  const n = [.77, .82, .87, .92].filter(x => p > x).length;
  llenarServidor(n);
  if (!n0) return;
  if (p > .31 && !marcada) { marcada = true; pulsar(3); }
  if (n !== puestos) cruzar(n);
}
$('#hora').textContent = new Date().toLocaleTimeString('es', { hour: '2-digit', minute: '2-digit' });
$('#dia').textContent = new Date().toLocaleDateString('es', { weekday: 'short', day: 'numeric' }).replace(/[.,]/g, '').toUpperCase();

// --- Los avisos --------------------------------------------------------------
// Dos recordatorios de ejemplo, que se reparten los temas.
const EJEMPLOS = ['Regar las plantas', 'Llamar al dentista'];
const ejemplo = t => EJEMPLOS[TEMAS.findIndex(x => x[0] === t) % 2];
let carteles = [], avisando = false, turno = 0;
const minuto = () => { const d = new Date(); return d.getHours() * 60 + d.getMinutes(); };
// Lo que se escribe en la página pasa al aparato por aquí, en UTF-8 y con un cero al final.
function buzon(texto) {
  const u = new Uint8Array(memoria.buffer), p = n0.buzon();
  u.fill(0, p, p + 64);
  u.set(new TextEncoder().encode(texto).slice(0, 62), p);
}
function callarAviso() { turno++; avisando = false; }
// En el teléfono el aparato asoma a medias: si se le pide, la página baja hasta que se ve entero.
function pedirAviso() {
  if (movil) scrollTo({ top: tope.avisos.y + tope.avisos.h - vh + arriba($('.carteles')) - 10, behavior: quieto ? 'auto' : 'smooth' });
  avisar();
}
// La animación tal cual sale en el aparato, estampa a estampa, y el cartel que se queda.
async function avisar(tras = 0) {
  if (!n0) return;
  const mio = ++turno;
  await espera(quieto ? 0 : tras);
  if (mio !== turno || escena !== 'avisos') return;
  buzon(ejemplo(tema));
  for (let k = 0, n = n0.aviso(tema, 0, minuto()); k < n && !quieto; k++) {
    n0.aviso(tema, k, minuto());
    cristal.poner(leer(n0.lienzo()), 'rapido');
    await espera(470);
    if (mio !== turno) return;
  }
  avisando = true;
  ver('completo');
}
function montarCarteles() {
  carteles = TEMAS.map(([i, t]) => {
    const b = document.createElement('button');
    b.type = 'button';
    b.setAttribute('aria-pressed', i === tema);
    b.innerHTML = '<canvas width="480" height="800" aria-hidden="true"></canvas><span></span>';
    b.lastChild.textContent = t;
    b.title = `Ver el aviso de ${t}`;
    b.onclick = () => { ponerTema(i); pedirAviso(); };
    $('.carteles').append(b);
    const c = new Cristal(b.firstChild);
    c.boton = b;
    return c;
  });
}
// Llevan la hora: solo se rehacen si ha cambiado.
function pintarCartel(c, k) {
  const m = minuto();
  if (c.de === m) return;
  c.de = m;
  buzon(ejemplo(TEMAS[k][0]));
  n0.aviso(TEMAS[k][0], -1, m);
  c.poner(leer(n0.lienzo()), 'directo');
}
const pintarCarteles = () => carteles.forEach(pintarCartel);
// Los seis de golpe se notan al bajar: se dejan hechos antes, de uno en uno y en los ratos libres.
const enUnHueco = window.requestIdleCallback ? f => requestIdleCallback(f) : f => setTimeout(f, 50);
function adelantarCarteles(k = 0) {
  if (k === carteles.length || escena === 'avisos') return;
  pintarCartel(carteles[k], k);
  enUnHueco(() => adelantarCarteles(k + 1));
}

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
montarCarteles();
llenarServidor(0);
marFinal = new Cristal($('#noche'));
medir();
{
  // Mientras llega el programa, la noche quieta.
  const im = new Image();
  im.onload = () => { if (!n0 && escena === 'mar') lienzo.getContext('2d').drawImage(im, 0, 0); };
  im.src = '/img/noche.png';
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
addEventListener('scroll', () => despertar(), { passive: true });
let ancho = innerWidth, alto = innerHeight;
const mide = new ResizeObserver(() => { if (tamano() !== medido) { medir(); despertar(); } });
mide.observe(document.body);
addEventListener('resize', () => {
  // En el teléfono la barra del navegador sube y baja: eso no es otro tamaño.
  if (innerWidth === ancho && Math.abs(innerHeight - alto) < 120 && movil) return;
  ancho = innerWidth; alto = innerHeight;
  medir(); despertar();
});
document.addEventListener('visibilitychange', () => { if (!document.hidden) despertar(); });
cargar().then(() => {
  if (quieto) { const b = leer(n0.noche(15)); cristal.poner(b, 'directo'); marFinal.poner(b, 'directo', 240); }
  escena = '';
  despertar();
  setTimeout(enUnHueco, 1000, () => adelantarCarteles());
  // El reloj y el Pomodoro: una mirada por segundo, y solo se repinta si algo ha cambiado.
  let minuto = -1;
  setInterval(() => {
    if (document.hidden || !enNitro() || escena === 'nada') return;
    const fin = n0.pomodoro(), m = Date.now() / 60000 | 0;
    if (fin) ver('completo');
    else if (m !== minuto && minuto >= 0) ver();
    if (m !== minuto) adelantarCarteles();
    minuto = m;
  }, 1000);
}).catch(e => console.error('nitr0S no ha podido arrancar', e));

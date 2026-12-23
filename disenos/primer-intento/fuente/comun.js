// Lo que comparten los siete diseños: los datos (los mismos que enseña el simulador), los
// dibujos de las apps y las piezas que dependen de una tecla física. Cada tema pone la forma.
const APPS = ['Test', 'Compra', 'Tareas', 'Noticias', 'Horario', 'Clima', 'Ajustes', 'Pomodoro', 'Libros', 'Calendario', 'App Store'];
const HORA = '22:25', FECHA = 'Miércoles, 23 dic 2026', GRADOS = '9°', CIELO = 'Nubes y claros', BAT = '72%', SINC = 'Pendiente';
// texto, para cuándo, vencido
const RECUERDA = [['Entregar la práctica de Fisiología', '19/12 23:40', 1], ['Sacar la basura', '18/12 20:30', 1],
  ['Tomar la pastilla', '18/12 09:00', 1], ['Llamar al médico', '18/12 08:00', 1], ['Comprar el regalo', '', 0]];
// texto, hecho, con el cursor
const COMPRA = [['Café molido'], ['Pan integral'], ['Pilas AAA', 1, 1], ['Champú'], ['Ñoquis, piña y café']];
const QUEDAN = 17, BLOQUE = 25;
const MES = 'Diciembre', ANO = 2026, HOY = 30, SEMANAS = [[0, 1, 2, 3, 4, 5, 6], [7, 8, 9, 10, 11, 12, 13],
  [14, 15, 16, 17, 18, 19, 20], [21, 22, 23, 24, 25, 26, 27], [28, 29, 30, 31, 0, 0, 0]];
const COSAS = { 21: 1, 28: 1, 29: 1, 30: 4, 31: 2 };
const DIAS = ['L', 'M', 'X', 'J', 'V', 'S', 'D'];
// inicial, qué, dónde, desde, hasta
const AGENDA = [['V', 'Vacaciones Marta', '', 'Todo el día', 'hasta 2 ene'], ['E', 'Examen de Estadística', 'Aula magna', '10:00', '11:30'],
  ['R', 'Recoger el paquete', '', '17:00', ''], ['C', 'Cena con la familia de Marta en el centro', 'Casa Paco', '20:30', '23:00']];
const NOTICIAS = [
  ['Granada Hoy', '22 dic', 'El Ayuntamiento amplía el horario de las bibliotecas durante los exámenes de enero', 'Las bibliotecas municipales abrirán hasta la medianoche entre el 7 de enero y el 4 de febrero.'],
  ['AEMET', '22 dic', 'Nieva por encima de mil metros', 'La cota baja esta noche y sube mañana a mediodía. Conviene llevar cadenas por la A-44.'],
  ['BOE', '22 dic', 'Convocadas 1.200 plazas de técnico auxiliar de informática en la oferta de empleo público', 'El plazo de instancias es de veinte días hábiles.'],
  ['', '21 dic', 'El precio de la luz cae un 12 % en diciembre', 'Es el mes más barato del año.']];

// --- Dibujos: los trazos de firmware/nucleo/iconos.c, en su rejilla de 48 ---
const caja = (x, y, w, h) => `M${x} ${y}h${w}v${h}h${-w}z`;
const redondo = (x, y, r) => `M${x - r} ${y}a${r} ${r} 0 1 1 ${2 * r} 0a${r} ${r} 0 1 1 ${-2 * r} 0z`;
const NUBE = 'M14 42a8 8 0 1 1 0-16a9 9 0 0 1 17.7-1.4a9 9 0 1 1 2.3 17.4z';
const DIBUJO = {
  Test: 'M4 16L24 6L44 16L24 26zM12 21V33L24 38L36 33V21M44 16V30',
  Compra: 'M4 6H11L15 28H38L42 12H12' + redondo(16, 41, 4) + redondo(36, 41, 4),
  Tareas: caja(8, 8, 32, 32) + 'M16 24L21 29L32 18',
  Noticias: 'M8 12H36L40 16V36L36 40H8L4 36V12L8 8H36M14 18H22M14 26H34M14 32H26',
  Horario: 'M8 6V42M8 8H14M8 19H14M8 30H14M8 41H14' + caja(20, 8, 22, 11) + caja(20, 30, 22, 11),
  Clima: 'M18 20a10 10 0 0 1 18 1M24 4V8M10 10L13 13M38 10L35 13M40 22H45' + NUBE,
  Ajustes: 'M8 40V28M8 20V8M24 40V24M24 16V8M40 40V32M40 24V8' + caja(4, 20, 8, 8) + caja(20, 16, 8, 8) + caja(36, 24, 8, 8),
  Pomodoro: redondo(24, 27, 16) + 'M24 18V27L30 31M20 4H28M24 4V11M38 12L42 16',
  Libros: caja(5, 10, 38, 30) + 'M24 10V40M10 18H19M10 25H19M10 32H19M29 18H38M29 25H38M29 32H38',
  Calendario: caja(6, 8, 36, 34) + 'M6 18H42M16 4V12M32 4V12M16 26V30M24 26V30M32 26V30M16 34V38M24 34V38',
  'App Store': 'M8 16H40L43 42H5zM15 16a9 9 0 0 1 18 0M17 36L24 21L31 36M19.5 31H28.5',
  cielo: 'M27 19a11 11 0 0 1 9-16.9a10 10 0 0 0 9.5 14a11 11 0 0 1-5.5 6.5' + NUBE,
  luna: 'M20 6a18 18 0 1 0 22 22a14 14 0 0 1-22-22z',
};
const ico = (n, px, grosor = 2, mas = '') => `<svg class="ico" width="${px}" height="${px}" viewBox="0 0 48 48" fill="none" stroke="currentColor" stroke-width="${grosor * 48 / px}" ${mas}><path d="${DIBUJO[n]}"/></svg>`;
// El mismo dibujo pasado a puntos gordos: rejilla de `r` y cada punto de `k` px.
const pix = (n, r = 24, k = 2, cl = '') => `<canvas class="pix ${cl}" data-n="${n}" data-r="${r}" data-k="${k}"></canvas>`;

// --- El logotipo: siempre Geist Pixel, y la S siempre en su cuadro. `p` es cuánto mide un punto. ---
const logo = (p, cl = '') => `<span class="logo ${cl}" style="--p:${p}px">nitr0<b>S</b></span>`;
const tesela = (p, cl = '') => `<span class="logo sola ${cl}" style="--p:${p}px"><b>S</b></span>`;

// Texto con las letras de mapa de bits del aparato. ancho y renglones: dónde partir.
const bm = (f, t, o = {}) => `<canvas class="bm ${o.cl || ''}" data-f="${f}" data-t="${String(t).replace(/"/g, '&quot;')}" data-w="${o.w || 0}" data-l="${o.l || 1}" data-k="${o.k || 1}" data-x="${o.x || 0}" data-tacha="${o.tacha || ''}"></canvas>`;

const pila = (cl = '') => `<svg class="pila ${cl}" width="34" height="16" viewBox="0 0 34 16"><path d="M1 1h28v14h-28z" fill="none" stroke="currentColor" stroke-width="2"/><path d="M29 5h4v6h-4zM4 4h6v8h-6zM11.500 4h6v8h-6z" fill="currentColor"/></svg>`;
const rayo = `<svg class="rayo" width="10" height="16" viewBox="0 0 10 16"><path d="M7 0L0 9h4l-2 7l8-10h-4z" fill="currentColor"/></svg>`;
const bat = (t = x => x) => `<span class="bat">${t(BAT)}${rayo}${pila()}</span>`;

// LAS CUATRO TECLAS DE ABAJO: cada hueco va encima de su botón, en todos los temas.
// [qué hace, qué hace al mantenerla, principal, apagada]
const TECLAS = {
  compra: { t: [['Atrás', 'Hechos'], ['Deshacer', 'Añadir', 1], ['Ant', '', 0, 1], ['Sig', '', 0, 1]], pag: 'Página 1 / 1' },
  enfoque: { t: [['Salir', 'Reiniciar'], ['Pausar', 'Saltar', 1], ['Historial', ''], ['Ajustes', '']], pag: '' },
  calendario: { t: [['Atrás', ''], ['Próximo', 'Hoy', 1], ['Sem -', ''], ['Sem +', '']], pag: '' },
  noticias: { t: [['Atrás', ''], ['Leer', 'Leída', 1], ['Ant', ''], ['Sig', '']], pag: 'Página 1 / 2' },
};
const flecha = (t, q) => q === 'Ant' ? `<s class="fl i"></s>${t(q)}` : q === 'Sig' ? `${t(q)}<s class="fl d"></s>` : t(q);
const barra = (cual, t = x => x, m = t) => `<footer class="barra">${TECLAS[cual].t.map(([a, b, p, o]) =>
  `<div class="tecla${p ? ' pri' : ''}${o ? ' off' : ''}"><b>${flecha(t, a)}</b>${b ? `<i>${m(b)}</i>` : ''}</div>`).join('')}${TECLAS[cual].pag ? `<span class="pag">${m(TECLAS[cual].pag)}</span>` : ''}</footer>`;

const visto = (px, g = 4) => `<svg width="${px}" height="${px}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="${g}"><path d="M4 12.500L10 18L20 6"/></svg>`;
const TEMAS = {};

// --- Después de poner el HTML: pintar los canvas ---
function pintaTodo(raiz) {
  for (const c of raiz.querySelectorAll('canvas.bm')) pintaBm(c);
  for (const c of raiz.querySelectorAll('canvas.pix')) pintaPix(c);
}
const DEC = {};
function pintaBm(c) {
  const F = LETRAS[c.dataset.f], k = +c.dataset.k, W = +c.dataset.w, L = +c.dataset.l, X = +c.dataset.x;
  const bits = DEC[c.dataset.f] ||= Uint8Array.from(atob(F.b), x => x.charCodeAt(0));
  const gl = ch => F.g[ch.codePointAt(0)] || F.g[63] || Object.values(F.g)[0];
  const an = s => [...s].reduce((n, ch) => n + (gl(ch)[4] + X) * k, 0);
  let r = [c.dataset.t];
  if (W) {
    r = ['']; const pal = c.dataset.t.split(' ');
    for (const p of pal) { const u = r[r.length - 1], n = u ? u + ' ' + p : p; if (an(n) <= W || !u) r[r.length - 1] = n; else r.push(p); }
    if (r.length > L) { r.length = L; let u = r[L - 1] + '…'; while (an(u) > W) u = u.slice(0, -2).trimEnd() + '…'; r[L - 1] = u; }
    if (an(r[r.length - 1]) > W) { let u = r[r.length - 1]; while (an(u + '…') > W) u = u.slice(0, -1).trimEnd(); r[r.length - 1] = u + '…'; }
  }
  const al = F.alto * k; c.width = Math.max(1, ...r.map(an)); c.height = al * r.length;
  const g = c.getContext('2d'); g.fillStyle = getComputedStyle(c).color;
  r.forEach((s, i) => {
    let x = 0;
    for (const ch of s) { const [w, h, xo, yo, av, off] = gl(ch), fb = (w + 7) >> 3;
      for (let b = 0; b < h; b++) for (let a = 0; a < w; a++) if (bits[off + b * fb + (a >> 3)] >> (7 - (a & 7)) & 1)
        g.fillRect(x + (xo + a) * k, i * al + (F.asc + yo + b) * k, k, k);
      x += (av + X) * k; }
    if (c.dataset.tacha) g.fillRect(0, i * al + Math.round(F.asc * k * .66), x, 3);
  });
}
function pintaPix(c) {
  const r = +c.dataset.r, k = +c.dataset.k, e = r / 48, d = DIBUJO[c.dataset.n];
  const o = document.createElement('canvas'); o.width = o.height = r * 8; const q = o.getContext('2d'); q.scale(8 * e, 8 * e);
  q.lineWidth = 1 / e; q.lineCap = 'square'; q.lineJoin = 'miter'; q.stroke(new Path2D(d));
  const p = q.getImageData(0, 0, r * 8, r * 8).data; c.width = c.height = r * k; const g = c.getContext('2d'); g.fillStyle = getComputedStyle(c).color;
  for (let y = 0; y < r; y++) for (let x = 0; x < r; x++) { let n = 0; for (let j = 0; j < 8; j++) for (let i = 0; i < 8; i++) if (p[((y * 8 + j) * r * 8 + x * 8 + i) * 4 + 3] > 127) n++;
    if (n > 30) g.fillRect(x * k, y * k, k, k); }
}

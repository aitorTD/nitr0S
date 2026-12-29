// Todo funciona sin esto, con formularios y enlaces de siempre. Lo que hace es que el panel se
// comporte como una aplicación: las páginas se piden antes de que hagan falta, cambian sin
// recargar y, si algo cambia en la Pi, se ponen al día sin tocar lo que se está escribiendo.
(() => {
  'use strict';
  const d = document, raiz = d.documentElement;
  const $ = (s, de) => (de || d).querySelector(s), $$ = (s, de) => [...(de || d).querySelectorAll(s)];
  const main = () => $('main'), crea = (que, clase, texto) => {
    const e = d.createElement(que);
    if (clase) e.className = clase;
    if (texto) e.textContent = texto;
    return e;
  };
  const estrecho = matchMedia('(max-width: 900px)'), quieto = matchMedia('(prefers-reduced-motion: reduce)');
  const CAJA = 'nitr0s';
  if (d.body.classList.contains('entrar')) {
    if (window.caches) caches.delete(CAJA);
    // La Pi tarda un poco en comprobar la contraseña: que se vea, y que no se mande dos veces.
    const f = $('form'), b = $('button', f), dice = b.textContent;
    const va = si => { b.disabled = si; b.textContent = si ? 'Entrando…' : dice; };
    f.addEventListener('submit', () => { va(true); setTimeout(va, 20000, false); });
    addEventListener('pageshow', e => { if (e.persisted) va(false); });
    return;
  }
  history.scrollRestoration = 'manual';

  // === Las páginas ===============================================================================
  // Lo que se ha visto o se ha pedido por adelantado, en memoria y nunca en el disco. Vale mientras
  // la Pi no diga que ha cambiado algo; si no se sabe, se enseña y se pide otra vez.
  let aqui = location.pathname + location.search, turno = 0, enviando = 0, cola = Promise.resolve();
  let visto = Date.now(), tanda = 0, ultima, canal;
  const guardadas = new Map(), viajes = new Map(), vistas = new Set(), sitios = new Map();
  const clave = url => { const u = new URL(url, location.href); return u.pathname + u.search; };

  const pasada = (marca, cuando) => {
    if (Date.now() - cuando > 240000) return true;  // «hace un minuto» ya no es verdad
    const a = (ultima || '').split('.'), b = (marca || '').split('.');
    return a.length > 1 && (a[0] !== b[0] || +a[1] > +b[1]);
  };
  const fresca = p => p && canal && canal.readyState === 1 && ultima && !pasada(p.marca, p.cuando);
  const guardar = (k, p) => {
    guardadas.delete(k);
    guardadas.set(k, p);
    if (guardadas.size > 30) guardadas.delete(guardadas.keys().next().value);
  };
  const olvidar = () => { tanda++; guardadas.clear(); viajes.clear(); };

  async function leer(r) {
    const html = /^text\/html/.test(r.headers.get('Content-Type') || ''), texto = await r.text();
    return { url: r.url, ok: r.ok, html, texto, cuando: Date.now(), marca: (texto.match(/<main[^>]* data-marca="([^"]+)"/) || [])[1] };
  }
  // X-Callado: que no se lleve el aviso que la Pi tuviera para la página siguiente.
  function traer(k, cabeceras) {
    if (viajes.has(k)) return viajes.get(k);
    const mia = tanda, v = fetch(k, { headers: cabeceras || { 'X-Callado': '1' } }).then(leer).then(p => {
      if (p.ok && p.html && mia === tanda) guardar(k, p);
      return p;
    }).finally(() => { if (viajes.get(k) === v) viajes.delete(k); });
    viajes.set(k, v);
    return v;
  }
  const adelantar = k => k === aqui || enviando || fresca(guardadas.get(k)) ? null : traer(k).catch(() => {});

  // Las de la barra de abajo, en cuanto hay un momento: son las que se abren a cada rato.
  let rato;
  function preparar(en) {
    clearTimeout(rato);
    if (navigator.connection && navigator.connection.saveData) return;
    rato = setTimeout(async () => {
      for (const a of $$('.abajo a[href^="/"]')) {
        if (d.hidden || enviando) return;
        await adelantar(clave(a.href));
      }
    }, en);
  }

  // Lleva a una página. Si se tiene al día, en el acto; si tarda, primero lo último que se vio.
  async function ir(url, como = {}) {
    const u = new URL(url, location.href), k = u.pathname + u.search, yo = ++turno, g = guardadas.get(k);
    marcar(u.pathname);
    if (!enviando && fresca(g)) return pintar(g, u, como);
    let puesta = false;
    const poner = () => {
      if (yo !== turno || k === aqui) return;
      puesta = true;
      if (g) pintar(g, u, como); else hueco(u, como);
    };
    const reloj = setTimeout(poner, como.vuelta && g ? 0 : 220);
    let p;
    try { p = await (enviando ? cola.then(() => traer(k)) : traer(k)); } catch (e) { /* sin conexión */ }
    clearTimeout(reloj);
    if (yo !== turno) return;
    if (p && p.ok && p.html) return pintar(p, u, puesta ? { callado: !!g, sigue: true } : como);
    if (p && p.ok) { location.href = url; return; }
    if (!puesta) poner();
    if (g || !$('main > .hueco')) decir((p ? 'El servidor no ha podido abrir la página' : 'No hay conexión con el servidor') + '. Se muestra la última versión guardada.');
    else sinPagina(p && p.texto.trim());
  }
  window.ir = ir;

  // Los formularios van de uno en uno: marcar tres cosas seguidas son tres cambios, y se pinta el
  // último. Dice si se ha guardado.
  function enviar(accion, datos, forma) {
    const yo = ++turno;
    enviando++;
    cola = cola.then(() => fetch(accion, { method: 'POST', body: datos })).then(leer).then(p => {
      olvidar();
      if (!p.html) { decir(p.texto.trim() || 'No se ha podido guardar.'); return false; }
      if (yo === turno) pintar(p, new URL(p.url), { envio: true, forma });
      return true;
    }).catch(() => { decir('No hay conexión con el servidor. El cambio no se ha guardado.'); return false; })
      .finally(() => { enviando--; preparar(2500); });
    return cola;
  }

  // Un fichero tarda: no pasa por la cola, y el botón dice por dónde va.
  function subir(f, b) {
    if (f.dataset.enviado) return;
    f.dataset.enviado = 1;
    const x = new XMLHttpRequest(), dice = b && b.textContent, casa = location.pathname;
    const fin = mal => {
      delete f.dataset.enviado;
      if (b) { b.disabled = false; b.textContent = dice; }
      if (mal) decir(mal);
    };
    if (b) b.disabled = true;
    x.upload.onprogress = e => { if (b && e.lengthComputable) b.textContent = e.loaded < e.total ? 'Subiendo, ' + Math.floor(e.loaded / e.total * 100) + ' %' : 'Guardando…'; };
    x.onload = () => {
      const html = /^text\/html/.test(x.getResponseHeader('Content-Type') || '');
      fin(html ? '' : x.responseText.trim() || 'No se ha podido subir.');
      olvidar();
      if (html && location.pathname === casa) pintar({ texto: x.responseText, url: x.responseURL, cuando: Date.now() }, new URL(x.responseURL), { envio: true, forma: f });
    };
    x.onerror = () => fin('Se ha interrumpido la conexión con el servidor. La subida no se ha completado.');
    x.open('POST', f.getAttribute('action'));
    x.send(new FormData(f));
  }

  // === Pintar ====================================================================================
  function pintar(p, pedida, como) {
    const n = new DOMParser().parseFromString(p.texto, 'text/html'), nuevo = $('main', n);
    if (!nuevo || n.body.classList.contains('entrar')) { location.href = '/login'; return; }
    const u = p.url ? new URL(p.url, location.href) : pedida;
    // La Pi lleva otra versión: con el estilo de antes saldría descolocada.
    const estilo = 'link[rel=stylesheet]';
    if (!como.envio && $(estilo, n).getAttribute('href') !== $(estilo).getAttribute('href')) return renovar(u);
    if (!como.envio) u.hash = pedida.hash;

    // Lo que señala lo recién guardado vale para esta vez: la dirección es la de siempre.
    if (como.envio && u.pathname !== '/bancos/ver' && !$('nav.paginas', nuevo)) for (const x of ['seguir', 'mira']) u.searchParams.delete(x);
    const k = u.pathname + u.search, viejo = main(), y = scrollY, esqueleto = !!$('main > .hueco, main > .sin-pagina');
    // Si se viene de una página que cuelga de otra, y si se va a una.
    const era = !!$('.tope a'), hijo = !!$('.tope a', n);
    const misma = u.pathname === new URL(aqui, location.href).pathname && era === hijo && !esqueleto, igual = misma && (como.envio || k === aqui);
    if (como.sigue || como.callado || como.vuelta) { if (k !== clave(location.href)) history.replaceState(history.state, '', u); }
    else apuntar(u, como, y);
    aqui = k;
    d.title = n.title;
    visto = p.cuando;
    if (como.envio && !$('.aviso, .token', nuevo)) guardar(k, { ...p, marca: nuevo.dataset.marca });

    const otraPiel = n.documentElement.dataset.piel !== raiz.dataset.piel;
    if (otraPiel) vestir(n);
    marcar(u.pathname);
    const viaja = $('.lado nav a.viaja'), suyo = viaja && $('.lado nav a[href="' + viaja.getAttribute('href') + '"]', n);
    if (suyo) { suyo.className = viaja.className; suyo.style.cssText = viaja.style.cssText; }
    for (const s of ['.lado nav', '.abajo', '.arriba', '.tope']) mezclar($(s), $(s, n), {});

    if (misma) {
      nuevo.className = otraPiel ? 'entra' : viejo.className;
      const antes = igual && sitioDeFilas();
      mezclar(viejo, nuevo, { callado: como.callado, igual, forma: como.forma, malo: !!$('.aviso[data-malo]', nuevo) });
      if (antes) recolocar(antes);
    } else {
      // Se presenta la primera vez que se ve; después ya está ahí, como en cualquier aplicación.
      const de = hijo && !era ? 'empuja' : era && !hijo ? 'vuelve' : '';
      nuevo.className = como.sinMover ? '' : estrecho.matches && de ? de : vistas.has(u.pathname + hijo) && !otraPiel && !esqueleto ? '' : 'entra';
      vistas.add(u.pathname + hijo);
      viejo.replaceWith(d.adoptNode(nuevo));
    }
    puesta();
    if (como.callado) return;

    const foco = $('[autofocus]', main());
    if (foco) foco.focus({ preventScroll: true });
    else if (!misma) main().focus({ preventScroll: true });
    if (!como.envio && senalar()) return;
    if (!misma) scrollTo(0, como.y || 0);
    const mira = $('li.mira', main());
    if (mira) mira.scrollIntoView({ block: 'nearest' });
  }

  // Dónde queda en el historial.
  function apuntar(u, como, y) {
    const otra = u.pathname + u.search !== aqui;
    if (como.envio ? u.pathname === location.pathname : como.sustituye || !otra) return history.replaceState(null, '', u);
    if (!(history.state && history.state.hoja)) history.replaceState({ y }, '');
    history.pushState(null, '', u);
  }

  // Lo que hay que hacer cada vez que la página cambia.
  function puesta() {
    avisos();
    titular();
    clima();
    ubicacion();
    $$('[data-bytes]', main()).forEach(contar);
    desplegar(d.activeElement);
    preparar(800);
    setTimeout(alDia, 0);
  }

  function vestir(n) {
    raiz.dataset.piel = n.documentElement.dataset.piel;
    raiz.toggleAttribute('data-modo', n.documentElement.hasAttribute('data-modo'));
    const m = 'meta[name=theme-color]';
    $(m).replaceWith($(m, n));
    tinta(tema());
    guardarArmazon();
  }

  // Convierte lo que hay en lo que ha llegado, cambiando solo lo distinto. Así no se pierde el
  // teclado, ni lo que se estaba escribiendo, ni lo que está desplegado.
  const llave = e => e.nodeType !== 1 ? null : e.getAttribute('id') || e.dataset.k ||
    e.localName === 'li' && ($('.nombre, .rotulo', e) || {}).textContent || null;
  const valor = (e, puesto) => e.type === 'checkbox' || e.type === 'radio' ? puesto ? e.defaultChecked : e.checked
    : e.localName === 'select' ? puesto ? Math.max([...e.options].findIndex(o => o.defaultSelected), 0) : e.selectedIndex
    : puesto ? e.defaultValue : e.value;
  const poner = (e, v) => { if (e.type === 'checkbox' || e.type === 'radio') e.checked = v; else if (e.localName === 'select') e.selectedIndex = v; else if (e.value !== v) e.value = v; };
  const esCampo = e => /^(input|textarea|select)$/.test(e.localName) && e.type !== 'file';
  const tocado = f => [...f.elements].some(e => esCampo(e) && e.type !== 'hidden' && valor(e) !== valor(e, true)) ||
    f.contains(d.activeElement) && esCampo(d.activeElement);

  function mezclar(v, n, o) {
    if (v.nodeType !== 1) { if (v.nodeValue !== n.nodeValue) v.nodeValue = n.nodeValue; return; }
    if (o.callado && (v.hasAttribute('data-borrador') || v.localName === 'form' && tocado(v))) return;
    if (!(o.forma && v.contains(o.forma)) && !esCampo(v) && !$('input, textarea, select, details', v) && v.isEqualNode(n)) return;
    const campo = esCampo(v) && v.type !== 'hidden', antes = campo && valor(v), era = campo && valor(v, true);
    // Lo desplegado sigue así, menos lo que se acaba de guardar.
    const abierta = v.localName === 'details' && o.igual && (!(o.forma && v.contains(o.forma)) || o.malo);
    for (const a of [...v.attributes]) if (!n.hasAttribute(a.name) && !(a.name === 'open' && abierta)) v.removeAttribute(a.name);
    for (const a of n.attributes) if (v.getAttribute(a.name) !== a.value) v.setAttribute(a.name, a.value);

    const con = new Map(), sin = [];
    for (const c of v.childNodes) { const x = llave(c); if (x && !con.has(x)) con.set(x, c); else sin.push(c); }
    let sitio = v.firstChild;
    for (const c of [...n.childNodes]) {
      const x = llave(c);
      let e = x && con.get(x);
      if (e && e.nodeName === c.nodeName) con.delete(x);
      else if (!x) {
        const i = sin.findIndex(s => s.nodeName === c.nodeName && (c.nodeType !== 1 || s.classList[0] === c.classList[0]));
        e = i < 0 ? null : sin.splice(i, 1)[0];
      } else e = null;
      if (e) mezclar(e, c, o); else e = d.importNode(c, true);
      if (e === sitio) sitio = sitio.nextSibling; else v.insertBefore(e, sitio);
    }
    for (const s of [...con.values(), ...sin]) if (!(o.callado && s.nodeType === 1 && s.matches('.aviso'))) s.remove();

    if (campo) {
      const llega = valor(n), suyo = o.forma && v.form === o.forma;
      if (antes === era || !o.callado && (llega !== era || suyo && !(o.malo && llega === ''))) poner(v, llega);
      else poner(v, antes);
    }
  }

  // Las filas van de donde estaban a donde quedan.
  const sitioDeFilas = () => quieto.matches ? null : new Map($$('ul.filas > li', main()).slice(0, 80).map(l => [l, l.getBoundingClientRect().top]));
  function recolocar(antes) {
    if (!antes.size) return;
    const mueve = [];
    for (const l of $$('ul.filas > li', main()).slice(0, 80)) {
      const t = l.getBoundingClientRect().top;
      if (t > innerHeight) break;
      if (!antes.has(l)) mueve.push([l, [{ opacity: 0, transform: 'translateY(-8px)' }, {}]]);
      else if (Math.abs(antes.get(l) - t) > 1) mueve.push([l, [{ transform: 'translateY(' + (antes.get(l) - t) + 'px)' }, {}]]);
    }
    if (mueve.length < 60) mueve.forEach(([l, k]) => l.animate(k, { duration: 200, easing: 'cubic-bezier(.2, .7, .3, 1)' }));
  }

  // Lo elegido se marca al tocarlo, sin esperar a la página.
  const CUELGA = { '/agentes': '/ajustes', '/versiones': '/ajustes', '/bancos/ver': '/bancos' };
  function marcar(ruta) {
    ruta = CUELGA[ruta] || ruta;
    const lado = $('.lado nav [aria-current]'), va = $('.lado nav a[href="' + ruta + '"]');
    if (lado === va) return;
    const de = lado && lado.getBoundingClientRect();
    $$('.lado nav a, .abajo a').forEach(a => a.classList.remove('viaja') || a.removeAttribute('aria-current'));
    if (va) va.setAttribute('aria-current', 'page');
    const abajo = $('.abajo a[href="' + ruta + '"]');
    if (abajo) abajo.setAttribute('aria-current', 'page'); else $('.abajo a[href="#menu"]').setAttribute('aria-current', 'true');
    // Quién manda en el movimiento es la hoja de estilo; esto solo le dice de dónde viene.
    if (!va || !de || estrecho.matches) return;
    const b = va.getBoundingClientRect();
    va.style.setProperty('--dx', de.left - b.left + 'px');
    va.style.setProperty('--dy', de.top - b.top + 'px');
    va.classList.add('viaja');
  }

  // Lo que apunta la dirección, abierto y a la vista.
  function senalar() {
    const e = location.hash.length > 1 && d.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (!e || !main().contains(e)) return false;
    const x = e.matches('details') ? e : $('details', e);
    if (x) x.open = true;
    e.scrollIntoView({ block: 'center' });
    return true;
  }

  // === Cuando la Pi tarda o no está ==============================================================
  function vacia(u, como, dentro) {
    if (!como.sigue && !como.vuelta) apuntar(u, como, scrollY);
    aqui = u.pathname + u.search;
    const m = crea('main'), t = crea('div', 'titulo'), a = $('.lado nav [aria-current]');
    m.tabIndex = -1;
    t.append(crea('h1', '', a ? a.childNodes[1].textContent.trim() : u.pathname === '/buscar' ? 'Buscar' : ' '));
    m.append(t, dentro);
    main().replaceWith(m);
    scrollTo(0, 0);
    titular();
  }
  function hueco(u, como) {
    const h = crea('div', 'marco hueco');
    h.setAttribute('aria-hidden', 'true');
    for (let i = 0; i < 6; i++) h.append(crea('i'));
    vacia(u, como, h);
  }
  let insiste;
  function sinPagina(texto) {
    const c = crea('div', 'marco estrecha sin-pagina'), p = crea('p', 'vacio', texto || 'No hay conexión con el servidor.'), b = crea('button', 'fuerte', 'Reintentar');
    b.type = 'button';
    b.onclick = () => { b.disabled = true; otraVez(); };
    c.append(p, b);
    vacia(new URL(aqui, location.href), { sigue: true }, c);
    clearTimeout(insiste);
    if (!texto) insiste = setTimeout(() => { if (c.isConnected && !d.hidden) otraVez(); }, 5000);
  }
  function otraVez() {
    const yo = ++turno, u = new URL(location.href);
    traer(aqui).then(p => { if (yo === turno) p.ok && p.html ? pintar(p, u, { sigue: true }) : sinPagina(p.texto.trim()); }, () => { if (yo === turno) sinPagina(); });
  }
  addEventListener('online', () => { if ($('.sin-pagina')) otraVez(); });

  // === La aplicación instalada ===================================================================
  // El trabajador de servicio (sw.js) abre con el armazón: el menú y el tema, sin un solo dato.
  function guardarArmazon() {
    if (!window.caches || !navigator.serviceWorker) return;
    navigator.serviceWorker.register('/sw.js').then(() => caches.open(CAJA)).then(async c => {
      const r = await fetch('/cascaron', { cache: 'no-store' });
      if (!r.ok || r.redirected) return;
      const hace = $$('link[rel=stylesheet], link[rel=preload], script[src]').map(e => e.href || e.src);
      for (const s of hace) if (!await c.match(s)) await c.add(s);
      for (const v of await c.keys()) if (/\/estatico\//.test(v.url) && !hace.includes(v.url)) await c.delete(v);
      await c.put('/cascaron', r);
    }).catch(() => {});
  }
  function renovar(u) {
    const va = () => { if (clave(u) === clave(location.href)) location.reload(); else location.href = u; };
    if (window.caches) caches.delete(CAJA).then(va, va); else va();
  }

  // === Al día sola ===============================================================================
  // La Pi avisa cuando cambia algo —el aparato ha sincronizado, un agente ha escrito— y se vuelve a
  // pedir esta página. Lo que se está escribiendo no se toca; con algo seleccionado, se espera.
  let espera, fallos = 0;
  const aMedias = () => !!(hoja || String(getSelection()) || $('main .token, main .tirando, main .hueco, main .sin-pagina'));
  function alDia() {
    clearTimeout(espera);
    if (d.hidden || !pasada(main().dataset.marca, visto)) return;
    if (Date.now() - visto < 1500 || enviando || aMedias()) espera = setTimeout(alDia, 1500);
    else refrescar();
  }
  function refrescar() {
    const yo = turno, k = aqui;
    visto = Date.now();
    traer(k).then(p => {
      if (yo !== turno || k !== aqui) return;
      if (p.ok && p.html && !enviando && !aMedias()) pintar(p, new URL(location.href), { callado: true });
      else espera = setTimeout(alDia, p.ok ? 1500 : 30000);
    }, () => {});
  }
  function escuchar() {
    if (canal) canal.close();
    canal = null;
    clearTimeout(espera);
    if (d.hidden) return;
    canal = new EventSource('/cambios');
    canal.onmessage = e => { fallos = 0; if (ultima !== e.data) { probado = 0; preparar(ultima ? 3000 : 700); } ultima = e.data; alDia(); };
    // Si se corta, vuelve sola. Si le dicen que no, hay que insistir a mano.
    canal.onerror = () => {
      if (canal && canal.readyState === 2) espera = setTimeout(escuchar, Math.min(5000 * Math.pow(2, fallos++), 300000));
    };
  }
  // Oculta no gasta. Al volver, además, los «hace 5 minutos» ya no valen.
  d.addEventListener('visibilitychange', () => {
    escuchar();
    if (!d.hidden && $('.sin-pagina')) otraVez();
    else if (!d.hidden && Date.now() - visto > 60000 && !enviando && !aMedias()) refrescar();
    comprobar();
  });

  // === Avisos y preguntas ========================================================================
  let reloj;
  function avisos() {
    clearTimeout(reloj);
    const a = $('main .aviso');
    if (a && !a.hasAttribute('data-malo')) reloj = setTimeout(() => quitar(a), $('form', a) ? 9000 : 4500);
  }
  function quitar(a) {
    if (quieto.matches) return a.remove();
    a.animate([{}, { opacity: 0, transform: 'translateY(12px)' }], { duration: 160, easing: 'ease-in', fill: 'forwards' }).finished.then(() => a.remove(), () => a.remove());
  }
  function decir(t, bien) {
    const a = $('main .aviso') || main().insertBefore(crea('div'), main().firstChild);
    a.className = 'aviso'; a.setAttribute('role', bien ? 'status' : 'alert'); a.toggleAttribute('data-malo', !bien);
    a.replaceChildren(crea('p', '', t));
    avisos();
  }
  // «¿Borrar esto? Se pierde aquello.» La pregunta, de título; lo demás, debajo.
  function preguntar(texto, si) {
    const q = crea('dialog', 'marco pide'), f = crea('form'), b = crea('div', 'botones'), no = crea('button', '', 'Cancelar'), ok = crea('button', 'fuerte', si);
    const i = texto.indexOf('? ') + 1;
    f.method = 'dialog'; no.value = ''; ok.value = 'si';
    f.append(crea('h2', '', i ? texto.slice(0, i) : texto));
    if (i) f.append(crea('p', '', texto.slice(i + 1)));
    b.append(no, ok); f.append(b); q.append(f); d.body.append(q);
    q.addEventListener('click', e => { if (e.target === q) q.close(''); });
    q.showModal(); ok.focus();
    return new Promise(r => q.addEventListener('close', () => { q.remove(); r(q.returnValue === 'si'); }));
  }

  // === Tocar =====================================================================================
  const enlace = e => {
    const a = e.target.closest && e.target.closest('a[href]');
    return a && !a.target && !a.hasAttribute('download') && a.origin === location.origin && a.getAttribute('href')[0] !== '#' ? a : null;
  };
  d.addEventListener('touchstart', () => {}, { passive: true });  // sin esto, el iPhone no enseña lo pulsado
  let asoma;
  d.addEventListener('pointerover', e => {
    if (e.pointerType !== 'mouse') return;
    clearTimeout(asoma);
    const a = enlace(e);
    if (a) asoma = setTimeout(() => adelantar(clave(a.href)), 60);
  });
  d.addEventListener('pointerdown', e => { const a = !e.button && enlace(e); if (a) adelantar(clave(a.href)); });

  d.addEventListener('click', e => {
    if (e.defaultPrevented || e.button || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
    const t = e.target, h = t.closest('a[href^="#"]');
    if (t.closest('#modo')) return tinta(tema(raiz.dataset.tema === 'oscuro' ? 'claro' : 'oscuro'));
    if (h && (h.hash === '' || h.hash === '#menu')) { e.preventDefault(); return menu(h.hash !== '' && !hoja); }
    if (t.closest('.tope') && !enlace(e)) return arriba();
    const v = t.closest('main .aviso');
    if (v && !t.closest('button')) return quitar(v);
    const a = enlace(e);
    if (!a) return;
    e.preventDefault();
    const k = clave(a.href), sustituye = hoja;
    if (k === aqui && !a.hash) { menu(false); arriba(); return pasada(main().dataset.marca, visto) ? refrescar() : null; }
    if (a.closest('.abajo') && a.pathname === location.pathname && !$('.tope a')) { arriba(); return ir(a.href); }
    menu(false, true);
    // Cada pestaña se queda por donde iba.
    if (a.closest('.abajo')) sitios.set(aqui, scrollY);
    ir(a.href, { sustituye, y: a.closest('.abajo') ? sitios.get(k) : 0 });
  });
  const arriba = () => scrollTo({ top: 0, behavior: quieto.matches ? 'auto' : 'smooth' });

  d.addEventListener('submit', async e => {
    const f = e.target, b = e.submitter;
    if (e.defaultPrevented || f.method === 'dialog') return;
    const pregunta = b && b.dataset.pregunta || f.dataset.pregunta;
    if (pregunta && !f.dataset.seguro) {
      e.preventDefault();
      if (!await preguntar(pregunta, b && b.dataset.si || f.dataset.si || b && b.textContent.trim() || 'Aceptar')) return;
      f.dataset.seguro = 1;
      f.requestSubmit(b);
      delete f.dataset.seguro;
      return;
    }
    if (f.enctype === 'multipart/form-data') { e.preventDefault(); return subir(f, b); }
    const datos = new URLSearchParams(), accion = f.getAttribute('action') || location.href;
    new FormData(f).forEach((v, k) => { if (typeof v === 'string') datos.append(k, v); });
    if (b && b.name) datos.append(b.name, b.value);
    if (accion === '/logout') { if (window.caches) caches.delete(CAJA); return; }
    e.preventDefault();
    if (f.matches('#lugar [role=search]')) { lugares(f.elements.q, true); return; }
    if (accion === '/clima/lugar') tiempo = null;
    if (f.method !== 'post') {
      const sustituye = hoja;
      menu(false, true);
      if (d.activeElement) d.activeElement.blur();
      return ir(accion + '?' + datos, { sustituye });
    }
    // Que se vea ya, sin esperar a la Pi.
    if (b && b.classList.contains('casilla')) {
      if (b.disabled) return;
      const li = b.closest('li'), marca = si => { li.classList.toggle('hecho', si); b.firstElementChild.textContent = si ? '\u2713' : ''; };
      const era = li.classList.contains('hecho');
      marca(!era);
      b.disabled = true;
      if (!await enviar(accion, datos, f)) { marca(era); suelta(li); }
      b.disabled = false;
      return;
    }
    if (f.dataset.enviado) return;
    // Al añadir, el campo queda libre para lo siguiente. Si no se guarda, vuelve lo escrito.
    const rapida = f.classList.contains('anadir') && f.elements.texto, habia = rapida && [...f.elements].filter(esCampo).map(c => [c, valor(c)]);
    f.dataset.enviado = 1;
    const va = enviar(accion, datos, rapida ? null : f);
    if (rapida) { f.reset(); delete f.dataset.enviado; }
    if (!await va) {
      if (rapida && !rapida.value) habia.forEach(([c, v]) => poner(c, v));
      const li = f.closest('li');
      if (li) suelta(li);
    }
    delete f.dataset.enviado;
  });

  addEventListener('popstate', e => {
    if (hoja) return menu(false, true);
    if (cerrando) { cerrando = false; return; }
    if (location.pathname + location.search === aqui) { senalar(); return; }
    ir(location.href, { vuelta: true, y: e.state && e.state.y || 0, sinMover: e.hasUAVisualTransition });
  });
  addEventListener('hashchange', senalar);

  // === En el teléfono ============================================================================
  // Las demás páginas, en una hoja que sube desde abajo: se cierra tirando de ella, tocando fuera o
  // con el botón de atrás.
  const lado = $('.lado');
  let hoja = false, cerrando = false;
  function menu(si, sinVolver) {
    if (si === hoja || si && !estrecho.matches) return;
    hoja = si;
    lado.classList.toggle('abierto', si);
    raiz.classList.toggle('con-hoja', si);
    for (const s of ['main', '.arriba', '.abajo']) $(s).inert = si;
    if (si) {
      history.replaceState({ y: scrollY }, '');
      history.pushState({ hoja: 1 }, '');
      lado.scrollTop = 0;
      lado.tabIndex = -1;
      lado.focus({ preventScroll: true });
    } else if (!sinVolver) { cerrando = true; history.back(); }
  }
  estrecho.addEventListener('change', () => menu(false));
  let agarre;
  lado.addEventListener('touchstart', e => {
    agarre = hoja && lado.scrollTop <= 0 && e.touches.length === 1 ? { y: e.touches[0].clientY, t: e.timeStamp, va: 0 } : null;
  }, { passive: true });
  lado.addEventListener('touchmove', e => {
    if (!agarre) return;
    const y = e.touches[0].clientY - agarre.y;
    if (y <= 0 && !agarre.va) { agarre = null; return; }
    e.preventDefault();
    agarre.va = Math.max(y, 0);
    lado.style.transition = 'none';
    lado.style.transform = 'translateY(' + agarre.va + 'px)';
  }, { passive: false });
  const suelto = e => {
    if (!agarre) return;
    const { va, t } = agarre;
    agarre = null;
    lado.style.transition = lado.style.transform = '';
    if (va > 120 || va > 24 && va / (e.timeStamp - t) > .45) menu(false);
  };
  lado.addEventListener('touchend', suelto);
  lado.addEventListener('touchcancel', suelto);

  // Cuando el título de la página ya no se ve, sale en la barra de arriba.
  let ojo;
  function titular() {
    if (ojo) ojo.disconnect();
    const h = $('main h1');
    $('.tope b').textContent = h ? h.textContent.trim() : '';
    raiz.classList.remove('bajada');
    if (!h || !estrecho.matches) return;
    ojo = new IntersectionObserver(v => { const x = v[v.length - 1]; raiz.classList.toggle('bajada', !x.isIntersecting && x.boundingClientRect.top < 40); });
    ojo.observe(h);
  }

  // Una fila se arrastra: a la derecha, hecho; a la izquierda, fuera. Se puede deshacer.
  let tira;
  const suelta = li => { li.classList.remove('tirando', 'basta', 'regresa'); li.style.removeProperty('--x'); const t = $('.tras', li); if (t) t.remove(); };
  d.addEventListener('pointerdown', e => {
    tira = null;
    if (e.pointerType !== 'touch' || !e.isPrimary || e.clientX < 28) return;
    const li = e.target.closest('main ul.filas > li');
    if (!li || $('details[open]', li)) return;
    const hecho = $('button.casilla:not(:disabled)', li), borra = $('form.borra', li);
    if (hecho || borra) tira = { li, hecho, borra, x: e.clientX, y: e.clientY };
  });
  d.addEventListener('pointermove', e => {
    if (!tira || !e.isPrimary) return;
    let x = e.clientX - tira.x;
    const { li, hecho, borra } = tira;
    if (!tira.va) {
      if (Math.abs(e.clientY - tira.y) > 12) { tira = null; return; }
      if (Math.abs(x) < 14) return;
      tira.va = true;
      li.classList.add('tirando');
      li.append(crea('span', 'tras'));
    }
    const que = x > 0 ? hecho : borra, basta = !!que && Math.abs(x) > 92;
    if (!que) x *= .18;
    li.style.setProperty('--x', x + 'px');
    const t = $('.tras', li);
    t.textContent = !que ? '' : x > 0 ? li.classList.contains('hecho') ? 'Pendiente' : 'Hecho' : 'Borrar';
    t.dataset.lado = x > 0 ? 'hecho' : 'borrar';
    if (basta !== !!tira.basta) { li.classList.toggle('basta', basta); if (basta && navigator.vibrate) navigator.vibrate(8); }
    tira.basta = basta;
    tira.lado = x > 0;
  });
  const finTira = e => {
    if (!tira || !tira.va) { tira = null; return; }
    const { li, hecho, borra, basta, lado: derecha } = tira;
    tira = null;
    if (e.type !== 'pointerup' || !basta) { li.classList.add('regresa'); li.style.setProperty('--x', '0px'); setTimeout(() => suelta(li), 200); return; }
    li.classList.add('regresa');
    li.style.setProperty('--x', derecha ? '100%' : '-100%');
    if (derecha) hecho.form.requestSubmit(hecho); else borra.requestSubmit();
  };
  d.addEventListener('pointerup', finTira);
  d.addEventListener('pointercancel', finTira);

  // La fecha y la repetición salen al empezar a escribir, y se recogen si no se ha escrito nada.
  function desplegar(e) {
    const f = e && e.closest && e.closest('.anadir:is(.con-hora, .en-dos)');
    if (f) f.classList.add('abierta');
  }
  d.addEventListener('focusin', e => desplegar(e.target));
  d.addEventListener('pointerdown', e => {
    for (const f of $$('.anadir.abierta')) if (!f.parentNode.contains(e.target) || e.target.closest('.filas, .pestanas')) if (![...f.elements].some(c => esCampo(c) && c.type !== 'hidden' && valor(c) !== valor(c, true))) f.classList.remove('abierta');
  });

  // === En el ordenador ===========================================================================
  // ⌘K, Ctrl+K o «/»: ir a cualquier página, buscar en todo o apuntar algo sin soltar el teclado.
  const llano = t => t.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();
  function paleta() {
    if ($('dialog[open]')) return;
    const q = crea('dialog', 'marco paleta'), i = crea('input'), l = crea('ul');
    i.type = 'search'; i.placeholder = 'Buscar, abrir una página o añadir un elemento'; i.autocomplete = 'off'; i.spellcheck = false;
    i.setAttribute('aria-label', i.placeholder); i.setAttribute('role', 'combobox'); i.setAttribute('aria-expanded', 'true'); i.setAttribute('aria-controls', 'paleta');
    l.id = 'paleta'; l.setAttribute('role', 'listbox');
    q.append(i, l); d.body.append(q);
    let hallado = [], cosas = [], en = 0, pide;
    const paginas = $$('.lado nav a').map(a => ({ texto: a.childNodes[1].textContent.trim(), ico: $('use', a).getAttribute('href'), haz: () => ir(a.href) }));
    const apunta = (texto, ico, accion, t) => ({ texto, meta: '«' + t + '»', ico, haz: () => enviar(accion, new URLSearchParams({ texto: t })) });
    const pinta = () => {
      const t = i.value.trim(), b = llano(t);
      cosas = paginas.filter(p => !b || llano(p.texto).split(' ').some(x => x.startsWith(b)) || llano(p.texto).startsWith(b));
      if (raiz.hasAttribute('data-modo') && (!b || 'modo claro oscuro'.includes(b))) cosas.push({ texto: $('#modo').textContent, ico: '#i-temas', haz: () => $('#modo').click() });
      if (t) cosas = cosas.concat(hallado, apunta('Añadir a la compra', '#i-compra', '/listas/crear', t), apunta('Añadir a recordatorios', '#i-recordatorios', '/recordatorios/crear', t));
      en = Math.max(0, Math.min(en, cosas.length - 1));
      l.replaceChildren(...cosas.map((c, n) => {
        const li = crea('li'), s = d.createElementNS('http://www.w3.org/2000/svg', 'svg'), u = d.createElementNS('http://www.w3.org/2000/svg', 'use');
        li.id = 'pal' + n; li.setAttribute('role', 'option'); li.setAttribute('aria-selected', n === en);
        s.setAttribute('class', 'ico'); s.setAttribute('aria-hidden', 'true'); u.setAttribute('href', c.ico); s.append(u);
        li.append(s, crea('span', 'nombre', c.texto));
        if (c.meta) li.append(crea('span', 'meta', c.meta));
        li.onpointermove = () => { if (en !== n) mueve(n); };
        li.onclick = () => haz(c);
        return li;
      }));
      i.setAttribute('aria-activedescendant', 'pal' + en);
    };
    const mueve = n => {
      en = (n + cosas.length) % cosas.length;
      [...l.children].forEach((li, x) => li.setAttribute('aria-selected', x === en));
      l.children[en].scrollIntoView({ block: 'nearest' });
      i.setAttribute('aria-activedescendant', 'pal' + en);
    };
    const haz = c => { q.close(); c.haz(); };
    i.oninput = () => {
      en = 0;
      clearTimeout(pide);
      const t = i.value.trim();
      if (t.length < 2) hallado = [];
      else pide = setTimeout(() => fetch('/buscar?q=' + encodeURIComponent(t), { headers: { 'X-Callado': '1' } }).then(r => r.text()).then(h => {
        if (i.value.trim() !== t) return;
        const n = new DOMParser().parseFromString(h, 'text/html');
        hallado = $$('main section', n).flatMap(s => $$('a.enlazada', s).slice(0, 4).map(a => ({
          texto: $('.nombre', a).textContent, meta: $('h2', s).textContent, ico: '#i-buscar', haz: () => ir(a.getAttribute('href')) })))
          // Lo que se repite cada semana en el horario sale una vez.
          .filter((x, n, todo) => todo.findIndex(y => y.texto === x.texto && y.meta === x.meta) === n);
        pinta();
      }).catch(() => {}), 120);
      pinta();
    };
    i.onkeydown = e => {
      if (e.key === 'ArrowDown' || e.key === 'ArrowUp') { e.preventDefault(); if (cosas.length) mueve(en + (e.key === 'ArrowDown' ? 1 : -1)); }
      else if (e.key === 'Escape') { e.preventDefault(); q.close(); }
      else if (e.key === 'Enter' && !e.isComposing) { e.preventDefault(); if (cosas[en]) haz(cosas[en]); }
    };
    q.addEventListener('click', e => { if (e.target === q) q.close(); });
    q.addEventListener('close', () => q.remove());
    pinta();
    q.showModal(); i.focus();
  }
  d.addEventListener('keydown', e => {
    if (e.key === 'Escape') menu(false);
    if ((e.metaKey || e.ctrlKey) && !e.altKey && !e.shiftKey && e.key.toLowerCase() === 'k') {
      e.preventDefault();
      const p = $('dialog.paleta');
      if (p) p.close(); else paleta();
    } else if (e.key === '/' && !e.ctrlKey && !e.metaKey && !/INPUT|TEXTAREA|SELECT/.test(d.activeElement.tagName) && !estrecho.matches) {
      e.preventDefault();
      paleta();
    }
  });

  // === Lo de cada página =========================================================================
  // El modo. El tema, que es otra cosa, lo pone la Pi: es el del aparato.
  const tinta = t => { $('#modo').textContent = t === 'oscuro' ? 'Modo claro' : 'Modo oscuro'; };

  // El tiempo del inicio se pide aparte: si la Pi no lo tiene a mano tiene que bajarlo, y el inicio
  // no espera. En Abisal, además, llueve cuando llueve fuera.
  let tiempo, probado = 0;
  function clima() {
    const a = $('#clima');
    if (!a && raiz.dataset.piel !== 'inmersion') return;
    const pon = () => {
      raiz.dataset.cielo = tiempo.cielo;
      const a = $('#clima'), h = Math.floor((Date.now() / 1000 - tiempo.medido_en) / 3600);
      if (!a) return;
      $('use', a).setAttribute('href', '#i-cielo' + tiempo.dibujo);
      $('b', a).textContent = tiempo.grados + '°';
      $('span', a).textContent = tiempo.nombre + (h < 3 ? '' : h < 48 ? ', hace ' + h + ' h' : ', hace ' + Math.floor(h / 24) + ' días');
      a.hidden = false;
    };
    if (tiempo) pon();
    if (Date.now() - probado < (tiempo ? 600000 : 30000)) return;
    probado = Date.now();
    fetch('/tiempo', { cache: 'no-store' }).then(r => r.ok ? r.json() : Promise.reject()).then(c => { tiempo = c; pon(); }).catch(() => {});
  }

  // El municipio se elige de una lista que sale según se escribe.
  let busca;
  function lugares(i, baja) {
    clearTimeout(busca);
    const t = i.value.trim();
    const pon = (...que) => {
      const l = $('#lugares');
      if (!l || !i.isConnected || i.value.trim() !== t) return;
      l.replaceChildren(...que);
      l.toggleAttribute('data-borrador', !!t);  // que no la vacíe la página al ponerse al día
      if (baja && $('button', l)) $('button', l).focus();
    };
    if (t.length < 2) return pon();
    fetch('/clima/lugares?q=' + encodeURIComponent(t)).then(r => r.text())
      .then(h => pon(...$$('#lugares > *', new DOMParser().parseFromString(h, 'text/html'))), () => pon(crea('li', 'vacio', 'No hay conexión con el servidor.')));
  }
  const deLugar = i => i.closest && i.closest('#lugar [type=search]');
  d.addEventListener('input', e => { if (deLugar(e.target)) { clearTimeout(busca); busca = setTimeout(lugares, 120, e.target); } });
  d.addEventListener('keydown', e => {
    if (e.key !== 'ArrowDown' && e.key !== 'ArrowUp' || !e.target.closest('#lugar :is([type=search], .elige)')) return;
    e.preventDefault();
    const c = $$('#lugar :is([type=search], .elige button)'), n = c.indexOf(e.target) + (e.key === 'ArrowDown' ? 1 : -1);
    if (c[n]) c[n].focus();
  });
  d.addEventListener('toggle', e => { if (e.target.id === 'lugar' && e.target.open) $('[type=search]', e.target).focus({ preventScroll: true }); }, true);

  // DÓNDE ESTÁ ESTE DISPOSITIVO. Con el interruptor de Ajustes puesto, el panel mira al abrirse dónde
  // está, y el tiempo pasa a ser el de ese municipio. Que está puesto lo recuerda este navegador, con
  // la hora de la última vez; y la Pi, que el lugar lo pone un dispositivo: si alguien elige otro a
  // mano, manda ese y aquí se apaga.
  const mirado = () => { try { return +localStorage.sigue || 0; } catch (e) { return 0; } };
  const seguir = v => { try { if (v) localStorage.sigue = v; else localStorage.removeItem('sigue'); } catch (e) { /* sin memoria, vale para esta vez */ } };
  const PIDE = 'El panel y el dispositivo mostrarán el tiempo de tu ubicación.';
  let mirando = false, intento = 0, porque = '';

  // Le dice a la Pi dónde está. Si no se puede, el error lleva lo que hay que contar, y «fuera» si es
  // para no insistir.
  async function mirar(activa) {
    const mal = (texto, fuera) => Object.assign(new Error(texto), { fuera }), que = new URLSearchParams({ activa });
    if (activa !== 0) {
      const c = await new Promise((si, no) => navigator.geolocation.getCurrentPosition(p => si(p.coords), e => no(e.code === 1
        ? mal('El navegador no tiene permiso para usar la ubicación. Concédelo en sus ajustes y vuelve a activar esta opción.', true)
        : mal('No se ha podido obtener la ubicación.')), { maximumAge: activa ? 0 : 600000, timeout: 20000 }));
      if (c.accuracy > 30000) throw mal('La ubicación tiene un margen de error de ' + Math.round(c.accuracy / 1000) + ' km. Es demasiado para elegir el municipio.');
      que.set('lat', c.latitude.toFixed(2)); que.set('lon', c.longitude.toFixed(2));  // un kilómetro basta
    }
    const r = await fetch('/clima/aqui', { method: 'POST', body: que }).catch(() => { throw mal('No hay conexión con el servidor.'); });
    if (r.redirected) throw mal('La sesión ha caducado. Inicia sesión de nuevo.');
    if (!r.ok) throw mal((await r.text()).trim(), r.status === 409);
    const l = await r.json();
    if (l.cambia) tiempo = null;
    olvidar();
    refrescar();
    return l;
  }

  // Cómo está el interruptor, y por qué.
  function ubicacion() {
    const i = $('#aqui'), q = $('#lugar:not([open]) [type=search]');
    if (q) q.value = '';
    if (!i) return;
    const puede = isSecureContext && !!navigator.geolocation;
    if (!mirando && mirado() && !i.hasAttribute('data-sigue')) seguir(0);
    i.checked = puede && (mirando || mirado() > 0);
    i.disabled = !puede || mirando;
    $('.meta', i.closest('label')).textContent = !puede ? 'Para usar la ubicación, abre el panel mediante HTTPS.' : mirando ? 'Obteniendo la ubicación…'
      : porque || (i.checked ? 'Activada. Se comprueba al abrir el panel.' : PIDE);
  }
  d.addEventListener('change', async e => {
    const i = e.target, activa = i.checked;
    if (i.id !== 'aqui') return;
    porque = '';
    mirando = activa;
    if (!activa) seguir(0);
    ubicacion();
    try {
      await mirar(activa ? 1 : 0);
      seguir(activa && Date.now());
      i.toggleAttribute('data-sigue', activa);
    } catch (x) { porque = x.message; }
    mirando = false;
    ubicacion();
  });

  // Al abrir el panel y al volver a él. Si el permiso no es para siempre, el navegador preguntaría
  // otra vez: entonces, dos veces al día como mucho.
  async function comprobar() {
    const hace = Date.now() - mirado();
    if (!mirado() || mirando || d.hidden || hace < 2400000 || Date.now() - intento < 300000 || !isSecureContext) return;
    intento = Date.now();
    const p = navigator.permissions && await navigator.permissions.query({ name: 'geolocation' }).catch(() => null);
    if (!(p && p.state === 'granted') && hace < 43200000) return;
    mirando = true;
    try {
      const l = await mirar('');
      seguir(Date.now());
      if (l.cambia) decir('La previsión corresponde ahora a ' + l.nombre + '.', true);
    } catch (x) { if (x.fuera) { seguir(0); porque = x.message; } }
    mirando = false;
    ubicacion();
  }

  // Lo que dice cada barra de una gráfica, encima.
  function barra(e) {
    const b = e.target.closest && e.target.closest('.graf .barra');
    $$('.graf:not(.de-raya) output').forEach(o => { if (!b || !b.closest('.graf').contains(o)) o.hidden = true; });
    if (!b) return;
    const g = b.closest('.graf'), o = $('output', g), c = g.getBoundingClientRect(), r = b.getBoundingClientRect();
    o.hidden = false; o.textContent = b.dataset.dice;
    o.style.left = Math.max(0, Math.min(c.width - o.offsetWidth, r.left - c.left + r.width / 2 - o.offsetWidth / 2)) + 'px';
  }
  d.addEventListener('pointerover', barra);
  d.addEventListener('focusin', barra);

  // La de la batería es una raya: se recorre con el dedo, el ratón o las flechas.
  let punto = null;
  function raya(g, i) {
    const P = JSON.parse(g.dataset.puntos), s = $('svg', g), o = $('output', g), l = $('line.cruz', g), c = $('circle.cruz', g), v = i === null ? 'hidden' : 'visible';
    o.hidden = i === null;
    l.setAttribute('visibility', v); c.setAttribute('visibility', v);
    if (i === null || !P || !P.length) return;
    const ancho = s.getBoundingClientRect().width;
    punto = Math.max(0, Math.min(P.length - 1, typeof i === 'object' ? P.reduce((m, p, n) => Math.abs(p.X - i.x) < Math.abs(P[m].X - i.x) ? n : m, 0) : i));
    const p = P[punto];
    l.setAttribute('x1', p.X); l.setAttribute('x2', p.X); c.setAttribute('cx', p.X); c.setAttribute('cy', p.Y);
    o.textContent = p.Dice;
    o.style.left = Math.max(0, Math.min(ancho - o.offsetWidth, p.X * ancho / 900 - o.offsetWidth / 2)) + 'px';
  }
  const deRaya = e => e.target.closest && e.target.closest('.graf.de-raya');
  d.addEventListener('pointermove', e => {
    const g = deRaya(e);
    if (!g) return;
    const c = $('svg', g).getBoundingClientRect();
    raya(g, { x: (e.clientX - c.left) * 900 / c.width });
  });
  d.addEventListener('pointerout', e => { const g = deRaya(e); if (g && !g.contains(e.relatedTarget)) raya(g, null); });
  d.addEventListener('focusin', e => { const g = deRaya(e); if (g) raya(g, punto === null ? 1e9 : punto); });
  d.addEventListener('focusout', e => { const g = deRaya(e); if (g) raya(g, null); });
  d.addEventListener('keydown', e => {
    const g = deRaya(e);
    if (!g || e.key !== 'ArrowLeft' && e.key !== 'ArrowRight') return;
    e.preventDefault();
    raya(g, punto + (e.key === 'ArrowLeft' ? -1 : 1));
  });

  const dos = n => ('0' + n).slice(-2);
  d.addEventListener('click', e => {
    const t = e.target;
    // Fichas que rellenan una fecha: <button data-pon="campo" data-en="minutos|hh:mm+días">
    let b = t.closest('[data-pon]');
    if (b) {
      let h = new Date();
      const k = b.dataset.en.split('+');
      if (k.length > 1) { h.setDate(h.getDate() + +k[1]); h.setHours(+k[0].slice(0, 2), +k[0].slice(3), 0, 0); }
      else h = new Date(Math.ceil((+h + k[0] * 60000) / 300000) * 300000);
      d.getElementById(b.dataset.pon).value = h.getFullYear() + '-' + dos(h.getMonth() + 1) + '-' + dos(h.getDate()) + 'T' + dos(h.getHours()) + ':' + dos(h.getMinutes());
      return;
    }
    if (b = t.closest('[data-copia]')) {
      const x = d.getElementById(b.dataset.copia);
      if (navigator.clipboard) navigator.clipboard.writeText(x.textContent).then(() => { b.textContent = 'Copiado'; });
      else getSelection().selectAllChildren(x);
      return;
    }
    // Más respuestas en una pregunta.
    if (b = t.closest('.otra')) {
      const f = b.parentNode, u = $$('.opcion', f), n = u.length, o = u[n - 1].cloneNode(true), l = String.fromCharCode(65 + n), r = $('[type=radio]', o), x = $('[name=opcion]', o);
      r.value = n; r.checked = false; r.setAttribute('aria-label', 'La ' + l + ' es la correcta'); $('span', o).textContent = l;
      x.value = ''; x.setAttribute('aria-label', 'Respuesta ' + l);
      f.insertBefore(o, b); x.focus();
      if (n === 9) b.hidden = true;
      return;
    }
    // Tocar un hueco de la rejilla del horario es añadir ahí.
    if ((b = t.closest('.horas .col')) && !t.closest('a')) {
      const g = b.closest('.horas'), m = Math.floor((e.clientY - g.getBoundingClientRect().top) / (g.clientHeight / g.dataset.horas / 2)) * 30 + g.dataset.desde * 60;
      ir('/horario?dia=' + b.dataset.dia + '&desde=' + dos(Math.floor(m / 60)) + ':' + dos(m % 60) + '#nuevo');
    }
  });

  d.addEventListener('focusin', e => { const c = e.target; if (c.name === 'dia' && c.type === 'date' && !c.dataset.era) c.dataset.era = c.value; });
  d.addEventListener('change', e => {
    const c = e.target, f = c.form;
    if (c.dataset.vuelca && c.files[0]) c.files[0].text().then(t => { d.getElementById(c.dataset.vuelca).value = t; });
    if (!f) return;
    // Al mover el comienzo, el final va detrás lo mismo que estaba; y la hora de fin, una después.
    const h = f.elements.hasta, x = f.elements.fin;
    if (c.name === 'dia' && c.type === 'date' && h) {
      const era = c.dataset.era || c.defaultValue, a = Date.parse(era), b = Date.parse(c.value), z = Date.parse(h.value || era);
      if (isNaN(b)) return;
      if (!isNaN(a) && !isNaN(z)) h.value = new Date(z + b - a).toISOString().slice(0, 10);
      c.dataset.era = c.value;
    }
    if (c.name === 'inicio' && x) {
      if (!c.value) { if (!x.required) x.value = ''; return; }
      const n = +c.value.slice(0, 2) + 1;
      if (!x.value && (n < 24 || x.required)) x.value = dos(n % 24) + c.value.slice(2);
    }
  });

  // En el aparato cabe lo que cabe, y una tilde ocupa dos: se cuenta como cuenta él.
  function contar(t) {
    const tope = +t.dataset.bytes, b = new TextEncoder().encode(t.value.trim()).length, sobra = b - tope;
    let n = t.nextElementSibling;
    if (!n || !n.classList.contains('cuenta')) { if (b < tope * .8) return; t.after(n = crea('p', 'nota cuenta')); }
    n.hidden = b < tope * .8;
    n.textContent = sobra > 0 ? 'Supera en ' + sobra + ' el máximo del dispositivo.' : 'Quedan ' + -sobra + ' caracteres.';
    t.setCustomValidity(sobra > 0 ? 'La nota supera el tamaño máximo del dispositivo.' : '');
  }
  d.addEventListener('input', e => { if (e.target.dataset.bytes) contar(e.target); });

  // === Y a andar =================================================================================
  tinta(raiz.dataset.tema);
  if ($('main > .hueco')) {  // esto es el armazón: la página viene de camino
    marcar(location.pathname);
    const a = $('.lado nav [aria-current]');
    if (a) { $('main h1').textContent = a.childNodes[1].textContent.trim(); a.classList.remove('viaja'); }
    const yo = turno;
    traer(aqui, { 'X-Cascaron': '1' }).then(p => {
      if (yo !== turno) return;
      if (p.ok && p.html) pintar(p, new URL(location.href), { sigue: true }); else sinPagina(p.texto.trim());
    }, () => { if (yo === turno) sinPagina(); });
  } else {
    vistas.add(location.pathname + !!$('.tope a'));
    puesta();
    senalar();
  }
  escuchar();
  setTimeout(comprobar, 900);
  // El armazón de esta versión, para la próxima vez.
  setTimeout(guardarArmazon, 1200);
})();

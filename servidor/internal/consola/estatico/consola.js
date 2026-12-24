// Todo funciona sin esto, con formularios y enlaces de siempre. Lo que hace es que marcar,
// añadir o cambiar de día no recargue la página: pide la misma, y cambia lo de en medio.
(function () {
  'use strict';
  var d = document, aqui = location.pathname + location.search, cola = Promise.resolve(), turno = 0, visto = Date.now(), reloj, ocupado = 0;
  var main = function () { return d.querySelector('main'); };
  if (d.body.classList.contains('entrar')) return;
  history.scrollRestoration = 'manual';

  // --- Claro u oscuro. El tema, que es otra cosa, lo pone la Pi: es el del aparato.
  var tinta = function (t) { d.getElementById('modo').textContent = t === 'oscuro' ? 'Modo claro' : 'Modo oscuro'; };

  // --- El menú del teléfono
  function menu(si) {
    d.querySelector('.lado').classList.toggle('abierto', si);
    d.documentElement.style.overflow = si ? 'hidden' : '';
  }

  // --- Avisos: los buenos se van solos.
  function avisos() {
    clearTimeout(reloj);
    var a = main().querySelector('.aviso');
    if (!a) return;
    a.addEventListener('click', function (e) { if (!e.target.closest('button')) a.remove(); });
    if (!a.hasAttribute('data-malo')) reloj = setTimeout(function () { a.remove(); }, a.querySelector('form') ? 9000 : 4500);
  }
  function decir(t) {
    var a = main().querySelector('.aviso') || main().insertBefore(d.createElement('div'), main().firstChild), p = d.createElement('p');
    a.className = 'aviso'; a.setAttribute('role', 'alert'); a.setAttribute('data-malo', '');
    p.textContent = t; a.replaceChildren(p);
    avisos();
  }

  // Lo que dice cada barra de una gráfica, encima. Escucha desde fuera: la página de dentro cambia.
  function barra(e) {
    var b = e.target.closest && e.target.closest('.graf .barra');
    d.querySelectorAll('.graf .barra').length && d.querySelectorAll('.graf output').forEach(function (o) { if (!b || !b.closest('.graf').contains(o)) o.hidden = true; });
    if (!b) return;
    var g = b.closest('.graf'), o = g.querySelector('output'), c = g.getBoundingClientRect(), r = b.getBoundingClientRect();
    o.hidden = false; o.textContent = b.dataset.dice;
    o.style.left = Math.max(0, Math.min(c.width - o.offsetWidth, r.left - c.left + r.width / 2 - o.offsetWidth / 2)) + 'px';
  }
  d.addEventListener('pointerover', barra);
  d.addEventListener('focusin', barra);

  // Lo que apunta la dirección, abierto y a la vista.
  function senalar() {
    var e = location.hash.length > 1 && d.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (!e || !main().contains(e)) return false;
    var x = e.matches('details') ? e : e.querySelector('details');
    if (x) x.open = true;
    e.scrollIntoView({ block: 'center' });
    return true;
  }

  // Quién manda en el movimiento es la hoja de estilo; esto solo le dice de dónde viene lo elegido.
  function viaja(de) {
    var a = d.querySelector('.lado nav [aria-current]');
    if (!de || !a) return;
    var b = a.getBoundingClientRect(), x = de.left - b.left, y = de.top - b.top;
    if (!x && !y) return;
    a.style.setProperty('--dx', x + 'px');
    a.style.setProperty('--dy', y + 'px');
    a.classList.add('viaja');
  }
  // En Abisal llueve cuando llueve fuera, y de noche las nubes tapan las estrellas.
  function cielo() {
    if (d.documentElement.dataset.piel !== 'inmersion') return;
    fetch('/tiempo', { cache: 'no-store' }).then(function (r) { return r.ok ? r.json() : Promise.reject(); })
      .then(function (c) { d.documentElement.dataset.cielo = c.cielo; }).catch(function () {});
  }

  function pintar(html, url, como) {
    var n = new DOMParser().parseFromString(html, 'text/html'), nuevo = n.querySelector('main'), u = new URL(url, location.href);
    if (!nuevo || n.body.classList.contains('entrar')) { location.href = url; return; }
    // La Pi lleva otra versión: con el estilo de antes saldría descolocada.
    var hoja = 'link[rel=stylesheet]';
    if (!como.envio && n.querySelector(hoja).getAttribute('href') !== d.querySelector(hoja).getAttribute('href')) { location.href = url; return; }
    var y = scrollY, misma = u.pathname === location.pathname, tenia = d.activeElement && main().contains(d.activeElement) && d.activeElement.id;
    if (como.hash) u.hash = como.hash;
    if (como.pon) {
      history.replaceState({ y: y }, '');
      history.pushState(null, '', u);
    } else if (como.envio) history.replaceState(null, '', u);
    aqui = u.pathname + u.search;
    d.title = n.title;
    var suyo = n.documentElement, otraPiel = suyo.dataset.piel !== d.documentElement.dataset.piel, antes = d.querySelector('.lado nav [aria-current]');
    antes = antes && antes.getBoundingClientRect();
    // La página entra al llegar a ella, no cada vez que se marca algo o se pone al día.
    nuevo.classList.toggle('entra', otraPiel || !como.callado && !como.envio && !misma);
    d.documentElement.dataset.piel = suyo.dataset.piel;
    d.documentElement.toggleAttribute('data-modo', suyo.hasAttribute('data-modo'));
    var malo = como.callado && main().querySelector('.aviso[data-malo]');
    if (malo) nuevo.insertBefore(malo, nuevo.firstChild);
    // El tiempo llega aparte: que no se vaya y vuelva.
    var clima = como.callado && d.getElementById('clima'), otro = nuevo.querySelector('#clima');
    if (clima && otro) otro.replaceWith(clima);
    main().replaceWith(nuevo);
    ['.lado nav', '.abajo', '.arriba'].forEach(function (s) { d.querySelector(s).replaceWith(n.querySelector(s)); });
    if (otraPiel) cielo(); else viaja(antes);
    // Los guiones que llegan así no se ejecutan solos.
    nuevo.querySelectorAll('script').forEach(function (s) {
      var x = d.createElement('script'); x.textContent = s.textContent; s.replaceWith(x);
    });
    visto = Date.now();
    avisos();
    setTimeout(alDia, 0);
    var foco = !como.callado && nuevo.querySelector('[autofocus]') || tenia && d.getElementById(tenia);
    if (foco) foco.focus({ preventScroll: true });
    else if (!misma) nuevo.focus({ preventScroll: true });
    if (como.callado) return scrollTo(0, y);
    if (senalar()) return;
    scrollTo(0, como.y !== undefined ? como.y : como.envio || misma ? y : 0);
    var mira = nuevo.querySelector('li.mira');
    if (mira) mira.scrollIntoView({ block: 'nearest' });
  }

  // De uno en uno: marcar tres cosas seguidas son tres cambios, y se pinta el último.
  function pedir(url, opciones, como) {
    var yo = ++turno;
    ocupado++;
    cola = cola.then(function () {
      if (!como.envio && yo !== turno) return;
      return fetch(url, opciones).then(function (r) {
        return r.text().then(function (t) {
          if (yo !== turno) return;
          // Lo que nadie ha pedido no molesta: ni con un error, ni si mientras se ha tocado algo.
          if (como.callado && (!r.ok || aMedias())) { setTimeout(alDia, r.ok ? 1500 : 30000); return; }
          if (!/^text\/html/.test(r.headers.get('Content-Type') || '')) {
            if (como.envio) return decir(t.trim() || 'No se ha podido guardar.');
            location.href = url; return;
          }
          pintar(t, r.url, como);
        });
      }).catch(function () {
        if (como.envio) decir('No hay conexión con la Pi: no se ha guardado.');
        else if (!como.callado) location.href = url;
      });
    }).then(function () { ocupado--; });
    return cola;
  }
  // Para los guiones de las páginas.
  window.ir = function (url) { pedir(url, {}, { pon: true, hash: new URL(url, location.href).hash }); };

  d.addEventListener('click', function (e) {
    var t = e.target.closest('#modo');
    if (t) return tinta(tema(d.documentElement.dataset.tema === 'oscuro' ? 'claro' : 'oscuro'));
    var a = e.target.closest('a[href]');
    if (!a || e.defaultPrevented || e.button || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey || a.target || a.hasAttribute('download')) return;
    var u = new URL(a.href), h = a.getAttribute('href');
    if (h === '#' || h === '#menu') { e.preventDefault(); menu(h !== '#'); return; }
    if (u.origin !== location.origin || h[0] === '#') return;
    e.preventDefault();
    menu(false);
    ir(u.href);
  });

  // Un fichero tarda: no pasa por la cola, y el botón dice por dónde va.
  function subir(f, b) {
    if (f.dataset.enviado) return;
    f.dataset.enviado = 1;
    var x = new XMLHttpRequest(), dice = b && b.textContent, casa = location.pathname;
    var fin = function (mal) {
      ocupado--;
      delete f.dataset.enviado;
      if (b) { b.disabled = false; b.textContent = dice; }
      if (mal) decir(mal);
    };
    ocupado++;
    if (b) b.disabled = true;
    x.upload.onprogress = function (e) { if (b && e.lengthComputable) b.textContent = e.loaded < e.total ? 'Subiendo, ' + Math.floor(e.loaded / e.total * 100) + ' %' : 'Guardando…'; };
    x.onload = function () {
      var html = /^text\/html/.test(x.getResponseHeader('Content-Type') || '');
      fin(html ? '' : x.responseText.trim() || 'No se ha podido subir.');
      if (html && location.pathname === casa) pintar(x.responseText, x.responseURL, { envio: true });
    };
    x.onerror = function () { fin('Se ha cortado la conexión con la Pi: no se ha subido.'); };
    x.open('POST', f.getAttribute('action'));
    x.send(new FormData(f));
  }

  d.addEventListener('submit', function (e) {
    var f = e.target, b = e.submitter;
    if (e.defaultPrevented) return;
    if (f.enctype === 'multipart/form-data') { e.preventDefault(); subir(f, b); return; }
    var datos = new URLSearchParams();
    new FormData(f).forEach(function (v, k) { if (typeof v === 'string') datos.append(k, v); });
    if (b && b.name) datos.append(b.name, b.value);
    var accion = f.getAttribute('action') || location.href;
    if (accion === '/logout') return;
    e.preventDefault();
    if (f.method !== 'post') { menu(false); if (d.activeElement) d.activeElement.blur(); ir(accion + '?' + datos); return; }
    // Que se vea ya, sin esperar a la Pi.
    if (b && b.classList.contains('casilla')) {
      if (b.disabled) return;
      var li = b.closest('li'), si = li.classList.toggle('hecho');
      b.disabled = true;
      b.firstElementChild.textContent = si ? '\u2713' : '';
    } else if (b) {
      if (f.dataset.enviado) return;
      f.dataset.enviado = 1;
    }
    pedir(accion, { method: 'POST', body: datos }, { envio: true }).then(function () {
      delete f.dataset.enviado;
      if (b) b.disabled = false;
    });
  });

  addEventListener('popstate', function (e) {
    if (location.pathname + location.search === aqui) { senalar(); return; }
    pedir(location.href, {}, { y: e.state && e.state.y || 0 });
  });
  addEventListener('hashchange', senalar);

  // --- Al día sola: la Pi avisa cuando cambia algo —el aparato ha sincronizado, un agente
  // ha escrito— y se vuelve a pedir esta página. Con algo a medias no se toca: espera.
  var canal, ultima, espera, fallos = 0;
  function aMedias() {
    var a = d.activeElement;
    return String(getSelection()) || main().querySelector('details[open], .aviso:not([data-malo]), .token, [data-borrador]') ||
      matchMedia('(pointer: coarse)').matches && a && main().contains(a) && /INPUT|TEXTAREA|SELECT/.test(a.tagName) ||
      [].some.call(main().querySelectorAll('input:not([type=hidden]), textarea, select'), function (i) {
        if (i.type === 'checkbox' || i.type === 'radio') return i.checked !== i.defaultChecked;
        if (i.tagName !== 'SELECT') return i.value !== i.defaultValue;
        var de = [].findIndex.call(i.options, function (o) { return o.defaultSelected; });
        return i.selectedIndex !== Math.max(de, 0);
      });
  }
  function vieja() {
    if (Date.now() - visto > 240000) return true;  // «hace un minuto» ya no es verdad
    var a = (ultima || '').split('.'), b = (main().dataset.marca || '').split('.');
    return a.length > 1 && (a[0] !== b[0] || +a[1] > +b[1]);
  }
  function alDia() {
    clearTimeout(espera);
    if (d.hidden || !vieja()) return;
    if (Date.now() - visto < 1500 || ocupado || aMedias()) espera = setTimeout(alDia, 1500);
    else refrescar();
  }
  function refrescar() {
    visto = Date.now();
    pedir(location.href, { headers: { 'X-Callado': '1' } }, { callado: true });
  }
  function escuchar() {
    if (canal) canal.close();
    canal = null;
    clearTimeout(espera);
    if (d.hidden) return;
    canal = new EventSource('/cambios');
    canal.onmessage = function (e) { fallos = 0; ultima = e.data; alDia(); };
    // Si se corta, vuelve sola. Si le dicen que no, hay que insistir a mano.
    canal.onerror = function () {
      if (canal.readyState === 2) espera = setTimeout(escuchar, Math.min(5000 * Math.pow(2, fallos++), 300000));
    };
  }
  // Oculta no gasta. Al volver, además, los «hace 5 minutos» ya no valen.
  d.addEventListener('visibilitychange', function () {
    escuchar();
    if (!d.hidden && Date.now() - visto > 60000 && !ocupado && !aMedias()) refrescar();
  });
  escuchar();

  // --- Fichas que rellenan una fecha: <button data-pon="campo" data-en="minutos|hh:mm+días">
  d.addEventListener('click', function (e) {
    var b = e.target.closest('[data-pon]');
    if (!b) return;
    var t = new Date(), v = b.dataset.en, c = d.getElementById(b.dataset.pon), k = v.split('+');
    if (k.length > 1) { t.setDate(t.getDate() + +k[1]); t.setHours(+k[0].slice(0, 2), +k[0].slice(3), 0, 0); }
    else t = new Date(Math.ceil((+t + v * 60000) / 300000) * 300000);
    var dos = function (n) { return ('0' + n).slice(-2); };
    c.value = t.getFullYear() + '-' + dos(t.getMonth() + 1) + '-' + dos(t.getDate()) + 'T' + dos(t.getHours()) + ':' + dos(t.getMinutes());
  });

  // «/» busca, como en todas partes.
  d.addEventListener('keydown', function (e) {
    if (e.key === 'Escape') menu(false);
    if (e.key !== '/' || e.ctrlKey || e.metaKey || /INPUT|TEXTAREA|SELECT/.test(d.activeElement.tagName) || innerWidth <= 900) return;
    e.preventDefault();
    d.querySelector('.busca input').focus();
  });

  tinta(d.documentElement.dataset.tema);
  cielo();
  avisos();
  senalar();
})();

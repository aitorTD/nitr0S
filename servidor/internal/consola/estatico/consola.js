// Todo funciona sin esto, con formularios y enlaces de siempre. Lo que hace es que marcar,
// añadir o cambiar de día no recargue la página: pide la misma, y cambia lo de en medio.
(function () {
  'use strict';
  var d = document, aqui = location.pathname + location.search, cola = Promise.resolve(), turno = 0, visto = Date.now(), reloj;
  var main = function () { return d.querySelector('main'); };
  if (d.body.classList.contains('entrar')) return;
  history.scrollRestoration = 'manual';

  // --- El tema
  var tinta = function (t) { d.getElementById('tema').textContent = t === 'oscuro' ? 'Tema claro' : 'Tema oscuro'; };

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

  // Lo que apunta la dirección, abierto y a la vista.
  function senalar() {
    var e = location.hash.length > 1 && d.getElementById(decodeURIComponent(location.hash.slice(1)));
    if (!e || !main().contains(e)) return false;
    var x = e.matches('details') ? e : e.querySelector('details');
    if (x) x.open = true;
    e.scrollIntoView({ block: 'center' });
    return true;
  }

  function pintar(html, url, como) {
    var n = new DOMParser().parseFromString(html, 'text/html'), nuevo = n.querySelector('main'), u = new URL(url, location.href);
    if (!nuevo || n.body.classList.contains('entrar')) { location.href = url; return; }
    var y = scrollY, misma = u.pathname === location.pathname, tenia = d.activeElement && main().contains(d.activeElement) && d.activeElement.id;
    if (como.hash) u.hash = como.hash;
    if (como.pon) {
      history.replaceState({ y: y }, '');
      history.pushState(null, '', u);
    } else if (como.envio) history.replaceState(null, '', u);
    aqui = u.pathname + u.search;
    d.title = n.title;
    main().replaceWith(nuevo);
    ['.lado nav', '.abajo', '.arriba'].forEach(function (s) { d.querySelector(s).replaceWith(n.querySelector(s)); });
    // Los guiones que llegan así no se ejecutan solos.
    nuevo.querySelectorAll('script').forEach(function (s) {
      var x = d.createElement('script'); x.textContent = s.textContent; s.replaceWith(x);
    });
    visto = Date.now();
    avisos();
    var foco = nuevo.querySelector('[autofocus]') || tenia && d.getElementById(tenia);
    if (foco) foco.focus({ preventScroll: true });
    else if (!misma) nuevo.focus({ preventScroll: true });
    if (senalar()) return;
    scrollTo(0, como.y !== undefined ? como.y : como.envio || misma ? y : 0);
    var mira = nuevo.querySelector('li.mira');
    if (mira) mira.scrollIntoView({ block: 'nearest' });
  }

  // De uno en uno: marcar tres cosas seguidas son tres cambios, y se pinta el último.
  function pedir(url, opciones, como) {
    var yo = ++turno;
    cola = cola.then(function () {
      if (!como.envio && yo !== turno) return;
      return fetch(url, opciones).then(function (r) {
        return r.text().then(function (t) {
          if (yo !== turno) return;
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
    });
    return cola;
  }
  // Para los guiones de las páginas.
  window.ir = function (url) { pedir(url, {}, { pon: true, hash: new URL(url, location.href).hash }); };

  d.addEventListener('click', function (e) {
    var t = e.target.closest('#tema');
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

  d.addEventListener('submit', function (e) {
    var f = e.target, b = e.submitter;
    if (e.defaultPrevented) return;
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

  // Al volver a la pestaña el aparato puede haber sincronizado. Si hay algo a medio
  // escribir o abierto, no se toca.
  d.addEventListener('visibilitychange', function () {
    if (d.hidden || Date.now() - visto < 60000 || main().querySelector('details[open]')) return;
    var sucio = [].some.call(main().querySelectorAll('input:not([type=hidden]), textarea'), function (i) {
      return i.type === 'checkbox' || i.type === 'radio' ? i.checked !== i.defaultChecked : i.value !== i.defaultValue;
    });
    if (!sucio) pedir(location.href, {}, { callado: true, y: scrollY });
  });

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
  avisos();
  senalar();
})();

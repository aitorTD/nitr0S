// Lo único que hace falta de JavaScript en Docs: copiar órdenes y saber por dónde vas.
document.documentElement.classList.add('js');
const indice = document.querySelector('.indice');
const plegable = indice.querySelector('details');
const rotulo = indice.querySelector('summary span');
const enlaces = [...indice.querySelectorAll('nav a')];
const partes = enlaces.map(a => document.getElementById(a.hash.slice(1)));
const estrecho = matchMedia('(max-width: 860px)');

// En ancho, el índice está siempre abierto; en el teléfono se abre al tocarlo.
const plegar = () => { plegable.open = !estrecho.matches; };
estrecho.addEventListener('change', plegar);
plegar();
enlaces.forEach(a => a.addEventListener('click', () => { if (estrecho.matches) plegable.open = false; }));
addEventListener('keydown', e => {
  if (e.key !== 'Escape' || !estrecho.matches || !plegable.open) return;
  plegable.open = false;
  indice.querySelector('summary').focus();
});

let actual = -1, pedido = false;
function situar() {
  pedido = false;
  const raya = innerHeight * .3;
  let i = 0;
  partes.forEach((p, k) => { if (p.getBoundingClientRect().top <= raya) i = k; });
  if (innerHeight + scrollY >= document.documentElement.scrollHeight - 4) i = partes.length - 1;
  if (i === actual) return;
  actual = i;
  enlaces.forEach((a, k) => k === i ? a.setAttribute('aria-current', 'location') : a.removeAttribute('aria-current'));
  rotulo.textContent = enlaces[i].textContent;
  // Si el índice no cabe entero, la fila marcada se deja ver.
  if (!estrecho.matches && indice.scrollHeight > indice.clientHeight) {
    const a = enlaces[i];
    indice.scrollTop = a.offsetTop - indice.clientHeight / 2;
  }
}
const avisar = () => { if (!pedido) { pedido = true; requestAnimationFrame(situar); } };
addEventListener('scroll', avisar, { passive: true });
addEventListener('resize', avisar);
situar();

const ajustar = () => document.querySelectorAll('.orden-doc pre').forEach(p => {
  // Lo que se desplaza de lado tiene que poder moverse con el teclado.
  if (p.scrollWidth > p.clientWidth) p.tabIndex = 0; else p.removeAttribute('tabindex');
});
document.querySelectorAll('.orden-doc:not(.sin)').forEach(caja => {
  const codigo = caja.querySelector('code'), b = document.createElement('button');
  b.type = 'button';
  b.textContent = 'Copiar';
  b.setAttribute('aria-live', 'polite');
  b.onclick = async () => {
    try { await navigator.clipboard.writeText(codigo.textContent); b.textContent = 'Copiado'; }
    catch { getSelection().selectAllChildren(codigo); b.textContent = 'Seleccionado'; }
    setTimeout(() => { b.textContent = 'Copiar'; }, 1800);
  };
  caja.classList.add('con');
  caja.append(b);
});
ajustar();
addEventListener('resize', ajustar);

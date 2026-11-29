// Trabajador de servicio del aparato.
//
// Está aquí por una razón concreta: que abrir nitr0S desde la pantalla de
// inicio funcione aunque no haya red. El aparato de verdad es offline-first
// —guarda en su tarjeta y sincroniza cuando puede—, y una versión web que se
// quede en blanco sin cobertura no sería el mismo aparato, sería una página
// que lo imita cuando hay wifi.
//
// La regla es corta: el armazón (página, wasm, iconos) se sirve de la caché y
// se refresca por detrás; todo lo que sea datos o identidad va SIEMPRE a la
// red y no se guarda nunca.
const CACHE = 'nitr0s-armazon-v1';
const ARMAZON = [
  '/aparato/',
  '/aparato/aparato.html',
  '/aparato/aparato.wasm',
  '/aparato/manifiesto.json',
  '/aparato/icono-192.png',
  '/aparato/icono-512.png',
  // Las tipografías y el relieve del fondo van en el ARMAZÓN, no en la red.
  // Vienen de Google Fonts y son OFL, así que se pueden empotrar; servidas
  // desde la Pi, la aplicación se ve igual sin cobertura. Cargarlas de un CDN
  // habría roto la única promesa que justifica este trabajador de servicio.
  '/aparato/Inter.woff2',
  '/aparato/JetBrainsMono.woff2',
  '/aparato/PixelifySans.woff2',
  '/aparato/Michroma.woff2',
  '/aparato/SpaceGrotesk.woff2',
  '/aparato/SpaceMono.woff2',
  '/aparato/relieve.jpg',
];

self.addEventListener('install', e => {
  // addAll falla entero si falla uno; aquí interesa lo contrario, porque un
  // icono que no esté no es razón para dejar la app sin armazón en caché.
  e.waitUntil((async () => {
    const c = await caches.open(CACHE);
    await Promise.all(ARMAZON.map(u => c.add(u).catch(() => {})));
    await self.skipWaiting();
  })());
});

self.addEventListener('activate', e => {
  e.waitUntil((async () => {
    for (const k of await caches.keys()) {
      if (k !== CACHE) await caches.delete(k);
    }
    await self.clients.claim();
  })());
});

self.addEventListener('fetch', e => {
  const u = new URL(e.request.url);
  if (e.request.method !== 'GET' || u.origin !== location.origin) return;

  // Datos e identidad: nunca de la caché. Servir operaciones viejas como si
  // fueran de ahora sería mentir sobre el estado de la sincronización, que es
  // justo lo que la pantalla de Estado existe para no hacer.
  if (u.pathname.startsWith('/v1/') || u.pathname === '/aparato/credenciales') return;

  if (!u.pathname.startsWith('/aparato')) return;

  e.respondWith((async () => {
    const c = await caches.open(CACHE);
    const guardado = await c.match(e.request, { ignoreSearch: true });
    const red = fetch(e.request).then(r => {
      // Una redirección a la pantalla de entrada de la consola (sesión
      // caducada) NO se guarda: si se guardara, el armazón quedaría sustituido
      // por un formulario de contraseña y la app no volvería a abrir sola.
      // Se guarda lo que llegue. Que haya cambiado respecto a lo que se está
      // usando lo mira la PÁGINA, no el trabajador: desde aquí el aviso se
      // mandaba mientras la página aún se cargaba, o sea antes de que hubiera
      // nadie escuchando, y se perdía siempre.
      if (r.ok && r.type === 'basic') c.put(e.request, r.clone());
      return r;
    }).catch(() => null);
    if (guardado) { red.catch(() => {}); return guardado; }
    const r = await red;
    if (r) return r;
    return new Response('nitr0S: sin red y sin copia guardada todavía.',
                        { status: 503, headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
  })());
});

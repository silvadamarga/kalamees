/* Kalamees offline helper: always try the network first (so updates arrive at once; no-cache
 * skips the phone's 10-minute HTTP copy, so an old build can't come back after a new one),
 * and fall back to the last copy when there's no signal out on the ice. */
const C = 'kalamees';
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (e) => e.waitUntil(self.clients.claim()));
self.addEventListener('fetch', (e) => {
  if (e.request.method !== 'GET' || new URL(e.request.url).origin !== location.origin) return;
  e.respondWith(fetch(e.request, { cache: 'no-cache' }).then((r) => {
    if (r.ok) { const c = r.clone(); caches.open(C).then((k) => k.put(e.request, c)); }
    return r;
  }).catch(() => caches.match(e.request, { ignoreSearch: true })));
});

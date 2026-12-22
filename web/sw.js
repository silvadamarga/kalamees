/* Kalamees offline helper: always try the network first (so updates arrive at once; no-cache
 * skips the phone's 10-minute HTTP copy, so an old build can't come back after a new one),
 * and fall back to the last copy when there's no signal out on the ice. */
const C = 'kalamees';
const BUILD = '__BUILD__';   /* the newest build: open pages read it here (web/shell.html, update) */
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', (e) => e.waitUntil(self.clients.claim().then(() => { nudge(); })));   /* not waited for: the reload it asks for needs this worker active */
/* Pages from before Dec 22 can't update themselves: a game page that doesn't answer is loaded again. */
async function nudge() {
  const all = await self.clients.matchAll({ type: 'window' });
  await Promise.all(all.filter((c) => /\/(index\.html)?$/.test(new URL(c.url).pathname)).map(async (c) => {
    const ch = new MessageChannel();
    const ok = await new Promise((done) => { ch.port1.onmessage = () => done(true); setTimeout(() => done(false), 3000); c.postMessage('build?', [ch.port2]); });
    if (!ok) await c.navigate(c.url).catch(() => {});
  }));
}
self.addEventListener('fetch', (e) => {
  if (e.request.method !== 'GET' || new URL(e.request.url).origin !== location.origin) return;
  e.respondWith(fetch(e.request, { cache: 'no-cache' }).then((r) => {
    if (r.ok) { const c = r.clone(); caches.open(C).then((k) => k.put(e.request, c)); }
    return r;
  }).catch(() => caches.match(e.request, { ignoreSearch: true })));
});

/* The build picker on the staging pages, top left: every open pull request and main. tools/staging.sh puts it
 * into each build, always from main, so a pull request's branch doesn't need to have it. */
{
  const here = location.pathname.split('/').slice(-2)[0], sel = document.createElement('select');
  sel.setAttribute('aria-label', 'Staging build');
  sel.style.cssText = 'position:fixed;top:max(4px,env(safe-area-inset-top));left:max(4px,env(safe-area-inset-left));z-index:9;width:62px;height:24px;background:#ffd23f;color:#000;font:700 11px system-ui;border:0;border-radius:6px;padding:0 2px';
  const list = () => fetch('../builds.json', { cache: 'no-cache' }).then((r) => r.json()).then((builds) => {
    sel.textContent = '';
    for (const b of builds) {
      const o = new Option((b.num ? '#' + b.num + ' ' : '') + b.title + (b.ok ? '' : ' (build failed)'), b.dir, false, b.dir === here);
      o.disabled = !b.ok; sel.add(o);
    }
    if (!builds.some((b) => b.dir === here)) sel.add(new Option('closed', here, false, true), 0);   /* merged or closed while this page was open */
    if (!sel.isConnected) document.body.appendChild(sel);
  }).catch(() => {});
  sel.addEventListener('change', () => { location.href = '../' + sel.value + '/'; });
  for (const ev of ['keydown', 'keyup']) sel.addEventListener(ev, (e) => e.stopPropagation());   /* choosing is not playing */
  document.addEventListener('visibilitychange', () => { if (!document.hidden) list(); });
  list();
}

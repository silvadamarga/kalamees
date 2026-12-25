/* The build picker on the staging pages, top left: every open pull request and main; and the text of the pull request
 * you are playing: under the game, or over it behind INFO on a phone held sideways, where the page doesn't scroll.
 * tools/staging.sh puts this into each build, always from main, so a pull request's branch doesn't need to have it. */
{
  const here = location.pathname.split('/').slice(-2)[0], land = matchMedia('(orientation: landscape) and (max-height: 540px)');
  const make = (n, text, up) => { const e = document.createElement(n); if (text) e.textContent = text; if (up) up.appendChild(e); return e; };
  make('style', `
.stag{position:fixed;top:max(4px,env(safe-area-inset-top));z-index:9;height:24px;background:#ffd23f;color:#000;font:700 11px system-ui;border:0;border-radius:6px;padding:0 6px}
select.stag{left:max(4px,env(safe-area-inset-left));width:62px;padding:0 2px}
button.stag{right:max(4px,env(safe-area-inset-right))}
#recap{width:100%;max-width:760px;font-size:15px;overflow-wrap:break-word;border-top:1px solid var(--line);padding-top:10px;scroll-margin-top:30px}
#recap h2{font-size:19px;line-height:1.25;margin:6px 0}
#recap .text h1,#recap .text h2,#recap .text h3{display:block;font-size:16px;margin:16px 0 4px}
#recap a{color:inherit}
#recap ul,#recap ol{padding-left:22px}
#recap img{max-width:100%}
#recap table{display:block;overflow-x:auto;border-collapse:collapse}
#recap th,#recap td{border:1px solid var(--line);padding:4px 8px;text-align:left;vertical-align:top}
#recap .warn{background:#ffd23f;color:#000;border-radius:6px;padding:4px 8px}
@media ${land.media}{
#recap{display:none;position:fixed;inset:0;z-index:8;max-width:none;overflow:auto;overscroll-behavior:contain;touch-action:pan-y;background:var(--bg);border:0;padding:34px max(14px,env(safe-area-inset-right)) 24px max(14px,env(safe-area-inset-left))}
#recap.open{display:block}
}`, document.head);

  const sel = make('select'); sel.className = 'stag'; sel.setAttribute('aria-label', 'Staging build');
  const info = make('button', 'INFO'); info.className = 'stag';
  const recap = make('article'); recap.id = 'recap';
  const open = (on) => { recap.classList.toggle('open', on); info.textContent = on && land.matches ? 'PLAY' : 'INFO'; };
  let shown = '';
  function text(b) {
    if (!b || !b.num || shown === JSON.stringify(b)) return;
    const first = !shown; shown = JSON.stringify(b);
    recap.textContent = '';
    const a = make('a', '#' + b.num + ' ' + b.title, make('h2', '', recap)); a.href = b.url;
    if (b.conflict) make('p', 'Has conflicts with main: this build is the branch alone, so newer changes and cheats may be missing.', recap).className = 'warn';
    const t = make('div', '', recap); t.className = 'text'; t.innerHTML = b.html;   /* rendered and cleaned by GitHub */
    for (const l of recap.querySelectorAll('a')) { l.target = '_blank'; l.rel = 'noopener'; }
    if (!first) return;
    document.querySelector('main').appendChild(recap); document.body.appendChild(info);
    const key = 'staging.' + here + '.recap';
    try { if (land.matches && !localStorage.getItem(key)) open(true); localStorage.setItem(key, '1'); } catch (e) {}
  }
  const list = () => fetch('../builds.json', { cache: 'no-cache' }).then((r) => r.json()).then((builds) => {
    sel.textContent = '';
    for (const b of builds) {
      const o = new Option((b.num ? '#' + b.num + ' ' : '') + b.title + (b.ok ? '' : ' (build failed)'), b.dir, false, b.dir === here);
      o.disabled = !b.ok; sel.add(o);
    }
    const mine = builds.find((b) => b.dir === here);
    if (!mine) sel.add(new Option('closed', here, false, true), 0);   /* merged or closed while this page was open */
    if (!sel.isConnected) document.body.appendChild(sel);
    text(mine);
  }).catch(() => {});
  sel.addEventListener('change', () => { location.href = '../' + sel.value + '/'; });
  info.addEventListener('click', () => {
    const cheats = document.getElementById('cheats'); if (cheats && !cheats.hidden) { cheats.hidden = true; open(false); }   /* they cover the text */
    if (land.matches) open(!recap.classList.contains('open')); else recap.scrollIntoView({ behavior: 'smooth' });
    info.blur();
  });
  land.addEventListener('change', () => open(false));
  for (const e of [sel, info, recap]) for (const ev of ['keydown', 'keyup']) e.addEventListener(ev, (x) => x.stopPropagation());   /* choosing and reading is not playing */
  document.addEventListener('visibilitychange', () => { if (!document.hidden) list(); });
  list();
}

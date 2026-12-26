// SPDX-License-Identifier: MIT
// The website's search, its menu on phones, and the Copy buttons.
const find = document.getElementById('find'), hits = document.getElementById('hits'), menu = document.getElementById('menu');
let index, chosen = 0;

async function look() {
  index ??= fetch('search.json').then(r => r.json());
  const entries = await index, words = find.value.toLowerCase().split(/[\s()]+/).filter(Boolean);
  if (!words.length) { hits.hidden = true; return; }
  const found = [];
  for (const [title, url, where, text] of entries) {
    const t = title.toLowerCase(), all = `${t} ${where} ${text}`.toLowerCase();
    if (words.every(w => all.includes(w))) found.push([(where === 'Signal' ? 4 : 0) + (words.every(w => t.includes(w)) ? 0 : 2) + (t.startsWith(words[0]) ? 0 : 1), title, url, where, text]);
  }
  found.sort((a, b) => a[0] - b[0] || a[1].length - b[1].length);
  hits.replaceChildren(...found.slice(0, 12).map(([, title, url, where, text]) => {
    const li = document.createElement('li'), a = document.createElement('a'), s = document.createElement('span');
    a.href = url; a.textContent = title; s.textContent = text ? `${where}: ${text}` : where;
    a.append(s); li.append(a); return li;
  }));
  if (!found.length) { const p = document.createElement('p'); p.textContent = 'Nothing found.'; const li = document.createElement('li'); li.append(p); hits.append(li); }
  hits.hidden = false; choose(0);
}
function choose(n) {
  const all = [...hits.querySelectorAll('a')];
  if (!all.length) return;
  chosen = (n + all.length) % all.length;
  all.forEach((a, i) => a.classList.toggle('on', i === chosen));
  all[chosen].scrollIntoView({block: 'nearest'});
}
find.addEventListener('input', look);
find.addEventListener('focus', look);
find.addEventListener('keydown', e => {
  if (e.key === 'ArrowDown') { e.preventDefault(); choose(chosen + 1); }
  else if (e.key === 'ArrowUp') { e.preventDefault(); choose(chosen - 1); }
  else if (e.key === 'Enter') { hits.querySelector('a.on')?.click(); hits.hidden = true; }
  else if (e.key === 'Escape') { hits.hidden = true; find.blur(); }
});
document.addEventListener('click', e => { if (!e.target.closest('.find') || e.target.closest('#hits a')) hits.hidden = true; });
document.addEventListener('keydown', e => { if (e.key === '/' && !/INPUT|TEXTAREA/.test(document.activeElement.tagName)) { e.preventDefault(); find.focus(); } });

// the list of signals: show the rows that have all the words; the address keeps them, so a filtered list can be passed on
const filter = document.getElementById('filter');
if (filter) {
  const rows = [...document.querySelectorAll('#signals tbody tr')].map(r => [r, r.textContent.toLowerCase()]), count = document.getElementById('count');
  const sift = () => {
    const words = filter.value.toLowerCase().split(/\s+/).filter(Boolean);
    let n = 0;
    for (const [row, text] of rows) { const on = words.every(w => text.includes(w)); row.hidden = !on; n += on; }
    count.textContent = words.length ? `${n.toLocaleString('en')} of ${rows.length.toLocaleString('en')} signals` : `${n.toLocaleString('en')} signals`;
  };
  filter.value = new URLSearchParams(location.search).get('q') ?? '';
  filter.addEventListener('input', () => { sift(); history.replaceState(null, '', filter.value ? '?q=' + encodeURIComponent(filter.value) : location.pathname); });
  if (filter.value) sift();
}

const show = on => { document.body.classList.toggle('menu', on); menu.setAttribute('aria-expanded', on); };
menu.addEventListener('click', () => show(!document.body.classList.contains('menu')));
const side = document.getElementById('side'), current = side.querySelector('[aria-current]');
if (current) side.scrollTop = current.offsetTop - side.clientHeight / 2;

for (const box of document.querySelectorAll('.code:not(.sig)')) {
  const b = document.createElement('button');
  b.className = 'copy'; b.textContent = 'Copy';
  b.onclick = async () => { await navigator.clipboard.writeText(box.querySelector('code').textContent); b.textContent = 'Copied'; setTimeout(() => b.textContent = 'Copy', 1500); };
  box.append(b);
}

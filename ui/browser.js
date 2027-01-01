'use strict';

const $ = id => document.getElementById(id);
const address = $('url');
const search = $('search');
const bridge = window.webkit?.messageHandlers?.bloody || window.chrome?.webview;
const providers = {
  DuckDuckGo: 'https://duckduckgo.com/?q=',
  Google: 'https://www.google.com/search?q=',
  Brave: 'https://search.brave.com/search?q=',
  Bing: 'https://www.bing.com/search?q=',
};
const tabs = new Map();
const closed = [];
let current, panel, sequence = 0, lastTitle, timer;
let prefs = { engine: 'DuckDuckGo', quick: true, art: true, saved: [] };
try {
  const data = JSON.parse(localStorage.getItem('bloody-v1'));
  if (data && Object.hasOwn(providers, data.engine) && Array.isArray(data.saved)) prefs = data;
} catch { /* Memory-only preferences if this platform blocked local storage. */ }

function send(verb, id = 0, value = '') {
  bridge?.postMessage(verb + ' ' + id + ' ' + value);
}

function toast(message) {
  clearTimeout(timer);
  $('toast').textContent = message;
  $('toast').hidden = false;
  timer = setTimeout(() => { $('toast').hidden = true; }, 2500);
}

function save() {
  try {
    localStorage.setItem('bloody-v1', JSON.stringify(prefs));
  } catch {
    toast('Changes will only last for this session');
  }
}

function applyPrefs() {
  $('provider').value = prefs.engine;
  search.placeholder = 'Search ' + prefs.engine + ' or enter an address';
  $('quickToggle').checked = prefs.quick;
  $('quick').hidden = !prefs.quick;
  $('artToggle').checked = prefs.art;
  $('start').classList.toggle('plain', !prefs.art);
}

function label(button, text) {
  button.title = text;
  button.setAttribute('aria-label', text);
}

function updateTab(tab) {
  const button = tab.node.querySelector('.select');
  const title = tab.title || (tab.url ? new URL(tab.url).host : 'New Tab');
  button.querySelector('span').textContent = title;
  button.title = title;
  button.querySelector('img').hidden = !!tab.url;
  button.querySelector('svg').toggleAttribute('hidden', !tab.url);
  tab.node.classList.toggle('loading', tab.loading);
  if (tab !== current) return;

  if (title !== lastTitle) {
    lastTitle = title;
    send('title', 0, title + ' - Bloody Browser');
  }
  $('back').disabled = !tab.back && !panel;
  $('forward').disabled = !tab.forward || !!panel;
  $('reload').disabled = !tab.url || !!panel;
  $('reload').querySelector('use').setAttribute('href', tab.loading ? '#x' : '#refresh');
  label($('reload'), tab.loading ? 'Stop' : 'Reload');
  if (document.activeElement !== address) address.value = tab.url;
  const http = tab.url.startsWith('http:');
  $('protocol').classList.toggle('http', http);
  $('protocol').querySelector('use').setAttribute('href', http ? '#warn' : '#globe');
  $('location').title = http ? 'Unencrypted HTTP connection' : '';
  $('zoom').hidden = tab.zoom === 100;
  $('zoom').textContent = $('reset').textContent = tab.zoom + '%';
  for (const id of ['in', 'out', 'reset']) $(id).disabled = !tab.url;
  const saved = prefs.saved.some(item => item.url === tab.url);
  $('bookmark').disabled = !tab.url;
  $('bookmark').classList.toggle('on', saved);
  label($('bookmark'), saved ? 'Remove bookmark' : 'Bookmark this page');
}

// A blank tab is a record and one button. Only load asks the host for a page view.
function newTab(url = '') {
  const node = $('tab').content.firstElementChild.cloneNode(true);
  const tab = { id: ++sequence, url: '', title: '', loading: false, zoom: 100, draft: '', node };
  node.querySelector('.select').onclick = () => select(tab);
  node.querySelector('.close').onclick = () => closeTab(tab);
  node.onauxclick = e => { if (e.button === 1) closeTab(tab); };
  tabs.set(tab.id, tab);
  $('tabs').appendChild(node);
  select(tab, url);
}

function select(tab, url = '') {
  if (current) {
    current.draft = search.value;
    current.node.classList.remove('active');
    current.node.querySelector('.select').setAttribute('aria-selected', 'false');
  }
  current = tab;
  tab.node.classList.add('active');
  tab.node.querySelector('.select').setAttribute('aria-selected', 'true');
  tab.node.scrollIntoView({ block: 'nearest', inline: 'nearest' });
  search.value = tab.draft;
  if (url) navigate(url);
  else display();
}

function closeTab(tab) {
  if (!tabs.has(tab.id)) return;
  if (tabs.size === 1) return send('quit');
  const order = [...tabs.values()];
  const i = order.indexOf(tab);
  if (tab.url) {
    closed.push(tab.url);
    if (closed.length > 25) closed.shift();
  }
  if (current === tab) select(order[i + 1] || order[i - 1]);
  if (tab.url) send('drop', tab.id);
  tabs.delete(tab.id);
  tab.node.remove();
}

function display(section = null) {
  panel = section;
  const page = current.url && !current.error && !panel;
  $('drawer').hidden = !panel;
  for (const id of ['prefs', 'guide', 'saved']) $(id).hidden = panel !== id;
  $('start').hidden = !!(current.url || panel);
  $('failure').hidden = !!panel || !current.error;
  $('reason').textContent = current.error || '';
  if (panel === 'saved') showBookmarks();
  address.blur();
  address.value = current.url;
  updateTab(current);
  send('show', page ? current.id : 0);
  if (panel) {
    $('drawer').scrollTop = 0;
    $('dismiss').focus();
  } else if (!current.url) search.focus();
  else if (current.error) $('retry').focus();
  else document.activeElement?.blur();
}

function navigate(input) {
  const url = resolveAddress(input, providers[prefs.engine]);
  if (!url) return toast('Check the address or enter a search');
  if (!bridge) return toast('Open Bloody Browser to visit websites');
  Object.assign(current, { url, title: '', draft: '', loading: true, error: null });
  search.value = '';
  send('load', current.id, url);
  display();
}

function bookmark() {
  if (!current.url) return;
  const i = prefs.saved.findIndex(entry => entry.url === current.url);
  if (i < 0) prefs.saved.unshift({ url: current.url, title: current.title });
  else prefs.saved.splice(i, 1);
  toast(i < 0 ? 'Bookmarked' : 'Bookmark removed');
  save();
  updateTab(current);
  if (panel === 'saved') showBookmarks();
}

function showBookmarks() {
  const links = $('links');
  links.replaceChildren();
  if (!prefs.saved.length) links.textContent = 'Click the star in the address bar to save a page here.';
  for (const entry of prefs.saved) {
    const row = document.createElement('div');
    row.className = 'saved-row';
    const button = document.createElement('button');
    const title = document.createElement('span');
    const host = document.createElement('small');
    title.textContent = entry.title || entry.url;
    host.textContent = new URL(entry.url).host;
    button.title = entry.url;
    button.append(title, host);
    button.onclick = () => current.url ? newTab(entry.url) : navigate(entry.url);
    const remove = document.createElement('button');
    remove.appendChild($('dismiss').firstElementChild.cloneNode(true));
    label(remove, 'Remove ' + title.textContent);
    remove.onclick = () => {
      prefs.saved.splice(prefs.saved.indexOf(entry), 1);
      save();
      showBookmarks();
      updateTab(current);
    };
    row.append(button, remove);
    links.appendChild(row);
  }
}

function command(key) {
  const tab = current;
  switch (key) {
    case 'new': newTab(); break;
    case 'close': closeTab(tab); break;
    case 'restore': if (closed.length) newTab(closed.pop()); break;
    case 'location':
      send('focus');
      address.focus();
      address.select();
      break;
    case 'escape':
      if (panel || document.activeElement === address) display();
      else if (tab.loading) send('stop', tab.id);
      else if (!tab.url) search.value = '';
      break;
    case 'back': case 'forward':
      if (panel) display();
      else if (tab[key]) {
        if (tab.error) { tab.error = null; display(); }
        send(key, tab.id);
      }
      break;
    case 'reload':
      if (tab.error) navigate(tab.url);
      else if (tab.url) send(tab.loading ? 'stop' : 'reload', tab.id);
      break;
    case 'next': case 'prev': {
      const order = [...tabs.values()];
      const offset = key === 'next' ? 1 : -1;
      select(order[(order.indexOf(tab) + offset + order.length) % order.length]);
      break;
    }
    case 'in': case 'out': case 'reset':
      if (!tab.url) break;
      tab.zoom = key === 'reset' ? 100 : Math.min(300, Math.max(30, tab.zoom + (key === 'in' ? 10 : -10)));
      send('zoom', tab.id, tab.zoom / 100);
      updateTab(tab);
      break;
    case 'bookmark': bookmark(); break;
    case 'quit': send('quit'); break;
    default:
      if (/^[1-9]$/.test(key)) {
        const index = key === '9' ? tabs.size : Number(key);
        if (index <= tabs.size) select([...tabs.values()][index - 1]);
      }
  }
}

window.receive = event => {
  if (event.type === 'key') return command(event.key);
  if (event.type === 'open') return navigate(event.url);
  const tab = tabs.get(event.id);
  if (!tab) return;
  if (event.type === 'popup') {
    if (/^https?:\/\//i.test(event.url) && resolveAddress(event.url)) newTab(event.url);
    return;
  }
  if (event.type === 'error') {
    tab.loading = false;
    tab.error = event.message || 'Check the address and try again.';
    if (tab === current) display();
  }
  if (event.type === 'state') {
    if (/^https?:\/\//i.test(event.url)) {
      try { tab.url = new URL(event.url).href; } catch { return; }
    }
    tab.title = (event.title || '').replace(/[\x00-\x1f\u202a-\u202e\u2066-\u2069]/g, '').slice(0, 180);
    tab.loading = !tab.error && !!event.loading;
    tab.back = event.back;
    tab.forward = event.forward;
  }
  updateTab(tab);
};

for (const id of ['back', 'forward', 'reload', 'new', 'bookmark', 'in', 'out', 'reset']) {
  $(id).onclick = () => command(id);
}
for (const [id, section] of Object.entries({ settingsButton: 'prefs', bookmarks: 'saved', keys: 'guide', help: 'guide' })) {
  $(id).onclick = () => display(panel === section ? null : section);
}
$('home').onclick = () => current.url ? newTab() : display();
$('dismiss').onclick = () => display();
$('zoom').onclick = () => command('reset');
$('retry').onclick = () => navigate(current.url);
$('go').onclick = () => navigate(search.value);
$('tabs').onwheel = event => { if (event.deltaY) $('tabs').scrollLeft += event.deltaY; };
for (const item of document.querySelectorAll('[data-link]')) item.onclick = () => navigate(item.dataset.link);
for (const field of [address, search]) {
  field.onkeydown = event => {
    if (event.key === 'Enter' && !event.isComposing) {
      event.preventDefault();
      navigate(field.value);
    }
  };
}
address.onfocus = () => address.select();
address.onblur = () => { address.value = current.url; };
for (const id of ['provider', 'quickToggle', 'artToggle']) {
  $(id).onchange = () => {
    prefs.engine = $('provider').value;
    prefs.quick = $('quickToggle').checked;
    prefs.art = $('artToggle').checked;
    save();
    applyPrefs();
  };
}

const mac = /Mac/.test(navigator.platform);
document.addEventListener('keydown', event => {
  if (event.defaultPrevented || event.isComposing) return;
  const k = event.key.toLowerCase();
  let action;
  if (event.ctrlKey && k === 'tab') action = event.shiftKey ? 'prev' : 'next';
  else if (event.altKey) action = { arrowleft: 'back', arrowright: 'forward' }[k];
  else if (mac ? event.metaKey : event.ctrlKey) {
    action = { t: event.shiftKey ? 'restore' : 'new', l: 'location', w: 'close', d: 'bookmark',
      r: 'reload', '+': 'in', '=': 'in', '-': 'out', 0: 'reset', q: 'quit' }[k];
    if (/^[1-9]$/.test(k)) action = k;
  } else action = { f5: 'reload', escape: 'escape' }[k];
  if (action) { event.preventDefault(); command(action); }
});

for (const [text, key] of [
  ['Focus address', 'Ctrl L'], ['New tab', 'Ctrl T'], ['Close tab', 'Ctrl W'],
  ['Reopen closed page', 'Ctrl Shift T'], ['Next / previous tab', 'Ctrl (Shift) Tab'],
  ['Go to tab', 'Ctrl 1 to 9'], ['Back / forward', 'Alt ← / →'], ['Reload', 'Ctrl R'],
  ['Toggle bookmark', 'Ctrl D'], ['Zoom in / out / reset', 'Ctrl + / - / 0'],
]) {
  const row = document.createElement('div');
  row.className = 'row';
  const hint = document.createElement('kbd');
  hint.textContent = mac && !key.includes('Tab') ? key.replace('Ctrl', 'Cmd').replace('Alt', 'Option') : key;
  row.append(text, hint);
  $('shortcuts').appendChild(row);
}

applyPrefs();
newTab();
send('ready');

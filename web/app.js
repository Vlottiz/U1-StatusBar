const $ = id => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const send = (url, body) => fetch(url, { method: 'POST', body: body === undefined ? undefined : typeof body === 'string' ? body : JSON.stringify(body) });
const post = o => send('/api/config', o);
const get = async u => (await fetch(u)).json();
let C, EF = [], ST = [], S = {}, mode = 'follow';

function toast(t) { const e = $('toast'); e.textContent = t; e.hidden = false; clearTimeout(toast.t); toast.t = setTimeout(() => e.hidden = true, 1800); }
const fill = r => r.style.setProperty('--v', (r.value - r.min) / (r.max - r.min) * 100 + '%');
document.addEventListener('input', e => { if (e.target.type === 'range') fill(e.target); });

// Changes show on the bar at once and are written to its memory when you stop fiddling.
let liveT, saveT, pend = {};
function push(o) {
  Object.assign(pend, o);
  clearTimeout(liveT); liveT = setTimeout(() => post(Object.assign({ live: 1 }, pend)).catch(() => {}), 80);
  clearTimeout(saveT); saveT = setTimeout(async () => { const p = pend; pend = {}; let ok = false; try { ok = (await post(p)).ok; } catch (e) {} toast(ok ? 'Saved' : 'Could not save'); }, 1500);
}

/* ---------- effect gallery, used on the Effects tab and in the editor ---------- */
function gallery(root, current, onpick) {
  FX.drop(root); root.textContent = '';
  const chips = el('div', 'chips'), grid = el('div', 'fx'), groups = ['All', ...new Set(EF.filter(e => e.on).map(e => e.group))], tiles = [];
  EF.forEach((e, i) => {
    if (!e.on) return;
    const b = el('button'), c = el('canvas', 'mini'); b.append(c, el('span', '', e.name)); b.title = e.name + (e.flashy ? ' (flashes fast)' : ''); b._g = e.group; b._i = i;
    FX.strip(c, { effect: i, c1: e.c1, c2: e.c2, speed: 50 });
    b.onclick = () => { root.mark(i); onpick({ effect: i, c1: e.c1, c2: e.c2, speed: 50, bright: 100 }); };
    grid.append(b); tiles.push(b);
  });
  groups.forEach((g, k) => { const b = el('button', k ? '' : 'on', g); b.onclick = () => { chips.querySelectorAll('button').forEach(x => x.classList.toggle('on', x === b)); tiles.forEach(t => t.hidden = k > 0 && t._g !== g); }; chips.append(b); });
  root.mark = i => tiles.forEach(t => t.classList.toggle('on', t._i === i));
  root.append(chips, grid); root.mark(current);
}

/* ---------- editor sheet ---------- */
let back;
function edit(title, look, opt, onchange) {
  let cur = Object.assign({}, look); back = document.activeElement;
  $('stitle').textContent = title; $('sheet').hidden = false; document.body.style.overflow = 'hidden';
  const strip = FX.strip($('sprev'), cur, { fast: 1, inputs: opt.inputs });
  const fire = () => { strip.look = cur; onchange(Object.assign({}, cur)); };
  function tune() {
    const t = $('stune'), e = EF[cur.effect]; t.textContent = '';
    if (opt.step) { const l = el('label', 'sw wide', 'Show this step on the bar'), i = el('input'); i.type = 'checkbox'; i.checked = stepOn(opt.step); i.onchange = () => { C.steps = (i.checked ? C.steps | 1 << opt.step : C.steps & ~(1 << opt.step)) >>> 0; push({ steps: C.steps }); }; l.append(i, el('i')); t.append(l); }
    const color = (k, name) => { const l = el('label', '', name), i = el('input'); i.type = 'color'; i.value = '#' + cur[k]; i.oninput = () => { cur[k] = i.value.slice(1).toUpperCase(); fire(); }; l.append(i); return l; };
    const range = (k, name) => { const l = el('label', '', name + ' '), b = el('b', '', cur[k] + '%'), i = el('input'); i.type = 'range'; i.min = 1; i.max = 100; i.value = cur[k]; fill(i); i.oninput = () => { cur[k] = +i.value; b.textContent = i.value + '%'; fire(); }; l.append(b, i); return l; };
    if (e.colours > 0) t.append(color('c1', e.colours > 1 ? 'Colour 1' : 'Colour'));
    if (e.colours > 1) t.append(color('c2', 'Colour 2'));
    t.append(range('speed', 'Speed'), range('bright', 'Brightness'));
    const sw = el('label', 'sw', 'React to sound'), c = el('input'); c.type = 'checkbox'; c.checked = !!cur.react; c.onchange = () => { cur.react = c.checked; fire(); }; sw.append(c, el('i')); t.append(sw);
    if (opt.band) { const l = el('label', '', 'Follows the music'), s = el('select'); ['Nothing', 'Bass (drums)', 'Mids (instruments)', 'Highs (cymbals)'].forEach((n, k) => { const o = el('option', '', n); o.value = k; s.append(o); }); s.value = cur.band || 0; s.onchange = () => { cur.band = +s.value; fire(); }; l.append(s); t.append(l); }
  }
  tune(); gallery($('sgal'), cur.effect, l => { cur = Object.assign(cur, l); tune(); fire(); });
  $('sheet').firstElementChild.scrollTop = 0; $('sdone').focus();
}
function closeSheet() { if ($('sheet').hidden) return; $('sheet').hidden = true; document.body.style.overflow = ''; FX.drop($('sheet')); cards(); if (back && back.isConnected) back.focus(); }
$('sdone').onclick = closeSheet;
$('sheet').onclick = e => { if (e.target === $('sheet')) closeSheet(); };
addEventListener('keydown', e => { if (e.key === 'Escape') closeSheet(); });

/* ---------- lights ---------- */
const lines = { Offline: 'Printer is off or out of reach', Idle: 'Printer is on, nothing to do', Heating: 'Warming up before a print', Printing: 'Print is running', Paused: 'Waiting for you', Complete: 'Print just finished', Error: 'Something went wrong',
  Homing: 'Finding its zero position', 'Bed leveling': 'Checking the plate and measuring the bed', 'Nozzle cleaning': 'Wiping the nozzle', 'Loading filament': 'Feeding, priming or refilling', 'Unloading filament': 'Pulling filament back out', Calibrating: 'Flow, nozzle offset or vibration', 'Tool change': '5 seconds after each switch while printing', 'First layer': 'Until layer 2 starts', 'Almost done': 'The last 5% of the print', 'Out of filament': 'Paused because a spool ran out', Cancelled: 'The first minute after you cancel', 'Cooling down': 'Bed or nozzle still too hot to touch' };
const ANIMS = ['Meet in the middle', 'Double blink', 'Sweep', 'Sparkle', 'Ripple', 'Just fade'];
let split0 = 0;
function splitCard(root) {
  const P = C.split, b = el('div', 'card splitcard'), c = el('canvas', 'mini'), cap = el('p', 'small muted'), g = el('div', 'three');
  b.append(el('h2', '', 'Split bar'), el('p', 'small muted', 'Shows two temperatures at once while your printer warms up.'), c, cap);
  FX.strip(c, C.states[3], { fast: 1, inputs: () => ({ live: 2, progress: .42 }), split: now => {
    if (!split0) split0 = now; const t = (now - split0) / 1000 % 18.5;
    const w = t < 6.5 ? 'Print starts: nozzle on the left, bed on the right' : t < 9.3 ? 'Both at temperature' : t < 11.5 ? 'Printing' : t < 16.5 ? 'Tool change: nozzle on the left, print on the right' : 'Printing again';
    if (cap.textContent !== w) cap.textContent = w; return { nozzle: P.nozzle, bed: P.bed, ready: P.ready, anim: P.anim, centre: P.centre, t };
  } });
  const save = () => push({ split: P });
  const color = (k, name) => { const l = el('label', '', name), i = el('input'); i.type = 'color'; i.value = '#' + P[k]; i.oninput = () => { P[k] = i.value.slice(1).toUpperCase(); save(); }; l.append(i); return l; };
  g.append(color('nozzle', 'Nozzle'), color('bed', 'Bed'), color('ready', 'Ready'));
  const al = el('label', '', 'When both are at temperature'), s = el('select'); ANIMS.forEach((n, k) => { const o = el('option', '', n); o.value = k; s.append(o); }); s.value = P.anim;
  s.onchange = () => { P.anim = +s.value; split0 = performance.now() + 1000 - 5200; save(); }; al.append(s);
  const fl = el('label', '', 'Temperatures fill'), fs = el('select'); ['Left to right', 'From the centre of each half'].forEach((n, k) => { const o = el('option', '', n); o.value = k; fs.append(o); }); fs.value = P.centre ? 1 : 0;
  fs.onchange = () => { P.centre = fs.value === '1'; split0 = performance.now() + 1000; save(); }; fl.append(fs);
  const sw = (k, name) => { const l = el('label', 'sw', name), i = el('input'); i.type = 'checkbox'; i.checked = P[k]; i.onchange = () => { P[k] = i.checked; save(); cards(); }; l.append(i, el('i')); return l; };
  const play = el('button', '', 'Play it on the bar'); play.onclick = async () => { split0 = performance.now() + 1000; const r = await send('/api/split'); if (!r.ok) toast('Could not play it'); };
  b.append(g, al, fl, sw('start', 'Split when a print starts'), sw('tool', 'Split during a tool change'));
  if (P.tool) b.append(sw('pre', 'Split early, while the next nozzle warms up'));
  b.append(play); root.append(b);
}
const BASE = 7, stepOn = k => k < BASE || (C.steps >>> k & 1) === 1;
function cards() {
  const root = $('cards'); FX.drop(root); root.textContent = '';
  const card = (name, line, look, opt, onchange) => {
    const b = el('button', 'card state'), r = el('div', 'row'), c = el('canvas', 'mini'); r.append(el('h3', '', name), el('span', 'tag push', 'Now')); r.lastChild.hidden = true;
    if (opt.step && !stepOn(opt.step)) { r.append(el('span', 'tag off push', 'Off')); b.classList.add('off'); }
    b.append(r, c, el('span', '', EF[look.effect].name), el('span', 'small muted', line)); b._s = name; root.append(b);
    FX.strip(c, look, { inputs: opt.inputs }); b.onclick = () => edit(name, look, opt, onchange);
  };
  if (mode === 'follow') C.states.forEach((l, k) => { if (k === BASE) { splitCard(root); const h = el('div', 'steps'); h.append(el('h2', '', 'Print steps'), el('p', 'small muted', 'These take over for as long as the step lasts. Open one to change it or switch it off.')); root.append(h); } card(ST[k], ST[k] === 'Heating' && C.split.start ? 'When you preheat by hand. A print uses the split bar.' : ST[k] === 'Tool change' && C.split.tool ? 'Replaced by the split bar' : lines[ST[k]] || '', l, { inputs: t => ST[k] === 'Heating' ? { live: 1, heat: Math.min(1, (t % 9000) / 7500) } : ST[k] === 'Printing' ? { live: 2 } : ST[k] === 'Almost done' ? { live: 2, progress: .95 + (t % 9000) / 180000 } : ST[k] === 'Cooling down' ? { live: 1, heat: 1 - (t % 12000) / 12000 } : {}, step: k >= BASE ? k : 0 }, n => { C.states[k] = n; send('/api/preview', n); push({ states: C.states }); }); });
  else if (mode === 'one') card('Always on', 'Same light whatever the printer does', C.manualLook, {}, n => { C.manualLook = n; push({ manual: true, triple: false, manualLook: n }); });
  else ['Left', 'Middle', 'Right'].forEach((n, k) => card(n, ['Follows nothing', 'Follows the bass', 'Follows the mids', 'Follows the highs'][C.tripleLooks[k].band || 0], C.tripleLooks[k], { band: true }, l => { C.tripleLooks[k] = l; push({ manual: true, triple: true, tripleLooks: C.tripleLooks }); }));
  $('mode').querySelectorAll('button').forEach(b => b.classList.toggle('on', b.dataset.m === mode)); $('rand').hidden = mode !== 'three'; $('follow').classList.toggle('primary', mode === 'follow');
  now();
}
function now() { document.querySelectorAll('.state').forEach(b => { const on = mode === 'follow' && b._s === (S.shown || S.state); b.classList.toggle('now', on); b.querySelector('.tag').hidden = !on; }); }
function setMode(m) { mode = m; C.manual = m !== 'follow'; if (m !== 'follow') C.triple = m === 'three'; push(m === 'follow' ? { manual: false } : { manual: true, triple: m === 'three' }); cards(); title(); }
$('mode').onclick = e => { if (e.target.dataset.m) setMode(e.target.dataset.m); };
$('rand').onclick = () => {
  const ok = EF.map((e, i) => i).filter(i => EF[i].on && !['Off', 'Solid', 'Progress bar', 'Sound reactive', 'Live band'].includes(EF[i].name)), p = [];
  while (p.length < 3 && ok.length) p.push(ok.splice(Math.random() * ok.length | 0, 1)[0]);
  C.tripleLooks = p.map((i, k) => ({ effect: i, c1: EF[i].c1, c2: EF[i].c2, speed: 50, bright: 100, react: false, band: C.tripleLooks[k].band || 0 }));
  push({ manual: true, triple: true, tripleLooks: C.tripleLooks }); cards(); title();
};
$('follow').onclick = () => { setMode('follow'); $('gallery').mark(-1); };
$('on').onchange = () => { C.on = $('on').checked; push({ on: C.on }); };
$('master').oninput = () => { $('masterv').textContent = $('master').value + '%'; push({ master: +$('master').value }); };
$('demo').onclick = async () => { S.demo = S.demo ? '' : '...'; await send('/api/demo', { on: !!S.demo, ms: 4000 }); title(); };

/* ---------- live view ---------- */
const lit = $('lit').getContext('2d'), halo = $('halo').getContext('2d');
let busy = false;
async function frame() {
  if (busy || document.hidden) return; busy = true;
  try {
    const s = await (await fetch('/api/frame')).text(), n = s.length / 6 | 0, a = new Uint8Array(n * 3);
    for (let i = 0; i < n * 3; i++) a[i] = 255 * Math.pow(parseInt(s.substr(i * 2, 2), 16) / 255, 1 / 1.8);   // undo the correction made for the LEDs, or it looks too dark on a screen
    if (n) { FX.paint(lit, a); FX.paint(halo, a); }
  } catch (e) {}
  busy = false;
}
function title() {
  const p = S.link && S.state === 'Printing' ? ' ' + Math.round(S.progress * 100) + '%' : S.state === 'Heating' && S.split !== 1 ? ' ' + Math.round(S.heat * 100) + '%' : '';
  const three = mode === 'three' && C.triple, pc = x => Math.round((x || 0) * 100) + '%';
  $('title').textContent = S.demo ? 'Playing them all' : S.ap && !C.manual ? 'Waiting for Wi-Fi' : S.printer || S.ap ? (ST.indexOf(S.shown) >= BASE ? S.shown + (S.state === 'Printing' ? p : '') : S.state + p) : 'Looking for your printer';
  const look = C.manual ? C.manualLook : C.states[Math.max(0, ST.indexOf(S.shown || S.state))];
  $('sub').textContent = S.demo ? S.demo : S.order && !C.manual ? S.order + ', asked for by the G-code' : S.ap && !C.manual ? 'Pick "One effect" to use it without Wi-Fi' : three ? 'Split in three' : EF[look.effect].name + (C.manual ? ', always on' : '');
  if (S.split === 1) $('sub').textContent = 'Nozzle ' + pc(S.nozzle) + ', bed ' + pc(S.bed);
  if (S.split === 2) $('sub').textContent = 'Nozzle warming up, ' + pc(S.nozzle);
  if (S.split === 3) $('sub').textContent = 'Both at temperature';
  if (C.night.on && !S.demo) $('sub').textContent = 'Night mode' + (C.night.auto && S.clock >= 0 ? ' until ' + nice(C.night.to) : '') + (C.night.mode === 0 ? ', ' + $('sub').textContent : '');
  $('demo').textContent = S.demo ? 'Stop' : 'Play them all'; $('demo').classList.toggle('primary', !!S.demo);
  $('dot').className = S.link ? 'ok' : 'wait'; $('dot').title = S.link ? 'Connected to the printer' : 'Not connected to a printer';
  $('apnote').hidden = !S.ap; $('ver').textContent = S.fw; now();
}
async function status() {
  try { S = await get('/api/status'); if (!pend.night && S.night !== undefined) { C.night.on = S.night; } if (!$('nightcard').contains(document.activeElement) || document.activeElement.type === 'checkbox') night(); title(); $('plink').textContent = S.link ? 'Connected on port ' + S.port : S.why || ''; $('plink').className = 'small ' + (S.link ? 'good' : 'bad');
    if (S.port && S.port !== C.printerPort) { const f = $('printerPort'); if (+f.value === C.printerPort) f.value = S.port; C.printerPort = S.port; }
    if (S.printer && !C.printerHost) { const c = await get('/api/config'); C.printerHost = c.printerHost; C.printerPort = c.printerPort; if ($('savebar').hidden) fields(); toast('Found your printer'); } } catch (e) { $('title').textContent = 'Connecting'; $('sub').textContent = 'The bar is not answering'; $('dot').className = ''; $('dot').title = 'The bar is not answering'; }
  setTimeout(status, 2000);
}

/* ---------- tabs ---------- */
function view() {
  const v = ['lights', 'effects', 'music', 'setup'].includes(location.hash.slice(1)) ? location.hash.slice(1) : 'lights';
  document.querySelectorAll('.view').forEach(x => x.classList.toggle('on', x.id === 'v-' + v));
  $('nav').querySelectorAll('button').forEach(b => b.classList.toggle('on', b.dataset.v === v));
  $('hero').hidden = v === 'setup';
}
$('nav').onclick = e => { if (e.target.dataset.v) { location.hash = e.target.dataset.v; scrollTo(0, 0); } };
$('gowifi').onclick = () => { location.hash = 'setup'; setTimeout(() => $('wscan').click(), 50); };
addEventListener('hashchange', view);

/* ---------- setup ---------- */
const NUM = ['printerPort', 'hold', 'offMin', 'mic', 'leds', 'order', 'power'], TXT = ['ssid', 'host', 'printerHost'];
function fields() {
  NUM.concat(TXT).forEach(k => $(k).value = C[k]); $('litn').value = C.lit; $('reverse').value = C.reverse ? 1 : 0; $('pass').value = ''; $('hostv').textContent = C.host; $('micv').textContent = C.mic + '%';
  $('on').checked = C.on; $('master').value = C.master; $('masterv').textContent = C.master + '%'; ['volv', 'vol', 'sensv', 'sens'].forEach((k, i, a) => { if (!(i % 2)) $(k).textContent = $(a[i + 1]).value + '%'; });
  night(); document.querySelectorAll('input[type=range]').forEach(fill); $('savebar').hidden = true;
}
/* ---------- night mode ---------- */
const hhmm = m => String(m / 60 | 0).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
const nice = m => new Date(2020, 0, 1, m / 60 | 0, m % 60).toLocaleTimeString([], { hour: 'numeric', minute: '2-digit' });
function night() {
  const N = C.night; $('non').checked = N.on; $('nauto').checked = N.auto; $('nfrom').value = hhmm(N.from); $('nto').value = hhmm(N.to); $('nmode').value = N.mode; $('nbright').value = N.bright; $('nbv').textContent = N.bright + '%'; $('nglow').value = '#' + N.glow; $('nalert').checked = N.alert;
  $('ntimes').hidden = !N.auto; $('ngl').hidden = N.mode !== 1; $('nbl').hidden = N.mode === 2 && !N.alert; $('nal').hidden = N.mode === 0; fill($('nbright'));
  $('moon').classList.toggle('primary', N.on); $('moon').setAttribute('aria-pressed', N.on);
  $('nclock').hidden = !N.auto; $('nclock').textContent = S.clock >= 0 ? 'The bar\'s clock says ' + nice(S.clock) + '. ' + (N.from === N.to ? 'Pick two different times.' : N.on ? 'Night mode ends at ' + nice(N.to) + '.' : 'Night mode starts at ' + nice(N.from) + '.') : 'The bar gets the time from your printer.';
}
const setNight = o => { Object.assign(C.night, o); push({ night: Object.assign({}, pend.night, o) }); night(); };
$('moon').onclick = () => { setNight({ on: !C.night.on }); title(); };
$('non').onchange = () => { setNight({ on: $('non').checked }); title(); };
$('nauto').onchange = () => setNight({ auto: $('nauto').checked });
for (const [id, k] of [['nfrom', 'from'], ['nto', 'to']]) $(id).onchange = () => { const v = $(id).value.split(':'); if (v.length > 1) setNight({ [k]: v[0] * 60 + +v[1] }); };
$('nmode').onchange = () => setNight({ mode: +$('nmode').value }); $('nbright').oninput = () => setNight({ bright: +$('nbright').value });
$('nglow').oninput = () => setNight({ glow: $('nglow').value.slice(1).toUpperCase() }); $('nalert').onchange = () => setNight({ alert: $('nalert').checked });
// The time zone as a rule the bar understands, so it changes its clock in spring and autumn without this page.
function zoneRule(zone, year) {
  const f = new Intl.DateTimeFormat('en-US', { timeZone: zone, hourCycle: 'h23', year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric' });
  const off = t => { const p = {}; f.formatToParts(t).forEach(x => p[x.type] = +x.value); return Math.round((Date.UTC(p.year, p.month - 1, p.day, p.hour, p.minute) - Math.floor(t / 6e4) * 6e4) / 6e4); };
  const txt = m => { const a = Math.abs(m); return (m < 0 ? '-' : '') + (a / 60 | 0) + (a % 60 ? ':' + String(a % 60).padStart(2, '0') : ''); };
  const shifts = y => { const r = []; let a = Date.UTC(y, 0, 1); const end = Date.UTC(y + 1, 0, 1); while (a < end) { let b = Math.min(a + 7 * 864e5, end), was = off(a); if (off(b) !== was) { let lo = a, hi = b; while (hi - lo > 6e4) { const m = Math.floor((lo + hi) / 12e4) * 6e4; if (off(m) === was) lo = m; else hi = m; } r.push({ was, to: off(hi), d: new Date(hi + was * 6e4) }); } a = b; } return r; };
  const now = off(Date.UTC(year, 6, 1)), S1 = shifts(year);
  if (S1.length !== 2) return 'STD' + txt(-off(Date.now()));
  const rule = up => { const all = [0, 1, 2, 3, 4, 5].map(k => shifts(year + k).find(x => (x.to > x.was) === up)).filter(Boolean).map(x => x.d), d = all[0]; if (all.length < 6) return null;
    const last = all.every(x => x.getUTCDate() + 7 > new Date(Date.UTC(x.getUTCFullYear(), x.getUTCMonth() + 1, 0)).getUTCDate()), w = last ? 5 : Math.ceil(d.getUTCDate() / 7);
    if (!all.every(x => x.getUTCMonth() === d.getUTCMonth() && x.getUTCDay() === d.getUTCDay() && (last || Math.ceil(x.getUTCDate() / 7) === w))) return null;
    return 'M' + (d.getUTCMonth() + 1) + '.' + w + '.' + d.getUTCDay() + '/' + txt(d.getUTCHours() * 60 + d.getUTCMinutes()); };
  const std = Math.min(S1[0].was, S1[0].to), dst = Math.max(S1[0].was, S1[0].to), a = rule(true), b = rule(false);
  return a && b ? 'STD' + txt(-std) + 'DST' + txt(-dst) + ',' + a + ',' + b : 'STD' + txt(-off(Date.now()));
}
async function clock() { try { const d = new Date(), tz = zoneRule(Intl.DateTimeFormat().resolvedOptions().timeZone, d.getFullYear()); if ((await send('/api/time', { t: Math.round(d / 1000), tz })).ok) C.tz = tz; } catch (e) {} }
$('v-setup').addEventListener('input', e => { if (e.target.type === 'file' || e.target.closest('#nightcard') || e.target.closest('#bakcard')) return; $('savebar').hidden = false; $('micv').textContent = $('mic').value + '%'; });
$('save').onclick = async () => {
  const b = { lit: +$('litn').value, reverse: $('reverse').value === '1', save: 1 };
  NUM.forEach(k => b[k] = +$(k).value); TXT.forEach(k => b[k] = k === 'ssid' ? $(k).value : $(k).value.trim()); if ($('pass').value) b.pass = $('pass').value; else if (b.ssid !== C.ssid) b.pass = '';
  const move = b.ssid !== C.ssid ||  b.pass !== undefined || b.host !== C.host;
  Object.keys(b).forEach(k => { if (k !== 'save' && k !== 'pass' && b[k] === C[k]) delete b[k]; });
  let r; try { r = await post(b); } catch (e) { return toast('The bar is not answering'); }
  if (!r.ok) return toast(r.status === 400 ? 'Printer IP must be on your own network' : 'Could not save');
  Object.assign(C, b); delete C.pass; FX.n = C.leds; fields(); toast(move ? 'Restarting. Join your home Wi-Fi, then open http://' + C.host + '.local' : 'Saved'); if (move) clearTimeout(toast.t);
};
async function poll(url, button, label, box, row, done, none) {
  if (button.disabled) return; button.disabled = true; button.textContent = 'Looking...'; box.textContent = '';
  try { await send(url);
    for (let i = 0; i < 90; i++) { await new Promise(r => setTimeout(r, 1000)); let s; try { s = await get(url); } catch (e) { continue; } if (s.progress) button.textContent = 'Looking... ' + Math.round(s.progress * 100) + '%'; if (done(s)) { box.textContent = ''; const seen = new Set(); s.list.forEach(x => { const b = row(x); if (b && !seen.has(b._k)) { seen.add(b._k); box.append(b); } }); if (!seen.size) box.append(el('p', 'small muted', none)); break; } }
  } catch (e) { toast('The bar is not answering'); }
  button.disabled = false; button.textContent = label;
}
$('wscan').onclick = () => poll('/api/wifi', $('wscan'), 'Find networks', $('wlist'), x => { if (!x.ssid) return; const b = el('button', '', x.ssid); b._k = x.ssid; b.append(el('span', 'small muted', (x.rssi > -60 ? 'Strong' : x.rssi > -75 ? 'Good' : 'Weak') + (x.open ? ', open' : ''))); b.onclick = () => { $('ssid').value = x.ssid; $('savebar').hidden = false; $('pass').focus(); }; return b; }, s => !s.busy, 'No networks found. The bar only sees 2.4 GHz Wi-Fi.');
$('pscan').onclick = () => S.ap ? toast('Join your Wi-Fi first') : poll('/api/scan', $('pscan'), 'Find printers', $('plist'), x => { const b = el('button', '', x.name); b._k = x.ip; b.append(el('span', 'small muted', x.ip + ':' + x.port)); b.onclick = async () => { const r = await post({ printerHost: x.ip, printerPort: x.port }); if (r.ok) { C.printerHost = $('printerHost').value = x.ip; C.printerPort = $('printerPort').value = x.port; } toast(r.ok ? 'Printer set' : 'Could not save'); }; return b; }, s => s.state === 2, 'No printers found. Type its IP address below.');
$('host').oninput = () => $('hostv').textContent = $('host').value;
$('reboot').onclick = async () => { await send('/api/reboot'); toast('Restarting'); };
const sure = on => { $('sure').hidden = !on; $('defaults').hidden = on; };
$('defaults').onclick = () => sure(true); $('sureno').onclick = () => sure(false);
$('sureyes').onclick = async () => { clearTimeout(liveT); clearTimeout(saveT); pend = {}; const ok = (await send('/api/defaults')).ok; toast(ok ? 'Back to defaults' : 'Could not reset'); if (ok) await load(); sure(false); };
/* ---------- backup ---------- */
// Everything the bar tells about its settings, except what belongs to this one bar and network. Wi-Fi must never change by loading a file.
const KEEP = ['ssid', 'pass', 'hasPass', 'host', 'printerName', 'tz'];
let bakup;
$('bak').onclick = async () => {
  try {
    const c = await get('/api/config'), d = new Date(), day = d.getFullYear() + '-' + String(d.getMonth() + 1).padStart(2, '0') + '-' + String(d.getDate()).padStart(2, '0');
    KEEP.forEach(k => delete c[k]); delete c.night.on;
    const a = el('a'); a.href = URL.createObjectURL(new Blob([JSON.stringify({ app: 'Pulsar', kind: 'backup', fw: S.fw, saved: d.toISOString(), settings: c }, null, 1)], { type: 'application/json' }));
    a.download = 'pulsar-backup-' + day + '.json'; document.body.append(a); a.click(); a.remove(); setTimeout(() => URL.revokeObjectURL(a.href), 10000); toast('Backup saved');
  } catch (e) { toast('The bar is not answering'); }
};
const bakAsk = on => { $('baksure').hidden = !on; $('bakrow').hidden = on; };
$('unbak').onclick = () => $('bakfile').click(); $('bakno').onclick = () => bakAsk(false);
$('bakfile').onchange = async () => {
  const f = $('bakfile').files[0]; if (!f) return; $('bakfile').value = '';
  try {
    const j = f.size < 65536 ? JSON.parse(await f.text()) : 0, s = j && j.app === 'Pulsar' && j.kind === 'backup' && j.settings;
    if (!s || !Array.isArray(s.states) || !s.states.length) throw 0;
    bakup = {}; Object.keys(s).forEach(k => { if (k in C && !KEEP.includes(k) && s[k] !== null) bakup[k] = s[k]; }); if (bakup.night) delete bakup.night.on;
    if (C.printerHost) { delete bakup.printerHost; delete bakup.printerPort; }      // the address in an old file may be out of date
    const d = new Date(j.saved); $('bakq').textContent = 'Load the backup' + (isNaN(d) ? '' : ' from ' + d.toLocaleDateString([], { day: 'numeric', month: 'long', year: 'numeric' })) + '? It replaces your current settings. Wi-Fi' + (C.printerHost ? ' and printer stay.' : ' stays.'); bakAsk(true);
  } catch (e) { toast('That is not a Pulsar backup'); }
};
$('bakyes').onclick = async () => {
  clearTimeout(liveT); clearTimeout(saveT); pend = {};
  let ok = false; try { ok = (await post(bakup)).ok; if (ok) await load(); } catch (e) {}
  toast(ok ? 'Backup loaded' : 'Could not load it'); bakAsk(false);
};
$('fw').onclick = () => $('fwfile').click();
$('fwfile').onchange = () => {
  const f = $('fwfile').files[0]; if (!f) return; $('fwfile').value = '';
  const say = t => { $('fws').hidden = false; $('fws').textContent = t; }, x = new XMLHttpRequest(), d = new FormData(); d.append('fw', f);
  $('fwm').hidden = false; $('fw').disabled = true; say('Sending ' + f.name + '. Keep it plugged in.');
  x.upload.onprogress = e => $('fwm').firstElementChild.style.width = e.loaded / e.total * 100 + '%';
  x.onload = () => { $('fw').disabled = false; if (x.status !== 200) return say('Not installed: ' + x.responseText); say('Installed. This page reloads in 15 seconds.'); setTimeout(() => location.reload(), 15000); };
  x.onerror = () => { $('fw').disabled = false; say('The connection dropped. If the page still works, nothing changed: try again.'); }; x.open('POST', '/ota'); x.send(d);
};

/* ---------- music ---------- */
let ctx, an, gain, bins, last = 0, flying = false, sent = 0, wasTri = false;
const pk = [1, 1, 1], lw = [0, 0, 0], lv = [0, 0, 0], R = [[40, 250], [250, 2500], [2500, 10000]];
const song = f => { if (!f) return; $('audio').src = URL.createObjectURL(f); $('songname').textContent = f.name; };
$('pick').onclick = () => $('song').click(); $('song').onchange = () => song($('song').files[0]);
document.body.ondragover = e => e.preventDefault(); document.body.ondrop = e => { e.preventDefault(); const f = e.dataTransfer.files[0]; if (f && f.type.startsWith('audio')) { song(f); location.hash = 'music'; } };
const volume = () => { $('volv').textContent = $('vol').value + '%'; if (gain) gain.gain.value = $('vol').value / 100; }; $('vol').oninput = volume;
$('sens').oninput = () => $('sensv').textContent = $('sens').value + '%';
['mc1', 'mc2'].forEach(k => $(k).oninput = () => sent = 0);
$('audio').onplay = () => {
  if (!ctx) { ctx = new (window.AudioContext || window.webkitAudioContext)(); an = ctx.createAnalyser(); an.fftSize = 2048; an.smoothingTimeConstant = .45; const src = ctx.createMediaElementSource($('audio')); gain = ctx.createGain(); src.connect(an); src.connect(gain); gain.connect(ctx.destination); bins = new Uint8Array(an.frequencyBinCount); volume(); }
  ctx.resume(); sent = 0;
};
function look() {
  if ($('tri').checked) { if (!wasTri) { wasTri = true; C.tripleLooks = C.tripleLooks.map((l, k) => Object.assign({}, l, { band: k + 1 })); C.manual = C.triple = true; mode = 'three'; push({ manual: true, triple: true, tripleLooks: C.tripleLooks }); cards(); } return; }
  wasTri = false; const i = EF.findIndex(e => e.name === 'Live band'); if (i > 0) send('/api/preview', { effect: i, c1: $('mc1').value.slice(1), c2: $('mc2').value.slice(1), speed: 50, bright: 100 }).catch(() => {});
}
function listen() {
  const a = $('audio');
  if (!ctx || a.paused || a.ended) { for (let k = 0; k < 3; k++) if (lv[k] > .001) $('m' + k).style.width = (lv[k] *= .8) * 100 + '%'; return; }
  an.getByteFrequencyData(bins); const hz = ctx.sampleRate / an.fftSize, s = $('sens').value / 100;
  for (let k = 0; k < 3; k++) {
    const lo = Math.max(1, Math.round(R[k][0] / hz)), hi = Math.min(bins.length - 1, Math.round(R[k][1] / hz)); let t = 0; for (let i = lo; i <= hi; i++) t += bins[i];
    const v = t / (hi - lo + 1); pk[k] = Math.max(v, pk[k] * .997); lw[k] = v < lw[k] ? v : lw[k] + (v - lw[k]) * .002;
    lv[k] = Math.min(1, Math.pow(Math.max(0, (v - lw[k]) / (pk[k] - lw[k] + 10)), 1.3) * s); $('m' + k).style.width = lv[k] * 100 + '%';
  }
  const t = performance.now(); if (t - sent > 4000 || !sent) { sent = t; look(); }
  if (t - last > 33 && !flying) { last = t; flying = true; send('/api/bands', lv.map(x => Math.round(x * 255)).join(',')).catch(() => {}).finally(() => flying = false); }
}

/* ---------- start ---------- */
async function load() {
  C = await get('/api/config'); mode = C.manual ? (C.triple ? 'three' : 'one') : 'follow'; FX.n = C.leds; fields(); cards();
  clock();
  gallery($('gallery'), C.manual && !C.triple ? C.manualLook.effect : -1, l => { C.on = true; $('on').checked = true; C.manual = true; C.triple = false; C.manualLook = Object.assign({}, C.manualLook, l); mode = 'one'; push({ on: true, manual: true, triple: false, manualLook: C.manualLook }); cards(); title(); });
}
(async function start() {
  view();
  try {
    const m = await get('/api/meta'); ST = m.states; EF = m.effects.map(e => ({ name: e[0], group: e[1], c1: e[2], c2: e[3], colours: e[4], flashy: e[5], on: e[6] }));
    await load();
  } catch (e) { $('sub').textContent = 'The bar is not answering'; return setTimeout(start, 2000); }
  status(); setInterval(frame, 70); setInterval(listen, 33);
  try { FX.start(await (await fetch('/fx.wasm?v=' + EF.length)).arrayBuffer()); } catch (e) {}
})();

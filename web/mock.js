// Stand-in for the bar, so the page can be tried without one: open build/demo.html
{
  const wasm = Uint8Array.from(atob('{{WASM}}'), c => c.charCodeAt(0)), meta = {{META}};
  const L = (n, c1, c2, speed, bright) => { const i = meta.effects.findIndex(e => e[0] === n), e = meta.effects[i]; return { effect: i, c1: c1 || e[2], c2: c2 || e[3], speed: speed || 50, bright: bright || 100, react: false, band: 0 }; };
  const cfg = { on: true, master: 70, reverse: true, leds: 27, lit: 0, order: 0, power: 550, manual: false, hold: 120, offMin: 0, mic: 50, triple: false, ssid: 'Home', host: 'pulsar', printerHost: '192.168.1.50', printerPort: 7125, hasPass: true, tz: '', night: { on: false, auto: false, from: 1320, to: 420, mode: 0, bright: 15, glow: 'FF6A20', alert: true }, split: { start: true, tool: true, pre: true, centre: false, anim: 0, nozzle: 'FF7020', bed: '40A0FF', ready: '50FF90' },
    manualLook: L('Orbit'), tripleLooks: [L('Campfire'), L('Aurora'), L('Comet')],
    states: [L('Twinkling stars', 0, 0, 30, 50), L('Orbit', 0, 0, 30, 70), L('Heat-up'), L('Layer by layer'), L('Breathing', 'FF8000'), L('Hyperspace jump'), L('Red alert'), L('Homing'), L('Bed probe'), L('Nozzle wipe'), L('Filament in'), L('Filament out'), L('Sonar', 'B090FF', '080014'), L('Tool swap'), L('Layer by layer', '8090FF', 'FFD060', 35), L('Progress bar', '60FF90', '004020', 70), L('Flashing', 'FF6000', '100400', 25), L('Breathing', 'FF2040', '000000', 40, 80), L('Heat-up', '2040FF', 'FF3010', 25, 60)], steps: ~(1 << 15) >>> 0 };
  let splitAt = 0;
  let demo = 0, demoT = 0, preview = null, prevT = 0, t0 = performance.now(), last = 0;
  const eng = { ok: 0 }, S = {};
  WebAssembly.instantiate(wasm).then(({ instance }) => { eng.w = instance.exports; eng.w._initialize(); eng.ok = 1; });
  const draw = (slot, l, n, now, dt, live, u) => { eng.w.inputs(live, u, u, .4, .4, .4, .4); eng.w.set(slot, l.effect, parseInt(l.c1, 16), parseInt(l.c2, 16), l.speed, now); eng.w.draw(slot, n, now, dt); return [...new Uint8Array(eng.w.memory.buffer, eng.w.pixels(), n * 3)].map(v => v * l.bright / 100); };
  const frame = () => {
    if (!eng.ok) return '';
    const now = Math.round(performance.now()) + 1000, dt = Math.min(.1, (now - last) / 1000); last = now; const u = S.progress || 0, n = cfg.leds; let px;
    const st = (now - splitAt) / 1000, sc = cfg.split, h = x => parseInt(x, 16);
    if (splitAt && st < 18) { const l = cfg.states[3]; eng.w.inputs(2, u, u, 0, 0, 0, 0); eng.w.set(9, l.effect, h(l.c1), h(l.c2), l.speed, now); eng.w.split(9, n, now, dt, h(sc.nozzle), h(sc.bed), h(sc.ready), sc.anim, st, sc.centre ? 1 : 0); px = [...new Uint8Array(eng.w.memory.buffer, eng.w.pixels(), n * 3)]; }
    else if (demo) { if (now - demoT > 4000) { demoT = now; do demo = (demo + 1) % meta.effects.length; while (demo < 2); } const e = meta.effects[demo]; px = draw(0, { effect: demo, c1: e[2], c2: e[3], speed: 50, bright: 100 }, n, now, dt, 0, .4); }
    else if (preview && now < prevT) px = draw(0, preview, n, now, dt, 0, .4);
    else if (cfg.manual && cfg.triple) { const z = n / 3 | 0; px = [].concat(...[z, z, n - 2 * z].map((m, k) => draw(k + 1, cfg.tripleLooks[k], m, now, dt, 0, u))); }
    else px = draw(0, cfg.manual ? cfg.manualLook : cfg.states[3], n, now, dt, 2, u);
    const nt = cfg.night, calm = nt.on && !demo && !(preview && now < prevT) && !(splitAt && st < 18); if (calm && nt.mode === 1) for (let i = 0; i < px.length; i++) px[i] = parseInt(nt.glow.substr(i % 3 * 2, 2), 16);
    const bright = calm ? nt.mode === 2 ? 0 : Math.min(nt.bright, cfg.master) : cfg.master;
    return px.map(v => Math.round(255 * Math.pow(v / 255 * (cfg.on ? bright / 100 : 0), 1.8)).toString(16).padStart(2, '0')).join('');
  };
  const real = window.fetch;
  window.fetch = async (url, o = {}) => {
    const p = String(url).split('?')[0], J = x => new Response(JSON.stringify(x)), body = o.body && o.body[0] === '{' ? JSON.parse(o.body) : {}, isPost = o.method === 'POST';
    if (p === '/fx.wasm') return new Response(wasm);
    if (!p.startsWith('/api/')) return real(url, o);
    if (p === '/api/meta') return J(meta);
    if (p === '/api/config') { if (isPost) { if (body.manual !== undefined || body.states || body.manualLook) demo = 0; if (body.manual !== undefined) preview = null; if (body.night) { const o = cfg.night, n = body.night = Object.assign({}, o, body.night), d = new Date(), m = d.getHours() * 60 + d.getMinutes(); if (n.auto && (!o.auto || n.from !== o.from || n.to !== o.to)) n.on = n.from <= n.to ? m >= n.from && m < n.to : m >= n.from || m < n.to; } delete body.live; delete body.save; Object.assign(cfg, structuredClone(body)); return new Response('ok'); } return J(cfg); }
    if (p === '/api/preview') { demo = 0; preview = Object.assign({ speed: 50, bright: 100 }, body); prevT = performance.now() + 13000; return new Response('ok'); }
    if (p === '/api/split') { demo = 0; preview = null; splitAt = performance.now() + 1000; return new Response('ok'); }
    if (p === '/api/demo') { demo = body.on ? 1 : 0; demoT = 0; return new Response('ok'); }
    if (p === '/api/frame') return new Response(frame());
    if (p === '/api/status') { S.progress = (.42 + (performance.now() - t0) / 240000) % 1; return J({ state: 'Printing', shown: 'Printing', link: true, progress: S.progress, heat: 1, demo: demo ? meta.effects[demo][0] : '', ap: false, printer: true, night: cfg.night.on, clock: new Date().getHours() * 60 + new Date().getMinutes(), port: 7125, why: '', fw: 'preview' }); }
    if (p === '/api/scan') return isPost ? new Response('ok') : J({ state: 2, list: [{ ip: '192.168.1.50', name: 'Snapmaker U1', port: 7125 }] });
    if (p === '/api/wifi') return isPost ? new Response('ok') : J({ busy: false, list: [{ ssid: 'Home', rssi: -52 }, { ssid: 'Garage', rssi: -71 }] });
    return new Response('ok');
  };
}

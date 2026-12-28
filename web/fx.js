// Runs the bar's real effect code (fx.wasm) in the browser and paints it on small canvases.
const FX = {
  ok: false, w: null, n: 27, strips: new Set(), 
  async start(bytes) {
    try {
      const { instance } = await WebAssembly.instantiate(bytes);
      this.w = instance.exports; this.w._initialize(); this.w.seed((Math.random() * 1e9) | 0);
      this.px = this.w.pixels(); this.ok = true; requestAnimationFrame(t => this.tick(t));
    } catch (e) { console.warn('previews are off', e); }
  },
  // A strip is a canvas one pixel high, one pixel per light. The browser's own smoothing does the diffuser.
  strip(canvas, look, opt = {}) {
    const used = new Set([...this.strips].map(s => s.slot)); let slot = 0; while (used.has(slot)) slot++;
    const s = { canvas, slot: slot % 256, look, seen: true, last: 0, opt, ctx: canvas.getContext('2d') };
    canvas.width = this.n; canvas.height = 1; canvas._strip = s;
    this.strips.add(s);
    if (this.io) { s.seen = false; this.io.observe(canvas); }
    return s;
  },
  io: 'IntersectionObserver' in window ? new IntersectionObserver(es => es.forEach(e => { if (e.target._strip) e.target._strip.seen = e.isIntersecting; }), { rootMargin: '60px' }) : null,
  drop(root) { for (const s of [...this.strips]) if (root.contains(s.canvas)) { this.strips.delete(s); if (this.io) this.io.unobserve(s.canvas); } },
  // made-up music, so sound effects have something to react to in a preview
  beat(t) {
    const b = t / 1000 * 2, f = b % 1, h = (b * 4) % 1;
    const bass = Math.exp(-f * 5) * (Math.floor(b) % 4 === 3 ? .6 : 1), mid = .35 + .3 * Math.sin(b * 1.7) + .2 * Math.sin(b * 5.1), high = Math.exp(-h * 6) * .8;
    return { bass, mid: Math.max(0, mid), high, sound: Math.min(1, bass * .7 + mid * .4) };
  },
  render(s, now, dt, inp) {
    const l = s.look, w = this.w;
    w.inputs(inp.live, inp.progress, inp.heat, inp.sound, inp.bass, inp.mid, inp.high);
    w.set(s.slot, l.effect, parseInt(l.c1, 16) || 0, parseInt(l.c2, 16) || 0, l.speed || 50, now);
    if (s.opt.split) { const p = s.opt.split(now), h = x => parseInt(x, 16) || 0; w.split(s.slot, this.n, now, dt, h(p.nozzle), h(p.bed), h(p.ready), p.anim, p.t, p.centre ? 1 : 0); }
    else w.draw(s.slot, this.n, now, dt);
    return new Uint8Array(w.memory.buffer, this.px, this.n * 3);
  },
  paint(ctx, rgb, k = 1) {
    const n = rgb.length / 3; if (ctx.canvas.width !== n) ctx.canvas.width = n;
    const d = ctx.createImageData(n, 1);
    for (let i = 0; i < n; i++) { d.data[i * 4] = rgb[i * 3] * k; d.data[i * 4 + 1] = rgb[i * 3 + 1] * k; d.data[i * 4 + 2] = rgb[i * 3 + 2] * k; d.data[i * 4 + 3] = 255; }
    ctx.putImageData(d, 0, 0);
  },
  tick(t) {
    requestAnimationFrame(x => this.tick(x));
    if (document.hidden) return;
    const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
    const now = Math.round(performance.now()) + 1000, beat = this.beat(now);
    for (const s of this.strips) {
      if (!s.seen || now - s.last < (still ? 1500 : s.opt.fast ? 15 : 32)) continue;
      const dt = Math.min(.1, (now - s.last) / 1000); s.last = now;
      const u = (now % 14000) / 14000;                                            // previews of effects that follow a print: run through one
      const inp = Object.assign({ live: 0, progress: Math.min(1, u * 1.15), heat: 0 }, beat, s.opt.inputs ? s.opt.inputs(now) : {});
      const rgb = this.render(s, now, dt, inp);
      const k = (s.look.bright || 100) / 100 * (s.look.react ? .2 + .8 * inp.sound : 1);
      this.paint(s.ctx, rgb, k); if (s.opt.glow) this.paint(s.opt.glow, rgb, k);
      if (s.opt.on) s.opt.on(rgb);
    }
  }
};

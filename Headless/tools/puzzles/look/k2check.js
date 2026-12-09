(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const ids = await fetch('index15.json').then(r => r.json()).then(a => a.map(x => x.id));
  const out = { puzzles: 0, k2: 0, visibleHidden: [], totals: {} };
  for (const id of ids) {
    location.hash = id;
    const t0 = performance.now();
    while (__pz() !== id && performance.now() - t0 < 20000) await sleep(50);
    await sleep(100);
    const s = S(); out.puzzles++;
    const tot = [];
    for (const o of s.options) {
      const u = s.units.find(q => q.id === o.id);
      if (!u) continue;
      for (const d of o.danger || []) {
        for (const k of d[2]) if (k[0] === 2) {
          out.k2++;
          const e = s.units.find(q => q.owner === k[1] && (q.engineId != null ? q.engineId === k[2] : q.id === k[2]));
          if (e && __known0(e)) out.visibleHidden.push([id, o.id, d[0], d[1], e.type, e.x, e.y]);
        }
        tot.push(__dz0(u, d[0], d[1]));
      }
    }
    out.totals[id] = tot;
  }
  out.visibleHidden = out.visibleHidden.slice(0, 20);
  return JSON.stringify(out);
})()

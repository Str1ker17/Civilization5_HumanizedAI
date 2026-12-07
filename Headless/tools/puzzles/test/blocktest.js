const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3).flatMap(a => fs.statSync(a).isDirectory() ? fs.readdirSync(a).filter(n => n.endsWith('.json')).sort().map(n => path.join(a, n)) : [a]);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civBlock = pz => {
    st.pz = pz; st.g = buildGeo(pz);
    const s = S(), [tx, ty] = s.target, tk = key(tx, ty);
    const s0 = initialState();
    const city = s.cities.find(c => c.x === tx && c.y === ty);
    if (!city || s0.cityOwner.get(tk) === s.player || s0.cityHp.get(tk) * 4 > city.maxhp) return null;
    const occ = (x, y, f) => s.units.some(o => !s0.dead.has(o.id) && !o.civilian && s0.pos.get(o.id)[0] === x && s0.pos.get(o.id)[1] === y && f(o));
    const wall = [];
    for (let d = 0; d < 6; d++) { const q = neighbor(tx, ty, d); if (q && !q.mtn && !/COAST|OCEAN/.test(q.ter) && !occ(q.x, q.y, o => !ours(o))) wall.push(q); }
    const freeWall = wall.filter(q => !occ(q.x, q.y, o => ours(o)));
    const melee = s.units.filter(u => ours(u) && !u.civilian && !u.ranged && u.canatk && !u.defonly && !u.sea && opt(u.id) && !s0.dead.has(u.id));
    let res = 'no melee';
    const rank = { 'no melee': 0, 'far': 1, 'no free wall': 2, 'blocked by own': 3, 'adjacent': 4, 'reachable': 5 };
    const up = k => { if (rank[k] > rank[res]) res = k; };
    for (const u of melee) {
      const p = s0.pos.get(u.id);
      if (hexDistance(p[0], p[1], tx, ty) === 1) { up('adjacent'); continue; }
      if (spots(u, s0).some(q => hexDistance(q.x, q.y, tx, ty) === 1)) { up('reachable'); continue; }
      if (!freeWall.length) { up('no free wall'); continue; }
      const r = reach(u, s0);
      let blocked = false;
      for (const [i] of r) {
        const q = st.g.list[i];
        if (q.x === p[0] && q.y === p[1]) continue;
        if (!occ(q.x, q.y, o => ours(o) && o.id !== u.id)) continue;
        if (hexDistance(q.x, q.y, tx, ty) === 1 || freeWall.some(w => hexDistance(w.x, w.y, q.x, q.y) === 1)) { blocked = true; break; }
      }
      up(blocked ? 'blocked by own' : 'far');
    }
    return { res, hp: s0.cityHp.get(tk), max: city.maxhp, wall: wall.length, free: freeWall.length };
  };
`;
code = code.replace('  window.civRulesCheck =', hook + '\n  window.civRulesCheck =');
const stub = () => {};
const ctx = new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : k === 'getImageData' ? () => ({ data: new Uint8ClampedArray(4) }) : () => {}, set: () => true });
const el = () => ({ textContent: '', hidden: false, className: '', value: '', style: {}, dataset: {}, classList: { toggle() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, append() {}, getContext: () => ctx, getBoundingClientRect: () => ({ left: 0, top: 0, width: 900, height: 900 }), clientWidth: 900 });
const els = {};
const sandbox = { console, Math, JSON, Promise, Map, Set, Array, Object, Number, String, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent, DOMMatrix: function () {},
  document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el(), addEventListener() {} },
  localStorage: { getItem: () => null, setItem() {} }, location: { hash: '' },
  fetch: async () => ({ json: async () => ({ rects: {}, maps: { terrain: {}, feature: {}, improvement: {}, unit: {} } }) }),
  Image: function () { this.decode = async () => {}; } };
sandbox.window = sandbox; sandbox.window.addEventListener = () => {}; sandbox.devicePixelRatio = 1;
sandbox.matchMedia = () => ({ matches: false });
vm.createContext(sandbox);
vm.runInContext(code, sandbox);
const cnt = {}, games = {};
for (const f of files) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  let r = null;
  try { r = sandbox.window.civBlock(pz); } catch (e) { r = { res: 'error ' + e.message.slice(0, 60) }; }
  if (!r) continue;
  cnt[r.res] = (cnt[r.res] || 0) + 1;
  (games[r.res] = games[r.res] || new Set()).add(pz.game);
  if (process.env.SHOW && r.res === process.env.SHOW) console.log(path.basename(f), JSON.stringify(r));
}
console.log("positions " + JSON.stringify(cnt) + " games " + JSON.stringify(Object.fromEntries(Object.entries(games).map(([k, v]) => [k, v.size]))));

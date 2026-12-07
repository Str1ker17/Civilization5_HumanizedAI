const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civT = pz => { st.pz = pz; st.g = buildGeo(pz); return { initialState, apply, attacks, spots, unitById, opt, ggAt, S, isGeneral, danger }; };
  window.civRoom = pz => {
    st.pz = pz; st.g = buildGeo(pz);
    const s = S(), [tx, ty] = s.target, tk = key(tx, ty);
    const s0 = initialState();
    const hp0 = s0.cityHp.get(tk);
    const adj = (x, y) => hexDistance(x, y, tx, ty) === 1;
    const capturers = s.units.filter(u => ours(u) && !u.civilian && !u.ranged && opt(u.id));
    const captureFrom = (state) => {
      for (const u of capturers) {
        if (state.attacked.has(u.id) || state.moves.get(u.id) <= 0) continue;
        const here = state.pos.get(u.id);
        const tries = [{ x: here[0], y: here[1], left: state.moves.get(u.id), stay: true }].concat(spots(u, state));
        for (const sp of tries) {
          if (!adj(sp.x, sp.y) || sp.left <= 0) continue;
          const st2 = sp.stay ? state : (() => { const c = cloneState(state); apply(c, { t: 'move', unit: u.id, from: here, to: [sp.x, sp.y], movesLeft: sp.left }); return c; })();
          const hit = attacks(u, st2).find(k => k.tx === tx && k.ty === ty && k.capture);
          if (hit) return { unit: u.type, hp: state.hp.get(u.id), from: here, via: [sp.x, sp.y], dealt: hit.dealt, taken: hit.taken };
        }
      }
      return null;
    };
    const direct = captureFrom(s0);
    let room = null;
    if (!direct) {
      for (const o of s.units) {
        if (!ours(o) || o.civilian || !adj(s0.pos.get(o.id)[0], s0.pos.get(o.id)[1])) continue;
        for (const sp of spots(o, s0)) {
          if (adj(sp.x, sp.y) && capturers.indexOf(o) < 0) continue;
          const c = cloneState(s0);
          apply(c, { t: 'move', unit: o.id, from: s0.pos.get(o.id), to: [sp.x, sp.y], movesLeft: sp.left });
          const cap = captureFrom(c);
          if (cap && cap.unit !== o.type + '#') { room = Object.assign({ moved: o.type, mfrom: s0.pos.get(o.id), mto: [sp.x, sp.y] }, cap); break; }
        }
        if (room) break;
      }
    }
    return { hp: hp0, owner: s0.cityOwner.get(tk), direct, room };
  };
  function cloneState(a) { return { pos: new Map([...a.pos].map(([k, v]) => [k, v.slice()])), hp: new Map(a.hp), moves: new Map(a.moves), dead: new Set(a.dead), attacked: new Set(a.attacked), held: new Set(a.held), holdKind: new Map(a.holdKind), cityHp: new Map(a.cityHp), cityOwner: new Map(a.cityOwner), hurt: new Set(a.hurt) }; }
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
vm.createContext(sandbox);
vm.runInContext(code, sandbox);
for (const f of files) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  const T = sandbox.civT(pz);
  const s0 = T.initialState();
  const gens = T.S().units.filter(u => u.owner === T.S().player && T.isGeneral(u));
  for (const u of T.S().units.filter(u => u.owner === T.S().player && !u.civilian && T.opt(u.id))) {
    const a0 = T.attacks(u, s0);
    if (!T.ggAt(u, s0, u.x, u.y)) continue;
    const st1 = T.initialState();
    for (const g of gens) { const far = T.spots(g, st1).sort((p, q) => Math.hypot(q.x - u.x, q.y - u.y) - Math.hypot(p.x - u.x, p.y - u.y))[0]; T.apply(st1, { t: 'move', unit: g.id, from: [g.x, g.y], to: [far.x, far.y], movesLeft: far.left }); }
    const a1 = T.attacks(u, st1);
    const d0 = T.danger(u, s0, u.x, u.y), d1 = T.danger(u, st1, u.x, u.y);
    console.log(path.basename(f, '.json'), u.type, 'gg here', T.ggAt(u, s0, u.x, u.y), '-> after moving generals away', T.ggAt(u, st1, u.x, u.y), '| attack', a0.map(k => k.dealt + '/' + k.taken + ' att ' + k.att).join(' '), '->', a1.map(k => k.dealt + '/' + k.taken + ' att ' + k.att).join(' '), '| danger', d0 && d0.total, '->', d1 && d1.total);
  }
}

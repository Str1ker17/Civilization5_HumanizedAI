const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civT = pz => { st.pz = pz; st.g = buildGeo(pz); return { initialState, apply, attacks, spots, unitById, opt, ggAt, S, isGeneral, danger, swapWith, stateAfter, describe }; };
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
try {
for (const f of files) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  const T = sandbox.civT(pz);
  const s0 = T.initialState();
  const w = T.S().units.find(u => u.owner === T.S().player && u.type === 'UNIT_WARRIOR');
  for (const [x, y] of [[44, 22], [43, 21], [45, 22], [43, 19]]) {
    const sw = T.swapWith(w, s0, { x, y });
    console.log('warrior 44:21 swap with', x + ':' + y, sw ? (sw.other.type + ' left ' + sw.left + '/' + sw.otherLeft) : 'no');
  }
  const sw = T.swapWith(w, s0, { x: 44, y: 22 });
  const a = { t: 'swap', unit: w.id, type: w.type, other: sw.other.id, otherType: sw.other.type, from: [44, 21], to: [44, 22], movesLeft: sw.left, otherLeft: sw.otherLeft };
  const st1 = T.stateAfter([a]);
  console.log('after swap warrior at', st1.pos.get(w.id).join(':'), 'archer at', st1.pos.get(sw.other.id).join(':'), '|', T.describe(a));
  const atk = T.attacks(w, st1).map(k => k.tx + ':' + k.ty + ' ' + k.dealt + '/' + k.taken + (k.capture ? ' capture' : ''));
  console.log('warrior attacks after swap', atk);
}
} catch (err) { console.log('ERR', err.stack); }

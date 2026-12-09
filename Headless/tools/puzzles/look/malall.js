const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civMalAll = pz => { st.pz = pz; st.g = buildGeo(pz); st.view = "mine"; st.plan = []; const s0 = initialState(); const out = []; for (const u of S().units.filter(q => ours(q) && !q.civilian && opt(q.id))) { const k = attacks(u, s0)[0]; if (!k) continue; const pos = s0.pos.get(u.id); const plan = [{ t: "attack", unit: u.id, type: u.type, from: pos.slice(), to: pos.slice(), target: [k.tx, k.ty], dealt: k.dealt, taken: k.taken, capture: k.capture }]; const s = stateAfter(plan); if (s.dead.has(u.id) || k.capture) continue; out.push([u.type.replace("UNIT_", ""), u.mal ? 1 : 0, u.ranged ? "R" : "M", s.moves.get(u.id), canMove(u, s), spots(u, s).filter(q => q.left >= 0).length]); } return out; };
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
  for (const r of sandbox.civMalAll(pz)) console.log(r.join(" "));
}

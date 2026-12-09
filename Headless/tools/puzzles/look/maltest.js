const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civMal = (pz, plan) => { st.pz = pz; st.g = buildGeo(pz); st.view = "mine"; st.plan = plan; const s = stateAfter(plan); const u = unitById(270336); const sp = spots(u, s); const back = sp.find(q => q.x === 40 && q.y === 27); const mv = back ? { t: "move", unit: u.id, from: [40, 25], to: [40, 27], movesLeft: back.left } : null; const hold = { t: "hold", kind: "stand", unit: u.id, type: u.type, from: [40, 25], to: [40, 25], target: null }; const s2 = stateAfter(plan.concat([hold])); return { inNext: nextList(s).some(c => c.id === u.id), holdOk: sameAction(hold, s), inNextAfterHold: nextList(s2).some(c => c.id === u.id), moves: s.moves.get(u.id), attacked: s.attacked.has(u.id), canMove: canMove(u, s), spots: sp.length, back: back && back.left, sameAction: mv && sameAction(mv, s), attacksAgain: attacks(u, s).length }; };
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
  console.log(JSON.stringify(sandbox.civMal(pz, JSON.parse(process.env.PLAN))));
}

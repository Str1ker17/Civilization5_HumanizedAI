const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civTip = (pz, uid, x, y) => { st.pz = pz; st.g = buildGeo(pz); st.view = "mine"; st.hist = []; const u = S().units.find(q => q.id === uid || q.engineId === uid); st.sel = u.id; let out = null; el("tip").replaceChildren = (...ds) => { out = ds.map(d => d.textContent + (d.style.color ? " [" + d.style.color + "]" : "")); }; eventPlot = () => ({ p: st.g.plots.get(key(x, y)), x: 0, y: 0 }); draw = () => {}; onMove({}); return [u.type, u.x + ":" + u.y, out]; };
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
  console.log(JSON.stringify(sandbox.civTip(pz, 303118, 17, 21)));
}

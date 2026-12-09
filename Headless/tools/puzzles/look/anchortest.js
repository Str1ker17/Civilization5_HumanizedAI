const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const hook = `
  window.civAnchor = () => { st.packs = [{ num: 13, name: "Пак 13", items: [{ id: "a" }, { id: "b" }] }, { num: 14, name: "Пак 14", items: [{ id: "c" }, { id: "b" }] }]; st.pack = 1; st.index = st.packs[1].items; const loaded = []; loadPuzzle = id => loaded.push(id); const out = { b: anchorOf("b"), a: anchorOf("a"), c: anchorOf("c"), x: anchorOf("zz") }; location.hash = "#puzzle_13.2"; route(); out.p13_2 = [loaded.pop(), st.pack]; location.hash = "#puzzle_14.1"; route(); out.p14_1 = [loaded.pop(), st.pack]; let rep = null; location.replace = h => { rep = h; }; location.hash = "#a"; route(); out.oldA = rep; location.hash = "#puzzle_99.1"; route(); out.bad = [loaded.pop(), st.pack]; return out; };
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
console.log(JSON.stringify(sandbox.civAnchor())); for (const f of []) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  for (const r of sandbox.civDanger(pz)) if (r.d && r.d.list.length) console.log(path.basename(f, '.json'), r.type.replace('UNIT_', ''), r.at.join(':'), 'hp', r.hp, '|', r.text.join(' | '));
}

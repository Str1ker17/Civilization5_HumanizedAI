const fs = require('fs'), path = require('path'), vm = require('vm');
const [site, file, ux, uy] = [process.argv[2], process.argv[3], +process.argv[4], +process.argv[5]];
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
let code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
code = code.replace('window.civRulesCheck = pz =>', 'window.civReach = (pz, x, y) => { st.pz = pz; st.g = buildGeo(pz); const u = S().units.find(q => ours(q) && !q.civilian && q.x === x && q.y === y); const s0 = initialState(); const r = reach(u, s0); return [...r.entries()].map(([i, left]) => [st.g.list[i].x, st.g.list[i].y, left, r.prev.has(i) ? [st.g.list[r.prev.get(i)].x, st.g.list[r.prev.get(i)].y] : null]); };\n  window.civRulesCheck = pz =>');
const stub = () => new Proxy(function () {}, { get: (t, k) => k === 'classList' ? { toggle() {} } : k === 'style' ? {} : k === 'clientWidth' ? 900 : k === 'dataset' ? {} : stub(), set: () => true, apply: () => stub() });
const el = () => { const o = { textContent: '', hidden: false, className: '', value: '', style: {}, dataset: {}, classList: { toggle() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, appendChild() {}, getContext: () => new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : k === 'getImageData' ? () => ({ data: new Uint8ClampedArray(4) }) : () => {}, set: () => true }), querySelectorAll: () => [], querySelector: () => null, getBoundingClientRect: () => ({ left: 0, top: 0, width: 900, height: 600 }), clientWidth: 900, clientHeight: 600 }; return o; };
const els = {};
const sandbox = { console, Math, JSON, Promise, Map, Set, Array, Object, Number, String, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent, matchMedia: () => ({ matches: false, addEventListener() {} }), requestAnimationFrame() {},
  document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el(), addEventListener() {}, querySelectorAll: () => [] },
  localStorage: { getItem: () => null, setItem() {} }, location: { hash: '' },
  fetch: async () => ({ json: async () => ({ rects: {}, maps: { terrain: {}, feature: {}, improvement: {}, unit: {} } }) }), Image: function () { this.decode = async () => {}; } };
sandbox.window = sandbox; sandbox.window.addEventListener = () => {}; sandbox.devicePixelRatio = 1;
vm.createContext(sandbox);
vm.runInContext(code, sandbox);
const pz = JSON.parse(fs.readFileSync(file, 'utf8'));
for (const r of sandbox.civReach(pz, ux, uy).sort()) console.log(JSON.stringify(r));

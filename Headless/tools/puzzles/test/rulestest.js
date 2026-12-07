const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
const html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
const code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const stub = () => new Proxy(function () {}, { get: (t, k) => k === 'classList' ? { toggle() {} } : k === 'style' ? {} : k === 'clientWidth' ? 900 : k === 'dataset' ? {} : stub(), set: () => true, apply: () => stub() });
const ctx = new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : k === 'getImageData' ? () => ({ data: new Uint8ClampedArray(4) }) : () => {}, set: () => true });
const el = () => { const o = { textContent: '', hidden: false, className: '', value: '', style: {}, dataset: {}, classList: { toggle() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, append() {}, getContext: () => ctx, getBoundingClientRect: () => ({ left: 0, top: 0, width: 900, height: 900 }), clientWidth: 900 }; return o; };
const els = {};
const sandbox = { console, Math, JSON, Promise, Map, Set, Array, Object, Number, String, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent,
  document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el() },
  localStorage: { getItem: () => null, setItem() {} },
  location: { hash: '' },
  fetch: async () => ({ json: async () => ({ rects: {}, maps: { terrain: {}, feature: {}, improvement: {}, unit: {} } }) }),
  Image: function () { this.decode = async () => {}; } };
sandbox.window = sandbox; sandbox.window.addEventListener = () => {}; sandbox.devicePixelRatio = 1;
vm.createContext(sandbox);
vm.runInContext(code, sandbox);
for (const f of files) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  const r = sandbox.civRulesCheck(pz);
  console.log(path.basename(f), 'paths', r.pathsOk + '/' + r.pathsAll, 'damage', r.dmgOk + '/' + r.dmgAll, 'sight', r.visOk + '/' + r.visAll, r.bad.slice(0, 6).join(' | '));
}

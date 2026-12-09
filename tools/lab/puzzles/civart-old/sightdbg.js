const fs = require('fs'), vm = require('vm');
const html = fs.readFileSync('site/index.html', 'utf8');
const code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const ctx = new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : () => {}, set: () => true });
const el = () => ({ textContent: '', style: {}, dataset: {}, classList: { toggle() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, append() {}, getContext: () => ctx, clientWidth: 900 });
const els = {};
const sb = { console: { log() {}, warn() {} }, Math, JSON, Promise, Map, Set, Array, Object, Number, String, Uint8Array, parseInt, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent, document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el() }, localStorage: { getItem: () => null, setItem() {} }, location: { hash: '' }, fetch: async () => ({ json: async () => [] }), Image: function () { this.decode = async () => {}; } };
sb.window = sb; sb.addEventListener = () => {};
vm.createContext(sb); vm.runInContext(code, sb);
const tally = {};
for (const f of process.argv.slice(2)) {
  const pz = JSON.parse(fs.readFileSync(f, 'utf8'));
  const r = sb.civRulesCheck(pz);
  for (const b of r.bad) {
    const m = b.match(/^обзор (\d+):(\d+): страница (видит|не видит)/);
    if (!m) continue;
    const p = pz.snapshot.plots.find(q => q[0] == m[1] && q[1] == m[2]);
    const k = m[3] + ' rev' + p[11] + ' static' + p[12] + (p[5] ? ' mountain' : p[4] ? ' hills' : '') + (p[2] === 'TERRAIN_COAST' || p[2] === 'TERRAIN_OCEAN' ? ' water' : '');
    tally[k] = (tally[k] || 0) + 1;
  }
}
console.error(Object.entries(tally).sort((a, b) => b[1] - a[1]).slice(0, 14).map(e => e[1] + '  ' + e[0]).join('\n'));

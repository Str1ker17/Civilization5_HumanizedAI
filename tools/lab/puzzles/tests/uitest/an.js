const fs = require('fs'), os = require('os'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
let html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
html = html.replace('  window.civRulesCheck = ', fs.readFileSync(path.join(__dirname, 'hook.js'), 'utf8') + '  window.civRulesCheck = ');
const code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const ctx = new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : k === 'getImageData' ? () => ({ data: new Uint8ClampedArray(4) }) : k === 'createPattern' ? () => ({ setTransform() {} }) : k === 'createLinearGradient' || k === 'createRadialGradient' ? () => ({ addColorStop() {} }) : () => {}, set: () => true });
const el = () => ({ textContent: '', hidden: false, className: '', value: '', style: {}, dataset: {}, title: '', classList: { toggle() {}, add() {}, remove() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, getAttribute() { return null; }, append() {}, insertAdjacentHTML() {}, querySelector: () => el(), getContext: () => ctx, getBoundingClientRect: () => ({ left: 0, top: 0, width: 900, height: 700 }), clientWidth: 900, clientHeight: 700, offsetHeight: 50, width: 100, height: 100, focus() {}, scrollIntoView() {} });
const els = {};
const sb = { console, Math, JSON, Promise, Map, Set, Array, Object, Number, String, Uint8Array, Uint8ClampedArray, DOMMatrix: function () {}, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent, requestAnimationFrame() {},
  document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el(), addEventListener() {} },
  localStorage: { getItem: () => null, setItem() {} }, location: { hash: '' },
  fetch: async () => ({ json: async () => ({ rects: {}, maps: { terrain: {}, feature: {}, improvement: {}, unit: {} } }) }),
  Image: function () { this.decode = async () => {}; } };
sb.window = sb; sb.addEventListener = () => {}; sb.devicePixelRatio = 1;
vm.createContext(sb); vm.runInContext(code, sb);
for (const f of files) { const id = path.basename(f, '.json'); const ans = JSON.parse(fs.readFileSync(path.join(process.env.CIV5_WORK || path.join(os.homedir(), 'tmp', 'claude', 'civ5'), 'answers-backup-2026-12-06', 'pack4a-solved', 'answers', id + '.json'), 'utf8')); console.log(id.slice(6), '| ' + sb.civUI(JSON.parse(fs.readFileSync(f, 'utf8')), ans).join(' | ') + ' | ' + (ans.comment || '').replace(/\n/g, ' ').slice(0, 200) + (ans.alt ? ' || alt: ' + (ans.alt.comment || '').slice(0, 120) : '')); }

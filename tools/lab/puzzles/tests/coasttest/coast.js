const fs = require('fs'), path = require('path'), vm = require('vm');
const site = process.argv[2], files = process.argv.slice(3);
let html = fs.readFileSync(path.join(site, 'index.html'), 'utf8');
const hook = `  window.civCoast = pz => { st.pz = pz; st.g = buildGeo(pz); const s0 = initialState(); const out = []; for (const u of S().units) { if (!ours(u) || u.civilian || u.sea) continue; const here = st.g.plots.get(key(u.x, u.y)); let coast = false; for (let d = 0; d < 6; d++) { const n = neighbor(u.x, u.y, d); if (n && /COAST|OCEAN/.test(n.ter)) coast = true; } if (!coast) continue; const o = opt(u.id); const mine = o ? spots(u, s0).length : -1; const eng = o ? o.spots.length - 1 : -1; out.push(unitName(u.type) + ' ' + u.x + ':' + u.y + ' moves ' + u.moves + ' opt ' + !!o + ' page ' + mine + ' engine ' + eng); } return out; };
  window.civCaptureCheck = pz => {
    st.pz = pz; st.g = buildGeo(pz);
    const s = S(), tk = key(s.target[0], s.target[1]);
    const city = s.cities.find(c => key(c.x, c.y) === tk);
    const s0 = initialState(), direct = [], afterClear = [];
    const tryUnit = (u, base, prefix, out) => {
      const st1 = stateAfter(base);
      if (st1.dead.has(u.id) || st1.attacked.has(u.id) || st1.moves.get(u.id) <= 0) return;
      const p0 = st1.pos.get(u.id);
      for (const sp of [{ x: p0[0], y: p0[1], left: st1.moves.get(u.id) }].concat(spots(u, st1))) {
        if (sp.left <= 0) continue;
        const plan = base.concat(sp.x === p0[0] && sp.y === p0[1] ? [] : [{ t: 'move', unit: u.id, type: u.type, from: p0.slice(), to: [sp.x, sp.y], movesLeft: sp.left }]);
        const a = attacks(u, stateAfter(plan)).find(k => k.tx === s.target[0] && k.ty === s.target[1]);
        if (a && a.capture) { out.push(prefix + unitName(u.type) + ' ' + p0.join(':') + ' -> ' + sp.x + ':' + sp.y); return; }
      }
    };
    const melee = s.units.filter(u => ours(u) && !u.civilian && !u.ranged && !u.nocap && opt(u.id));
    for (const u of melee) tryUnit(u, [], '', direct);
    if (!direct.length) {
      for (const b of s.units.filter(u => ours(u) && !u.civilian && opt(u.id))) {
        for (const sp of spots(b, s0)) {
          const base = [{ t: 'move', unit: b.id, type: b.type, from: [b.x, b.y], to: [sp.x, sp.y], movesLeft: sp.left }];
          for (const u of melee) if (u.id !== b.id) tryUnit(u, base, unitName(b.type) + ' ' + b.x + ':' + b.y + ' уходит на ' + sp.x + ':' + sp.y + ', затем ', afterClear);
          if (afterClear.length) break;
        }
        if (afterClear.length) break;
      }
    }
    return { city: city && city.name, hp: city && city.hp, melee: melee.length, direct, afterClear };
  };
`;
html = html.replace('  window.civRulesCheck = ', hook + '  window.civRulesCheck = ');
const code = html.slice(html.indexOf('<script>') + 8, html.lastIndexOf('</script>'));
const ctx = new Proxy({}, { get: (t, k) => k === 'measureText' ? () => ({ width: 50 }) : k === 'getImageData' ? () => ({ data: new Uint8ClampedArray(4) }) : () => {}, set: () => true });
const el = () => { const o = { textContent: '', hidden: false, className: '', value: '', style: {}, dataset: {}, classList: { toggle() {}, add() {}, remove() {} }, addEventListener() {}, replaceChildren() {}, setAttribute() {}, append() {}, insertAdjacentHTML() {}, querySelector: () => el(), getContext: () => ctx, getBoundingClientRect: () => ({ left: 0, top: 0, width: 900, height: 700 }), clientWidth: 900, clientHeight: 700, offsetHeight: 50 }; return o; };
const els = {};
const sb = { console, Math, JSON, Promise, Map, Set, Array, Object, Number, String, Uint8Array, Uint8ClampedArray, setTimeout: () => 0, clearTimeout() {}, decodeURIComponent, requestAnimationFrame() {},
  document: { getElementById: id => els[id] || (els[id] = el()), createElement: () => el(), addEventListener() {} },
  localStorage: { getItem: () => null, setItem() {} }, location: { hash: '' },
  fetch: async () => ({ json: async () => ({ rects: {}, maps: { terrain: {}, feature: {}, improvement: {}, unit: {} } }) }),
  Image: function () { this.decode = async () => {}; } };
sb.window = sb; sb.addEventListener = () => {}; sb.devicePixelRatio = 1;
vm.createContext(sb); vm.runInContext(code, sb);
for (const f of files) {
  const o = sb.civCoast(JSON.parse(fs.readFileSync(f, 'utf8'))); if (o.length) console.log(path.basename(f), o.join(' | ')); continue; const r = sb.civCaptureCheck(JSON.parse(fs.readFileSync(f, 'utf8')));
  console.log(path.basename(f), r.city, r.hp + ' HP', 'melee ' + r.melee, '| direct:', r.direct.length ? r.direct.join('; ') : 'none', '| after clearing:', r.afterClear.length ? r.afterClear.join('; ') : (r.direct.length ? '-' : 'none'));
}

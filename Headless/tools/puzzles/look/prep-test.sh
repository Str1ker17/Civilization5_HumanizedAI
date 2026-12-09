#!/bin/sh
set -eu
F=/home/striker/tmp/claude/civ5/work/3d/site/index.html
sed -i 's/  const T3 = { on: false/  const T3 = window.T3 = { on: false/; s/  const st = { style/  const st = window.st = { style/; s/^  function camera3d() {/  window.__draw = () => draw(); window.S = () => S(); window.__cam = () => camera3d(); window.__hexW = (x, y) => hexW(x, y); window.__h = (x, z) => height3d(x, z); window.__focus = k => focusHex(k); window.__sum = () => showSummary(); window.__sel = id => { st.sel = id; renderSide(); draw(); }; window.__attacks = (acts, id) => { const s0 = initialState(); for (const a of acts) apply(s0, a); const u = unitById(id); return { pos: s0.pos.get(id), list: attacks(u, s0).map(a => [a.tx, a.ty, a.dealt, a.taken]) }; }; window.__known0 = e => known(initialState(), e); window.__visPlan = acts => { const s0 = initialState(); for (const a of acts) apply(s0, a); return [...visibleSet(s0)].map(i => st.g.list[i].x + ":" + st.g.list[i].y); }; window.__dz0 = (u, x, y) => { const d = danger(u, initialState(), x, y); return d ? d.total : null; }; window.__pz = () => (st.pz ? st.pz.id : null);\n  function camera3d() {/' "$F"
sed -i "s/const R3 = 74, R2D3 = 64, FOV = [0-9.]*,/const R3 = 74, R2D3 = 64, FOV = ${FOV:-31.07},/" "$F"
grep -c '__cam\|FOV = ' "$F"
sed -i 's/^  let gfxQ3 = 1;$/  let gfxQ3 = +(new URLSearchParams(location.search).get("gfx") || 1);/' "$F"
grep -c 'get("gfx")' "$F"

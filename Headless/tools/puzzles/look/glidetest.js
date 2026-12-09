(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const b = document.getElementById('nextBtn'), cv = document.getElementById('cv');
  const off = k => {
    const [x, y] = k.split(',').map(Number);
    const brd = document.getElementById('board').getBoundingClientRect();
    let sx, sy;
    if (T3.on) {
      const w = __hexW(x, y);
      const v = new THREE.Vector3(w[0], Math.max(0, __h(w[0], w[1])), w[1]).project(T3.cam);
      const r = T3.dom.getBoundingClientRect();
      sx = r.left + (v.x + 1) / 2 * r.width; sy = r.top + (1 - v.y) / 2 * r.height;
    } else {
      const cvr = cv.getBoundingClientRect(), g = st.g, r = st.r, z = cvr.width / st.cssW;
      sx = cvr.left + z * (18 + (g.un(x) - g.minX + ((y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r);
      sy = cvr.top + z * (18 + (g.maxY - y) * 1.5 * r + r);
    }
    return [Math.round(sx - (brd.left + brd.width / 2)), Math.round(sy - (brd.top + brd.height / 2))];
  };
  const shift = (dx, dy) => { st.pan.x += dx; st.pan.y += dy; if (T3.on) { __cam(); return; } const bd = document.getElementById('board'), z = (st.zoom || 1) / (st.renderZoom || 1); st.pan.x = Math.min(0, Math.max(bd.clientWidth - st.cssW * z, st.pan.x)); st.pan.y = Math.min(0, Math.max(bd.clientHeight - st.cssH * z, st.pan.y)); cv.style.transform = 'translate(' + Math.round(st.pan.x) + 'px,' + Math.round(st.pan.y) + 'px)' + (z !== 1 ? ' scale(' + z.toFixed(4) + ')' : ''); };
  const out = { three: T3.on, units: [] };
  const ours = S().units.filter(u => u.owner === S().player).slice(0, 40);
  for (const u of ours) {
    st.sel = u.id;
    shift(-300, -200);
    const k = u.x + ',' + u.y;
    const before = off(k);
    b.click();
    await sleep(30);
    if (!st.flash || st.flash.k !== k) continue;
    const s = [before];
    for (const t of [150, 400, 1000]) { await sleep(t - (t === 150 ? 30 : t === 400 ? 150 : 400)); s.push(off(k)); }
    out.units.push([k, s]);
    if (out.units.length >= 3) break;
  }
  const k0 = out.units[0][0];
  st.sel = null;
  shift(-300, -200);
  b.click(); await sleep(200);
  shift(120, 0);
  await sleep(1000);
  out.cancel = { k: st.flash ? st.flash.k : k0, glide: !!st.glide };
  out.cancel.off = off(out.units[0][0]);
  if (!T3.on) { const bd = document.getElementById('board'); const z = (st.zoom || 1) / (st.renderZoom || 1); out.bounds = [Math.round(st.pan.x), Math.round(bd.clientWidth - st.cssW * z), Math.round(st.pan.y), Math.round(bd.clientHeight - st.cssH * z)]; }
  return JSON.stringify(out);
})()

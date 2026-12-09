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
  const out = { three: T3.on };
  const runs = [];
  for (let n = 0; n < 3; n++) {
    if (b.hidden) return 'hidden';
    if (n !== 1) st.sel = null;
    st.pan.x += 350; st.pan.y += 220;
    if (T3.on) __cam(); else cv.style.transform = 'translate(' + Math.round(st.pan.x) + 'px,' + Math.round(st.pan.y) + 'px)';
    b.click();
    await sleep(30);
    const k = st.flash && st.flash.k;
    runs.push([k, 'after', off(k)]);
  }
  st.pan.x += 350; st.pan.y += 220;
  if (T3.on) __cam(); else cv.style.transform = 'translate(' + Math.round(st.pan.x) + 'px,' + Math.round(st.pan.y) + 'px)';
  out.shiftedBefore = off(runs[0][0]);
  b.click();
  await sleep(900); out.flashAt900 = !!st.flash;
  await sleep(250); out.flashAt1150 = !!st.flash;
  out.runs = runs;
  return JSON.stringify(out);
})()

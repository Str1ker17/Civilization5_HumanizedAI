(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  __focus('24,19'); await sleep(2600);
  const g = st.g, r = st.r, cv = document.getElementById('cv'), out = [];
  const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
  const pos = (x, y) => { const p = g.list.find(q => q.x === x && q.y === y); return [rc.left + (18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r) * z, rc.top + (18 + (g.maxY - p.y) * 1.5 * r + r) * z]; };
  for (const [x, y] of [[24, 18], [24, 19], [24, 20], [25, 19]]) out.push([x, y, pos(x, y).map(Math.round), g.list.find(q => q.x === x && q.y === y).owner]);
  const [hx, hy] = pos(24, 19);
  cv.dispatchEvent(new MouseEvent('mousemove', { clientX: hx, clientY: hy, bubbles: true }));
  await sleep(150);
  return JSON.stringify(out);
})()

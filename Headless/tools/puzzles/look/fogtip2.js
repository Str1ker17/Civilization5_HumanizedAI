(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const g = st.g, r = st.r, cv = document.getElementById('cv');
  const p = g.list.find(q => q.x === 18 && q.y === 23);
  const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
  const cx = 18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, cy = 18 + (g.maxY - p.y) * 1.5 * r + r;
  cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
  await sleep(150);
  const t = document.getElementById('tip').getBoundingClientRect(), d = document.getElementById('tip').children[1];
  return JSON.stringify({ box: [t.left, t.top, t.width, t.height].map(Math.round), clipped: d.scrollWidth > d.clientWidth });
})()

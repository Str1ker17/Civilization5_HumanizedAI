(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const g = st.g, r = st.r, cv = document.getElementById('cv');
  const p = g.list.find(q => q.x === 24 && q.y === 19);
  const cx = 18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, cy = 18 + (g.maxY - p.y) * 1.5 * r + r;
  const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
  cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
  await sleep(100);
  const tip = document.getElementById('tip').getBoundingClientRect();
  return JSON.stringify({ at: [Math.round(rc.left + cx * z), Math.round(rc.top + cy * z)], rc: [rc.left, rc.top, rc.width, st.cssW], tip: [tip.left, tip.top], text: document.getElementById('tip').textContent.slice(0, 200) });
})()

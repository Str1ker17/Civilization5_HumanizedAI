(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const g = st.g, r = st.r, cv = document.getElementById('cv'), out = [];
  const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
  for (const p of g.list) {
    if (!p.rev) continue;
    const cx = 18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, cy = 18 + (g.maxY - p.y) * 1.5 * r + r;
    cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
    const tip = document.getElementById('tip');
    const rows = [...tip.children].map(d => d.innerHTML);
    const hit = rows.find(h => h.includes('туман'));
    if (hit) { out.push([p.x, p.y, rows.slice(0, 3)]); if (out.length >= 2) break; }
  }
  return JSON.stringify(out);
})()

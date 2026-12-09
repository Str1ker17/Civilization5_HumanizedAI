(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const s = S(), out = [];
  const cv = document.getElementById('cv');
  for (const want of [true, false]) {
    const p = st.g.list.find(q => (q.owner === s.player) === want && q.rev);
    const [cx, cy] = (function () { const g = st.g, r = st.r; return [18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, 18 + (g.maxY - p.y) * 1.5 * r + r]; })();
    const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
    cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
    await sleep(80);
    const first = document.getElementById('tip').firstElementChild;
    out.push({ owner: p.owner, mine: want, html: first ? first.innerHTML.slice(0, 120) : null });
  }
  return JSON.stringify(out);
})()

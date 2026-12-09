(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const s = S(), out = [], g = st.g, r = st.r, cv = document.getElementById('cv');
  const war = o => o !== s.player && s.players.find(q => q.id === o) && !!s.players.find(q => q.id === o).war;
  const picks = [['mine', q => q.owner === s.player], ['war', q => q.owner >= 0 && war(q.owner)], ['peace', q => q.owner >= 0 && q.owner !== s.player && !war(q.owner)], ['none', q => q.owner < 0]];
  for (const [name, f] of picks) {
    const p = g.list.find(q => f(q) && q.rev);
    if (!p) { out.push([name, null]); continue; }
    const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
    const cx = 18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, cy = 18 + (g.maxY - p.y) * 1.5 * r + r;
    cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
    await sleep(80);
    const first = document.getElementById('tip').firstElementChild;
    out.push([name, p.owner, first ? first.innerHTML.slice(0, 90) : null]);
  }
  return JSON.stringify(out);
})()

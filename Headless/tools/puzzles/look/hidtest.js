(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const s = S(), g = st.g, r = st.r, cv = document.getElementById('cv');
  const hid = s.units.find(u => u.owner !== s.player && !u.seen && !u.civilian);
  if (!hid) return 'no hidden enemy';
  for (const o of s.options) for (const d of o.danger || []) if (d[0] === 18 && d[1] === 23) d[2].push([2, hid.owner, hid.engineId != null ? hid.engineId : hid.id, 40, 38]);
  const hover = async () => {
    const p = g.list.find(q => q.x === 18 && q.y === 23);
    const rc = cv.getBoundingClientRect(), z = rc.width / st.cssW;
    const cx = 18 + (g.un(p.x) - g.minX + ((p.y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * r, cy = 18 + (g.maxY - p.y) * 1.5 * r + r;
    cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z + 1, clientY: rc.top + cy * z, bubbles: true }));
    await sleep(80);
    cv.dispatchEvent(new MouseEvent('mousemove', { clientX: rc.left + cx * z, clientY: rc.top + cy * z, bubbles: true }));
    await sleep(80);
    return document.getElementById('tip').children[1].textContent;
  };
  const before = await hover();
  const hp = g.list.find(q => q.x === hid.x && q.y === hid.y);
  hp.stat = 1;
  const after = await hover();
  return JSON.stringify({ hid: [hid.type, hid.x, hid.y], before, after });
})()

(() => {
  const p = (x, y) => { const [X, Z] = __hexW(x, y); const v = new THREE.Vector3(X, __h(X, Z), Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [Math.round(r.left + (v.x + 1) / 2 * r.width), Math.round(r.top + (1 - v.y) / 2 * r.height)]; };
  const out = { cities: S().cities.map(c => [c.name, c.x, c.y, p(c.x, c.y)]), imps: [], units: [] };
  for (const q of st.g.list) if (q.imp && /PASTURE|MINE|CAMP|QUARRY|FISH/.test(q.imp)) out.imps.push([q.imp.replace('IMPROVEMENT_', ''), q.x, q.y, p(q.x, q.y)]);
  return JSON.stringify(out);
})()

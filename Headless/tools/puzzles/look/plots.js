(() => {
  const p = (x, y) => { const [X, Z] = __hexW(x, y); const v = new THREE.Vector3(X, 0, Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [Math.round(r.left + (v.x + 1) / 2 * r.width), Math.round(r.top + (1 - v.y) / 2 * r.height)]; };
  const occ = new Set(S().units.map(u => u.x + ',' + u.y));
  return JSON.stringify(st.g.list.map(q => [q.x, q.y, q.ter, q.feat || '', q.hills ? 1 : 0, q.mtn ? 1 : 0, q.imp || '', occ.has(q.x + ',' + q.y) ? 1 : 0, q.vis ? 1 : 0, q.rev ? 1 : 0, q.res || '', p(q.x, q.y)]));
})()

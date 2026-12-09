(() => {
  const p = (x, y) => { const [X, Z] = __hexW(x, y); const v = new THREE.Vector3(X, __h(X, Z), Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [Math.round(r.left + (v.x + 1) / 2 * r.width), Math.round(r.top + (1 - v.y) / 2 * r.height)]; };
  return JSON.stringify(S().units.map(u => [u.type.replace('UNIT_', ''), u.owner, u.x, u.y, p(u.x, u.y)]));
})()

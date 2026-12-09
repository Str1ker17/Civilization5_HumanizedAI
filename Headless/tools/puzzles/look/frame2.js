(async () => {
  const p = (x, y) => { const [X, Z] = __hexW(x, y); const v = new THREE.Vector3(X, __h(X, Z), Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [(v.x + 1) / 2 * r.width, (1 - v.y) / 2 * r.height]; };
  T3.target = __hexW(24, 21); T3.tiltAdd = 0;
  const want = 443 * T3.dom.clientHeight / 2160;
  for (let k = 0; k < 5; k++) { __cam(); const a = p(24, 21), b = p(25, 21), w = Math.abs(b[0] - a[0]); T3.zoom = Math.max(.3, Math.min(6, T3.zoom * want / w)); }
  __cam();
  await new Promise(r => setTimeout(r, 1500));
  const a = p(24, 21), b = p(25, 21);
  return JSON.stringify({ zoom: +T3.zoom.toFixed(3), hexw: +(b[0] - a[0]).toFixed(1), want, fov: T3.cam.fov });
})()

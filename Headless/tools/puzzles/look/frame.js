(async () => {
  const p = (x, y) => { const [X, Z] = __hexW(x, y); const v = new THREE.Vector3(X, __h(X, Z), Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [(v.x + 1) / 2 * r.width, (1 - v.y) / 2 * r.height]; };
  T3.target = __hexW(24, 21); T3.tiltAdd = 2;
  for (let k = 0; k < 4; k++) { __cam(); const a = p(24, 21), b = p(21, 25), w = Math.abs(b[0] - a[0]) / 3; T3.zoom = Math.max(.5, Math.min(4, T3.zoom * 368 / w)); }
  __cam();
  await new Promise(r => setTimeout(r, 1500));
  const a = p(24, 21), b = p(21, 25);
  return JSON.stringify({ zoom: +T3.zoom.toFixed(3), hexw: +(Math.abs(b[0] - a[0]) / 3).toFixed(1), ratio: +(Math.abs((b[1] - a[1]) / (b[0] - a[0]))).toFixed(3), seoul: a.map(Math.round), board: [T3.dom.clientWidth, T3.dom.clientHeight] });
})()

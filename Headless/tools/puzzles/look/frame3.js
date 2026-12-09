(async () => {
  const P = window.__shotParams, g = st.g, SQ3 = Math.sqrt(3), R3 = 74;
  const tgt = [P.tx + (.5 - g.minX) * SQ3 * R3, P.tz + (g.maxY * 1.5 + 1) * R3];
  const p = (X, Z) => { const v = new THREE.Vector3(X, 0, Z).project(T3.cam); const r = T3.dom.getBoundingClientRect(); return [(v.x + 1) / 2 * r.width, (1 - v.y) / 2 * r.height]; };
  T3.target = tgt.slice(); T3.tiltAdd = P.tiltAdd || 0;
  const want = P.hexw * T3.dom.clientHeight / (P.H || 2160);
  for (let k = 0; k < 6; k++) { T3.target = tgt.slice(); __cam(); const a = p(tgt[0], tgt[1]), b = p(tgt[0] + SQ3 * R3, tgt[1]); T3.zoom = Math.max(.2, Math.min(8, T3.zoom * want / Math.abs(b[0] - a[0]))); }
  T3.target = tgt.slice(); __cam();
  await new Promise(r => setTimeout(r, 2000));
  const a = p(tgt[0], tgt[1]), b = p(tgt[0] + SQ3 * R3, tgt[1]);
  return JSON.stringify({ zoom: +T3.zoom.toFixed(3), hexw: +(b[0] - a[0]).toFixed(1), want });
})()

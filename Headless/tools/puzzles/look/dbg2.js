(() => {
  const snap = () => { T3.rd.render(T3.scene, T3.cam); return T3.dom.toDataURL('image/png'); };
  const out = [snap()];
  T3.groundTex.needsUpdate = true; out.push(snap());
  out.push(snap());
  window.__dbg = out;
  return out[0];
})()

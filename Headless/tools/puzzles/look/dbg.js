(() => {
  const snap = () => { T3.rd.render(T3.scene, T3.cam); return T3.dom.toDataURL('image/png'); };
  const out = [];
  out.push(snap());
  T3.water.visible = false; out.push(snap()); T3.water.visible = true;
  T3.rd.shadowMap.enabled = false; T3.scene.traverse(o => { if (o.material) o.material.needsUpdate = true; }); out.push(snap());
  window.__dbg = out;
  return out[0];
})()

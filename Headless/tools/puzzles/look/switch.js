(async () => {
  const ids = st.packs.find(pk => pk.items.some(it => it.id === st.pz.id)).items.map(it => it.id);
  const out = [];
  for (const id of ids.slice(1, 4).concat(ids.slice(0, 1))) {
    T3.tm = null;
    const t0 = performance.now();
    location.hash = 'puzzle_' + id;
    location.hash = id;
    await new Promise(r => { const poll = () => (T3.tm && T3.tm.total != null && st.pz.id === id) ? r() : setTimeout(poll, 20); poll(); });
    out.push([id.slice(0, 26), Math.round(performance.now() - t0), JSON.stringify(T3.tm)]);
  }
  return JSON.stringify(out);
})()

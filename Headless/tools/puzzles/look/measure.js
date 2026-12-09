new Promise(async done => {
  const btn = document.getElementById('threeToggle'), board = document.querySelector('.board');
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const frames = () => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)));
  const until = async f => { while (!f()) await sleep(5); await frames(); };
  const out = {};
  const assets = t0 => {
    const es = performance.getEntriesByType('resource').filter(e => /m3d\/|three/.test(e.name) && e.startTime >= t0 - 1);
    return { n: es.length, mb: +(es.reduce((a, e) => a + (e.encodedBodySize || 0), 0) / 1e6).toFixed(1), end: Math.round(Math.max(0, ...es.map(e => e.responseEnd)) - t0) };
  };
  let t0 = performance.now();
  btn.click();
  await until(() => !btn.disabled && board.classList.contains('three') && !(document.getElementById('load3d') && !document.getElementById('load3d').hidden));
  out.on1 = Math.round(performance.now() - t0);
  await sleep(8000);
  out.on1assets = assets(t0);
  t0 = performance.now();
  btn.click();
  await until(() => !btn.disabled && !board.classList.contains('three') && !(document.getElementById('load3d') && !document.getElementById('load3d').hidden));
  out.off1 = Math.round(performance.now() - t0);
  await sleep(1500);
  t0 = performance.now();
  btn.click();
  await until(() => !btn.disabled && board.classList.contains('three') && !(document.getElementById('load3d') && !document.getElementById('load3d').hidden));
  out.on2 = Math.round(performance.now() - t0);
  await sleep(1500);
  t0 = performance.now();
  btn.click();
  await until(() => !btn.disabled && !board.classList.contains('three') && !(document.getElementById('load3d') && !document.getElementById('load3d').hidden));
  out.off2 = Math.round(performance.now() - t0);
  out.tm = window.T3 && window.T3.tm;
  done(JSON.stringify(out));
})

(want => new Promise(async done => {
  const btn = document.getElementById('threeToggle'), board = document.querySelector('.board');
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const t0 = performance.now();
  btn.click();
  const lim = t0 + 60000;
  while (!( !btn.disabled && board.classList.contains('three') === want) && performance.now() < lim) await sleep(5);
  await new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)));
  done([want, Math.round(performance.now() - t0), btn.disabled, board.classList.contains('three')]);
}))

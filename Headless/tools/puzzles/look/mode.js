(want => new Promise(async done => {
  const btn = document.getElementById('threeToggle'), board = document.querySelector('.board');
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  await sleep(1500);
  let lim = performance.now() + 60000;
  while (btn.disabled && performance.now() < lim) await sleep(20);
  if (board.classList.contains('three') !== want) btn.click();
  lim = performance.now() + 60000;
  while (!(!btn.disabled && board.classList.contains('three') === want) && performance.now() < lim) await sleep(20);
  done(board.classList.contains('three'));
}))

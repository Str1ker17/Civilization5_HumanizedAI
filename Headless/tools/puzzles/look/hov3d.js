(async () => {
  const sleep = ms => new Promise(r => setTimeout(r, ms));
  const out = [];
  const dom = T3.dom;
  for (const [x, y] of [[500, 370], [400, 370], [700, 300], [720, 230], [650, 400], [880, 240], [940, 140]]) {
    dom.dispatchEvent(new MouseEvent('mousemove', { clientX: x, clientY: y, bubbles: true }));
    await sleep(120);
    const t = document.getElementById('tip');
    out.push([x, y, t.hidden ? null : [...t.children].slice(0, 2).map(d => d.textContent).join(' | ')]);
  }
  return JSON.stringify(out);
})()

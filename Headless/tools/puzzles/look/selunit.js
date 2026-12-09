(() => {
  const s = S();
  const u = s.units.find(q => q.owner === s.player && !q.civilian && q.moves > 0 && q.x === 23 && q.y === 20) || s.units.find(q => q.owner === s.player && !q.civilian && q.moves > 0);
  st.view = 'mine'; st.sel = u.id; __draw();
  return u.type + ' ' + u.x + ',' + u.y;
})()

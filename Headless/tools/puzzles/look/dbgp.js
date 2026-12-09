(() => {
  const pc = T3.pieces.asia['hill:Grass Hill'][0];
  const st8 = a => [Math.min(...a), Math.max(...a), Math.round(a.reduce((x, y) => x + y, 0) / a.length)];
  const hexW2 = (x, y) => { const g = st.g; return [(g.un(x) - g.minX + ((y & 1) ? .5 : 0) + .5) * Math.sqrt(3) * 74, ((g.maxY - y) * 1.5 + 1) * 74]; };
  const out = { n: pc.n, top: pc.top, h: st8(pc.h), hb: st8(pc.hb), tb: st8(pc.tb), cont: T3.cont, piecesPlots: T3.relief.filter(q => q.pc).length };
  for (const [x, y] of [[23, 21], [26, 20], [24, 22], [20, 22]]) {
    const q = T3.relief.find(r => r.x === x && r.y === y);
    out[x + ':' + y] = { hill: q.hill, mtn: q.mtn, pc: !!q.pc, uv: q.pc ? JSON.stringify(([].concat(Object.values({}))), null) : null };
  }
  return JSON.stringify(out);
})()

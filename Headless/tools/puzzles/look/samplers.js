(() => {
  const gl = T3.rd.getContext(), out = [];
  for (const p of T3.rd.info.programs) {
    const pr = p.program, n = gl.getProgramParameter(pr, gl.ACTIVE_UNIFORMS);
    let s = 0;
    const names = [];
    for (let i = 0; i < n; i++) {
      const u = gl.getActiveUniform(pr, i);
      if ([gl.SAMPLER_2D, gl.SAMPLER_CUBE, gl.SAMPLER_3D || -1, gl.SAMPLER_2D_SHADOW || -1].includes(u.type)) { s += u.size; names.push(u.name); }
    }
    out.push(p.name + ':' + s + (s > 16 ? ' [' + names.join(' ') + ']' : ''));
  }
  return out.join(' | ');
})()

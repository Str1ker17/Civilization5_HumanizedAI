(() => {
  for (const C of [WebGLRenderingContext, WebGL2RenderingContext]) {
    const g = C.prototype.getParameter;
    C.prototype.getParameter = function (p) {
      if (p === 0x8872) return 16;
      if (p === 0x8B4D) return 32;
      return g.call(this, p);
    };
  }
  return 'limited';
})()

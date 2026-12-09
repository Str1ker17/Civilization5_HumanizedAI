p = 'site/index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

s = s.replace('\u2212', '-')
rep("(res ? res.dealt + '/' + res.taken : '\u2014')", "(res ? res.dealt + '/' + res.taken : 'нет')")

rep('''        <button class="btn" id="viewAi" type="button" aria-pressed="false">Старт и ход ИИ</button>
      </div>''', '''        <button class="btn" id="viewAi" type="button" aria-pressed="false">Старт и ход ИИ</button>
      </div>
      <div class="seg" role="group" aria-label="Вид карты">
        <button class="btn" id="styleNormal" type="button" aria-pressed="true">Обычная карта</button>
        <button class="btn" id="styleStrategic" type="button" aria-pressed="false">Стратегический вид</button>
      </div>''')

rep("const st = { atlas: null, img: null,", "const st = { style: 'normal', tex: null, terrain: null, atlas: null, img: null,")

rep("held: new Set(), cityHp: new Map(),", "held: new Set(), holdKind: new Map(), cityHp: new Map(),")
rep("else if (a.t === 'hold') { state.held.add(u.id); state.moves.set(u.id, 0); }", "else if (a.t === 'hold') { state.held.add(u.id); state.holdKind.set(u.id, a.kind || 'stand'); state.moves.set(u.id, 0); }")

rep('''  function viewState() {''', r'''  const TEX = { grass: 'tex/grass.jpg', plains: 'tex/plains.jpg', desert: 'tex/desert.jpg', tundra: 'tex/tundra.jpg', snow: 'tex/snow.jpg', marsh: 'tex/marsh.jpg', mountain: 'tex/mountain.jpg', peak: 'tex/peak.jpg', shallow: 'tex/shallow.jpg', oceanfloor: 'tex/oceanfloor.jpg', ice: 'tex/ice.jpg', forest: 'tex/forest.png', jungle: 'tex/jungle.png' };
  async function loadTextures() {
    const out = {};
    await Promise.all(Object.entries(TEX).map(async ([k, src]) => { try { out[k] = await loadImage(src); } catch (e) { } }));
    st.tex = out;
    st.terrain = null;
    if (st.g) draw();
  }
  const GROUND = [
    { cls: 'ocean', tex: 'oceanfloor', span: 1.2, base: [20, 58, 92], texAlpha: .22 },
    { cls: 'coast', tex: 'shallow', span: 3, base: [44, 118, 140], texAlpha: .3 },
    { cls: 'ice', tex: 'ice', span: 2 },
    { cls: 'desert', tex: 'desert', span: 4 },
    { cls: 'flood', tex: 'desert', span: 4, over: [92, 124, 38, .32] },
    { cls: 'tundra', tex: 'tundra', span: 4 },
    { cls: 'plains', tex: 'plains', span: 4 },
    { cls: 'grass', tex: 'grass', span: 4 },
    { cls: 'marsh', tex: 'marsh', span: 3 },
    { cls: 'snow', tex: 'snow', span: 4 },
    { cls: 'mountain', tex: 'mountain', span: 2 }
  ];
  function groundClass(p) {
    if (p.ter === 'TERRAIN_OCEAN') return 'ocean';
    if (p.feat === 'FEATURE_ICE') return 'ice';
    if (p.ter === 'TERRAIN_COAST') return 'coast';
    if (p.mtn) return 'mountain';
    if (p.feat === 'FEATURE_MARSH') return 'marsh';
    if (p.feat === 'FEATURE_FLOOD_PLAINS') return 'flood';
    return { TERRAIN_GRASS: 'grass', TERRAIN_PLAINS: 'plains', TERRAIN_DESERT: 'desert', TERRAIN_TUNDRA: 'tundra', TERRAIN_SNOW: 'snow' }[p.ter] || 'plains';
  }
  function canvasOf(w, h) { const c = document.createElement('canvas'); c.width = w; c.height = h; return c; }
  function hexOn(c, cx, cy, r) {
    c.beginPath();
    for (let i = 0; i < 6; i++) { const q = corner(cx, cy, i, r); if (i) c.lineTo(q[0], q[1]); else c.moveTo(q[0], q[1]); }
    c.closePath();
  }
  function rnd(x, y, i) { const h = Math.sin(x * 127.1 + y * 311.7 + i * 74.7) * 43758.5453; return h - Math.floor(h); }
  function spriteOn(c, name, x, y, w, h) { const q = sprite(name); if (q) c.drawImage(st.img, q[0], q[1], q[2], q[3], x, y, w, h); }
  function drawHills(c, cx, cy, r, x, y) {
    const mounds = [[-.34, .2, .44], [.32, .26, .4], [-.02, -.16, .5]];
    mounds.forEach(([dx, dy, k], i) => {
      const mx = cx + (dx + (rnd(x, y, i) - .5) * .08) * r, my = cy + dy * r, w = k * r, h = k * r * .62;
      c.fillStyle = 'rgba(20,14,4,.22)';
      c.beginPath(); c.ellipse(mx + w * .12, my + h * .08, w * 1.02, h * .3, 0, 0, Math.PI * 2); c.fill();
      const gr = c.createLinearGradient(mx - w, my - h, mx + w, my + h * .2);
      gr.addColorStop(0, 'rgba(255,246,210,.42)'); gr.addColorStop(.45, 'rgba(255,246,210,.06)'); gr.addColorStop(.6, 'rgba(30,20,6,.1)'); gr.addColorStop(1, 'rgba(30,20,6,.5)');
      c.fillStyle = gr;
      c.beginPath(); c.ellipse(mx, my, w, h, 0, Math.PI, Math.PI * 2); c.closePath(); c.fill();
    });
  }
  function drawMountain(c, cx, cy, r, snow) {
    const rock = st.tex.mountain ? c.createPattern(st.tex.mountain, 'repeat') : '#7d7a72';
    const cap = st.tex.peak ? c.createPattern(st.tex.peak, 'repeat') : '#f2f4f6';
    for (const pt of [rock, cap]) if (pt.setTransform) pt.setTransform(new DOMMatrix([r * 1.6 / 512, 0, 0, r * 1.6 / 512, 0, 0]));
    const peaks = [[-.4, .36, .42, .62], [.38, .4, .4, .58], [-.02, .3, .56, .98]];
    for (const [dx, by, hw, ht] of peaks) {
      const bx = cx + dx * r, y0 = cy + by * r, ax = bx + hw * r * .08, ay = y0 - ht * r;
      c.fillStyle = 'rgba(15,12,8,.3)';
      c.beginPath(); c.ellipse(bx + hw * r * .15, y0, hw * r * 1.05, r * .1, 0, 0, Math.PI * 2); c.fill();
      c.fillStyle = rock;
      c.beginPath(); c.moveTo(bx - hw * r, y0); c.lineTo(ax, ay); c.lineTo(bx + hw * r, y0); c.closePath(); c.fill();
      c.fillStyle = 'rgba(255,250,235,.22)';
      c.beginPath(); c.moveTo(bx - hw * r, y0); c.lineTo(ax, ay); c.lineTo(bx + hw * r * .05, y0); c.closePath(); c.fill();
      c.fillStyle = 'rgba(10,8,6,.34)';
      c.beginPath(); c.moveTo(bx + hw * r * .05, y0); c.lineTo(ax, ay); c.lineTo(bx + hw * r, y0); c.closePath(); c.fill();
      const f = snow ? .55 : .32;
      c.fillStyle = cap;
      c.beginPath(); c.moveTo(ax, ay);
      c.lineTo(ax + (bx + hw * r - ax) * f, ay + (y0 - ay) * f);
      c.lineTo(ax + (bx + hw * r - ax) * f * .5, ay + (y0 - ay) * f * .78);
      c.lineTo(ax + (bx - hw * r - ax) * f * .3, ay + (y0 - ay) * f * .9);
      c.lineTo(ax + (bx - hw * r - ax) * f, ay + (y0 - ay) * f);
      c.closePath(); c.fill();
    }
  }
  const TREE_SPOTS = [[-.42, -.22], [.02, -.34], [.44, -.18], [-.52, .14], [-.08, .06], [.36, .16], [-.28, .44], [.16, .46], [.52, .44]];
  function drawTrees(c, img, cx, cy, r, x, y, dense) {
    if (!img) return;
    const cell = img.width / 4;
    const list = TREE_SPOTS.filter((_, i) => dense || i % 4 !== 3).map(([dx, dy], i) => [cx + (dx + (rnd(x, y, i) - .5) * .14) * r, cy + (dy + (rnd(x, y, i + 9) - .5) * .1) * r, Math.floor(rnd(x, y, i + 17) * 16), .44 + rnd(x, y, i + 23) * .16]);
    list.sort((a, b) => a[1] - b[1]);
    for (const [tx, ty, k, sz] of list) {
      const w = sz * r, h = sz * r;
      c.fillStyle = 'rgba(10,16,4,.32)';
      c.beginPath(); c.ellipse(tx + w * .08, ty, w * .36, w * .12, 0, 0, Math.PI * 2); c.fill();
      c.drawImage(img, (k % 4) * cell, Math.floor(k / 4) * cell, cell, cell, tx - w / 2, ty - h * .92, w, h);
    }
  }
  function drawRoads(c, g, r) {
    const cityAt = new Set(g.s.cities.map(q => key(q.x, q.y)));
    const roadOn = q => q && (q.route >= 0 || cityAt.has(key(q.x, q.y)));
    const segs = [];
    for (const p of g.list) {
      if (!roadOn(p)) continue;
      const [cx, cy] = center(p.x, p.y);
      let any = false;
      for (let d = 0; d < 6; d++) {
        const n = neighbor(p.x, p.y, d);
        if (!roadOn(n)) continue;
        any = true;
        const [nx, ny] = center(n.x, n.y);
        segs.push([cx, cy, (cx + nx) / 2, (cy + ny) / 2, Math.max(p.route, n.route)]);
      }
      if (!any && !cityAt.has(key(p.x, p.y))) segs.push([cx - r * .25, cy + r * .1, cx + r * .25, cy - r * .1, p.route]);
    }
    c.lineCap = 'round';
    for (const pass of [0, 1]) for (const [x1, y1, x2, y2, rail] of segs) {
      c.strokeStyle = pass ? (rail > 0 ? '#3b3a38' : '#a07a4c') : 'rgba(35,24,12,.55)';
      c.lineWidth = Math.max(pass ? 2 : 4, r * (pass ? .09 : .15));
      c.beginPath(); c.moveTo(x1, y1); c.lineTo(x2, y2); c.stroke();
    }
  }
  function terrainLayer() {
    const g = st.g, r = st.r, dpr = window.devicePixelRatio || 1, W = cv.width, H = cv.height;
    const id = st.pz.id + '|' + W + '|' + H + '|' + r;
    if (st.terrain && st.terrain.id === id) return st.terrain.c;
    const tc = canvasOf(W, H), t = tc.getContext('2d');
    const mc = canvasOf(W, H), m = mc.getContext('2d');
    const lc = canvasOf(W, H), l = lc.getContext('2d');
    const cls = new Map(g.list.map(p => [p.i, groundClass(p)]));
    const pts = g.list.map(p => [p, center(p.x, p.y)]);
    for (const layer of GROUND) {
      const mine = pts.filter(([p]) => cls.get(p.i) === layer.cls);
      if (!mine.length) continue;
      m.setTransform(1, 0, 0, 1, 0, 0); m.clearRect(0, 0, W, H); m.setTransform(dpr, 0, 0, dpr, 0, 0);
      for (const [, [cx, cy]] of mine) {
        const gr = m.createRadialGradient(cx, cy, 0, cx, cy, r * 1.24);
        gr.addColorStop(0, '#000'); gr.addColorStop(.62, '#000'); gr.addColorStop(1, 'rgba(0,0,0,0)');
        m.fillStyle = gr; m.fillRect(cx - r * 1.3, cy - r * 1.3, r * 2.6, r * 2.6);
        hexOn(m, cx, cy, r * 1.01); m.fillStyle = '#000'; m.fill();
      }
      l.setTransform(1, 0, 0, 1, 0, 0); l.globalCompositeOperation = 'source-over'; l.globalAlpha = 1; l.clearRect(0, 0, W, H); l.setTransform(dpr, 0, 0, dpr, 0, 0);
      if (layer.base) { l.fillStyle = rgb(layer.base); l.fillRect(0, 0, st.cssW, st.cssH); }
      const img = st.tex[layer.tex];
      if (img) {
        const pat = l.createPattern(img, 'repeat'), k = layer.span * SQ3 * r / img.width;
        pat.setTransform(new DOMMatrix([k, 0, 0, k, 0, 0]));
        l.globalAlpha = layer.base ? layer.texAlpha : 1; l.fillStyle = pat; l.fillRect(0, 0, st.cssW, st.cssH); l.globalAlpha = 1;
      }
      if (layer.over) { l.fillStyle = rgb(layer.over, layer.over[3]); l.fillRect(0, 0, st.cssW, st.cssH); }
      l.setTransform(1, 0, 0, 1, 0, 0); l.globalCompositeOperation = 'destination-in'; l.drawImage(mc, 0, 0); l.globalCompositeOperation = 'source-over';
      t.drawImage(lc, 0, 0);
    }
    t.setTransform(dpr, 0, 0, dpr, 0, 0);
    for (const [p, [cx, cy]] of pts) { hexOn(t, cx, cy, r); t.strokeStyle = 'rgba(0,0,0,.2)'; t.lineWidth = 1; t.stroke(); }
    for (const [p, [cx, cy]] of pts) {
      if (p.mtn) drawMountain(t, cx, cy, r, p.ter === 'TERRAIN_SNOW');
      else if (p.hills) drawHills(t, cx, cy, r, p.x, p.y);
    }
    drawRoads(t, g, r);
    const maps = st.atlas.maps;
    for (const [p, [cx, cy]] of pts) {
      if (p.feat === 'FEATURE_FOREST') drawTrees(t, st.tex.forest, cx, cy, r, p.x, p.y, !p.hills);
      else if (p.feat === 'FEATURE_JUNGLE') drawTrees(t, st.tex.jungle, cx, cy, r, p.x, p.y, !p.hills);
      else if (p.feat && !/MARSH|FLOOD_PLAINS|ICE/.test(p.feat) && maps.feature[p.feat]) spriteOn(t, maps.feature[p.feat], cx - r * .6, cy - r * .6, r * 1.2, r * 1.2);
      if (p.imp && maps.improvement[p.imp]) spriteOn(t, maps.improvement[p.imp], cx + r * .1, cy + r * .08, r * .66, r * .66);
    }
    st.terrain = { id, c: tc };
    return tc;
  }
  function shieldPath(x, y, w, h) {
    const l = x - w / 2, rr = x + w / 2, t = y - h / 2, b = y + h / 2, k = w * .2;
    ctx.beginPath();
    ctx.moveTo(l + k, t); ctx.lineTo(rr - k, t); ctx.quadraticCurveTo(rr, t, rr, t + k);
    ctx.lineTo(rr, y + h * .06);
    ctx.quadraticCurveTo(rr, b - h * .16, x, b);
    ctx.quadraticCurveTo(l, b - h * .16, l, y + h * .06);
    ctx.lineTo(l, t + k); ctx.quadraticCurveTo(l, t, l + k, t);
    ctx.closePath();
  }
  function flagPath(kind, x, y, w, h) {
    if (kind === 'civ') { ctx.beginPath(); ctx.arc(x, y, w / 2, 0, Math.PI * 2); return; }
    if (kind === 'trade') { ctx.beginPath(); ctx.moveTo(x, y - h / 2); ctx.lineTo(x + w / 2, y); ctx.lineTo(x, y + h / 2); ctx.lineTo(x - w / 2, y); ctx.closePath(); return; }
    shieldPath(x, y, w, h);
  }
  function drawFlag(u, cx, cy, scale, state) {
    const r = st.r * scale, pl = player(u.owner);
    const kind = u.civilian ? (/CARAVAN|CARGO/.test(u.type) ? 'trade' : 'civ') : 'mil';
    const w = r * (kind === 'mil' ? .86 : .9), h = kind === 'mil' ? r * 1.0 : w;
    const hold = state.holdKind.get(u.id);
    const sel = st.view === 'mine' && st.sel === u.id;
    ctx.save();
    ctx.shadowColor = 'rgba(0,0,0,.6)'; ctx.shadowBlur = r * .16; ctx.shadowOffsetY = r * .05;
    flagPath(kind, cx, cy, w, h); ctx.fillStyle = rgb(pl.c1); ctx.fill();
    ctx.restore();
    ctx.save();
    flagPath(kind, cx, cy, w, h); ctx.clip();
    const gr = ctx.createLinearGradient(cx, cy - h / 2, cx, cy + h / 2);
    gr.addColorStop(0, 'rgba(255,255,255,.3)'); gr.addColorStop(.42, 'rgba(255,255,255,0)'); gr.addColorStop(1, 'rgba(0,0,0,.3)');
    ctx.fillStyle = gr; ctx.fillRect(cx - w, cy - h, w * 2, h * 2);
    const ic = tinted(st.atlas.maps.unit[u.type] || 'sv_unit', pl.c1, pl.c2);
    const isz = w * (kind === 'mil' ? 1.02 : .98);
    if (ic) ctx.drawImage(ic, cx - isz / 2, cy - isz / 2 - h * (kind === 'mil' ? .04 : 0), isz, isz);
    ctx.restore();
    if (hold === 'fortify' || hold === 'heal') {
      flagPath(kind, cx, cy, w + r * .22, h + r * .22);
      ctx.lineWidth = Math.max(3, r * .1); ctx.strokeStyle = 'rgba(0,0,0,.7)'; ctx.stroke();
      ctx.lineWidth = Math.max(2, r * .07); ctx.strokeStyle = hold === 'heal' ? '#9fe08a' : '#d9cfae'; ctx.stroke();
    }
    flagPath(kind, cx, cy, w, h);
    ctx.lineWidth = Math.max(2.5, r * .1); ctx.strokeStyle = 'rgba(0,0,0,.75)'; ctx.stroke();
    ctx.lineWidth = Math.max(1.5, r * .055); ctx.strokeStyle = rgb(pl.c2, .95); ctx.stroke();
    if (sel) { flagPath(kind, cx, cy, w + r * .3, h + r * .3); ctx.lineWidth = 3; ctx.strokeStyle = '#ffd56a'; ctx.stroke(); }
    const hp = state.hp.has(u.id) ? state.hp.get(u.id) : (u.maxhp || 100), max = u.maxhp || 100;
    if (!u.civilian && hp < max) {
      const bw = Math.max(4, r * .13), bh = h * .9, bx = cx - w / 2 - bw - r * .05, by = cy - bh / 2;
      ctx.fillStyle = 'rgba(0,0,0,.75)'; ctx.fillRect(bx - 1, by - 1, bw + 2, bh + 2);
      const f = Math.max(0, hp / max);
      ctx.fillStyle = f > .5 ? '#7fd36a' : f > .25 ? '#e8c34a' : '#e0603f';
      ctx.fillRect(bx, by + bh * (1 - f), bw, bh * f);
    }
    if (ours(u) && st.view === 'mine' && (state.attacked.has(u.id) || state.moves.get(u.id) <= 0 || state.held.has(u.id))) {
      flagPath(kind, cx, cy, w, h); ctx.fillStyle = 'rgba(10,16,22,.42)'; ctx.fill();
    }
  }
  function drawToken(u, cx, cy, scale, state) {
    if (normalView()) drawFlag(u, cx, cy, scale, state);
    else drawUnit(u, cx, cy, scale, state);
  }
  function normalView() { return st.style === 'normal' && !!st.tex; }
  function setStyle(v) {
    st.style = v;
    try { localStorage.setItem('mapStyle', v); } catch (e) { }
    el('styleNormal').setAttribute('aria-pressed', String(v === 'normal'));
    el('styleStrategic').setAttribute('aria-pressed', String(v !== 'normal'));
    if (st.g) draw();
  }

  function viewState() {''')

rep('''    const seenPlot = p => p.rev || vis.has(p.i);
    for (const p of g.list) {''', '''    const seenPlot = p => p.rev || vis.has(p.i);
    const normal = normalView();
    if (normal) {
      ctx.save(); ctx.setTransform(1, 0, 0, 1, 0, 0); ctx.drawImage(terrainLayer(), 0, 0); ctx.restore();
      for (const p of g.list) {
        const [cx, cy] = center(p.x, p.y);
        st.centers.push([cx, cy, p]);
        if (!seenPlot(p)) { hexPath(cx, cy, r * 1.02); ctx.fillStyle = '#070c11'; ctx.fill(); hexPath(cx, cy, r); ctx.strokeStyle = 'rgba(255,255,255,.04)'; ctx.lineWidth = 1; ctx.stroke(); }
        else if (!vis.has(p.i)) { hexPath(cx, cy, r); ctx.fillStyle = 'rgba(12,16,22,.5)'; ctx.fill(); }
      }
    }
    for (const p of normal ? [] : g.list) {''')
rep('''    for (const [cx, cy, p] of st.centers) {
      if (!seenPlot(p)) { hexPath(cx, cy, r); ctx.strokeStyle = 'rgba(255,255,255,.04)'; ctx.lineWidth = 1; ctx.stroke(); continue; }''', '''    for (const [cx, cy, p] of normal ? [] : st.centers) {
      if (!seenPlot(p)) { hexPath(cx, cy, r); ctx.strokeStyle = 'rgba(255,255,255,.04)'; ctx.lineWidth = 1; ctx.stroke(); continue; }''')
rep('''      hexPath(cx, cy, r);
      ctx.fillStyle = rgb(borderColor(player(p.owner)), .13);
      ctx.fill();''', '''      hexPath(cx, cy, r);
      ctx.fillStyle = rgb(borderColor(player(p.owner)), normal ? .1 : .13);
      ctx.fill();''')
rep('''          ctx.strokeStyle = '#3d8fd6'; ctx.lineWidth = Math.max(3, r * .14);''', '''          ctx.strokeStyle = normal ? '#4a9ad0' : '#3d8fd6'; ctx.lineWidth = Math.max(3, r * (normal ? .16 : .14));''')
rep('''      for (const sp of spots(sel, state)) {
        const [cx, cy] = center(sp.x, sp.y);
        drawSprite('sv_movementnodeoneturn', cx - r * .24, cy - r * .24, r * .48, r * .48, sp.left > 0 ? .95 : .55);''', '''      for (const sp of spots(sel, state)) {
        const [cx, cy] = center(sp.x, sp.y);
        if (normal) {
          hexPath(cx, cy, r * .9); ctx.fillStyle = sp.left > 0 ? 'rgba(80,170,255,.24)' : 'rgba(80,170,255,.1)'; ctx.fill();
          ctx.lineWidth = sp.left > 0 ? 2 : 1.2; ctx.strokeStyle = sp.left > 0 ? 'rgba(150,215,255,.9)' : 'rgba(150,215,255,.5)'; ctx.stroke();
        } else drawSprite('sv_movementnodeoneturn', cx - r * .24, cy - r * .24, r * .48, r * .48, sp.left > 0 ? .95 : .55);''')
rep('''      list.filter(u => !u.civilian).forEach((u, i) => drawUnit(u, cx + (city ? r * .5 : 0) + i * r * .3, cy - (city ? r * .45 : 0) + i * r * .2, city ? .78 : 1, state));
      list.filter(u => u.civilian).forEach((u, i) => drawUnit(u, cx - r * .45 + i * r * .18, cy + r * .42, .62, state));''', '''      list.filter(u => !u.civilian).forEach((u, i) => drawToken(u, cx + (city ? r * .5 : 0) + i * r * .3, cy - (city ? r * .45 : 0) + i * r * .2, city ? .78 : 1, state));
      list.filter(u => u.civilian).forEach((u, i) => drawToken(u, cx - r * .45 + i * r * .18, cy + r * .42, .62, state));''')
rep('''      drawUnit(Object.assign({}, live || {}, { id: -1, owner: m.owner, type: m.type, civilian: 0, maxhp: 100 }), cx, cy, .9, state);''', '''      drawToken(Object.assign({}, live || {}, { id: -1, owner: m.owner, type: m.type, civilian: 0, maxhp: 100 }), cx, cy, .9, state);''')
rep('''      const [cx, cy] = center(k.tx, k.ty);
      drawSprite('sv_movementnodeattack', cx - r * .42, cy - r * .42, r * .84, r * .84, .85);''', '''      const [cx, cy] = center(k.tx, k.ty);
      if (normal) { hexPath(cx, cy, r * .9); ctx.fillStyle = 'rgba(230,70,50,.22)'; ctx.fill(); ctx.lineWidth = 2.5; ctx.strokeStyle = '#ff6a4a'; ctx.stroke(); }
      else drawSprite('sv_movementnodeattack', cx - r * .42, cy - r * .42, r * .84, r * .84, .85);''')
rep('''    el('viewMine').addEventListener('click',''', '''    el('styleNormal').addEventListener('click', () => setStyle('normal'));
    el('styleStrategic').addEventListener('click', () => setStyle('strategic'));
    try { if (localStorage.getItem('mapStyle') === 'strategic') setStyle('strategic'); } catch (e) { }
    loadTextures();
    el('viewMine').addEventListener('click',''')
open(p, 'w', encoding='utf-8').write(s)
print('ok')

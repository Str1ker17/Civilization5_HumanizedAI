p = 'site/index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

rep('''        if (!best.has(to.i) || left > best.get(to.i)) { best.set(to.i, left); queue.push(to.i); }''', '''        if (!best.has(to.i) || left > best.get(to.i)) { best.set(to.i, left); prev.set(to.i, cur); queue.push(to.i); }''')
rep('''    best.set(start.i, state.moves.get(u.id));
    const queue = [start.i];''', '''    best.set(start.i, state.moves.get(u.id));
    const prev = new Map();
    best.prev = prev;
    const queue = [start.i];''')

rep('''      <button class="ai-toggle" id="aiToggle"''', '''      <button class="ai-toggle threat-toggle" id="threatToggle" type="button" aria-pressed="false" title="Карта угроз: сколько урона прилетит в ход противника">!</button>
      <div class="summary" id="summary" hidden></div>
      <button class="ai-toggle" id="aiToggle"''')
rep('''.ai-toggle[aria-pressed="true"] { background: var(--gold); color: #1a1408; }''', '''.ai-toggle[aria-pressed="true"] { background: var(--gold); color: #1a1408; }
.threat-toggle { top: 62px; }
.threat-toggle[aria-pressed="true"] { background: #d4402e; border-color: #ffb09e; color: #fff4e8; }
.tab svg { width: 11px; height: 11px; margin-left: 3px; vertical-align: -1px; fill: none; stroke: currentColor; stroke-width: 2.2; stroke-linecap: round; stroke-linejoin: round; }
.summary { position: absolute; left: 50%; top: 50%; transform: translate(-50%, -50%); z-index: 30; width: min(440px, calc(100% - 40px)); background: rgba(13, 21, 29, .97); border: 1px solid var(--gold); border-radius: 8px; padding: 14px 16px; box-shadow: 0 8px 30px rgba(0,0,0,.7); }
.summary h3 { margin: 0 0 10px; font-family: var(--font-ui); color: var(--gold); font-size: 17px; letter-spacing: .04em; text-transform: uppercase; }
.summary table { width: 100%; border-collapse: collapse; font-size: 14px; }
.summary th, .summary td { padding: 5px 6px; border-bottom: 1px solid var(--line); text-align: left; vertical-align: top; }
.summary th { color: var(--muted); font-weight: 400; }
.summary td.you { color: #dff3d4; }
.summary td.ai { color: #f6d8a8; }
.summary .later { margin: 10px 0 12px; color: var(--fg); font-size: 14px; }
.summary .row { display: flex; justify-content: flex-end; }''')

rep('''      b.textContent = String(i + 1);''', '''      b.textContent = String(i + 1);
      const kindIcon = { siege: '<path d="M5 21V10h2V7h2v3h2V7h2v3h2V7h2v3h2v11zM10 21v-4h4v4"/>', battle: '<path d="M4 4l10 10M20 4L10 14M5 19l3-3M19 19l-3-3M14 14l-2 2M10 14l2 2"/>', defense: '<path d="M12 3l7 3v5c0 4.6-3 8-7 10-4-2-7-5.4-7-10V6z"/>' }[it.kind || 'siege'];
      b.insertAdjacentHTML('beforeend', '<svg viewBox="0 0 24 24" aria-hidden="true">' + kindIcon + '</svg>');''')

rep('''      for (const sp of spots(sel, state)) {
        const [cx, cy] = center(sp.x, sp.y);
        if (normal) {
          hexPath(cx, cy, r * .9); ctx.fillStyle = sp.left > 0 ? 'rgba(80,170,255,.24)' : 'rgba(80,170,255,.1)'; ctx.fill();
          ctx.lineWidth = sp.left > 0 ? 2 : 1.2; ctx.strokeStyle = sp.left > 0 ? 'rgba(150,215,255,.9)' : 'rgba(150,215,255,.5)'; ctx.stroke();
        }''', '''      const zone = spots(sel, state);
      const zoneSet = new Set(zone.map(sp => st.g.plots.get(key(sp.x, sp.y)).i));
      const sp0 = state.pos.get(sel.id), home = st.g.plots.get(key(sp0[0], sp0[1]));
      if (home) zoneSet.add(home.i);
      for (const sp of zone) { const [cx, cy] = center(sp.x, sp.y); hexPath(cx, cy, r); ctx.fillStyle = sp.left > 0 ? 'rgba(70,160,255,.26)' : 'rgba(70,160,255,.14)'; ctx.fill(); }
      strokeRegion(zoneSet, 'rgba(0,0,0,.55)', 5, null);
      strokeRegion(zoneSet, '#7cc8ff', 2.5, null);
      for (const sp of zone) {
        const [cx, cy] = center(sp.x, sp.y);''')
rep('''    const byPlot = new Map();''', '''    if (sel && st.hover && !state.attacked.has(sel.id) && state.moves.get(sel.id) > 0) drawPath(sel, state, st.hover);
    if (st.threat && st.view === 'mine') drawThreat(state);
    drawRings(state, sel);
    const byPlot = new Map();''')
rep('''    if (sel && isGeneral(sel) && st.view === 'mine') {
      const gp = state.pos.get(sel.id);
      ctx.save(); ctx.setLineDash([5, 4]); ctx.strokeStyle = 'rgba(255,213,106,.75)'; ctx.lineWidth = 1.5;
      for (const [cx, cy, q] of st.centers) if (hexDistance(gp[0], gp[1], q.x, q.y) <= GENERAL_RANGE) { hexPath(cx, cy, r * .82); ctx.stroke(); }
      ctx.restore();
    }''', '')
rep('''  function borderColor(pl) {''', '''  function strokeRegion(set, color, width, dash) {
    const r = st.r;
    ctx.save();
    if (dash) ctx.setLineDash(dash);
    ctx.strokeStyle = color; ctx.lineWidth = width; ctx.lineCap = 'round';
    ctx.beginPath();
    for (const i of set) {
      const p = st.g.list[i];
      const [cx, cy] = center(p.x, p.y);
      for (let d = 0; d < 6; d++) {
        const n = neighbor(p.x, p.y, d);
        if (n && set.has(n.i)) continue;
        const a = corner(cx, cy, d, r), b = corner(cx, cy, (d + 1) % 6, r);
        ctx.moveTo(a[0], a[1]); ctx.lineTo(b[0], b[1]);
      }
    }
    ctx.stroke();
    ctx.restore();
  }
  function disc(x, y, radius) {
    const set = new Set();
    for (const p of st.g.list) if (hexDistance(p.x, p.y, x, y) <= radius) set.add(p.i);
    return set;
  }
  function drawRings(state, sel) {
    const s = S();
    for (const c of s.cities) {
      const k = key(c.x, c.y);
      if (!atWar(state.cityOwner.get(k)) || !st.g.plots.has(k)) continue;
      strokeRegion(disc(c.x, c.y, c.range || 2), 'rgba(255,110,70,.75)', 2, [7, 5]);
    }
    for (const g of s.units) {
      if (!ours(g) || !isGeneral(g) || state.dead.has(g.id)) continue;
      const q = state.pos.get(g.id);
      const hot = sel && sel.id === g.id && st.view === 'mine';
      strokeRegion(disc(q[0], q[1], GENERAL_RANGE), hot ? 'rgba(255,213,106,.95)' : 'rgba(255,213,106,.4)', hot ? 2.5 : 1.5, [4, 4]);
    }
  }
  function drawPath(sel, state, hk) {
    const best = reach(sel, state);
    const tgt = st.g.plots.get(hk);
    if (!tgt || !best.has(tgt.i) || !spots(sel, state).some(sp => sp.x === tgt.x && sp.y === tgt.y)) return;
    const chain = [];
    for (let i = tgt.i, guard = 0; i != null && guard < 64; i = best.prev.get(i), guard++) chain.push(i);
    chain.reverse();
    const pts = chain.map(i => center(st.g.list[i].x, st.g.list[i].y));
    ctx.save();
    ctx.lineCap = 'round'; ctx.lineJoin = 'round';
    for (const [w, col] of [[6, 'rgba(0,0,0,.6)'], [3, '#f3efe2']]) {
      ctx.setLineDash(w === 3 ? [2, 7] : []);
      ctx.strokeStyle = col; ctx.lineWidth = w;
      ctx.beginPath(); pts.forEach(([x, y], j) => j ? ctx.lineTo(x, y) : ctx.moveTo(x, y)); ctx.stroke();
    }
    ctx.restore();
    const left = best.get(tgt.i), [ex, ey] = pts[pts.length - 1];
    label(ex, ey - st.r * .62, left > 0 ? 'осталось ' + (left / 60).toFixed(1).replace('.0', '') : 'ход кончится', left > 0 ? '#cfe9ff' : '#ffd2c4');
  }
  function drawThreat(state) {
    const sel = st.sel != null ? unitById(st.sel) : null;
    const o = sel && !sel.civilian ? opt(sel.id) : null;
    if (o && o.danger) {
      const pos = state.pos.get(sel.id);
      const ks = new Set(o.danger.map(d => key(d[0], d[1]))); ks.add(key(pos[0], pos[1]));
      for (const k of ks) {
        const [x, y] = k.split(',').map(Number);
        if (!st.g.plots.has(k)) continue;
        const dz = danger(sel, state, x, y);
        if (!dz || !dz.total) continue;
        const [cx, cy] = center(x, y);
        hexPath(cx, cy, st.r);
        ctx.fillStyle = dz.dies === 'units' ? 'rgba(200,30,20,.5)' : dz.dies === 'city' ? 'rgba(235,110,20,.45)' : dz.total * 2 >= dz.hp ? 'rgba(240,160,40,.32)' : 'rgba(240,220,80,.22)';
        ctx.fill();
      }
      return;
    }
    const cnt = new Map();
    for (const op of S().options) for (const d of (op.danger || [])) {
      const alive = d[2].filter(e => e[0] === 0 ? atWar(state.cityOwner.get(key(e[1], e[2]))) : S().units.some(q => q.owner === e[1] && (q.engineId != null ? q.engineId === e[2] : q.id === e[2]) && !state.dead.has(q.id))).length;
      const k = key(d[0], d[1]);
      if (alive) cnt.set(k, Math.max(cnt.get(k) || 0, alive));
    }
    for (const [k, n] of cnt) {
      if (!st.g.plots.has(k)) continue;
      const [x, y] = k.split(',').map(Number);
      const [cx, cy] = center(x, y);
      hexPath(cx, cy, st.r); ctx.fillStyle = 'rgba(220,50,30,' + (.12 + .08 * Math.min(n, 4)) + ')'; ctx.fill();
    }
  }
  function borderColor(pl) {''')

rep('''  function onMove(e) {
    if (st.drag && st.drag.moved) return;
    const { p, x, y } = eventPlot(e);''', '''  function onMove(e) {
    if (st.drag && st.drag.moved) return;
    const { p, x, y } = eventPlot(e);
    const hk = p ? key(p.x, p.y) : null;
    if (hk !== st.hover) { st.hover = hk; if (st.sel != null && st.view === 'mine') draw(); }''')
rep('''    cv.addEventListener('mouseleave', () => { el('tip').hidden = true; el('duel').hidden = true; });''', '''    cv.addEventListener('mouseleave', () => { el('tip').hidden = true; el('duel').hidden = true; if (st.hover) { st.hover = null; draw(); } });
    el('threatToggle').addEventListener('click', () => { st.threat = !st.threat; el('threatToggle').setAttribute('aria-pressed', String(st.threat)); draw(); });''')

rep('''  async function endTurn() {
    if (!(await save(true))) return;
    const n = st.index.length, cur = st.index.findIndex(it => it.id === st.pz.id);
    for (let k = 1; k < n; k++) {
      const it = st.index[(cur + k) % n];
      if (!isDone(st.answers[it.id])) { location.hash = it.id; return; }
    }
    el('status').textContent = 'Все задачи пака решены. Claude прочитает ответы.';
  }''', '''  function goNextUnsolved() {
    const n = st.index.length, cur = st.index.findIndex(it => it.id === st.pz.id);
    for (let k = 1; k < n; k++) {
      const it = st.index[(cur + k) % n];
      if (!isDone(st.answers[it.id])) { location.hash = it.id; return; }
    }
    el('status').textContent = 'Все задачи пака решены. Claude прочитает ответы.';
  }
  function turnSummary() {
    const s = S(), s0 = initialState(), s1 = stateAfter(st.plan);
    const tk = key(s.target[0], s.target[1]);
    const city = s.cities.find(c => key(c.x, c.y) === tk && atWar(c.owner));
    const mine = { cityDmg: city ? s0.cityHp.get(tk) - s1.cityHp.get(tk) : 0, captured: city ? s1.cityOwner.get(tk) === s.player : false,
      killed: s.units.filter(u => !ours(u) && !u.civilian && s1.dead.has(u.id)).length,
      lost: s.units.filter(u => ours(u) && !u.civilian && s1.dead.has(u.id)).length, risk: 0 };
    if (mine.captured) mine.cityDmg = s0.cityHp.get(tk);
    for (const u of s.units) {
      if (!ours(u) || u.civilian || s1.dead.has(u.id) || !opt(u.id)) continue;
      const q = s1.pos.get(u.id), dz = danger(u, s1, q[0], q[1]);
      if (dz && dz.dies) mine.risk++;
    }
    const ai = { cityDmg: 0, captured: false, killed: 0, lost: 0 };
    let left = city ? city.hp : 0;
    const foeHp = new Map(), ourHp = new Map();
    for (const u of s.units) { if (!ours(u) && !u.civilian) foeHp.set(key(u.x, u.y), u.hp); if (ours(u)) ourHp.set(u.id, u.hp); }
    for (const a of st.pz.ai || []) {
      if (!a.to || a.dealt == null) continue;
      const k = key(a.to[0], a.to[1]);
      if (city && k === tk) {
        if (a.kind === 'melee' && a.dealt >= left) { ai.captured = true; ai.cityDmg += left; left = 0; }
        else { const d = a.kind === 'ranged' ? Math.min(a.dealt, Math.max(0, left - 1)) : Math.min(a.dealt, left); ai.cityDmg += d; left -= d; }
      } else if (foeHp.has(k)) {
        const h = foeHp.get(k) - a.dealt;
        if (h <= 0 && foeHp.get(k) > 0) ai.killed++;
        foeHp.set(k, h);
      }
      if (a.taken && a.id != null && ourHp.has(a.id)) { const h = ourHp.get(a.id) - a.taken; if (h <= 0 && ourHp.get(a.id) > 0) ai.lost++; ourHp.set(a.id, h); }
    }
    return { city, mine, ai, after: st.pz.after || null };
  }
  function showSummary() {
    const box = el('summary');
    const r = turnSummary();
    const h = document.createElement('h3'); h.textContent = 'Итог хода';
    const t = document.createElement('table');
    const row = (name, you, ai) => { const tr = document.createElement('tr'); const th = document.createElement('th'); th.textContent = name; const a = document.createElement('td'); a.className = 'you'; a.textContent = you; const b = document.createElement('td'); b.className = 'ai'; b.textContent = ai; tr.append(th, a, b); t.append(tr); };
    row('', 'Ты', 'ИИ');
    if (r.city) row('Город ' + r.city.name, (r.mine.captured ? 'взят' : '-' + r.mine.cityDmg + ' HP'), (r.ai.captured ? 'взят' : '-' + r.ai.cityDmg + ' HP'));
    row('Убито врагов', String(r.mine.killed), String(r.ai.killed));
    row('Свои потери', String(r.mine.lost), String(r.ai.lost));
    row('Под угрозой гибели', String(r.mine.risk), 'нет данных');
    const later = document.createElement('p'); later.className = 'later';
    const a = r.after;
    if (a && r.city) later.textContent = a.capture ? 'В партии ИИ взял ' + r.city.name + ' на ходу ' + a.capture + (a.capture > S().turn ? ' (через ' + (a.capture - S().turn) + ')' : '') + '.' : 'В партии ИИ не взял ' + r.city.name + ' до конца игры.';
    else if (a && a.lost && a.lost.length) later.textContent = 'В партии ИИ потерял в ход противника: ' + a.lost.map(unitName).join(', ') + '.';
    else if (a) later.textContent = 'В партии ИИ в ход противника юнитов не потерял.';
    else later.textContent = 'Данных о продолжении партии нет.';
    const rw = document.createElement('div'); rw.className = 'row';
    const btn = document.createElement('button'); btn.className = 'btn primary'; btn.type = 'button'; btn.textContent = 'Дальше';
    btn.addEventListener('click', () => { box.hidden = true; goNextUnsolved(); });
    rw.append(btn);
    box.replaceChildren(h, t, later, rw);
    box.hidden = false;
    btn.focus();
  }
  async function endTurn() {
    if (!(await save(true))) return;
    showSummary();
  }''')
open(p, 'w', encoding='utf-8').write(s)
print('ok')

p = 'site/index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

rep('''        const prey = !u.civilian && S().units.some(e => !ours(e) && e.civilian && atWar(e.owner) && capturable(e) && !state.dead.has(e.id) && state.pos.get(e.id)[0] === to.x && state.pos.get(e.id)[1] === to.y && known(state, e));
        const left = (code >= 9999 || prey || zocSlowed(u, from, to, state)) ? 0 : Math.max(0, m - code);''', '''        const left = (code >= 9999 || zocSlowed(u, from, to, state)) ? 0 : Math.max(0, m - code);''')
rep('''      const mine = new Set(spots(u, state).filter(p => hexDistance(u.x, u.y, p.x, p.y) <= radius).map(p => key(p.x, p.y)));''', '''      const rb = reach(u, state);
      const civAt = i => S().units.some(e => !ours(e) && e.civilian && e.x === st.g.list[i].x && e.y === st.g.list[i].y);
      const viaCivilian = k => { const t = st.g.plots.get(k); for (let i = rb.prev.get(t.i); i != null && rb.prev.has(i); i = rb.prev.get(i)) if (civAt(i)) return true; return false; };
      const mine = new Set(spots(u, state).filter(p => hexDistance(u.x, u.y, p.x, p.y) <= radius && !viaCivilian(key(p.x, p.y))).map(p => key(p.x, p.y)));''')

rep("rev: p.length > 11 ? p[11] : 1, stat: p.length > 12 ? p[12] : p[10] };", "rev: p.length > 11 ? p[11] : 1, stat: p.length > 12 ? p[12] : p[10], pil: p.length > 13 ? p[13] : 0 };")
rep("hurt: new Set(), cityStruck: new Set() };", "hurt: new Set(), cityStruck: new Set(), pillaged: new Set() };")
rep('''  function apply(state, a) {
    state.vis = null;''', '''  function apply(state, a) {
    state.vis = null;
    if (a.t === 'pillage') {
      const pu = unitById(a.unit), pl = st.g.plots.get(key(a.at[0], a.at[1]));
      if (!pu || !pl) return;
      state.pillaged.add(pl.i); state.acted.add(pu.id);
      if (!pu.fpm) state.moves.set(pu.id, Math.max(0, state.moves.get(pu.id) - S().rules.moveDenom));
      state.hp.set(pu.id, Math.min(pu.maxhp || 100, state.hp.get(pu.id) + (a.heal || 0)));
      return;
    }''')
rep('''  function swapWith(sel, state, p) {''', '''  const IMP_RU = { FARM: 'ферма', MINE: 'шахта', PASTURE: 'пастбище', PLANTATION: 'плантация', CAMP: 'лагерь', LUMBERMILL: 'лесопилка', QUARRY: 'каменоломня', FISHING_BOATS: 'рыбацкие лодки', TRADING_POST: 'фактория', FORT: 'форт', CUSTOMS_HOUSE: 'таможня', ACADEMY: 'академия', MANUFACTORY: 'мануфактура', WELL: 'скважина', OFFSHORE_PLATFORM: 'платформа', BARBARIAN_CAMP: 'лагерь варваров' };
  const impName = t => { const k = String(t || '').replace('IMPROVEMENT_', ''); return IMP_RU[k] || k.toLowerCase().replace(/_/g, ' '); };
  function pillageInfo(u, state) {
    if (!u || u.civilian || !u.pil || !ours(u) || state.dead.has(u.id) || state.moves.get(u.id) <= 0) return null;
    const q = state.pos.get(u.id), pl = st.g.plots.get(key(q[0], q[1]));
    if (!pl || !pl.pil || state.pillaged.has(pl.i)) return null;
    const dmg = (u.maxhp || 100) - state.hp.get(u.id);
    const heal = pl.pil === 2 && pl.owner >= 0 ? (u.hop ? dmg : Math.min(dmg, 25)) : 0;
    return { pl, heal, what: pl.pil === 2 ? impName(pl.imp) : 'дорога' };
  }
  function swapWith(sel, state, p) {''')
rep('''    if (a.t === 'swap') return name''', '''    if (a.t === 'pillage') return name + ' грабит: ' + (a.what || '?') + (a.heal ? ', +' + a.heal + ' HP' : '');
    if (a.t === 'swap') return name''')

rep('''          <button class="ub-icon" id="ubFree" type="button"''', '''          <button class="ub-icon" id="ubPillage" type="button" title="Грабить улучшение или дорогу на этой клетке" aria-label="Грабить" hidden><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3c1 3 4 4.5 4 8.5a4 4 0 0 1-8 0c0-2 1-3 2-4 0 2 1 3 2 3 0-3-1-5 0-7.5zM5 21h14"/></svg></button>
          <button class="ub-icon" id="ubFree" type="button"''')
rep('''        <button class="btn" id="holdWake" type="button" hidden title="Отменить приказ: юнит снова может ходить">Активировать</button>''', '''        <button class="btn" id="holdWake" type="button" hidden title="Отменить приказ: юнит снова может ходить">Активировать</button>
        <button class="btn" id="holdPillage" type="button" hidden title="Грабить улучшение или дорогу на этой клетке">Грабить</button>''')
rep('''      const asleep = state.held.has(sel.id);
      for (const id of ['ubHeal', 'ubFortify', 'ubStand', 'ubFree']) el(id).hidden = asleep;
      el('ubWake').hidden = !asleep;''', '''      const asleep = state.held.has(sel.id);
      for (const id of ['ubHeal', 'ubFortify', 'ubStand', 'ubFree']) el(id).hidden = asleep;
      el('ubWake').hidden = !asleep;
      const pi = asleep ? null : pillageInfo(sel, state);
      el('ubPillage').hidden = !pi;
      if (pi) el('ubPillage').title = 'Грабить: ' + pi.what + (pi.heal ? ', +' + pi.heal + ' HP' : '') + (sel.fpm ? ', без траты хода' : ', тратит 1 ход');''')
rep('''    el('holdWake').hidden = !(sel && state.held.has(sel.id) && !state.dead.has(sel.id));''', '''    el('holdWake').hidden = !(sel && state.held.has(sel.id) && !state.dead.has(sel.id));
    el('holdPillage').hidden = !(sel && !state.held.has(sel.id) && pillageInfo(sel, state));''')
rep('''    el('ubWake').addEventListener('click', wake);''', '''    el('ubWake').addEventListener('click', wake);
    const pillage = () => {
      if (st.view !== 'mine' || st.sel == null) return;
      const u = unitById(st.sel), state = stateAfter(st.plan), pi = pillageInfo(u, state);
      if (!pi) return;
      const q = state.pos.get(u.id);
      push({ t: 'pillage', unit: u.id, type: u.type, from: q.slice(), to: q.slice(), at: q.slice(), heal: pi.heal, what: pi.what, target: null, note: '' });
    };
    el('ubPillage').addEventListener('click', pillage);
    el('holdPillage').addEventListener('click', pillage);''')
rep('''      if (ours(u) && isGeneral(u)) lines.push(''', '''      if (ours(u) && !u.civilian && st.view === 'mine') { const pi = pillageInfo(u, state); if (pi) lines.push('Можно грабить: ' + pi.what + (pi.heal ? ', +' + pi.heal + ' HP' : '')); }
      if (ours(u) && isGeneral(u)) lines.push(''')

rep('''      <button class="ai-toggle threat-toggle" id="threatToggle"''', '''      <button class="ai-toggle relief-toggle" id="reliefToggle" type="button" aria-pressed="true" title="Пометки рельефа: холмы, лес, джунгли, болото и бонус защиты">▲</button>
      <button class="ai-toggle threat-toggle" id="threatToggle"''')
rep('''.threat-toggle { top: 62px; }''', '''.threat-toggle { top: 62px; }
.relief-toggle { top: 112px; font-size: 16px; }''')
rep('''    drawRings(state, sel);''', '''    drawRings(state, sel);
    if (st.relief !== false) drawRelief(state);''')
rep('''  function drawRings(state, sel) {''', '''  function reliefIcon(kind, x, y, sz) {
    ctx.save();
    ctx.translate(x, y); ctx.scale(sz / 24, sz / 24);
    ctx.strokeStyle = '#f3efe2'; ctx.fillStyle = '#f3efe2'; ctx.lineWidth = 2.2; ctx.lineCap = 'round'; ctx.lineJoin = 'round';
    ctx.beginPath();
    if (kind === 'hill') { ctx.moveTo(2, 19); ctx.quadraticCurveTo(9, 3, 16, 19); ctx.moveTo(11, 19); ctx.quadraticCurveTo(16, 9, 22, 19); ctx.stroke(); }
    else if (kind === 'forest') { ctx.moveTo(12, 3); ctx.lineTo(19, 16); ctx.lineTo(5, 16); ctx.closePath(); ctx.fill(); ctx.beginPath(); ctx.moveTo(12, 16); ctx.lineTo(12, 21); ctx.stroke(); }
    else if (kind === 'jungle') { ctx.moveTo(12, 21); ctx.lineTo(12, 9); ctx.moveTo(12, 9); ctx.quadraticCurveTo(5, 5, 3, 11); ctx.moveTo(12, 9); ctx.quadraticCurveTo(19, 5, 21, 11); ctx.moveTo(12, 9); ctx.quadraticCurveTo(9, 2, 5, 4); ctx.moveTo(12, 9); ctx.quadraticCurveTo(15, 2, 19, 4); ctx.stroke(); }
    else if (kind === 'marsh') { for (const xx of [6, 12, 18]) { ctx.moveTo(xx, 19); ctx.lineTo(xx, 8); } ctx.moveTo(2, 20); ctx.lineTo(22, 20); ctx.stroke(); }
    else if (kind === 'flood') { for (const yy of [9, 15]) { ctx.moveTo(2, yy); ctx.quadraticCurveTo(7, yy - 4, 12, yy); ctx.quadraticCurveTo(17, yy + 4, 22, yy); } ctx.stroke(); }
    ctx.restore();
  }
  function drawRelief(state) {
    const r = st.r, vis = visibleSet(state);
    for (const [cx, cy, p] of st.centers) {
      if (!(p.rev || vis.has(p.i)) || p.mtn || p.ter === 'TERRAIN_OCEAN' || p.ter === 'TERRAIN_COAST') continue;
      const kinds = [];
      let def = 0;
      if (p.hills) { kinds.push('hill'); def += 25; }
      if (p.feat === 'FEATURE_FOREST') { kinds.push('forest'); def += 25; }
      else if (p.feat === 'FEATURE_JUNGLE') { kinds.push('jungle'); def += 25; }
      else if (p.feat === 'FEATURE_MARSH') { kinds.push('marsh'); def -= 15; }
      else if (p.feat === 'FEATURE_FLOOD_PLAINS') { kinds.push('flood'); def -= 10; }
      else if (p.feat === 'FEATURE_OASIS') def -= 10;
      const pillaged = state.pillaged.has(p.i);
      if (!kinds.length && !def && !pillaged) continue;
      const sz = Math.max(9, r * .3), x0 = cx - r * .72, y0 = cy - r * .52;
      const txt = def ? (def > 0 ? '+' : '') + def : '';
      ctx.font = '700 ' + Math.max(9, Math.round(r * .24)) + 'px "PT Sans Narrow", sans-serif';
      const w = kinds.length * (sz + 1) + (txt ? ctx.measureText(txt).width + 4 : 0) + 4;
      ctx.fillStyle = 'rgba(8,12,16,.72)'; roundRect(x0, y0 - sz / 2 - 2, w, sz + 4, 3); ctx.fill();
      kinds.forEach((k, i) => reliefIcon(k, x0 + 2 + i * (sz + 1), y0 - sz / 2, sz));
      if (txt) { ctx.fillStyle = def > 0 ? '#9fe08a' : '#ff9a86'; ctx.textAlign = 'left'; ctx.textBaseline = 'middle'; ctx.fillText(txt, x0 + 3 + kinds.length * (sz + 1), y0 + .5); }
      if (pillaged) { ctx.fillStyle = 'rgba(200,60,30,.85)'; ctx.font = '700 ' + Math.max(9, Math.round(r * .24)) + 'px "PT Sans Narrow", sans-serif'; ctx.textAlign = 'center'; ctx.fillText('разграблено', cx, cy + r * .78); }
    }
  }
  function drawRings(state, sel) {''')
rep('''    el('threatToggle').addEventListener('click', () => {''', '''    try { st.relief = localStorage.getItem('relief') !== '0'; } catch (e) { st.relief = true; }
    el('reliefToggle').setAttribute('aria-pressed', String(st.relief));
    el('reliefToggle').addEventListener('click', () => { st.relief = !st.relief; try { localStorage.setItem('relief', st.relief ? '1' : '0'); } catch (e) { } el('reliefToggle').setAttribute('aria-pressed', String(st.relief)); draw(); });
    el('threatToggle').addEventListener('click', () => {''')
open(p, 'w', encoding='utf-8').write(s)
print('ok')

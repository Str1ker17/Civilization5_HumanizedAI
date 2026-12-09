p = 'site/index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

rep('''.tip div { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }''', '''.tip div { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.duel { position: absolute; left: 8px; top: 8px; width: 250px; pointer-events: none; background: rgba(13, 21, 29, .95); border: 1px solid var(--gold); border-radius: 6px; padding: 8px 10px; z-index: 3; font-size: 13px; }
.duel h4 { margin: 0 0 6px; font-family: var(--font-ui); font-size: 13px; color: var(--gold); letter-spacing: .04em; text-transform: uppercase; }
.duel .side { margin-bottom: 8px; }
.duel .who { display: flex; justify-content: space-between; gap: 8px; }
.duel .who b { font-family: var(--font-ui); font-weight: 600; }
.duel .str { color: var(--muted); font-variant-numeric: tabular-nums; }
.duel .bar { position: relative; height: 12px; margin-top: 3px; background: #10161c; border: 1px solid #000; border-radius: 2px; overflow: hidden; }
.duel .bar span { position: absolute; top: 0; bottom: 0; }
.duel .bar .keep { left: 0; background: #6fbf57; }
.duel .bar .loss { background: repeating-linear-gradient(135deg, #d4402e 0 4px, #8e2418 4px 8px); }
.duel .hp { font-size: 12px; color: var(--muted); font-variant-numeric: tabular-nums; margin-top: 2px; }
.duel .mods { margin: 4px 0 0; padding: 0; list-style: none; color: #cfe3c4; font-size: 12px; }
.duel .verdict { margin-top: 6px; font-family: var(--font-ui); font-weight: 600; }
.duel .verdict.good { color: #9fe08a; }
.duel .verdict.bad { color: #ff8a73; }''')
rep('''      <div class="tip" id="tip" hidden></div>''', '''      <div class="tip" id="tip" hidden></div>
      <div class="duel" id="duel" hidden></div>''')

rep('''  function strike(u, state, entry) {
    const [fx, fy, tx, ty, att0, def, flankNow] = entry;''', '''  const GENERAL_RANGE = 2;
  const isGeneral = u => !!(opt(u.id) || {}).general;
  function ggAt(u, state, x, y) {
    const o = opt(u.id);
    if (!o || !o.gg || o.general) return 0;
    for (const g of S().units) {
      if (!ours(g) || !isGeneral(g) || state.dead.has(g.id) || !!g.sea !== !!u.sea) continue;
      const q = state.pos.get(g.id);
      if (hexDistance(q[0], q[1], x, y) <= GENERAL_RANGE) return o.gg;
    }
    return 0;
  }
  function strike(u, state, entry) {
    const [fx, fy, tx, ty, attRaw, def, flankNow] = entry;
    const gg = ggAt(u, state, fx, fy);
    const att0 = attRaw + (u.ranged ? u.rstr : u.str) * gg;''')
rep('''        const raw = rangedDamage(att0, def, dmg, u.wm);
        const left = state.cityHp.get(k);
        return { dealt: Math.max(0, Math.min(raw, left - 1)), taken: 0, capture: false };''', '''        const raw = rangedDamage(att0, def, dmg, u.wm);
        const left = state.cityHp.get(k);
        return { dealt: Math.max(0, Math.min(raw, left - 1)), taken: 0, capture: false, att: att0, def, gg, flank: 0, floor: raw > left - 1 };''')
rep('''      if (def < 0) return { dealt: R.nonCombatRanged, taken: 0, capture: false };
      return { dealt: rangedDamage(att0, def, dmg, u.wm), taken: 0, capture: false };''', '''      if (def < 0) return { dealt: R.nonCombatRanged, taken: 0, capture: false, att: att0, def: 0, gg, flank: 0 };
      return { dealt: rangedDamage(att0, def, dmg, u.wm), taken: 0, capture: false, att: att0, def, gg, flank: 0 };''')
rep('''      if (dealt + cityDmg >= city.maxhp && taken + dmg >= R.maxHP) taken = R.maxHP - dmg - 1;
      return { dealt, taken, capture };''', '''      if (dealt + cityDmg >= city.maxhp && taken + dmg >= R.maxHP) taken = R.maxHP - dmg - 1;
      return { dealt, taken, capture, att: att0, def, gg, flank: 0 };''')
rep('''      if (attTotal > defTotal) taken = R.maxHP - dmg - 1; else dealt = R.maxHP - eDmg - 1;
    }
    return { dealt, taken, capture: false };''', '''      if (attTotal > defTotal) taken = R.maxHP - dmg - 1; else dealt = R.maxHP - eDmg - 1;
    }
    return { dealt, taken, capture: false, att, def, gg, flank: flankTerm(nowCount, u.flank) };''')

rep('''    let entries = [];
    if (fort) entries = o.dangerfort || [];
    else { const d = o.danger.find(e => e[0] === x && e[1] === y); entries = d ? d[2] : []; }
    const out = [];
    for (const [kind, a, b, dmg] of entries) {''', '''    let entries = [];
    if (fort) entries = o.dangerfort || [];
    else { const d = o.danger.find(e => e[0] === x && e[1] === y); entries = d ? d[2] : []; }
    const gOn = ggAt(u, state, x, y) > 0;
    const out = [];
    for (const e of entries) {
      const [kind, a, b] = e;
      const dmg = e.length > 4 ? (gOn ? e[4] : e[3]) : e[3];''')
rep('''    const c = { pos: state.pos, hp: state.hp, holdKind: new Map(state.holdKind), acted: state.acted, cityOwner: state.cityOwner, dead: state.dead, hurt: state.hurt };''', '''    const c = { pos: state.pos, hp: state.hp, holdKind: new Map(state.holdKind), acted: state.acted, cityOwner: state.cityOwner, dead: state.dead, hurt: state.hurt, vis: state.vis };''')

rep('''      if ((p.x === pos[0] && p.y === pos[1]) || ourCombatAt(state, p.x, p.y, u.id) || blockingCivilianAt(state, p.x, p.y) || terr[i] === '0') continue;''', '''      if ((p.x === pos[0] && p.y === pos[1]) || terr[i] === '0') continue;
      if (u.civilian ? (ownCivilianAt(state, p.x, p.y, u.id) || foreignUnitAt(state, p.x, p.y)) : (ourCombatAt(state, p.x, p.y, u.id) || blockingCivilianAt(state, p.x, p.y))) continue;''')
rep('''  const capturable = e => /WORKER|SETTLER|CARAVAN|CARGO_SHIP|WORK_BOAT/.test(e.type);''', '''  const capturable = e => /WORKER|SETTLER|CARAVAN|CARGO_SHIP|WORK_BOAT/.test(e.type);
  function ownCivilianAt(state, x, y, except) {
    return S().units.some(o => ours(o) && o.civilian && o.id !== except && !state.dead.has(o.id) && state.pos.get(o.id)[0] === x && state.pos.get(o.id)[1] === y);
  }
  function foreignUnitAt(state, x, y) {
    return S().units.some(e => !ours(e) && !state.dead.has(e.id) && state.pos.get(e.id)[0] === x && state.pos.get(e.id)[1] === y && known(state, e));
  }''')
rep('''      for (const e of S().units) if (!ours(e) && e.civilian && atWar(e.owner) && capturable(e) && !state.dead.has(e.id) && state.pos.get(e.id)[0] === a.to[0] && state.pos.get(e.id)[1] === a.to[1]) state.dead.add(e.id);''', '''      if (!u.civilian) for (const e of S().units) if (!ours(e) && e.civilian && atWar(e.owner) && capturable(e) && !state.dead.has(e.id) && state.pos.get(e.id)[0] === a.to[0] && state.pos.get(e.id)[1] === a.to[1]) state.dead.add(e.id);''')

rep('''    const here = S().units.find(u => ours(u) && !u.civilian && !state.dead.has(u.id) && state.pos.get(u.id)[0] === p.x && state.pos.get(u.id)[1] === p.y);
    if (here) { st.sel = here.id; renderSide(); draw(); }''', '''    const here = S().units.filter(u => ours(u) && (!u.civilian || isGeneral(u)) && !state.dead.has(u.id) && state.pos.get(u.id)[0] === p.x && state.pos.get(u.id)[1] === p.y).sort((a, b) => (a.civilian ? 1 : 0) - (b.civilian ? 1 : 0));
    if (here.length) { const i = here.findIndex(u => u.id === st.sel); st.sel = here[(i + 1) % here.length].id; renderSide(); draw(); }''')
rep('''    for (const u of s.units.filter(u => ours(u) && !u.civilian)) {
      const b = document.createElement('button');''', '''    for (const u of s.units.filter(u => ours(u) && (!u.civilian || isGeneral(u)))) {
      const b = document.createElement('button');''')
rep('''    el('holdFortify').disabled = holdOff;
    el('holdHeal').disabled = holdOff || state.hp.get(sel.id) >= sel.maxhp;''', '''    el('holdFortify').disabled = holdOff || !!sel.civilian;
    el('holdHeal').disabled = holdOff || !!sel.civilian || state.hp.get(sel.id) >= sel.maxhp;''')

rep('''      if (ours(u) && !u.civilian) lines.push(...dangerText(u, state, p.x, p.y));''', '''      if (ours(u) && isGeneral(u)) lines.push('Даёт +' + ((S().options.find(o => o.gg) || {}).gg || 15) + '% к силе своих юнитов в ' + GENERAL_RANGE + ' клетках, в атаке и в защите');
      else if (ours(u) && !u.civilian) { const g = ggAt(u, state, p.x, p.y); if (g) lines.push('Полководец рядом: +' + g + '% к силе'); lines.push(...dangerText(u, state, p.x, p.y)); }''')
rep('''      if (sp) { lines.push('Дойдёт, останется ходов ' + (sp.left / 60).toFixed(1).replace('.0', '')); lines.push(...dangerText(sel, state, p.x, p.y)); }''', '''      if (sp) { lines.push('Дойдёт, останется ходов ' + (sp.left / 60).toFixed(1).replace('.0', '')); if (!isGeneral(sel)) { const g = ggAt(sel, state, p.x, p.y); if (g) lines.push('Здесь полководец рядом: +' + g + '% к силе'); lines.push(...dangerText(sel, state, p.x, p.y)); } }
      showDuel(sel, state, a);''')
rep('''    cv.addEventListener('mouseleave', () => { el('tip').hidden = true; });''', '''    cv.addEventListener('mouseleave', () => { el('tip').hidden = true; el('duel').hidden = true; });''')
rep('''  function onMove(e) {
    const { p, x, y } = eventPlot(e);
    const tip = el('tip');
    if (!p) { tip.hidden = true; return; }''', '''  function hpBar(hp, loss, max) {
    const bar = document.createElement('div'); bar.className = 'bar';
    const keep = document.createElement('span'); keep.className = 'keep';
    const lost = Math.min(hp, Math.max(0, loss));
    keep.style.width = (100 * Math.max(0, hp - lost) / max) + '%';
    const red = document.createElement('span'); red.className = 'loss';
    red.style.left = (100 * Math.max(0, hp - lost) / max) + '%'; red.style.width = (100 * lost / max) + '%';
    bar.append(keep, red);
    return bar;
  }
  function showDuel(sel, state, a) {
    const box = el('duel');
    if (!sel || !a || st.view !== 'mine') { box.hidden = true; return; }
    const k = key(a.tx, a.ty);
    const city = state.cityOwner.has(k) ? S().cities.find(c => c.x === a.tx && c.y === a.ty) : null;
    const foe = city ? null : (enemyAt(state, a.tx, a.ty) || anyEnemyAt(state, a.tx, a.ty));
    const myHp = state.hp.get(sel.id), myMax = sel.maxhp || 100;
    const foeHp = city ? state.cityHp.get(k) : foe ? state.hp.get(foe.id) : 0;
    const foeMax = city ? city.maxhp : foe ? (foe.maxhp || 100) : 100;
    const side = (title, name, str, hp, loss, max, mods) => {
      const d = document.createElement('div'); d.className = 'side';
      const who = document.createElement('div'); who.className = 'who';
      const b = document.createElement('b'); b.textContent = name;
      const sp = document.createElement('span'); sp.className = 'str'; sp.textContent = str;
      who.append(b, sp);
      const hpl = document.createElement('div'); hpl.className = 'hp';
      hpl.textContent = title + ': ' + hp + ' HP' + (loss > 0 ? ' -' + Math.min(hp, loss) + ' = ' + Math.max(0, hp - loss) : ', без потерь');
      d.append(who, hpBar(hp, loss, max), hpl);
      if (mods.length) { const ul = document.createElement('ul'); ul.className = 'mods'; for (const m of mods) { const li = document.createElement('li'); li.textContent = m; ul.append(li); } d.append(ul); }
      return d;
    };
    const mods = [];
    if (a.gg) mods.push('Полководец рядом +' + a.gg + '%');
    if (a.flank) mods.push('Окружение +' + a.flank + '%');
    if (myHp < myMax && !sel.ranged) mods.push('Ранен: урон ниже');
    const h = document.createElement('h4'); h.textContent = sel.ranged ? 'Выстрел' : 'Атака';
    const me = side('Наш', unitName(sel.type), 'сила ' + (a.att / 100).toFixed(1), myHp, a.taken, myMax, mods);
    const them = side('Враг', city ? city.name : foe ? unitName(foe.type) : '?', 'сила ' + ((a.def || 0) / 100).toFixed(1), foeHp, a.dealt, foeMax, []);
    const v = document.createElement('div');
    let text = '', cls = '';
    if (a.capture) { text = 'Город будет взят'; cls = 'good'; }
    else if (a.taken >= myHp) { text = 'Наш юнит погибнет'; cls = 'bad'; }
    else if (!city && a.dealt >= foeHp) { text = 'Враг погибнет'; cls = 'good'; }
    else if (city && a.floor) { text = 'Стрельба не опускает город ниже 1 HP'; }
    v.className = 'verdict ' + cls; v.textContent = text;
    box.replaceChildren(h, me, them, v);
    box.hidden = false;
  }
  function onMove(e) {
    const { p, x, y } = eventPlot(e);
    const tip = el('tip');
    if (!p) { tip.hidden = true; el('duel').hidden = true; return; }
    el('duel').hidden = true;''')

rep('''    for (const k of selAttacks) {''', '''    if (sel && isGeneral(sel) && st.view === 'mine') {
      const gp = state.pos.get(sel.id);
      ctx.save(); ctx.setLineDash([5, 4]); ctx.strokeStyle = 'rgba(255,213,106,.75)'; ctx.lineWidth = 1.5;
      for (const [cx, cy, q] of st.centers) if (hexDistance(gp[0], gp[1], q.x, q.y) <= GENERAL_RANGE) { hexPath(cx, cy, r * .82); ctx.stroke(); }
      ctx.restore();
    }
    for (const k of selAttacks) {''')
open(p, 'w', encoding='utf-8').write(s)
print('ok')

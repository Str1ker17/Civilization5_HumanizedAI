p = 'site/index.html'
s = open(p, encoding='utf-8').read()
def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old[:80], s.count(old))
    s = s.replace(old, new)

rep("held: new Set(), holdKind: new Map(), cityHp: new Map(),", "held: new Set(), holdKind: new Map(), acted: new Set(), cityHp: new Map(),")
rep('''    if (a.t === 'move') {
      state.pos.set(u.id, a.to.slice());''', '''    if (a.t === 'move') {
      state.acted.add(u.id);
      state.pos.set(u.id, a.to.slice());''')
rep('''      state.attacked.add(u.id);
      state.moves.set(u.id, u.mal ? Math.max(0, state.moves.get(u.id) - S().rules.moveDenom) : 0);
      state.hp.set(u.id, state.hp.get(u.id) - (a.taken || 0));''', '''      state.attacked.add(u.id);
      state.acted.add(u.id);
      state.moves.set(u.id, u.mal ? Math.max(0, state.moves.get(u.id) - S().rules.moveDenom) : 0);
      state.hp.set(u.id, state.hp.get(u.id) - (a.taken || 0));
      if (state.hp.get(u.id) <= 0) state.dead.add(u.id);''')
rep('''            if (!u.ranged) state.pos.set(u.id, a.target.slice());''', '''            if (!u.ranged && !state.dead.has(u.id)) state.pos.set(u.id, a.target.slice());''')

rep('''  function stateAfter(plan) {''', '''  function dangerList(u, state, x, y) {
    const o = opt(u.id);
    if (!o || !o.danger) return null;
    const k = key(x, y);
    if (state.cityOwner.get(k) === S().player) return [];
    const pos = state.pos.get(u.id);
    const hold = state.holdKind.get(u.id);
    const fort = pos[0] === x && pos[1] === y && x === u.x && y === u.y && (hold === 'fortify' || hold === 'heal') && !state.acted.has(u.id) && o.fortgain > 0;
    let entries = [];
    if (fort) entries = o.dangerfort || [];
    else { const d = o.danger.find(e => e[0] === x && e[1] === y); entries = d ? d[2] : []; }
    const out = [];
    for (const [kind, a, b, dmg] of entries) {
      if (kind === 0) {
        const ck = key(a, b);
        if (!state.cityOwner.has(ck) || !atWar(state.cityOwner.get(ck))) continue;
        const c = S().cities.find(q => q.x === a && q.y === b);
        out.push({ city: true, name: 'город ' + (c ? c.name : a + ':' + b), dmg });
      } else {
        const e = S().units.find(q => q.owner === a && (q.engineId != null ? q.engineId === b : q.id === b));
        if (!e || state.dead.has(e.id)) continue;
        out.push({ city: false, name: unitName(e.type) + ' ' + state.pos.get(e.id).join(':'), dmg, hurt: state.hurt.has(e.id) });
      }
    }
    return out;
  }
  function danger(u, state, x, y) {
    const list = dangerList(u, state, x, y);
    if (!list) return null;
    const hp = state.hp.get(u.id);
    const units = list.filter(d => !d.city).reduce((a, d) => a + d.dmg, 0);
    const city = list.filter(d => d.city).reduce((a, d) => Math.max(a, d.dmg), 0);
    return { list, hp, units, city, total: units + city, dies: units >= hp ? 'units' : units + city >= hp ? 'city' : '' };
  }
  function dangerText(u, state, x, y) {
    const d = danger(u, state, x, y);
    if (!d) return [];
    if (!d.list.length) return ['В ход противника: сюда никто не достаёт'];
    const parts = d.list.map(q => q.name + ' -' + q.dmg + (q.city ? ' (стреляет раз за ход, выберет одну цель)' : '') + (q.hurt ? ' (ранен, ударит слабее)' : ''));
    const verdict = d.dies === 'units' ? 'погибнет и без города' : d.dies === 'city' ? 'погибнет, если город выстрелит в него' : 'переживёт';
    const lines = ['В ход противника: ' + parts.join('; '), 'Итого до -' + d.total + ' из ' + d.hp + ' HP: ' + verdict];
    const o = opt(u.id), pos = state.pos.get(u.id);
    const hold = state.holdKind.get(u.id);
    if (o && o.fortgain > 0 && x === u.x && y === u.y && pos[0] === x && pos[1] === y && !state.acted.has(u.id) && hold !== 'fortify' && hold !== 'heal') {
      const f = dangerFortified(u, state);
      if (f) lines.push('Если укрепиться (+' + o.fortgain + '% защиты сразу): до -' + f.total + ', ' + (f.dies === 'units' ? 'всё равно погибнет' : f.dies === 'city' ? 'погибнет, если город выстрелит в него' : 'переживёт'));
    }
    return lines;
  }
  function dangerFortified(u, state) {
    const c = { pos: state.pos, hp: state.hp, holdKind: new Map(state.holdKind), acted: state.acted, cityOwner: state.cityOwner, dead: state.dead, hurt: state.hurt };
    c.holdKind.set(u.id, 'fortify');
    return danger(u, c, u.x, u.y);
  }
  function stateAfter(plan) {''')

rep('''      if (a) lines.push('Удар: -' + a.dealt + (a.taken ? ', ответ -' + a.taken : '') + (a.capture ? ', город взят' : ''));
      const sp = spots(sel, state).find(k => k.x === p.x && k.y === p.y);
      if (sp) lines.push('Дойдёт, останется ходов ' + (sp.left / 60).toFixed(1).replace('.0', ''));''', '''      if (a) lines.push('Удар: -' + a.dealt + (a.taken ? ', ответ -' + a.taken : '') + (a.capture ? ', город взят' : '') + (a.taken >= state.hp.get(sel.id) ? ', наш юнит погибнет' : ''));
      const sp = spots(sel, state).find(k => k.x === p.x && k.y === p.y);
      if (sp) { lines.push('Дойдёт, останется ходов ' + (sp.left / 60).toFixed(1).replace('.0', '')); lines.push(...dangerText(sel, state, p.x, p.y)); }''')
rep('''      lines.push(unitName(u.type) + ' (' + who + '): ' + state.hp.get(u.id) + ' HP' + (u.str ? ', сила ' + u.str : '') + (u.rstr ? ', дальн. ' + u.rstr + '/' + u.range : '') + ', ходов ' + (state.moves.get(u.id) / 60).toFixed(1).replace('.0', '') + '/' + (u.maxmoves / 60));''', '''      lines.push(unitName(u.type) + ' (' + who + '): ' + state.hp.get(u.id) + ' HP' + (u.str ? ', сила ' + u.str : '') + (u.rstr ? ', дальн. ' + u.rstr + '/' + u.range : '') + ', ходов ' + (state.moves.get(u.id) / 60).toFixed(1).replace('.0', '') + '/' + (u.maxmoves / 60));
      if (ours(u) && !u.civilian) lines.push(...dangerText(u, state, p.x, p.y));''')

rep('''    return name + ' бьёт ' + (city ? city.name : foe ? unitName(foe.type) : a.target.join(':')) + ': -' + a.dealt + (a.taken ? ', ответ -' + a.taken : '') + (a.capture ? ', город''', '''    return name + ' бьёт ' + (city ? city.name : foe ? unitName(foe.type) : a.target.join(':')) + ': -' + a.dealt + (a.taken ? ', ответ -' + a.taken : '') + (a.died ? ', погибает' : '') + (a.capture ? ', город''')
open(p, 'w', encoding='utf-8').write(s)
print('ok')

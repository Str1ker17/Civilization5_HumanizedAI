import json, os
SITE = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site')
A = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'pack6-analysis', 'answers')
idx = json.load(open(SITE + '/index7.json'))
def hd(a, b, W, wrap):
    x1, y1 = a; x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2: x2 -= W
        elif d < -W / 2: x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1); dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))
def evalplan(s, acts, ai=False):
    W, wrap = s['width'], s.get('wrapx', 0)
    O = {o['id']: o for o in s['options']}
    mine = {u['id']: dict(u) for u in s['units'] if u['owner'] == s['player'] and not u.get('civilian')}
    gens = {u['id'] for u in s['units'] if u['owner'] == s['player'] and (O.get(u['id']) or {}).get('general')}
    pos = {k: (u['x'], u['y']) for k, u in mine.items()}; hp = {k: u['hp'] for k, u in mine.items()}
    hold = {}
    gpos = {u['id']: (u['x'], u['y']) for u in s['units'] if u['id'] in gens}
    dead_enemy = set()
    if not ai:
        for x in acts:
            u = x.get('unit')
            if x['t'] == 'move':
                if u in pos: pos[u] = tuple(x['to'])
                if u in gpos: gpos[u] = tuple(x['to'])
            if x['t'] == 'swap' and u in pos and x.get('other') in pos: pos[u], pos[x['other']] = tuple(x['to']), tuple(x['from'])
            if x['t'] == 'attack' and u in hp: hp[u] -= x.get('taken') or 0
            if x['t'] == 'hold' and u in pos: hold[u] = x.get('kind')
    out = []
    for k, u in mine.items():
        o = O.get(k)
        if not o or o.get('general') or hp[k] <= 0 or o.get('danger') is None: continue
        p = pos[k]
        if any((c['x'], c['y']) == p and c['owner'] == s['player'] for c in s['cities']): continue
        fort = p == (u['x'], u['y']) and hold.get(k) in ('fortify', 'heal') and o.get('fortgain', 0) > 0
        if fort: entries = o.get('dangerfort') or []
        else:
            d = next((d for d in o['danger'] if (d[0], d[1]) == p), None); entries = d[2] if d else []
        gon = any(hd(g, p, W, wrap) <= 2 for g in gpos.values()) and o.get('gg')
        units = sum((e[4] if gon and len(e) > 4 else e[3]) for e in entries if e[0] == 1)
        city = max([(e[4] if gon and len(e) > 4 else e[3]) for e in entries if e[0] == 0] or [0])
        if units + city >= hp[k]:
            out.append('%s %s hp%d in %d (units %d city %d)%s' % (u['type'].replace('UNIT_', '').lower(), p, hp[k], units + city, units, city, ' fort' if fort else ''))
    return out
for n, it in enumerate(idx, 1):
    pz = json.load(open(SITE + '/puzzles/' + it['id'] + '.json')); s = pz['snapshot']
    a = json.load(open(os.path.join(A, it['id'] + '.json')))
    r = evalplan(s, a['actions'])
    print('6.%d user lethal: %s' % (n, '; '.join(r) or '-'), '| AI lost after real turn:', pz.get('after', {}).get('lost'))

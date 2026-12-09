import json, os
SITE = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site')
A = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'pack6-analysis', 'answers')
def hd(a, b, W, wrap):
    x1, y1 = a; x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2: x2 -= W
        elif d < -W / 2: x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1); dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))
for pid in ['hunU8-dueln-tfc-s14-p1-t163', 'hunU8-dueln-tring-s18-p1-t100', 'hunU8-duelr-tcon-s17-p1-t141']:
    pz = json.load(open(SITE + '/puzzles/' + pid + '.json')); s = pz['snapshot']; W, wrap = s['width'], s.get('wrapx', 0); tgt = tuple(s['target'])
    city = next(c for c in s['cities'] if (c['x'], c['y']) == tgt)
    a = json.load(open(os.path.join(A, pid + '.json')))
    pos = {u['id']: (u['x'], u['y']) for u in s['units'] if u['owner'] == s['player']}
    aipos = dict(pos)
    for x in a['actions']:
        if x['t'] in ('move',): pos[x['unit']] = tuple(x['to'])
    for x in pz.get('ai') or []:
        if x.get('kind') in ('place ranged', 'place melee', 'retreat', 'march') and x.get('from'):
            u = next((k for k, v in aipos.items() if v == tuple(x['from'])), None)
            if u: aipos[u] = tuple(x['to'])
    print(pid, city['name'], 'range', city['range'])
    for u in s['units']:
        if u['owner'] != s['player'] or u.get('civilian'): continue
        role = 'ranged' if u.get('ranged') else 'melee'
        print('   %-22s %-6s start d%d  user d%d %s  ai d%d %s' % (u['type'].replace('UNIT_', ''), role, hd((u['x'], u['y']), tgt, W, wrap), hd(pos[u['id']], tgt, W, wrap), pos[u['id']], hd(aipos[u['id']], tgt, W, wrap), aipos[u['id']]))
pid = 'hunU8-duelr-tpan-s8-p1-t174'
pz = json.load(open(SITE + '/puzzles/' + pid + '.json')); s = pz['snapshot']
u = next(u for u in s['units'] if u['owner'] == s['player'] and u['x'] == 30 and u['y'] == 17)
o = next(o for o in s['options'] if o['id'] == u['id'])
U = {(q['owner'], q.get('engineId', q['id'])): q for q in s['units']}
print('6.8 HA at 30:17 hp', u['hp'])
for d in o['danger']:
    if (d[0], d[1]) in ((28, 18), (28, 17), (29, 18), (27, 18), (28, 19), (27, 17)):
        print('  ', d[0], d[1], [('city %d:%d' % (e[1], e[2]) if e[0] == 0 else (U.get((e[1], e[2]), {}).get('type', '?') + ' %s' % ((U.get((e[1], e[2]), {}).get('x'), U.get((e[1], e[2]), {}).get('y'))))) + ' -%d' % e[3] for e in d[2]])
spots = [(sp[0], sp[1]) for sp in o['spots']]
safe = [sp for sp in spots if not any((d[0], d[1]) == sp and d[2] for d in o['danger'])]
print('  reachable spots', len(spots), 'with no danger entry', safe)

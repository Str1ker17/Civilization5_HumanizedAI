import json, glob, os, collections
A = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'before-v50', 'answers')
P = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site', 'puzzles')
def hexdist(a, b, W, wrap):
    x1, y1 = a; x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2: x2 -= W
        elif d < -W / 2: x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1); dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))
out = []
for f in sorted(glob.glob(A + '/*.json')):
    a = json.load(open(f))
    pid = a.get('puzzle') or os.path.basename(f)[:-5]
    pf = os.path.join(P, pid + '.json')
    if not os.path.exists(pf):
        continue
    pz = json.load(open(pf)); s = pz['snapshot']
    W, wrap = s['width'], s.get('wrapx', 0)
    tgt = tuple(s['target'])
    city = next((c for c in s['cities'] if (c['x'], c['y']) == tgt), None)
    units = {u['id']: u for u in s['units']}
    acts = a.get('actions') or a.get('plan') or []
    d = lambda p: hexdist(tuple(p), tgt, W, wrap)
    kind = 'ranged' 
    for i, x in enumerate(acts):
        u = units.get(x.get('unit'), {})
        role = 'ranged' if u.get('ranged') else ('siege' if u.get('cao') else 'melee')
        if x['t'] == 'swap':
            o = units.get(x.get('other'), {})
            orole = 'ranged' if o.get('ranged') else ('siege' if o.get('cao') else 'melee')
            later = [y for y in acts[i + 1:] if y.get('unit') == x['unit'] and y['t'] == 'attack']
            out.append(('swap', pid, x['type'], role, tuple(x['from']), tuple(x['to']), d(x['from']), d(x['to']), x.get('otherType'), orole, 'then attacks ' + str(later[0]['target']) if later else '', x.get('note', ''), city['owner'] != s['player'] if city else None))
        if x['t'] == 'move':
            frm = tuple(x['from'])
            nxt = [ (j, y) for j, y in enumerate(acts[i + 1:], i + 1) if y['t'] in ('move', 'swap') and tuple(y.get('to', ())) == frm and y.get('unit') != x['unit']]
            if nxt:
                j, y = nxt[0]
                yu = units.get(y.get('unit'), {})
                yrole = 'ranged' if yu.get('ranged') else ('siege' if yu.get('cao') else 'melee')
                later = [z for z in acts[j + 1:] if z.get('unit') == y['unit'] and z['t'] == 'attack']
                out.append(('free', pid, x['type'], role, frm, tuple(x['to']), d(frm), d(x['to']), y['type'], yrole, 'then attacks ' + str(later[0]['target']) if later else '', (x.get('note', '') + ' | ' + y.get('note', '')).strip(' |'), city['owner'] != s['player'] if city else None))
print(len(out), 'events')
for e in out:
    print(e[0], e[1][:34], '|', e[2].replace('UNIT_', ''), e[3], e[4], '->', e[5], 'dist', e[6], '->', e[7], '| other', (e[8] or '').replace('UNIT_', ''), e[9], '|', e[10], '|', e[11][:90])
c = collections.Counter((e[0], e[3], e[9]) for e in out)
print(c.most_common())

import json, glob, os, collections
A = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'answers-backup-2026-12-06', 'before-v50', 'answers')
P = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old', 'site', 'puzzles')
def hd(a, b, W, wrap):
    x1, y1 = a; x2, y2 = b
    if wrap:
        d = x2 - x1
        if d > W / 2: x2 -= W
        elif d < -W / 2: x2 += W
    hx1, hx2 = x1 - (y1 >> 1), x2 - (y2 >> 1); dx, dy = hx2 - hx1, y2 - y1
    return abs(dx) + abs(dy) if (dx >= 0) == (dy >= 0) else max(abs(dx), abs(dy))
rows = []
for f in sorted(glob.glob(A + '/*.json')):
    a = json.load(open(f)); pid = a.get('puzzle') or os.path.basename(f)[:-5]
    pf = os.path.join(P, pid + '.json')
    if not os.path.exists(pf): continue
    s = json.load(open(pf))['snapshot']; W, wrap = s['width'], s.get('wrapx', 0); tgt = tuple(s['target'])
    U = {u['id']: u for u in s['units']}
    acts = a.get('actions') or []
    role = lambda u: 'ranged' if u.get('ranged') else ('siege' if u.get('cao') else 'melee')
    for i, x in enumerate(acts):
        if x['t'] == 'swap':
            r, m = U.get(x['other'], {}), U.get(x['unit'], {})
            T, S = tuple(x['to']), tuple(x['from'])
            if role(m) == 'ranged' and role(r) != 'ranged':
                r, m = m, r; T, S = S, T
            att = any(y.get('unit') == r.get('id') and y['t'] == 'attack' for y in acts[i + 1:])
            rows.append(('swap', pid, role(r), role(m), hd(T, tgt, W, wrap), hd(S, tgt, W, wrap), hd(S, T, W, wrap), r.get('range', 0), att, None))
        if x['t'] == 'move':
            T = tuple(x['from'])
            for j, y in enumerate(acts[i + 1:], i + 1):
                if y['t'] in ('move', 'swap') and tuple(y.get('to', ())) == T and y.get('unit') != x['unit']:
                    r, m = U.get(x['unit'], {}), U.get(y['unit'], {})
                    if role(m) == 'ranged' or hd(T, tgt, W, wrap) > 2:
                        break
                    S = tuple(y['from']); T2 = tuple(x['to'])
                    att = any(z.get('unit') == r.get('id') and z['t'] == 'attack' for z in acts[i + 1:])
                    rows.append(('free', pid, role(r), role(m), hd(T, tgt, W, wrap), hd(S, tgt, W, wrap), hd(S, T, W, wrap), r.get('range', 0), att, hd(T2, tgt, W, wrap)))
                    break
print('kind  leaver->enterer  distT distS S-T  rng  leaverShoots  leaverDest')
for r in rows:
    print('%-5s %-6s->%-6s T%d S%d |S-T|%d rng%d shoots=%s dest=%s  %s' % (r[0], r[2], r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[1][:30]))

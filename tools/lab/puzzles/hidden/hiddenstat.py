import json, os, sys

site = sys.argv[1]
packs = [int(a) for a in sys.argv[2:]]


def axial(x, y):
    return x - (y - (y & 1)) // 2, y


def dist(a, b, width, wrap):
    q1, r1 = axial(*a)
    q2, r2 = axial(*b)
    best = 10 ** 9
    for w in ([0, width, -width] if wrap else [0]):
        dq, dr = q2 - q1 + w, r2 - r1
        best = min(best, max(abs(dq), abs(dr), abs(dq + dr)))
    return best


def hidden_hits(s):
    war = {p['id'] for p in s.get('players', []) if p.get('war')}
    hid = [u for u in s['units'] if u['owner'] in war and not u.get('seen', 1) and u.get('canatk', 0 if u.get('civilian') else 1) and (u.get('ranged') or not (u.get('cao') or u.get('defonly')))]
    if not hid:
        return 0, 0
    reach = set()
    for o in s.get('options', []):
        for sp in o.get('spots', []):
            reach.add((sp[0], sp[1]))
    for u in s['units']:
        if u['owner'] == s['player']:
            reach.add((u['x'], u['y']))
    near = 0
    for u in hid:
        moves = max(1, u['maxmoves'] // 60)
        r = u['range'] + max(0, moves - 1) if u.get('ranged') else moves + 1
        if any(dist((u['x'], u['y']), p, s['width'], s.get('wrapx', 0)) <= r for p in reach):
            near += 1
    return len(hid), near


out = {}
for n in packs:
    b = json.load(open('%s/bundle%d.json' % (site, n)))
    tot = mark = anyh = 0
    for pid, p in b.items():
        h, near = hidden_hits(p['snapshot'])
        tot += 1
        anyh += h > 0
        if near:
            mark += 1
            out[pid] = near
    print('pack %d: %d puzzles, %d with hidden attackers, %d with one in reach' % (n, tot, anyh, mark))
json.dump(out, open(os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'hidden-mark.json'), 'w'))

import json, glob, sys, collections
def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def d(a, b):
    a1, b1 = cube(*a), cube(*b)
    return max(abs(a1[i] - b1[i]) for i in range(3))
for src in sys.argv[1:]:
    cover = []
    for f in sorted(glob.glob(src + '/*.json')):
        s = json.load(open(f))['snapshot']
        gens = [u for u in s['units'] if u['owner'] == s['player'] and 'GREAT_GENERAL' in u['type']]
        if not gens: continue
        t = tuple(s['target'])
        army = [u for u in s['units'] if u['owner'] == s['player'] and not u['civilian'] and not u['sea'] and d((u['x'], u['y']), t) <= 3]
        if len(army) < 3: continue
        best = max(sum(1 for u in army if d((u['x'], u['y']), (g['x'], g['y'])) <= 2) for g in gens)
        cover.append((best, len(army)))
    tot = sum(c[1] for c in cover); cv = sum(c[0] for c in cover)
    print(src, 'positions', len(cover), 'covered', cv, 'of', tot, '(%d%%)' % (100 * cv // max(1, tot)), 'covers nobody', sum(1 for c in cover if c[0] == 0))

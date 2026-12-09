import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
from expand import site
agg = {'H': collections.Counter(), 'AI': collections.Counter()}
n = {'H': 0, 'AI': 0}
focus = {'H': collections.Counter(), 'AI': collections.Counter()}
luxt = []
for gname in ['england-1', 'egypt-1', 'germany-1', 'babylon-1', 'assyria-2', 'france-2', 'persia-1']:
    g = lib.G(gname)
    found = {}
    for t in g.turns:
        for (o, cid), c in g.cities[t].items():
            if o in g.majors and (o, cid) not in found and int(c['original']) == o: found[(o, cid)] = (t, c)
            if o in g.majors: focus['H' if o == 0 else 'AI'][c['focus']] += 1
    for p in g.majors:
        mine = sorted((v for k, v in found.items() if k[0] == p), key=lambda z: z[0])[:4]
        for t, c in mine:
            k = 'H' if p == 0 else 'AI'
            s = site(g, int(c['x']), int(c['y']), t)
            n[k] += 1
            a = agg[k]
            a['river'] += s['river']; a['coast'] += s['coast']; a['lake'] += s['lake']; a['hill'] += s['hill']
            a['water_any'] += (s['river'] or s['coast'] or s['lake'])
            for f in ('foodr2', 'luxr2', 'sear2', 'grassr2', 'hillr2', 'forestr2', 'foodr3', 'luxr3', 'sear3', 'riverpr2'):
                a[f] += s.get(f, 0)
        firsts = {}
        for t in g.turns:
            res = g.D['res'].get((t, p), {})
            k = sum(1 for x in res if x in lib.LUX and res[x][2] > 0)
            for i in range(1, k + 1): firsts.setdefault(i, t)
        luxt.append('%s %s lux kinds first at: %s' % (gname, g.civ[p], ' '.join('%d:T%d' % kv for kv in sorted(firsts.items())[:6])))
for k in ('H', 'AI'):
    print(k, 'cities', n[k], ' '.join('%s=%.2f' % (f, v / n[k]) for f, v in sorted(agg[k].items())))
print('focus counts', {k: dict(v.most_common(6)) for k, v in focus.items()})
print('\n'.join(luxt))

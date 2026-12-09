import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
for gname in ['england-1', 'egypt-1', 'germany-1', 'babylon-1', 'assyria-2', 'france-2', 'persia-1']:
    g = lib.G(gname)
    row = []
    for t0 in (75, 100, 150, 200):
        if t0 > g.lastturn + 3: t0 = g.lastturn
        t = g.nt(t0)
        vals = {}
        for p in g.majors:
            pl = g.pl(t, p)
            if not pl or int(pl['cities']) == 0: continue
            cs = g.own_cities(t, p)
            vals[p] = (len(cs), sum(int(c['pop']) for c in cs), sum(int(c['prod']) for c in cs), int(pl['science']), int(pl['techs']), int(pl['gpt']))
        h = vals[0]; ai = [v for p, v in vals.items() if p != 0]
        best = [max(v[i] for v in ai) for i in range(6)]
        mean = [sum(v[i] for v in ai) / len(ai) for i in range(6)]
        row.append('T%d H c%d pop%d prod%d sci%d tech%d gpt%+d | AImax c%d pop%d prod%d sci%d tech%d | x%.1f pop x%.1f prod x%.1f sci vs AI mean' % (
            t, h[0], h[1], h[2], h[3], h[4], h[5], best[0], best[1], best[2], best[3], best[4], h[1] / mean[1], h[2] / mean[2], h[3] / mean[3]))
    print(gname); print('   ' + '\n   '.join(row))

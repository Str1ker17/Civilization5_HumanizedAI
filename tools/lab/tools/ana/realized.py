import os, sys
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'regroup2.py')).read().split('\nflip = ')[0])
P = sys.argv[1]
cd = []; pl_ = []; shots = []
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log):
        continue
    last = {}
    for l in open(log, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 6:
            continue
        t, pl, kind = int(x[0]), int(x[1]), x[3]
        if kind in ('campaign siege', 'campaign regroup', 'campaign assault'):
            f = parse(l)
            p = last.get(pl)
            if p and p[0] == t - 1 and p[1]['units'] == f['units'] and kind != 'campaign assault':
                q = p[1]
                cd.append((q['volley'] - q['heal'], q['hp'] - f['hp']))
                pool_now = sum(max(0, u[1] - 40) for u in f['list'])
                pool_prev = sum(max(0, u[1] - 40) for u in q['list'])
                pl_.append((q['incoming'], pool_prev - pool_now))
                inr = [u for u in q['list'] if u[3] > 0]
                shots.append((len(inr), sum(1 for u in inr if u[2] <= 2 or ('RAM' in u[0] and u[2] <= 1)), sum(u[3] for u in inr), sum(u[3] for u in inr if u[2] <= 2)))
            last[pl] = (t, f) if kind != 'campaign regroup' else None
            if kind == 'campaign regroup':
                last.pop(pl, None)
        elif kind.startswith('campaign'):
            last.pop(pl, None)
n = len(cd)
print('%s: %d consecutive turn pairs in assault with the same units' % (P, n))
print('city: modeled net damage per turn %.1f, realized %.1f' % (sum(a for a, b in cd) / n, sum(b for a, b in cd) / n))
print('force: modeled hp loss per turn %.1f, realized loss of hp above 40 %.1f' % (sum(a for a, b in pl_) / n, sum(b for a, b in pl_) / n))
print('volley units per turn %.1f, of them within 2 of the city %.1f; volley counted %.1f, of it within 2 %.1f' % tuple(sum(s[i] for s in shots) / n for i in range(4)))
import statistics as st
print('medians: city modeled %s realized %s; force modeled %s realized %s' % (st.median(a for a, b in cd), st.median(b for a, b in cd), st.median(a for a, b in pl_), st.median(b for a, b in pl_)))
small = [(a, b) for a, b in cd if a < 80]
print('pairs with modeled net < 80: %d, modeled %.1f realized %.1f' % (len(small), sum(a for a, b in small) / len(small), sum(b for a, b in small) / len(small)))
near = [(c, s) for c, s in zip(cd, shots)]
print('realized vs volley within 2 minus heal: %.1f vs %.1f' % (sum(c[1] for c, s in near) / n, sum(s[3] for c, s in near) / n - 10.5))

import os, sys, statistics as st
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'regroup2.py')).read().split('\nflip = ')[0])
P = sys.argv[1]; rows = []
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log): continue
    last = {}
    for l in open(log, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 6: continue
        t, pl, kind = int(x[0]), int(x[1]), x[3]
        if kind in ('campaign siege', 'campaign regroup', 'campaign assault'):
            f = parse(l); p = last.get(pl)
            if p and p[0] == t - 1 and p[1]['units'] == f['units']:
                q = p[1]
                if q['hp'] > q['heal'] + 3:
                    near = sum(u[3] for u in q['list'] if u[2] <= 2)
                    rows.append((q['volley'] - q['heal'], near - q['heal'], q['hp'] - f['hp'], q['incoming'], sum(u[1] for u in q['list']) - sum(u[1] for u in f['list'])))
            last[pl] = (t, f)
            if kind == 'campaign regroup': last.pop(pl, None)
        elif kind.startswith('campaign'): last.pop(pl, None)
n = len(rows)
m = lambda i: sum(r[i] for r in rows) / n
print('%s: %d assault turns above the hp floor, same units both checks' % (P, n))
print('city net damage per turn: modeled (all units) %.1f, modeled (units within 2) %.1f, realized %.1f; medians %s / %s / %s' % (m(0), m(1), m(2), st.median(r[0] for r in rows), st.median(r[1] for r in rows), st.median(r[2] for r in rows)))
print('force hp loss per turn: modeled %.1f, realized %.1f (healing included)' % (m(3), m(4)))

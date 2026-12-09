import os, sys, collections
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'regroup2.py')).read().split('\nflip = ')[0])
P = sys.argv[1]; out = []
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
            if p and p[0] == t - 1:
                q = p[1]
                inr = [u for u in q['list'] if u[3] > 0 and u[2] <= 2]
                if len(inr) >= 2 and q['hp'] - f['hp'] <= 0:
                    out.append((d, pl, t - 1, q['hp'], f['hp'], q['guards'], ' '.join('%s/%d/%d' % (u[0][5:], u[1], u[2]) for u in q['list'])))
            last[pl] = (t, f)
            if kind == 'campaign regroup': last.pop(pl, None)
        elif kind.startswith('campaign'): last.pop(pl, None)
c = collections.Counter(o[0] for o in out)
print(c.most_common(8))
for o in out[:6]: print(o)
print('city at full hp in those turns: %d of %d' % (sum(1 for o in out if o[3] == o[4]), len(out)))
low = [o for o in out if o[3] <= 13]
print('of them city hp <= 13 (1 hp floor + heal): %d' % len(low))
for g, n in c.most_common(3):
    hs = [o[3] for o in out if o[0] == g]
    print(g, 'hp values', sorted(set(hs))[:8], 'turns', min(o[2] for o in out if o[0] == g), '-', max(o[2] for o in out if o[0] == g))

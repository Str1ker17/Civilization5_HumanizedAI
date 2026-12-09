import os, sys, collections
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'regroup2.py')).read().split('\nflip = ')[0])
P = sys.argv[1]
b = collections.Counter(); tot = collections.Counter(); dmg = collections.defaultdict(list)
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log):
        continue
    last = {}
    for l in open(log, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 6: continue
        t, pl, kind = int(x[0]), int(x[1]), x[3]
        if kind in ('campaign siege', 'campaign regroup', 'campaign assault'):
            f = parse(l)
            p = last.get(pl)
            if p and p[0] == t - 1:
                q = p[1]
                inr = sum(1 for u in q['list'] if u[3] > 0 and (u[2] <= 2 or ('RAM' in u[0] and u[2] <= 1)))
                key = 'shooters in range 0' if inr == 0 else 'shooters in range 1' if inr == 1 else 'shooters in range 2+'
                tot[key] += 1
                dmg[key].append(q['hp'] - f['hp'])
                melee_in = sum(1 for u in q['list'] if u[3] == 0 and u[2] <= 2)
                melee_all = sum(1 for u in q['list'] if u[3] == 0)
                b['melee units'] += melee_all; b['melee within 2 (in city fire)'] += melee_in
            last[pl] = (t, f)
            if kind == 'campaign regroup': last.pop(pl, None)
        elif kind.startswith('campaign'):
            last.pop(pl, None)
for k in sorted(tot):
    v = dmg[k]
    print('%-22s turns %4d, realized net city damage mean %.1f, turns with no net damage %d' % (k, tot[k], sum(v) / len(v), sum(1 for z in v if z <= 0)))
print(dict(b))

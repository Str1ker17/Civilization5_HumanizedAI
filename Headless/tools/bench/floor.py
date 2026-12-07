import os, sys, collections
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'siegelog.py')).read().split('\nflip = ')[0])
P = sys.argv[1]
c = collections.Counter(); games = collections.Counter(); melee_d = collections.Counter(); first = {}
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log): continue
    for l in open(log, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 6 or x[3] != 'campaign siege': continue
        f = parse(l)
        if f['hp'] > f['heal'] + 3: continue
        c['siege turns with city at floor'] += 1
        games[d] += 1
        cap = [u for u in f['list'] if u[3] == 0 and 'RAM' not in u[0]]
        rng1 = [u for u in f['list'] if u[3] > 0 and u[2] == 1]
        if not cap: c['no melee unit in force'] += 1; continue
        best = min(u[2] for u in cap)
        melee_d[min(best, 6)] += 1
        if rng1: c['ranged units standing adjacent to city'] += 1
print(dict(c)); print('nearest melee distance:', dict(sorted(melee_d.items())))
print('games:', len(games), games.most_common(6))

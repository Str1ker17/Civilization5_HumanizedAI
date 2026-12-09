import os, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import warstat
costs = warstat.unit_costs(os.environ.get('JOURNAL_DB', warstat.journal.DEFAULT_DB))
roots = {'pF': os.path.join(ROOT, 'runs'), 'v102c8': os.path.join(ROOT, 'runs')}
groups = sys.argv[1:]
tot = {g: collections.Counter() for g in groups}
games = collections.Counter()
for m in ('tfc', 'tfra', 'tpan', 'tring'):
    for s in (1, 2, 3, 4):
        row = {}
        for g in groups:
            path = os.path.join(roots.get(g, os.path.join(ROOT, 'runs')), 'h8-%s-peacen-%s-s%d' % (g, m, s))
            if not os.path.isdir(path):
                break
            info, players, last = warstat.analyze(path, costs)
            c = collections.Counter()
            for p in players.values():
                for t in (100, 150, 200):
                    st = p['stats'].get(t, {})
                    c['sci%d' % t] += st.get('science', 0)
                    c['pop%d' % t] += st.get('pop', 0)
                    c['techs%d' % t] += st.get('techs', 0)
            row[g] = c
        if len(row) != len(groups):
            continue
        games['n'] += 1
        for g in groups:
            tot[g].update(row[g])
print('games', games['n'])
for g in groups:
    t = tot[g]
    print(g, ' '.join('%s %d' % (k, t[k]) for k in ('sci100', 'sci150', 'sci200', 'pop200', 'techs200')))
base = tot[groups[0]]
for g in groups[1:]:
    print(g, 'vs', groups[0], ' '.join('%s %+.1f%%' % (k, 100.0 * (tot[g][k] - base[k]) / max(1, base[k])) for k in ('sci100', 'sci150', 'sci200', 'pop200', 'techs200')))

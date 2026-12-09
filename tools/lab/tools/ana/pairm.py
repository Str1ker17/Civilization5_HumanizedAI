import os, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
os.environ.setdefault('RUNS', os.path.join(ROOT, 'runs'))
import warstat
costs = warstat.unit_costs(os.environ.get('JOURNAL_DB', warstat.journal.DEFAULT_DB))
A, B = sys.argv[1].split(','), sys.argv[2].split(',')
KEYS = ['captured', 'city_lost', 'capitals_taken', 'kills', 'lost']
def collect(prefixes):
    out = {}
    for pre in prefixes:
        for rest, path in warstat.runs_for(pre).items():
            info, players, last = warstat.analyze(path, costs)
            g = {}
            for p in players.values():
                if p['last'] is None:
                    continue
                k = 'stock' if p['name'].endswith('*') else 'hum'
                t = g.setdefault(k, collections.Counter())
                t['n'] += 1
                for turn in (100, 150, 200):
                    t['sci%d' % turn] += p['stats'].get(turn, {}).get('science', 0)
                for key in KEYS:
                    t[key] += p[key]
            if os.environ.get('MAPS') and rest.split('-')[1] not in os.environ['MAPS'].split(','):
                continue
            out[pre[-1] + ':' + rest] = g
    return out
a, b = collect(A), collect(B)
common = sorted(set(a) & set(b))
print('paired games', len(common))
for grp in ('hum', 'stock'):
    ta, tb = collections.Counter(), collections.Counter()
    better = collections.Counter()
    for k in common:
        ga, gb = a[k].get(grp), b[k].get(grp)
        if not ga or not gb:
            continue
        ta.update(ga); tb.update(gb)
        for turn in (100, 150, 200):
            s = 'sci%d' % turn
            if ga[s] * gb['n'] > gb[s] * ga['n']:
                better[s] += 1
            elif ga[s] * gb['n'] < gb[s] * ga['n']:
                better[s + 'w'] += 1
    line = []
    for turn in (100, 150, 200):
        s = 'sci%d' % turn
        x, y = ta[s] / ta['n'], tb[s] / tb['n']
        line.append('T%d %.1f vs %.1f (%+.1f%%, %d up %d down)' % (turn, x, y, (x / y - 1) * 100, better[s], better[s + 'w']))
    print('%-5s n %d/%d  %s' % (grp, ta['n'], tb['n'], ' | '.join(line)))
    print('      per player: ' + ' '.join('%s %.2f vs %.2f' % (k, ta[k] / ta['n'], tb[k] / tb['n']) for k in KEYS))
maps = collections.defaultdict(lambda: [collections.Counter(), collections.Counter()])
for k in common:
    m = k.split(':')[1].split('-')[1]
    for i, src in enumerate((a, b)):
        g = src[k].get('hum')
        if g:
            maps[m][i].update(g)
for m, (x, y) in sorted(maps.items()):
    print('%-6s hum T200 %.1f vs %.1f (%+.1f%%) captured %.2f vs %.2f lost %.2f vs %.2f' % (m, x['sci200'] / x['n'], y['sci200'] / y['n'], (x['sci200'] / x['n'] / (y['sci200'] / y['n']) - 1) * 100, x['captured'] / x['n'], y['captured'] / y['n'], x['city_lost'] / x['n'], y['city_lost'] / y['n']))

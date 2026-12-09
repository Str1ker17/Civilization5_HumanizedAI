import os, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
os.environ.setdefault('RUNS', os.path.join(ROOT, 'runs'))
import warstat
journal = warstat.journal
for spec in sys.argv[1:]:
    cnt = collections.Counter()
    for pre in spec.split(','):
        for rest, path in warstat.runs_for(pre).items():
            info = warstat.read_run(path)
            stock = warstat.mask_of(info, 'GAMEOPTION_HUMANIZED_STOCK_AI') | warstat.mask_of(info, 'GAMEOPTION_HUMANIZED_WAR_STOCK')
            cities, took = {}, collections.defaultdict(set)
            for kind, ints, blob in journal.parse(journal.load(os.path.join(path, 'journal.hj.gz'))):
                if kind == 10 and ints[2] == 1:
                    f = dict(zip(journal.CITY_FIELDS, ints[4:]))
                    cities[(ints[1], f['city'])] = (f['x'], f['y'])
                elif kind == 12:
                    c = dict(zip(journal.COMBAT_FIELDS, ints))
                    fl = c['flags']
                    if fl & (warstat.F_BOMB | warstat.F_SWEEP | warstat.F_NUKE) or not fl & warstat.F_CITY_DEF or fl & warstat.F_RANGED:
                        continue
                    if c['attacker'] < 0 or c['defender'] < 0 or c['defender_final'] < c['defender_max']:
                        continue
                    xy = cities.get((c['defender'], c['defender_id']))
                    took[c['attacker']].add(xy)
                    d = c['defender']
                    if d < 0 or d > 8:
                        continue
                    g = 'stock' if (stock >> d) & 1 else 'hum'
                    if g == "hum" and xy not in took[d]: print("  ", rest, pre, "turn", c["turn"], "lost by", d, "to", c["attacker"], xy)
                    cnt[g + (' retaken' if xy in took[d] else ' own')] += 1
    print(spec, dict(cnt))

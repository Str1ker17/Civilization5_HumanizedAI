import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal'))
import journal
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
F_RANGED, F_CITY_DEF = 1, 16
TURNS = (50, 100, 150, 200)

def one(path):
    rec = journal.parse(journal.load(os.path.join(path, 'journal.hj.gz')))
    stats = {}
    caps = []
    for kind, ints, blob in rec:
        if kind == 10 and ints[2] == 0 and ints[0] in TURNS:
            f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
            stats.setdefault(ints[1], {})[ints[0]] = f
        elif kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            if c['flags'] & F_CITY_DEF and not c['flags'] & F_RANGED and c['attacker'] >= 0 and c['defender_final'] >= c['defender_max']:
                caps.append((c['turn'], c['attacker'], c['defender']))
    return stats, caps

def g(st, p, t, k):
    return st.get(p, {}).get(t, {}).get(k, 0)

def main():
    for prefix in sys.argv[1:]:
        dirs = sorted(d for d in os.listdir(RUNS) if d.startswith('h8-%s-' % prefix) and os.path.exists(os.path.join(RUNS, d, 'journal.hj.gz')))
        agg = {}
        print('%-26s %5s %4s %4s %4s | %s | %s | %s' % ('run', 'first', 'c100', 'c150', 'c200', 'cities 50/100/150', 'sci huns 100/150', 'sci others 100/150'))
        for d in dirs:
            st, caps = one(os.path.join(RUNS, d))
            hc = [t for t, a, df in caps if a == 1]
            first = min(hc) if hc else None
            c100 = sum(1 for t in hc if t <= 100); c150 = sum(1 for t in hc if t <= 150); c200 = len(hc)
            others = [p for p in st if p != 1 and p <= 4]
            so = [sum(g(st, p, t, 'science') for p in others) / max(1, len(others)) for t in (100, 150)]
            row = (first, c100, c150, c200, [g(st, 1, t, 'cities') for t in (50, 100, 150)], [g(st, 1, t, 'science') for t in (100, 150)], so)
            print('%-26s %5s %4d %4d %4d | %s | %s | %.0f/%.0f' % (d[3:], first if first else '-', c100, c150, c200, '/'.join(map(str, row[4])), '/'.join(map(str, row[5])), so[0], so[1]))
            for k, v in (('games', 1), ('withcap', 1 if first else 0), ('first', first or 0), ('c100', c100), ('c150', c150), ('c200', c200), ('cit50', row[4][0]), ('cit100', row[4][1]), ('cit150', row[4][2]), ('sci100', row[5][0]), ('sci150', row[5][1]), ('osci100', so[0]), ('osci150', so[1])):
                agg[k] = agg.get(k, 0) + v
        n = agg['games']
        print('%s: games %d with capture %d, mean first %.0f, captures by 100 %.2f, 150 %.2f, 200 %.2f, cities 50/100/150 %.1f/%.1f/%.1f, huns sci 100/150 %.1f/%.1f, others %.1f/%.1f\n' % (
            prefix, n, agg['withcap'], agg['first'] / max(1, agg['withcap']), agg['c100'] / n, agg['c150'] / n, agg['c200'] / n,
            agg['cit50'] / n, agg['cit100'] / n, agg['cit150'] / n, agg['sci100'] / n, agg['sci150'] / n, agg['osci100'] / n, agg['osci150'] / n))
main()

import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
F_RANGED, F_CITY_DEF = 1, 16


def events(d):
    width = None
    caps = []
    for kind, ints, blob in journal.parse(journal.load(os.path.join(R, d, 'journal.hj.gz'))):
        if kind == 10 and ints[2] == 3 and width is None:
            width = ints[4]
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['flags'] & F_CITY_DEF and not c['flags'] & F_RANGED and c['defender_final'] >= c['defender_max']:
            caps.append((c['turn'], c['attacker'], c['defender'], c['plot']))
    return width, caps


for g in sys.argv[1:]:
    for pre in ('hunW18', 'hunW18j'):
        d = 'h8-%s-%s' % (pre, g)
        w, caps = events(d)
        xy = lambda p: '%d:%d' % (p % w, p // w) if w else str(p)
        ours = {}
        out = []
        for t, a, df, p in caps:
            if a == 1:
                ours[p] = t
            if df == 1:
                back = [t2 for t2, a2, d2, p2 in caps if p2 == p and a2 == 1 and t2 > t]
                out.append('T%d %s by p%d%s%s' % (t, xy(p), a, ' (taken by us T%d)' % ours[p] if p in ours else ' (own)', ' back T%d' % back[0] if back else ''))
        print('%-8s %-18s %s' % (pre, g, '; '.join(out) or '-'))

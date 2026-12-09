import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
NT = int(os.environ.get('NT', '25'))
def run(gname, players):
    g = lib.G(gname)
    print('=' * 20, gname)
    for p in players:
        for kind, n in (('techs', NT), ('policies', 40)):
            prev = None; seq = []
            for t in g.turns:
                cur = g.D[kind].get((t, p))
                if cur is None: continue
                cur = set(cur)
                if prev is not None:
                    for x in sorted(cur - prev): seq.append((t, x))
                    for x in sorted(prev - cur): seq.append((t, '-' + x))
                elif kind == 'policies':
                    for x in sorted(cur): seq.append((t, x))
                prev = cur
            if kind == 'policies':
                seq = [(t, x.replace('POLICY_', '')) for t, x in seq]
            print('  P%d %s %s(%d): %s' % (p, g.civ[p], kind, len(seq), ' '.join('T%d:%s' % s for s in seq[:n])))
        rel = [(t, g.pl(t, p)['pantheon'], g.pl(t, p)['religion']) for t in g.turns if g.pl(t, p)]
        pt = next(((t, a) for t, a, b in rel if a != '-1'), None)
        rt = next(((t, b) for t, a, b in rel if b != '-1'), None)
        print('  P%d pantheon %s religion %s' % (p, (pt[0], lib.DB['beliefs'].get(pt[1], pt[1])) if pt else None, rt))
for gname in sys.argv[1].split(','):
    run(gname, [int(x) for x in sys.argv[2].split(',')])

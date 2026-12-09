import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
N = int(os.environ.get('N', '15'))
def run(gname, players):
    g = lib.G(gname)
    print('=' * 20, gname)
    for p in players:
        found = {}
        for t in g.turns:
            for (o, cid), c in g.cities[t].items():
                if o == p and (o, cid) not in found and int(c['original']) == p:
                    found[(o, cid)] = t
        order = sorted(found, key=lambda k: found[k])
        print('-- P%d %s' % (p, g.civ[p]))
        done_first = {}
        for k in order[:int(os.environ.get('NC', '3'))]:
            seq = []
            comp = []
            prevb = None
            for t in g.turns:
                c = g.cities[t].get(k)
                if not c: continue
                b = c['build']
                if not seq or seq[-1][1] != b:
                    seq.append((t, b, c['pop']))
                bs = g.bld[t].get(k, set())
                if prevb is not None:
                    for nb in sorted(bs - prevb):
                        comp.append((t, nb))
                prevb = bs
            name = g.cities[found[k]][k]['name']
            print('  %s founded T%d' % (name, found[k]))
            print('    queue: ' + ' '.join('T%d:%s(p%s)' % x for x in seq[:N]))
            print('    built: ' + ' '.join('T%d:%s' % x for x in comp[:N]))
        allc = collections.defaultdict(list)
        prev = {}
        for t in g.turns:
            for k, bs in g.bld[t].items():
                if k[0] != p: continue
                if k in prev:
                    for nb in bs - prev[k]:
                        allc[nb].append(t)
                prev[k] = bs
        print('  first turns per building (all cities):')
        items = sorted(allc.items(), key=lambda z: min(z[1]))
        print('    ' + ' '.join('%s:%s' % (b, ','.join(str(x) for x in sorted(v)[:5])) for b, v in items))
        wonders = [(b, min(v)) for b, v in items if lib.DB['buildings'].get(b, {}).get('gmax') == 1]
        print('  world wonders: ' + ', '.join('%s T%d' % w for w in wonders))
for gname in sys.argv[1].split(','):
    run(gname, [int(x) for x in sys.argv[2].split(',')])

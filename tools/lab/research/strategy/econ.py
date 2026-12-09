import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
CK = [int(x) for x in os.environ.get('CK', '25,50,75,100,125,150,175,200').split(',')]
def run(gname):
    g = lib.G(gname)
    print('=' * 20, gname, g.civ)
    print(' turn civ    cit pop  prod food+ sci cult faith gold gpt  hap(+/-)   techs pol lux(kinds/copies) units')
    for t0 in CK:
        if t0 > g.lastturn + 3: continue
        t = g.nt(t0)
        for p in g.majors:
            pl = g.pl(t, p)
            if not pl: continue
            cs = g.own_cities(t, p)
            prod = sum(int(c['prod']) for c in cs); sur = sum(int(c['food']) - 2 * int(c['pop']) for c in cs)
            pop = sum(int(c['pop']) for c in cs)
            res = g.D['res'].get((t, p), {})
            lux = [k for k in res if k in lib.LUX and res[k][2] > 0]
            luxc = sum(res[k][2] for k in lux)
            print(' T%-3d %-6s %2d %4d %4d %+4d %4s %4s %4s %5s %+4s %3s(%s/%s) %3s %3s %2d/%-2d %s' % (t, g.civ[p][:6], len(cs), pop, prod, sur, pl['science'], pl['culture'], pl['faithpt'], pl['gold'], pl['gpt'], pl['happy'], pl['happiness'], pl['unhappiness'], pl['techs'], pl['policies'], len(lux), luxc, pl['units']))
    print('  unhappy turns (happy<0) / min / mean happy T1-T100 and T101-end:')
    for p in g.majors:
        vals = [(t, int(g.D['player'][(t, p)]['happy'])) for t in g.turns if (t, p) in g.D['player']]
        a = [v for t, v in vals if t <= 100]; b = [v for t, v in vals if t > 100]
        neg = [t for t, v in vals if v < 0]
        print('   %-8s neg %3d (first %s) min %3d mean %.1f / %.1f   happy at T50..: %s' % (g.civ[p], len(neg), neg[:6], min(v for t, v in vals), sum(a) / max(1, len(a)), sum(b) / max(1, len(b)), ' '.join('%d' % v for t, v in vals if t % 10 == 0)))
run(sys.argv[1])

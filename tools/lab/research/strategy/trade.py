import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
def routes(s):
    out = []
    for r in s.split(';'):
        if not r.strip(): continue
        d = dict(kv.split('=', 1) for kv in r.split(',') if '=' in kv)
        out.append(d)
    return out
for gname in sys.argv[1:]:
    g = lib.G(gname)
    print('=' * 10, gname)
    for p in g.majors:
        first = None; series = []
        types = collections.Counter()
        for t in g.turns:
            rs = routes(g.D['trade'].get((t, p), ''))
            if rs and first is None: first = t
            c = collections.Counter()
            for d in rs:
                to = int(d.get('ToID', -1)); fr = int(d.get('FromID', -1))
                if to == fr == p:
                    k = 'food' if int(d.get('ToFood', 0)) > 0 else ('prod' if int(d.get('ToProduction', 0)) > 0 else 'int?')
                elif to >= 22: k = 'cs'
                else: k = 'civ'
                c[k] += 1
            series.append((t, c))
            types.update(c)
        print('  P%d %-9s first route T%s | at T75/100/125/150/175/200: %s | route-turns %s' % (p, g.civ[p], first,
            ' '.join('%s' % dict(next((c for t, c in series if t >= x), {})) for x in (75, 100, 125, 150, 175, 200)), dict(types)))
    tr = [(t, routes(g.D['trade'].get((t, 0), ''))) for t in g.turns]
    seen = set(); ev = []
    for t, rs in tr:
        for d in rs:
            key = (d.get('FromCityName'), d.get('ToCityName'), d.get('ToFood'), d.get('ToProduction'))
            if key not in seen:
                seen.add(key)
                ev.append('T%d %s->%s food%s prod%s gpt%s dom%s' % (t, d.get('FromCityName'), d.get('ToCityName'), d.get('ToFood'), d.get('ToProduction'), d.get('FromGPT'), d.get('Domain')))
    print('  human new routes: ' + ' | '.join(ev[:14]))

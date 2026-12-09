import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
GPT = {'SCIENTIST','ENGINEER','MERCHANT','WRITER','ARTIST','MUSICIAN','PROPHET','GREAT_GENERAL','GREAT_ADMIRAL'}
for gname in sys.argv[1:]:
    g = lib.G(gname)
    print('=' * 10, gname)
    found = {}
    for t in g.turns:
        for (o, cid), c in g.cities[t].items():
            if o == 0 and (o, cid) not in found: found[(o, cid)] = t
    order = sorted(found, key=lambda k: found[k])
    line = []
    for t0 in (50, 75, 100, 125, 150, 175, 200):
        if t0 > g.lastturn + 3: continue
        t = g.nt(t0)
        pops = []
        for k in order:
            c = g.cities[t].get(k)
            pops.append('%s/%+d' % (c['pop'], int(c['food']) - 2 * int(c['pop'])) if c else '-')
        line.append('T%d [%s]' % (t, ' '.join(pops)))
    print('  human city pop/surplus in founding order: ' + ' '.join(line))
    for p in g.majors:
        cs = []
        for t0 in (50, 100, 150, 200):
            if t0 > g.lastturn + 3: continue
            t = g.nt(t0)
            fr = [v.get(p, 0) for (tt, m), v in g.D['minor'].items() if tt == t]
            cs.append('T%d f%d a%d' % (t, sum(1 for x in fr if x >= 30), sum(1 for x in fr if x >= 60)))
        gp = [(t, g.pl(t, p)) for t in g.turns]
        ga = [t for t, pl in gp if pl and int(pl['ga']) > 0]
        gaon = [t for i, t in enumerate(ga) if i == 0 or ga[i - 1] != t - 1]
        gpc = ' '.join('T%d:%s' % (t0, g.pl(t0, p)['gp']) for t0 in (100, 150, 200) if t0 <= g.lastturn + 3 and g.pl(t0, p))
        print('  P%d %-9s CS friends/allies %s | GA starts %s (%d turns) | GP created %s' % (p, g.civ[p], ' '.join(cs), gaon, len(ga), gpc))
    prev = set(); ev = []
    for t in g.turns:
        cur = {(u['id'], u['type']) for u in g.units[t] if u['owner'] == '0' and u['type'] in GPT}
        for x in sorted(cur - prev): ev.append('T%d+%s' % (t, x[1]))
        for x in sorted(prev - cur): ev.append('T%d-%s' % (t, x[1]))
        prev = cur
    print('  human GP units: ' + ' '.join(ev))
    sp = []
    for t0 in (100, 125, 150, 175, 200):
        if t0 > g.lastturn + 3: continue
        t = g.nt(t0); c = collections.Counter()
        for x in g.own_cities(t, 0):
            for it in x.get('specialists', '').split(','):
                if it.count(':') == 2:
                    a, b, _ = it.split(':'); c[a] += int(b)
        sp.append('T%d %s' % (t, dict(c)))
    print('  human specialists: ' + ' | '.join(sp))

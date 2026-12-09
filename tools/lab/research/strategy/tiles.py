import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
CK = [int(x) for x in os.environ.get('CK', '25,50,75,100,150,200').split(',')]
def cat(g, idx, f):
    st = g.st(idx)
    im = f[2]
    good = im not in ('-1', '') and not im.endswith('p')
    if good: return g.IMP.get(int(im), im)
    if st[1] == '3': return 'SEA' + ('+res' if g.resname(idx) else '')
    feat = f[4]
    fn = g.FEAT.get(int(feat)) if feat.lstrip('-').isdigit() and int(feat) >= 0 else None
    if fn: return 'bare-' + fn
    return 'bare-' + ('HILL' if st[1] == '1' else lib.TER[int(st[0])])
def run(gname, players):
    g = lib.G(gname)
    print('=' * 20, gname)
    for p in players:
        print('-- P%d %s' % (p, g.civ[p]))
        firstimp = {}
        firstunit = {}
        for t in g.turns:
            for idx, f in g.D['map'][t].items():
                if f[0] != str(p): continue
                im = f[2]
                if im not in ('-1', '') and not im.endswith('p'):
                    n = g.IMP.get(int(im), im)
                    firstimp.setdefault(n, t)
            for u in g.units[t]:
                if u['owner'] == str(p): firstunit.setdefault(u['type'], t)
        print('  first improvement: ' + ' '.join('%s:T%d' % kv for kv in sorted(firstimp.items(), key=lambda z: z[1])))
        print('  first unit: ' + ' '.join('%s:T%d' % kv for kv in sorted(firstunit.items(), key=lambda z: z[1])))
        for t0 in CK:
            if t0 > g.lastturn + 3: continue
            t = g.nt(t0)
            mp = g.D['map'][t]
            cs = g.own_cities(t, p)
            cityidx = {g.idx(int(c['x']), int(c['y'])) for c in cs}
            units = collections.Counter(u['type'] for u in g.units[t] if u['owner'] == str(p))
            owned = collections.Counter(); worked = collections.Counter()
            roads = 0
            for idx, f in mp.items():
                if f[0] != str(p) or idx in cityidx: continue
                c = cat(g, idx, f)
                if f[3] not in ('-1', ''): roads += 1
                if not c.startswith('bare') and not c.startswith('SEA'): owned[c] += 1
                if f[1] not in ('-1', ''): worked[c] += 1
            spec = 0
            for c in cs:
                for it in c.get('specialists', '').split(','):
                    if it.count(':') == 2: spec += int(it.split(':')[1])
            pop = sum(int(c['pop']) for c in cs)
            nw = sum(worked.values())
            land_imp = sum(v for k, v in worked.items() if not k.startswith('bare') and not k.startswith('SEA') and k != 'FISHING_BOATS')
            sea = sum(v for k, v in worked.items() if k.startswith('SEA') or k == 'FISHING_BOATS')
            bare = sum(v for k, v in worked.items() if k.startswith('bare'))
            print('  T%-3d pop%-3d wk%-2d boats%-2d caravan%d cargo%d | owned imp %s roads%d | worked %d: land-imp %d sea %d bare %d spec %d | %s' % (
                t, pop, units['WORKER'], units['WORKBOAT'], units['CARAVAN'], units['CARGO_SHIP'], dict(owned.most_common()), roads, nw, land_imp, sea, bare, spec,
                ' '.join('%s=%d' % kv for kv in worked.most_common())))
for gname in sys.argv[1].split(','):
    run(gname, [int(x) for x in sys.argv[2].split(',')])

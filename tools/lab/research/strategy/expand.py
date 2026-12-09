import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
CK = [50, 75, 100, 150, 200]
def site(g, x, y, t):
    i0 = g.idx(x, y); s0 = g.st(i0)
    river = s0[2] == '1'
    adj = g.ring(x, y, 1)
    coast = any(g.st(i)[0] == '5' and g.st(i)[3] != '1' for i, d in adj if d == 1)
    lake = any(g.st(i)[3] == '1' for i, d in adj if d == 1)
    hill = s0[1] == '1'
    cnt = collections.Counter()
    mp = g.D['map'][g.nt(t)]
    for i, d in g.ring(x, y, 3):
        if d == 0: continue
        st = g.st(i); rn = g.resname(i)
        k = 'r2' if d <= 2 else 'r3'
        if rn in lib.FOODRES: cnt['food' + k] += 1
        if rn in lib.LUX: cnt['lux' + k] += 1
        if st[1] == '3': cnt['sea' + k] += 1
        else:
            feat = mp.get(i, ['-1'] * 5)[4]
            fn = g.FEAT.get(int(feat)) if feat.lstrip('-').isdigit() and int(feat) >= 0 else None
            if fn == 'FLOOD_PLAINS' or (st[0] == '0' and st[1] == '2' and fn is None): cnt['grass' + k] += 1
            if st[1] == '1': cnt['hill' + k] += 1
            if fn in ('FOREST', 'JUNGLE'): cnt['forest' + k] += 1
            if st[2] == '1': cnt['riverp' + k] += 1
    return dict(river=river, coast=coast, lake=lake, hill=hill, **cnt)

def summary(gname):
    g = lib.G(gname)
    print('=' * 20, gname, g.civ, 'turns', g.turns[0], '-', g.lastturn)
    found = {}
    for t in g.turns:
        for (o, cid), c in g.cities[t].items():
            if (o, cid) not in found:
                found[(o, cid)] = (t, c)
    for p in g.majors:
        mine = sorted(((t, c) for (o, cid), (t, c) in found.items() if o == p), key=lambda z: z[0])
        print('-- P%d %s%s' % (p, g.civ[p], ' (human)' if g.D['slots'][p]['handicap'] == 'DEITY' else ''))
        prev = []
        for t, c in mine:
            x, y = int(c['x']), int(c['y'])
            orig = int(c['original'])
            dcap = g.dist(x, y, *prev[0]) if prev else 0
            dnear = min((g.dist(x, y, a, b) for a, b in prev), default=0)
            s = site(g, x, y, t)
            flags = ''.join(k[0].upper() for k in ('river', 'coast', 'lake', 'hill') if s.get(k))
            r2 = 'f%d l%d s%d g%d h%d fo%d' % (s.get('foodr2', 0), s.get('luxr2', 0), s.get('sear2', 0), s.get('grassr2', 0), s.get('hillr2', 0), s.get('forestr2', 0))
            r3 = 'f%d l%d s%d' % (s.get('foodr3', 0), s.get('luxr3', 0), s.get('sear3', 0))
            print('   T%-4d %-14s (%d,%d) orig=%d dcap=%d dnear=%d site=%-4s r1-2[%s] r3[%s]' % (t, c['name'][:14], x, y, orig, dcap, dnear, flags, r2, r3))
            prev.append((x, y))
    print('-- cities / pop / per-city pop (sorted) / food surplus (food-2*pop) at checkpoints')
    for t in CK:
        if t > g.lastturn + 5: continue
        tt = g.nt(t)
        line = []
        for p in g.majors:
            cs = g.own_cities(tt, p)
            pops = sorted((int(c['pop']) for c in cs), reverse=True)
            sur = sum(int(c['food']) - 2 * int(c['pop']) for c in cs)
            line.append('%s n%d pop%d %s sur%+d' % (g.civ[p][:4], len(cs), sum(pops), pops, sur))
        print('  T%-3d ' % tt + ' | '.join(line))

for gname in sys.argv[1:]:
    summary(gname)

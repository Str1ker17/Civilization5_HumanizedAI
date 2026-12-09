import sys, os, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lib
N = int(os.environ.get('N', '16'))
for gname in sys.argv[1:]:
    g = lib.G(gname)
    for p in [int(x) for x in os.environ.get('P', '0').split(',')]:
        prev = {}
        seq = []
        roads = []
        for t in g.turns:
            mp = g.D['map'][t]
            for idx, f in mp.items():
                im = f[2]
                cur = im if (im not in ('-1', '') and not im.endswith('p')) else None
                if f[0] == str(p) and cur and prev.get(idx) != cur and idx in prev:
                    st = g.st(idx)
                    rn = g.resname(idx) or ''
                    ter = 'hill' if st[1] == '1' else lib.TER[int(st[0])].lower()
                    fw = 'r' if st[2] == '1' else ''
                    seq.append('T%d:%s(%s%s%s)' % (t, g.IMP.get(int(cur), cur), ter, fw, ('+' + rn.lower()) if rn else ''))
                if f[0] == str(p) and f[3] not in ('-1', '') and idx in prev and prev.get(('r', idx)) in ('-1', ''):
                    roads.append(t)
                prev[idx] = cur
                prev[('r', idx)] = f[3]
        print('%s P%d improvements: %s' % (gname, p, ' '.join(seq[:N])))
        print('    road plots built at turns: %s' % roads[:20])

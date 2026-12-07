import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hun
RUNS = hun.RUNS
A, B = sys.argv[1], sys.argv[2]
def collect(p):
    out = {}
    for d in sorted(os.listdir(RUNS)):
        if d.startswith('h8-%s-' % p):
            stats, caps = hun.one(os.path.join(RUNS, d))
            key = d[len('h8-%s-' % p):]
            s = stats.get(1, {}).get(200, {})
            out[key] = (s.get('science', 0), len([c for c in caps if c[1] == 1 and c[0] <= 200]), len([c for c in caps if c[1] == 1 and c[0] <= 150]))
    return out
a = collect(A); b = collect(B)
keys = sorted(set(a) & set(b))
up = sum(1 for k in keys if b[k][0] > a[k][0]); dn = sum(1 for k in keys if b[k][0] < a[k][0])
cu = sum(1 for k in keys if b[k][1] > a[k][1]); cd = sum(1 for k in keys if b[k][1] < a[k][1])
c15u = sum(1 for k in keys if b[k][2] > a[k][2]); c15d = sum(1 for k in keys if b[k][2] < a[k][2])
same = sum(1 for k in keys if b[k] == a[k])
print('%s vs %s: %d games, identical %d; sci200 up %d down %d; captures200 more %d fewer %d; captures150 more %d fewer %d' % (B, A, len(keys), same, up, dn, cu, cd, c15u, c15d))

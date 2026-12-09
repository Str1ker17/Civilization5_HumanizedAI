import sys, re, subprocess, glob, statistics as st, os
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import hun
R = ROOT
def war(pre):
    out = subprocess.run([sys.executable, R + '/Headless/tools/bench/warstat.py', pre], capture_output=True, text=True, cwd=R).stdout
    res, cur = {}, None
    for l in out.splitlines():
        m = re.match(r'^(%s-\S+) turn' % pre, l)
        if m: cur = m.group(1)[len(pre):]
        m = re.search(r'p1\s+huns.*dmg\s+(\d+)/\s*(\d+) kills\s+(\d+).*lost\s+(\d+)', l)
        if m and cur: res[cur] = tuple(int(x) for x in m.groups())
    return res
def caps(pre):
    out = {}
    for d in sorted(glob.glob(R + '/runs/h8-%s-*' % pre)):
        if not glob.os.path.exists(d + '/journal.hj.gz'):
            continue
        stats, cp = hun.one(d); s1 = stats.get(1, {})
        out[d.split(pre)[1]] = [len([c for c in cp if c[1] == 1 and c[0] <= T]) for T in (100, 150, 200)] + [s1.get(200, {}).get('science', 0), s1.get(100, {}).get('cities', 0)]
    return out
def rep(name, a, b, A, B):
    ks = sorted(set(a) & set(b)); d = [b[k] - a[k] for k in ks]
    m = st.mean(d); se = st.stdev(d) / len(d) ** 0.5
    return '%-14s %s %8.2f %s %8.2f diff %+7.2f (%+.1f SE) n=%d' % (name, A, st.mean(a[k] for k in ks), B, st.mean(b[k] for k in ks), m, m / se if se else 0, len(ks))
A, B = sys.argv[1], sys.argv[2]
a, b = caps(A), caps(B); wa, wb = war(A), war(B)
for i, n in enumerate(['captures T100', 'captures T150', 'captures T200', 'sci T200', 'cities T100']):
    print(rep(n, {k: v[i] for k, v in a.items()}, {k: v[i] for k, v in b.items()}, A, B))
for n, i in (('dealt', 0), ('taken', 1), ('kills', 2), ('lost', 3)):
    print(rep(n, {k: v[i] for k, v in wa.items()}, {k: v[i] for k, v in wb.items()}, A, B))

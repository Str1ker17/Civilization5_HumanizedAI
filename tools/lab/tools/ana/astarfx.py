import os, re, sys, glob, statistics as st
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
R = os.path.join(ROOT, 'runs')
def game(d):
    seen = {10: {50: set(), 100: set()}, 21: {50: set(), 100: set()}}
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] != 'end':
            continue
        ai = int(x[5])
        if ai not in seen:
            continue
        t = int(x[0])
        for T in (50, 100):
            if t <= T:
                seen[ai][T].add((x[6], x[7]))
    camp = {'launched': 0, 'won': 0, 'gather': [], 'length': []}
    wl = d + '/HumanizedWarLog.csv'
    start = stage = None
    if os.path.exists(wl):
        for l in open(wl, encoding='utf-8', errors='replace'):
            m = re.match(r'^(\d+), 1, war, campaign (\w+)', l)
            if not m:
                continue
            t, k = int(m.group(1)), m.group(2)
            if k == 'launched':
                camp['launched'] += 1; start = t; stage = None
            elif k == 'stage' and start is not None and stage is None:
                stage = t; camp['gather'].append(t - start)
            elif k in ('won', 'ended') and start is not None:
                camp['length'].append(t - start); camp['won'] += k == 'won'; start = None
    lm = lossmap.game(d) or []
    ex = sum(1 for c in lm if c[0].startswith('разведка (сух'))
    exs = sum(1 for c in lm if c[0].startswith('разведка (мор'))
    off = sum(1 for c in lm if c[0] == 'вне тактики')
    return {'land50': len(seen[10][50]), 'land100': len(seen[10][100]), 'sea100': len(seen[21][100]), 'exloss': ex, 'seaexloss': exs, 'offtac': off, 'lost': len(lm), **camp}
def mean(v):
    return st.mean(v) if v else 0
if __name__ == '__main__':
    A, B = sys.argv[1], sys.argv[2]
    ga = {os.path.basename(d)[len('h8-' + A):]: d for d in glob.glob(R + '/h8-%s-*' % A)}
    gb = {os.path.basename(d)[len('h8-' + B):]: d for d in glob.glob(R + '/h8-%s-*' % B)}
    ks = sorted(set(ga) & set(gb))
    ra = {k: game(ga[k]) for k in ks}; rb = {k: game(gb[k]) for k in ks}
    print('paired games', len(ks))
    for key in ('land50', 'land100', 'sea100', 'exloss', 'seaexloss', 'offtac', 'lost', 'launched', 'won'):
        d = [rb[k][key] - ra[k][key] for k in ks]
        se = st.stdev(d) / len(d) ** 0.5 if len(d) > 1 else 0
        print('%-10s %s %7.2f  %s %7.2f  diff %+6.2f (%+.1f SE)' % (key, A, mean([ra[k][key] for k in ks]), B, mean([rb[k][key] for k in ks]), mean(d), mean(d) / se if se else 0))
    for key in ('gather', 'length'):
        va = [x for k in ks for x in ra[k][key]]; vb = [x for k in ks for x in rb[k][key]]
        print('%-10s %s mean %.1f (n %d)  %s mean %.1f (n %d)' % (key, A, mean(va), len(va), B, mean(vb), len(vb)))

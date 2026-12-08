import csv, os, sys, collections, statistics as st
R = os.environ.get('RUNS') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'runs')
MAJ = {'Рим', 'Греция', 'Египет', 'Китай'}
TURNS = [75, 100, 150, 199]


def game(run):
    p = os.path.join(R, run, 'EconomicCityMonitorLog.csv')
    if not os.path.exists(p):
        return None
    rows = collections.defaultdict(list)
    for r in csv.reader(open(p, encoding='utf-8', errors='replace')):
        if len(r) < 4 or r[0].strip() not in MAJ or not r[1].strip().isdigit():
            continue
        t = int(r[1])
        if t in TURNS:
            rows[(t, r[0].strip())].append(int(r[3]))
    if not any(t == 199 for t, _ in rows):
        return None
    out = {}
    for T in TURNS:
        cap, oth, mn, spread, small = [], [], [], [], []
        for civ in MAJ:
            v = rows.get((T, civ))
            if not v:
                continue
            cap.append(v[0])
            if len(v) > 1:
                o = v[1:]
                oth.append(st.mean(o))
                mn.append(min(o))
                spread.append(v[0] - st.mean(o))
                small.append(sum(x <= 4 for x in o))
        out[T] = (cap, oth, mn, spread, small)
    return out


def main(mode, runs):
    print('per AI, %s: capital pop | mean other city pop | smallest other city | capital minus mean other | other cities with pop <= 4' % mode)
    for r in runs:
        acc = {T: [[], [], [], [], []] for T in TURNS}
        n = 0
        for m in ('tpan', 'tfra'):
            for s in range(1, 9):
                g = game((os.environ.get('VS_PREFIX', 'b8') + '-%s-%s-%s-s%d') % (r, mode, m, s))
                if g is None:
                    continue
                n += 1
                for T in TURNS:
                    for k in range(5):
                        acc[T][k] += g[T][k]
        print('%s (%d games)' % (r, n))
        for T in TURNS:
            a = acc[T]
            print('  T%-3d %5.1f | %5.1f | %5.1f | %+5.1f | %4.2f' % (T, *(st.mean(x) if x else 0 for x in a)))


main(sys.argv[1], sys.argv[2:])

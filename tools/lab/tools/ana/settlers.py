import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.path.join(ROOT, 'runs')
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-%s-duelr-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        stock = int(re.search(r'WAR_STOCK=(\d+)', info['options']).group(1))
        units = {}
        for line in open(os.path.join(path, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) < 9 or f[4] != 'UNIT_SETTLER':
                continue
            units.setdefault((int(f[2]), f[3]), []).append((int(f[0]), f[1], int(f[6]), int(f[7]), f[8]))
        found = {}
        for line in open(os.path.join(path, 'HumanizedEconomyLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) > 3 and f[2] == 'found':
                found.setdefault(int(f[1]), []).append(line.strip())
        for (p, uid), rows in sorted(units.items()):
            t, kind, x, y, rest = rows[-1]
            g = 'stock' if (stock >> p) & 1 else 'hum'
            print(d[3:], g, p, uid, 'first', rows[0][0], 'last', t, kind, x, y, rest[:150])

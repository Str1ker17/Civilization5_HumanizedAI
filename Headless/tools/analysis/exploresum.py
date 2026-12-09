import collections, glob, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
TRESPASS = re.compile(r'explore (\d+) sea (\d+) land (\d+)')
for pre in sys.argv[1:]:
    runs = sorted(glob.glob(R + '/h8-%s-*' % pre))
    kinds = collections.Counter()
    units = collections.Counter()
    for d in runs:
        p = d + '/HumanizedExploreLog.csv'
        if not os.path.exists(p):
            continue
        for l in open(p, encoding='utf-8', errors='replace'):
            f = l.split(', ')
            if len(f) < 5:
                continue
            kinds[f[3]] += 1
            m = TRESPASS.search(l) if f[3] == 'trespass' else None
            if m:
                units['explore'] += int(m.group(1))
                units['sea'] += int(m.group(2))
                units['land'] += int(m.group(3))
    n = max(1, len(runs))
    print('%s %d games: %s' % (pre, len(runs), ', '.join('%s %.1f' % (k, v / n) for k, v in kinds.most_common())))
    print('  trespass unit-turns per game: %s' % ', '.join('%s %.2f' % (k, units[k] / n) for k in ('explore', 'sea', 'land')))

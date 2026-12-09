import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
agg = collections.defaultdict(collections.Counter)
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-%s-(?:duelr|dueln)-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        stock = int(re.search(r'WAR_STOCK=(\d+)', info['options']).group(1))
        settlers = collections.defaultdict(set)
        workers = collections.defaultdict(dict)
        military_t60 = collections.Counter()
        for line in open(os.path.join(path, 'HumanizedUnitLog.csv'), errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) < 9 or f[1] != 'end':
                continue
            t, p = int(f[0]), int(f[2])
            if p > 8 or t > 100:
                continue
            if f[4] == 'UNIT_SETTLER':
                settlers[p].add(f[3])
            if f[4] == 'UNIT_WORKER':
                workers[p][f[3]] = t
        found = collections.Counter()
        first = collections.defaultdict(list)
        for line in open(os.path.join(path, 'HumanizedEconomyLog.csv'), errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) > 3 and f[2] == 'found' and int(f[0]) <= 100:
                found[int(f[1])] += 1
                first[int(f[1])].append(int(f[0]))
        for p in set(settlers) | set(found):
            if p < 1 or p > 4:
                continue
            g = 'stock' if (stock >> p) & 1 else 'hum'
            a = agg[g]
            a['n'] += 1
            a['settlers'] += len(settlers[p])
            a['found'] += found[p]
            ts = sorted(first[p])
            if len(ts) >= 2:
                a['t2'] += ts[1]; a['n2'] += 1
            if len(ts) >= 3:
                a['t3'] += ts[2]; a['n3'] += 1
            a['workers'] += len(workers[p])
            a['workers_gone'] += sum(1 for t in workers[p].values() if t < 100)
for g, a in sorted(agg.items()):
    print(g, 'players', a['n'], 'settlers<=T100 %.2f' % (a['settlers'] / a['n']), 'found %.2f' % (a['found'] / a['n']), 'lost %.2f' % ((a['settlers'] - a['found']) / a['n']), '2nd city T%.0f' % (a['t2'] / max(1, a['n2'])), '3rd T%.0f (%d)' % (a['t3'] / max(1, a['n3']), a['n3']), 'workers %.2f gone %.2f' % (a['workers'] / a['n'], a['workers_gone'] / a['n']))

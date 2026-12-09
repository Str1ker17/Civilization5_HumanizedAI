import os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.path.join(ROOT, 'runs')
res = {}
for pre in sys.argv[1:]:
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'h8-%s-(duel[rn])-(\w+)-s(\d+)$' % pre, d)
        if not m:
            continue
        path = os.path.join(RUNS, d)
        info = dict(l.rstrip('\n').partition(' ')[::2] for l in open(os.path.join(path, 'run.txt')))
        mm = re.search(r'WAR_STOCK=(\d+)', info.get('options', ''))
        stock = int(mm.group(1)) if mm else 0
        last = {}
        for line in open(os.path.join(path, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
            f = line.split(', ')
            if len(f) < 5:
                continue
            t, p, uid, typ = int(f[0]), int(f[2]), f[3], f[4]
            if typ not in ('UNIT_WORKER', 'UNIT_SETTLER'):
                continue
            last[(p, uid)] = (t, typ, f[5:8])
        for (p, uid), (t, typ, where) in last.items():
            if t >= 199:
                continue
            g = 'stock' if (stock >> p) & 1 else 'hum'
            key = (m.group(1), g, typ, 0 if t <= 60 else (1 if t <= 120 else 2))
            res[key] = res.get(key, 0) + 1
for k in sorted(res):
    print(k, res[k])

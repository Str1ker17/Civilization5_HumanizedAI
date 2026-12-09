import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
R = os.path.join(ROOT, 'runs')
def kv(s):
    return dict(x.split('=', 1) for x in s.split() if '=' in x)
for pre in sys.argv[1:]:
    agg = collections.defaultdict(collections.Counter)
    for d in sorted(os.listdir(R)):
        m = re.match(r'h8-%s([AB])-duelr-\w+-s\d+$' % pre, d)
        if not m:
            continue
        stock = 20 if m.group(1) == 'A' else 10
        founds = set()
        for line in open(os.path.join(R, d, 'HumanizedEconomyLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) > 4 and f[2] == 'found':
                founds.add((int(f[1]), f[4]))
        last = {}
        first = {}
        for line in open(os.path.join(R, d, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
            f = line.rstrip('\n').split(', ')
            if len(f) < 9 or f[4] != 'UNIT_SETTLER':
                continue
            key = (int(f[2]), f[3])
            first.setdefault(key, int(f[0]))
            last[key] = (int(f[0]), f[1], f[6] + ':' + f[7], kv(f[8]))
        for (p, uid), (t, ph, xy, st) in last.items():
            if t > 100:
                continue
            g = 'stock' if (stock >> p) & 1 else 'hum'
            a = agg[g]
            a['settlers'] += 1
            if (p, xy) in founds:
                a['founded'] += 1
                continue
            if t >= 199:
                continue
            if ph == 'start':
                a['vanished on own turn'] += 1
                continue
            a['lost'] += 1
            a['lost phase ' + ph] += 1
            a['lost own=' + st.get('own', '?')] += 1
            a['lost friends1=' + st.get('friends1', '?')] += 1
            a['lost city=' + st.get('city', '?')] += 1
            a['lost danger>0'] += st.get('danger', '0') != '0'
            nv = int(st.get('nearestvis', '99'))
            a['lost nearestvis ' + ('<=2' if nv <= 2 else '3-4' if nv <= 4 else '5+')] += 1
            a['lost moves>0'] += not st.get('moves', '0/').startswith('0/')
            a['lost act=' + st.get('act', '?')] += 1
    for g in ('hum', 'stock'):
        print(pre, g, ' '.join('%s=%d' % (k, v) for k, v in sorted(agg[g].items())))

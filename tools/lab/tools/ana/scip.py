import os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.path.join(ROOT, 'runs')
PL = tuple(int(x) for x in os.environ.get('PL', '1,2,3,4').split(','))
for prefix in sys.argv[1:]:
    dirs = sorted(d for d in os.listdir(RUNS) if d.startswith('h8-%s-' % prefix))
    tot = {}
    n = 0
    for d in dirs:
        for kind, ints, blob in journal.parse(journal.load(os.path.join(RUNS, d, 'journal.hj.gz'))):
            if kind == 10 and ints[2] == 0 and ints[0] in (100, 150, 200) and ints[1] in PL:
                f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
                for k in ('science', 'cities', 'pop', 'techs'):
                    tot[(ints[0], k)] = tot.get((ints[0], k), 0) + f[k]
                if ints[0] == 100:
                    n += 1
    print(prefix, 'players', n, ' '.join('%s%d %.1f' % (k, t, tot.get((t, k), 0) / n) for k in ('science', 'cities', 'pop', 'techs') for t in (100, 150, 200)))

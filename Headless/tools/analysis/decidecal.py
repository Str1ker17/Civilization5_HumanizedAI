import collections, glob, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import forecastcal, lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
DECIDE = re.compile(r'^(\d+), 1, decide, ([^,]+), (\d+), (\S+), (\d+), (\d+), hp (\d+), worst (\d+), focus (\d+), killed (\d), death (\d+), threat (\d+), strikers(.*)$')


def strikers(text):
    return {(k, int(o), int(i)): int(h) for k, o, i, h in forecastcal.STRIKER.findall(text)}


def one(run):
    path = run + '/HumanizedForecastLog.csv'
    if not os.path.exists(path) or not os.path.exists(run + '/journal.hj.gz'):
        return []
    decide = {}
    for l in open(path, encoding='utf-8', errors='replace'):
        m = DECIDE.match(l.rstrip('\n'))
        if m:
            decide[(int(m.group(1)), int(m.group(3)))] = dict(kind=m.group(2), x=int(m.group(5)), y=int(m.group(6)), hp=int(m.group(7)), worst=int(m.group(8)), killed=int(m.group(10)), strikers=strikers(m.group(13)))
    end = {x['key']: x for x in forecastcal.one(run) if not x.get('missing')}
    out = []
    for r in lossrecords.game(run):
        k = (r['turn'], int(r['uid']))
        d, e = decide.get(k), end.get(k)
        if d is None or e is None:
            out.append(('no decision log' if d is None else 'no end forecast', r['why'], r['cat'], ''))
            continue
        moved = (d['x'], d['y']) != (r['x'], r['y'])
        new = set(e['strikers']) - set(d['strikers'])
        gone = set(d['strikers']) - set(e['strikers'])
        if d['killed']:
            state = 'decision said killed'
        elif not e['killed']:
            state = 'both said lives'
        elif moved:
            state = 'moved after decision'
        elif new:
            kinds = ''.join(sorted({s[0] for s in new}))
            state = 'new strikers at end (%s)' % kinds
        elif e['worst'] > d['worst']:
            state = 'same strikers, bigger hits'
        else:
            state = 'same strikers, focus changed'
        out.append((state, r['why'], d['kind'], 'worst>=hp at decision' if d['worst'] >= d['hp'] else 'worst<hp at decision'))
    return out


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [r for r in p.map(one, runs)]
    n = sum(1 for r in res if r is not None)
    rows = [x for r in res for x in r]
    print('%d games, deaths %.2f per game' % (n, len(rows) / n))
    for k, v in collections.Counter(x[0] for x in rows).most_common():
        print('  %-40s %.2f' % (k, v / n))
    print('\nby state and decision kind:')
    for k, v in collections.Counter((x[0], x[2]) for x in rows).most_common(25):
        print('  %-40s %-14s %.2f' % (k[0], k[1], v / n))
    print('\nfocus changed / new strikers, worst vs hp at decision:')
    for k, v in collections.Counter((x[0], x[3]) for x in rows if x[0].startswith('same') or x[0].startswith('new')).most_common():
        print('  %-40s %-24s %.2f' % (k[0], k[1], v / n))

import collections, glob, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'analysis'))
import forecastcal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
OPT = re.compile(r'^(\d+), 1, options, (\d+), (\S+), (\d+), (\d+), hp (\d+), moves (\d+), here (-?\d+),(.*)$')
SPOT = re.compile(r'(\d+):(\d+):(\w):(-?\d+):(\d)')
NAMES = dict(r='reachable', i='impassable', w='water', c='enemy city', o='own city', e='enemy unit', s='own unit', p='no path this turn')


def one(run):
    path = run + '/HumanizedForecastLog.csv'
    if not os.path.exists(path) or not os.path.exists(run + '/journal.hj.gz'):
        return None
    end = {f['key']: f for f in forecastcal.one(run) if not f.get('missing')}
    out = []
    for l in open(path, encoding='utf-8', errors='replace'):
        m = OPT.match(l.rstrip('\n'))
        if not m:
            continue
        t, uid, hp = int(m.group(1)), int(m.group(2)), int(m.group(6))
        spots = [(int(x), int(y), b, int(w), c == '1') for x, y, b, w, c in SPOT.findall(m.group(9))]
        reach = [s for s in spots if s[2] == 'r']
        free = [s for s in spots if not s[4]]
        reach_free = [s for s in reach if not s[4]]
        if reach_free:
            case = 'reachable spot outside city fire, units still kill'
        elif free:
            case = 'outside city fire only via: ' + '+'.join(sorted({NAMES[s[2]] for s in free}))
        else:
            case = 'every plot in move radius under city fire'
        e = end.get((t, uid))
        out.append(dict(case=case, died=bool(e and e['died']), moves=int(m.group(7)) // 60, typ=m.group(3), hp=hp // 20 * 20,
                        reach=min(6, len(reach)), free=min(6, len(free)), radius=len(spots)))
    return out


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [r for r in p.map(one, runs) if r is not None]
    n = len(res)
    rows = [x for r in res for x in r]
    dead = [x for x in rows if x['died']]
    print('%d games, retreats with no living spot %.2f per game, died %.2f' % (n, len(rows) / n, len(dead) / n))
    for key in ('case', 'moves', 'reach', 'free', 'hp'):
        a = collections.Counter(x[key] for x in rows)
        d = collections.Counter(x[key] for x in dead)
        print('  by %s:' % key)
        for k, v in a.most_common(12):
            print('    %-60s %.2f died %.2f' % (k, v / n, d[k] / n))

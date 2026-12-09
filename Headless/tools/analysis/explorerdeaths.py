import collections, glob, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, ROOT + '/Headless/tools/bench')
import lossmap, lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
EX = re.compile(r'^(\d+), 1, explore, ([^,]+), \S+ (\d+) ')


def one(run):
    recs = [r for r in lossrecords.game(run) if r['cat'].startswith('разведка')]
    if not recs:
        return []
    dead = lossmap.deaths(run)
    last = {}
    p = run + '/HumanizedExploreLog.csv'
    if os.path.exists(p):
        for l in open(p, encoding='utf-8', errors='replace'):
            m = EX.match(l)
            if m:
                last.setdefault(m.group(3), []).append((int(m.group(1)), m.group(2)))
    out = []
    for r in recs:
        acts = [k for t, k in last.get(r['uid'], []) if t == r['turn']]
        killer = dead.get(r['uid'], (0, '', -1))[2]
        out.append(dict(cat=r['cat'], typ=r['typ'], turn=r['turn'], vis=r['vis'], hp=r['hp'], own=r['own'], act=acts[-1] if acts else ('none' if r['uid'] in last else 'never'), killer='barb' if killer == 63 else 'major' if 0 <= killer < 22 else 'minor'))
    return out


if __name__ == '__main__':
    for pre in sys.argv[1:]:
        runs = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(12) as p:
            res = [x for g in p.map(one, runs) for x in g]
        n = len(runs)
        print(pre, 'explorer deaths %.2f' % (len(res) / n))
        for key in ('cat', 'killer', 'act', 'typ'):
            print('  by %s:' % key, [(k, round(v / n, 2)) for k, v in collections.Counter(r[key] for r in res).most_common(8)])
        print('  nearest visible enemy at turn end:', sorted(collections.Counter(min(r['vis'], 9) for r in res).items()))
        print('  turn buckets:', sorted(collections.Counter(r['turn'] // 25 * 25 for r in res).items()))
        print('  hp at turn end:', sorted(collections.Counter(r['hp'] // 25 * 25 for r in res).items()))

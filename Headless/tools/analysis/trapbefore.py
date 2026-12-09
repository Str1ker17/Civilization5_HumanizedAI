import collections, glob, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap, lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
UNIT = re.compile(r'^(\d+), (start|end), 1, (\d+), \S+, \d+, \d+, \d+, hp=(\d+)/')


def one(run):
    recs = [r for r in lossrecords.game(run) if r['why'] == 'знал и рискнул' and r['hp'] <= 50]
    if not recs:
        return []
    want = {(r['turn'] - 1, r['uid']) for r in recs} | {(r['turn'], r['uid']) for r in recs}
    acts = {}
    for l in open(run + '/HumanizedTacticsLog.csv', encoding='utf-8', errors='replace'):
        p = l.split(', ', 4)
        if len(p) < 5 or p[2] != 'tactics':
            continue
        m = lossmap.ACT.match(p[3] + ', ' + p[4].rstrip('\n'))
        if not m:
            continue
        u = lossmap.UID.search(m.group(2))
        if u and (int(p[0]), u.group(1)) in want:
            acts[(int(p[0]), u.group(1))] = lossmap.GROUP.get(m.group(1), m.group(1))
    hp = {}
    for l in open(run + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        m = UNIT.match(l)
        if m and m.group(2) == 'start' and (int(m.group(1)), m.group(3)) in want:
            hp[(int(m.group(1)), m.group(3))] = int(m.group(4))
    return [(acts.get((r['turn'] - 1, r['uid']), 'none'), hp.get((r['turn'] - 1, r['uid']), -1), hp.get((r['turn'], r['uid']), -1)) for r in recs]


if __name__ == '__main__':
    runs = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        res = [x for g in p.map(one, runs) for x in g]
    n = max(1, len(runs))
    print('wounded "knew and took the risk" deaths %.3f per game' % (len(res) / n))
    print('action the turn before:', [(k, round(v / n, 3)) for k, v in collections.Counter(r[0] for r in res).most_common(8)])
    print('HP at the start of the turn before:', sorted(collections.Counter(min(r[1] // 25, 3) if r[1] >= 0 else -1 for r in res).items()))
    print('HP lost between the two turn starts, mean %.1f' % (sum(r[1] - r[2] for r in res if r[1] >= 0 and r[2] >= 0) / max(1, sum(1 for r in res if r[1] >= 0 and r[2] >= 0))))

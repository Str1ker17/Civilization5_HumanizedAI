import collections, glob, math, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(d):
    owner = collections.defaultdict(dict)
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 1:
            f = dict(zip(journal.CITY_FIELDS, ints[4:]))
            owner[ints[0]][(f['x'], f['y'])] = ints[1]
    turns = sorted(owner)
    c = collections.Counter()
    ever = {}
    for i in range(1, len(turns)):
        a, b = owner[turns[i - 1]], owner[turns[i]]
        for xy, p in a.items():
            if p == 1:
                ever.setdefault(xy, turns[i - 1])
            q = b.get(xy, -1)
            if p == 1 and q != 1:
                who = 'razed' if q < 0 else 'barb' if q == 63 else 'cs' if q >= 22 else 'major'
                first = ever[xy]
                kind = 'own' if first <= 2 or all(owner[t].get(xy) in (None, 1) for t in turns if t <= first) and first == min(t for t in turns if xy in owner[t]) else 'conquered'
                back = any(owner[t].get(xy) == 1 for t in turns if t > turns[i])
                c['lost'] += 1
                c['lost %s' % kind] += 1
                c['lost by %s' % who] += 1
                c['lost %s, retaken later' % kind if back else 'lost %s, kept by enemy' % kind] += 1
    return os.path.basename(d).split('-', 2)[2], c


def load(pre):
    with Pool(12) as p:
        return dict(p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre))))


if __name__ == '__main__':
    A, B = load(sys.argv[1]), load(sys.argv[2])
    ks = sorted(set(A) & set(B))
    print('%s vs %s, %d pairs' % (sys.argv[1], sys.argv[2], len(ks)))
    for k in sorted({k for g in ks for k in list(A[g]) + list(B[g])}):
        d = [B[g][k] - A[g][k] for g in ks]
        m = sum(d) / len(d)
        sd = math.sqrt(sum((v - m) ** 2 for v in d) / max(1, len(d) - 1))
        print('  %-36s %5d %5d  %+.3f +- %.3f per game' % (k, sum(A[g][k] for g in ks), sum(B[g][k] for g in ks), m, sd / math.sqrt(len(d))))

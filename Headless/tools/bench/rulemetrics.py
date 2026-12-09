import collections, glob, math, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
KEYS = ['heal spot', 'campaign retarget minor', 'campaign retarget', 'avoid minor', 'front pull', 'pillage minor luxury', 'pillage skip', 'pillage', 'risk accepted', 'retreat', 'campaign won', 'campaign lost', 'campaign assault']


def one(d):
    c = collections.Counter()
    for f in ('HumanizedTacticsLog.csv', 'HumanizedWarLog.csv', 'HumanizedPlanLog.csv'):
        p = os.path.join(d, f)
        if not os.path.exists(p):
            continue
        cons = None
        for l in open(p, encoding='utf-8', errors='replace'):
            x = l.split(', ')
            if len(x) < 4 or x[1] != '1':
                continue
            k = x[3]
            if k in KEYS:
                c[k] += 1
            if f == 'HumanizedPlanLog.csv' and k == 'mode':
                t = int(x[0])
                if '-> consolidate' in l:
                    cons = t
                elif cons is not None and 'consolidate ->' in l:
                    c['consolidate turns'] += t - cons
                    c['consolidations'] += 1
                    if '-> campaign' in l or '-> prepare' in l:
                        c['consolidate to next war'] += 1
                    cons = None
    return os.path.basename(d).split('-', 2)[2], c


def load(pre):
    with Pool(12) as p:
        return dict(p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre))))


if __name__ == '__main__':
    base = load(sys.argv[1])
    for pre in sys.argv[2:]:
        other = load(pre)
        ks = sorted(set(base) & set(other))
        print('%s vs %s, %d pairs' % (sys.argv[1], pre, len(ks)))
        keys = sorted({k for g in ks for k in list(base[g]) + list(other[g])})
        for k in keys:
            a = [base[g][k] for g in ks]
            b = [other[g][k] for g in ks]
            d = [y - x for x, y in zip(a, b)]
            m = sum(d) / len(d)
            sd = math.sqrt(sum((v - m) ** 2 for v in d) / max(1, len(d) - 1))
            print('  %-26s %8.2f %8.2f %+7.2f +- %.2f' % (k, sum(a) / len(ks), sum(b) / len(ks), m, sd / math.sqrt(len(d))))

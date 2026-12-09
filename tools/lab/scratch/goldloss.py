import collections, glob, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal, lossreal


def one(d):
    gold = {}
    dead = {}
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind == 10 and ints[2] == 0 and ints[1] == 1 and ints[0] >= 0:
            f = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
            gold[ints[0]] = (f['gold'], f['gpt'])
        elif kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            for side in ('attacker', 'defender'):
                if c[side] == 1 and c[side + '_unit'] >= 0 and c[side + '_final'] >= c[side + '_max']:
                    dead[str(c[side + '_id'])] = c['turn']
    rows = {}
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) >= 9 and x[2] == '1' and 'combat=1' in l:
            rows[x[3]] = (int(x[0]), x[1])
    end = max(t for t, k in rows.values())
    res = collections.Counter()
    for uid, (t, k) in rows.items():
        if t >= end - 1 or uid in dead:
            continue
        g = gold.get(t + 1, gold.get(t, (None, None)))
        res['gone no combat'] += 1
        if g[0] is not None:
            res['gold<0 or gpt<0 at t+1' if (g[0] < 0 or (g[0] < 10 and g[1] < 0)) else 'gold ok at t+1'] += 1
    res['combat deaths'] += len(dead)
    neg = sum(1 for t, (gg, gp) in gold.items() if gg < 0)
    res['turns with gold<0'] += neg
    return res


if __name__ == '__main__':
    ds = sorted(glob.glob(os.path.join(ROOT, 'runs', 'h8-%s-*') % sys.argv[1]))
    tot = collections.Counter()
    with Pool(12) as p:
        for r in p.map(one, ds):
            tot.update(r)
    for k, v in tot.items():
        print('%-28s %.2f per game' % (k, v / len(ds)))

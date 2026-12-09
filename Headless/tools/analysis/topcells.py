import collections, glob, math, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal, lossrecords
from killdetail import UNITS, F_RANGED, owner, arm
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(d):
    killer = {}
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['defender_unit'] < 0 or c['defender_final'] < c['defender_max']:
            continue
        if c['attacker_unit'] < 0:
            who = 'city'
        else:
            typ, dom = UNITS.get(c['attacker_unit'], ('?', ''))
            who = 'ship' if dom == 'DOMAIN_SEA' else 'ranged' if c['flags'] & F_RANGED else 'melee'
        killer[str(c['defender_id'])] = '%s %s' % (who, owner(c['attacker']))
    out = collections.Counter()
    for r in lossrecords.game(d):
        if r.get('phase') != 'def' or r['uid'] not in killer:
            continue
        out[(killer[r['uid']], r['cat'], 'hp<40' if r['hp'] < 40 else 'hp>=40', arm(r['typ']))] += 1
    return os.path.basename(d).split('-', 2)[2], out


def load(pre):
    with Pool(12) as p:
        return dict(p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre))))


if __name__ == '__main__':
    A = load(sys.argv[1])
    B = load(sys.argv[2]) if len(sys.argv) > 2 else A
    ks = sorted(set(A) & set(B))
    keys = sorted({k for g in ks for k in list(A[g]) + list(B[g])}, key=lambda k: -sum(B[g][k] for g in ks))
    print('%d games' % len(ks))
    for k in keys[:int(os.environ.get('TOP', '18'))]:
        a = sum(A[g][k] for g in ks) / len(ks)
        b = sum(B[g][k] for g in ks) / len(ks)
        print('  %-62s %5.2f %5.2f' % (' | '.join(k), a, b))

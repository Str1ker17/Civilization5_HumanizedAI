import os
import collections, glob, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    attacks = []
    deaths = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1 and c['attacker_unit'] >= 0:
            hp = c['attacker_max'] - c['attacker_damage']
            attacks.append((c['turn'], c['attacker_id'], hp, c['attacker_final'] - c['attacker_damage'] > 0))
        if c['defender'] == 1 and c['defender_id'] >= 0 and c['defender_final'] >= c['defender_max']:
            deaths[c['defender_id']] = c['turn']
    w = [a for a in attacks if a[2] <= 50]
    died = [a for a in w if deaths.get(a[1]) == a[0]]
    return len(attacks), len(w), len(died), sum(1 for a in w if not a[3])


r = []
with Pool(6) as p:
    r = p.map(one, sorted(glob.glob(RUNS + '/h8-hunW21-*')))
n = len(r)
print('W21, %d games' % n)
print('our attacks per game                         %.1f' % (sum(x[0] for x in r) / n))
print('by units with HP<=50                         %.2f (ranged %.2f)' % (sum(x[1] for x in r) / n, sum(x[3] for x in r) / n))
print('those units killed in the same turn          %.2f' % (sum(x[2] for x in r) / n))

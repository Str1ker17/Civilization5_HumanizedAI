import collections, glob, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    attacks = []
    falls = {}
    hp_now = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender_unit'] != -1 or c['attacker'] != 1 or c['attacker_unit'] < 0:
            continue
        city = (c['defender'], c['plot'])
        took = c['attacker_final'] - c['attacker_damage']
        if c['defender_final'] >= c['defender_max'] and city not in falls:
            falls[city] = c['turn']
        if took > 0:
            attacks.append((c['turn'], city, took, c['attacker_damage'], c['defender_max'] - c['defender_final']))
    melee = len(attacks)
    wasted = [a for a in attacks if not (a[1] in falls and a[0] <= falls[a[1]] <= a[0] + 1)]
    return melee, len(wasted), sum(a[2] for a in wasted), sum(1 for a in wasted if a[3] >= 50)


games = sorted(glob.glob(RUNS + '/h8-hunW21-*'))
with Pool(6) as p:
    r = p.map(one, games)
n = len(r)
print('W21, %d games' % n)
print('melee/ram attacks on cities per game          %.2f' % (sum(x[0] for x in r) / n))
print('of them, city did not fall that turn or next %.2f' % (sum(x[1] for x in r) / n))
print('HP our attackers lost in those attacks         %.1f' % (sum(x[2] for x in r) / n))
print('of those attacks, attacker already had HP<=50  %.2f' % (sum(x[3] for x in r) / n))

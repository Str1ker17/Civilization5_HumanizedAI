import os
import collections, glob, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import journal, lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    att = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1 and c['attacker_unit'] >= 0:
            hp = c['attacker_max'] - c['attacker_damage']
            ranged = c['defender_final'] - c['defender_damage'] > 0 and c['attacker_final'] == c['attacker_damage']
            att.setdefault((c['turn'], str(c['attacker_id'])), []).append((hp, c['defender_unit'] == -1, c['defender_final'] >= c['defender_max'], c['attacker_final'] - c['attacker_damage']))
    out = []
    for r in lossrecords.game(run):
        a = att.get((r['turn'], r['uid']))
        if not a:
            continue
        hp0 = a[0][0]
        out.append((hp0 <= 50, r['cat'], r['why'], any(x[1] for x in a), any(x[2] for x in a), sum(x[3] for x in a) > 0))
    return out


RUNSET = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
with Pool(12) as p:
    res = [x for g in p.map(one, RUNSET) for x in g]
n = max(1, len(RUNSET))
w = [r for r in res if r[0]]
print('units that attacked and died the same turn: %.2f per game, wounded at first attack %.2f' % (len(res) / n, len(w) / n))
print('wounded, by loss category:')
for k, v in collections.Counter(r[1] for r in w).most_common():
    print('  %-28s %.3f' % (k, v / n))
print('wounded, by reason:')
for k, v in collections.Counter(r[2] for r in w).most_common():
    print('  %-28s %.3f' % (k, v / n))
print('wounded: hit a city %.3f, killed its target %.3f, took damage in own attack %.3f' % (sum(r[3] for r in w) / n, sum(r[4] for r in w) / n, sum(r[5] for r in w) / n))

import os
import collections, glob, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossrecords
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
STAY = re.compile(r'^(\d+), 1, tactics, stay, (\S+) (\d+) at (\d+):(\d+) after (.*), (-?\d+)$')
RISK = re.compile(r'^(\d+), 1, tactics, risk accepted, (\S+) (\d+) at \d+:\d+ death (\d+) after (.*), ')


def one(run):
    recs = [r for r in lossrecords.game(run) if r['cat'] == 'стоял на месте']
    if not recs:
        return []
    want = {(r['turn'], r['uid']) for r in recs}
    stay, risk = {}, {}
    for l in open(run + '/HumanizedTacticsLog.csv', encoding='utf-8', errors='replace'):
        m = STAY.match(l)
        if m and (int(m.group(1)), m.group(3)) in want:
            stay[(int(m.group(1)), m.group(3))] = (m.group(6), int(m.group(7)))
        m = RISK.match(l)
        if m and (int(m.group(1)), m.group(3)) in want:
            risk[(int(m.group(1)), m.group(3))] = (int(m.group(4)), m.group(5))
    return [(r['why'], r['hp'], stay.get((r['turn'], r['uid']), ('?', 0))[0], risk.get((r['turn'], r['uid']))) for r in recs]


RUNSET = [d for pre in sys.argv[1:] for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
with Pool(12) as p:
    res = [x for g in p.map(one, RUNSET) for x in g]
n = max(1, len(RUNSET))
print('stay deaths %.3f per game' % (len(res) / n))
for k, v in collections.Counter(r[2] for r in res).most_common():
    print('  after %-30s %.3f' % (k, v / n))
print('reasons', collections.Counter(r[0] for r in res).most_common())
print('risk logged', sum(1 for r in res if r[3]), collections.Counter(r[3][1] for r in res if r[3]).most_common())
print('hp buckets', collections.Counter(min(r[1] // 25, 3) for r in res))

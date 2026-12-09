import os, sys, glob, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
RUNS = os.path.join(ROOT, 'runs')
USER = {'city2': 32, 'city3': 47, 'assault': 65, 'capture': 72}
def rows(path):
    if not os.path.exists(path): return []
    return [l.rstrip('\n').split(', ') for l in open(path, errors='replace')]
for p in sys.argv[1:]:
    dirs = sorted(glob.glob(f'{RUNS}/h8-{p}-*'))
    lost = collections.Counter(); mile = collections.defaultdict(list); n = 0
    for d in dirs:
        n += 1
        for r in rows(d + '/HumanizedPlanLog.csv'):
            if len(r) > 5 and r[1] == '1' and r[3] == 'prepare dropped':
                lost['dropped prepare'] += max(0, int(r[-1]))
        launched = None
        first_assault = None; first_capture = None
        for r in rows(d + '/HumanizedWarLog.csv'):
            if len(r) < 5 or r[1] != '1': continue
            t = int(r[0])
            if r[3] == 'campaign launched': launched = t
            elif r[3] == 'campaign assault' and first_assault is None: first_assault = t
            elif r[3] == 'campaign ended' and launched is not None:
                lost['failed campaign'] += t - launched; launched = None
            elif r[3] == 'campaign won':
                launched = None
                if first_capture is None: first_capture = t
        seen = set()
        for r in rows(d + '/HumanizedUnitLog.csv'):
            if len(r) > 4 and r[2] == '1' and r[4] == 'UNIT_SETTLER' and (r[0], r[3]) not in seen:
                seen.add((r[0], r[3]))
        lost['settler turns'] += len(seen)
        cities = {}
        for k, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
            if k == 10 and ints[2] == 0 and ints[1] == 1:
                cities[ints[0]] = dict(zip(journal.PLAYER_FIELDS, ints[4:]))['cities']
        c2 = next((t for t in sorted(cities) if cities[t] >= 2), None)
        c3 = next((t for t in sorted(cities) if cities[t] >= 3), None)
        for k, v in (('city2', c2), ('city3', c3), ('assault', first_assault), ('capture', first_capture)):
            mile[k].append(v)
    def m(k):
        v = [x for x in mile[k] if x is not None]
        return '%s T%.0f (%d/%d, you T%d)' % (k, sum(v) / len(v), len(v), n, USER[k]) if v else '%s - (0/%d)' % (k, n)
    print(p, 'lost turns per game:', ', '.join('%s %.0f' % (k, v / n) for k, v in sorted(lost.items())), '| total %.0f' % (sum(lost.values()) / n))
    print(' ' * len(p), 'milestones:', '; '.join(m(k) for k in ('city2', 'city3', 'assault', 'capture')))

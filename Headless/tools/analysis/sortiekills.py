import collections, glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
import journal
from extract import puzzles

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def one(run):
    snaps = {}
    try:
        for s in puzzles(run, 1):
            snaps[s['turn']] = s['snapshot']
    except Exception:
        return None
    kills = []
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['defender'] != 1 or c['attacker_unit'] < 0 or c['defender_final'] < c['defender_max']:
            continue
        kills.append((c['turn'], c['attacker'], c['attacker_id'], c['attacker_plot']))
    sortie = inside = known = 0
    for t, owner, uid, aplot in kills:
        s = snaps.get(t)
        if s is None:
            continue
        known += 1
        cities = {(ci['x'], ci['y']) for ci in s['cities']}
        u = next((u for u in s['units'] if u['owner'] == owner and u['id'] == uid), None)
        if u and (u['x'], u['y']) in cities and aplot != u['y'] * s['width'] + u['x']:
            sortie += 1
    return len(kills), known, sortie


base, arm = sys.argv[1], sys.argv[2]
games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
with Pool(6) as p:
    rb = p.map(one, [RUNS + '/h8-%s-%s' % (base, g) for g in games])
    ra = p.map(one, [RUNS + '/h8-%s-%s' % (arm, g) for g in games])
pairs = [(b, a) for b, a in zip(rb, ra) if b and a]
for i, name in ((0, 'unit kills'), (2, 'kills by a unit that left a city and struck from outside')):
    d = [a[i] - b[i] for b, a in pairs]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1))
    print('%-58s base %.2f rule %.2f diff %+.2f +- %.2f' % (name, sum(b[i] for b, a in pairs) / len(pairs), sum(a[i] for b, a in pairs) / len(pairs), m, sd / math.sqrt(len(d))))
print('pairs', len(pairs), 'kills with a snapshot that turn: base %d rule %d' % (sum(b[1] for b, a in pairs), sum(a[1] for b, a in pairs)))

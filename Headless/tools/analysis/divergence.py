import glob, json, os, re, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.environ.get('OUT', os.path.join(ROOT, 'runs', 'analysis'))
os.makedirs(OUT, exist_ok=True)
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal

RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))


def first_diff(pair):
    a, b = pair
    try:
        ta = journal.turns(journal.parse(journal.load(a)))
        tb = journal.turns(journal.parse(journal.load(b)))
    except Exception as e:
        return None, 'error'
    for x, y in zip(ta, tb):
        if x != y:
            return x[0], 'diff'
    return None, 'same' if len(ta) == len(tb) else 'length'


base, arm = sys.argv[1], sys.argv[2]
games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
pairs = [(RUNS + '/h8-%s-%s/journal.hj.gz' % (base, g), RUNS + '/h8-%s-%s/journal.hj.gz' % (arm, g)) for g in games]
with Pool(6) as p:
    res = p.map(first_diff, pairs)
out = {g: r for g, r in zip(games, res)}
json.dump(out, open(os.path.join(OUT, 'div-%s-%s.json' % (base, arm)), 'w'))
same = sum(1 for t, k in res if k == 'same')
turns = sorted(t for t, k in res if k == 'diff')
print('%s vs %s: %d games, identical %d, diverged %d' % (base, arm, len(res), same, len(turns)))
if turns:
    q = lambda f: turns[int(f * (len(turns) - 1))]
    print('first divergent turn: min %d, quartiles %d %d %d, max %d' % (turns[0], q(0.25), q(0.5), q(0.75), turns[-1]))

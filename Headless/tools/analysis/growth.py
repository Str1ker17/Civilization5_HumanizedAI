import glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
TURNS = (30, 50, 80, 120, 160)
FIELDS = ('cities', 'pop', 'techs', 'military')


def one(run):
    out = {}
    for kind, ints, blob in journal.parse(journal.load(run + '/journal.hj.gz')):
        if kind != 10 or ints[2] != 0 or ints[1] != 1 or ints[0] not in TURNS:
            continue
        values = ints[4:4 + len(journal.PLAYER_FIELDS)]
        out[ints[0]] = [values[journal.PLAYER_FIELDS.index(f)] for f in FIELDS]
    return out


if __name__ == '__main__':
    base, arm = sys.argv[1], sys.argv[2]
    games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(R + '/h8-' + arm + '-*'))
    games = [g for g in games if os.path.exists(R + '/h8-%s-%s/journal.hj.gz' % (base, g))]
    with Pool(12) as p:
        rb = p.map(one, [R + '/h8-%s-%s' % (base, g) for g in games])
        ra = p.map(one, [R + '/h8-%s-%s' % (arm, g) for g in games])
    print('%s vs %s, %d pairs, Hun player stats' % (base, arm, len(games)))
    for t in TURNS:
        for i, f in enumerate(FIELDS):
            d = [a[t][i] - b[t][i] for b, a in zip(rb, ra) if t in a and t in b]
            if len(d) < 2:
                continue
            m = sum(d) / len(d)
            se = math.sqrt(sum((x - m) ** 2 for x in d) / (len(d) - 1) / len(d))
            mb = sum(b[t][i] for b, a in zip(rb, ra) if t in a and t in b) / len(d)
            print('  T%-3d %-9s %8.2f %8.2f %+7.2f +- %.2f' % (t, f, mb, mb + m, m, se))

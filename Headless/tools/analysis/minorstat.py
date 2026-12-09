import glob, math, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
LINE = re.compile(r'^(\d+), 1, status, minors, met (\d+) avg (-?\d+) low (\d+) war (\d+) friends (\d+) allies (\d+) protected (\d+)')


def one(run):
    st = {}
    bully = protect = 0
    for l in open(run + '/HumanizedEconomyLog.csv', encoding='utf-8', errors='replace'):
        m = LINE.match(l)
        if m:
            st[int(m.group(1))] = [int(x) for x in m.groups()[1:]]
        p = l.split(', ')
        if len(p) > 3 and p[1] == '1' and p[2] == 'bully':
            bully += 1
        if len(p) > 3 and p[1] == '1' and p[2] == 'protect':
            protect += 1
    return st, bully, protect


base, arm = sys.argv[1], sys.argv[2]
games = sorted(os.path.basename(d)[len('h8-' + arm) + 1:] for d in glob.glob(RUNS + '/h8-' + arm + '-*'))
rb = [one(RUNS + '/h8-%s-%s' % (base, g)) for g in games]
ra = [one(RUNS + '/h8-%s-%s' % (arm, g)) for g in games]


def paired(fn):
    pairs = [(fn(b), fn(a)) for b, a in zip(rb, ra)]
    pairs = [(x, y) for x, y in pairs if x is not None and y is not None]
    d = [y - x for x, y in pairs]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((v - m) ** 2 for v in d) / (len(d) - 1)) if len(d) > 1 else 0
    return sum(x for x, y in pairs) / len(pairs), sum(y for x, y in pairs) / len(pairs), m, sd / math.sqrt(len(d)), len(pairs)


print('%s vs %s, %d games' % (base, arm, len(games)))
for t in (49, 99, 149, 199):
    for i, name in ((1, 'avg influence'), (2, 'CS at influence <= 0'), (4, 'friends'), (5, 'allies'), (6, 'protected'), (3, 'at war with CS')):
        r = paired(lambda x, t=t, i=i: x[0].get(t, [None] * 7)[i] if t in x[0] else None)
        print('  T%-3d %-22s %7.2f %7.2f %+6.2f +- %.2f (n %d)' % ((t + 1, name) + r))
for name, fn in (('bully actions per game', lambda x: x[1]), ('pledges per game', lambda x: x[2])):
    print('  %-27s %7.2f %7.2f %+6.2f +- %.2f (n %d)' % ((name,) + paired(fn)))

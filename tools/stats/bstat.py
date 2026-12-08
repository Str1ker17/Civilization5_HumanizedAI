import os, re, sys, collections
R = os.environ.get('RUNS') or os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'runs')
MAJ = {'Рим', 'Греция', 'Египет', 'Китай'}
NAMES = ['Овин', 'Амбар', 'Маяк', 'Водяная мельница', 'Висячие сады', 'Храм Артемиды', 'Арена', 'Цирк', 'Термы', 'Храм', 'Рабочие', 'Рабочая лодка', 'Поселенцы']
TURNS = [75, 100, 199]
CH = re.compile(r'^(\d+), ([^,]+), ([^,]+), SEED: -?\d+, CHOSEN: ([^,]+),')


def game(run):
    p = os.path.join(R, run, 'CityStrategyAILog.csv')
    if not os.path.exists(p):
        return None
    first = {}
    for line in open(p, encoding='utf-8', errors='replace'):
        m = CH.match(line)
        if not m or m.group(2) not in MAJ:
            continue
        t, key = int(m.group(1)), (m.group(2), m.group(3), m.group(4).strip())
        first.setdefault(key, t)
    out = collections.Counter()
    for (civ, city, what), t in first.items():
        for T in TURNS:
            if t <= T:
                out[(what, T)] += 1
    return out


def main(runs, mode):
    print('distinct city orders per game (4 AIs), %s' % mode)
    print('%-18s %s' % ('', '  '.join('%-22s' % r for r in runs)))
    tot = {}
    for r in runs:
        n = 0
        c = collections.Counter()
        for m in ('tpan', 'tfra'):
            for s in range(1, 9):
                g = game((os.environ.get('VS_PREFIX', 'b8') + '-%s-%s-%s-s%d') % (r, mode, m, s))
                if g is not None:
                    n += 1
                    c.update(g)
        tot[r] = (n, c)
    for name in NAMES:
        cells = []
        for r in runs:
            n, c = tot[r]
            cells.append('%-22s' % ' / '.join('%.1f' % (c[(name, T)] / max(n, 1)) for T in TURNS))
        print('%-18s %s' % (name, '  '.join(cells)))
    print('turns: ' + ' / '.join('T%d' % T for T in TURNS))


main(sys.argv[2:], sys.argv[1])

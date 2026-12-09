import collections, csv, glob, math, os, sys
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
P = '1'
CHECK = (50, 100, 150, 200)


def mon(d):
    rows = {}
    f = d + '/EconomicMonitorLog.csv'
    if not os.path.exists(f):
        return rows
    with open(f, encoding='utf-8', errors='replace') as fh:
        r = csv.reader(fh)
        head = next(r)
        for row in r:
            if len(row) > 37 and row[1] == P and row[2].isdigit():
                rows[int(row[2])] = dict(zip(head, row))
    return rows


def num(x):
    try:
        return float(x)
    except ValueError:
        return 0.0


def one(d):
    m = {}
    mr = mon(d)
    for t in CHECK:
        row = mr.get(t) or mr.get(max([k for k in mr if k <= t], default=-1))
        if row:
            for k, name in (('Treasury', 'казна'), ('Net GPT', 'чистый доход'), ('Unit Maint', 'содержание юнитов'), ('Production', 'молотки за ход'),
                            ('Pop', 'население'), ('Policies', 'политики'), ('# Cities', 'городов'), ('Net Happiness', 'счастье')):
                m['%s T%d' % (name, t)] = num(row[k])
    turns = sorted(mr)
    if turns:
        m['молотков за игру'] = sum(num(mr[t]['Production']) for t in turns)
        m['содержание юнитов за игру'] = sum(num(mr[t]['Unit Maint']) for t in turns)
        m['чистый доход за игру'] = sum(num(mr[t]['Net GPT']) for t in turns)
        m['ходов в минусе'] = sum(1 for t in turns if num(mr[t]['Net GPT']) < 0)
    prod = collections.Counter()
    f = d + '/HumanizedEconomyLog.csv'
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            p = l.split(', ')
            if len(p) < 4 or p[1] != P:
                continue
            if p[2] == 'production':
                it = p[3]
                prod['стройка: ' + ('чудо' if it.startswith('BUILDING_') and False else 'юнит' if it.startswith('UNIT_') else 'здание' if it.startswith('BUILDING_') else 'проект/другое')] += 1
            elif p[2] in ('disband', 'gift unit', 'gift', 'buy plot', 'purchase', 'buy'):
                prod['событие: ' + p[2]] += 1
    m.update(prod)
    army = collections.defaultdict(list)
    f = d + '/HumanizedUnitLog.csv'
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            p = l.split(', ', 8)
            if len(p) < 9 or p[1] != 'start' or p[2] != P:
                continue
            kv = dict(x.split('=', 1) for x in p[8].split() if '=' in x)
            if kv.get('combat') == '1':
                army[int(p[0])].append(int(kv.get('str100', 0)))
    for t in CHECK:
        a = army.get(t) or army.get(max([k for k in army if k <= t], default=-1)) or []
        m['армия, отрядов T%d' % t] = len(a)
        m['армия, сумма силы T%d' % t] = sum(a) / 100.0
    if army:
        m['армия, среднее отрядов за игру'] = sum(len(v) for v in army.values()) / len(army)
    return os.path.basename(d).split('-', 2)[2], m


def load(pre):
    with Pool(12) as p:
        return dict(p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre))))


if __name__ == '__main__':
    pairs = [x.split(':') for x in sys.argv[1:]]
    diffs = collections.defaultdict(list)
    base = collections.defaultdict(list)
    for a, b in pairs:
        A, B = load(a), load(b)
        for g in sorted(set(A) & set(B)):
            for k in set(A[g]) | set(B[g]):
                diffs[k].append(B[g].get(k, 0) - A[g].get(k, 0))
                base[k].append(A[g].get(k, 0))
    order = sorted(diffs, key=lambda k: (k.split(' T')[0], int(k.split(' T')[1]) if ' T' in k and k.split(' T')[1].isdigit() else 0, k))
    print('%d pairs' % len(next(iter(diffs.values()))))
    for k in order:
        v = diffs[k]
        n = len(v)
        mu = sum(v) / n
        sd = math.sqrt(sum((x - mu) ** 2 for x in v) / max(1, n - 1))
        b = sum(base[k]) / n
        print('  %-36s %9.2f  %+8.2f ± %.2f%s' % (k, b, mu, sd / math.sqrt(n), '  *' if abs(mu) > 2 * sd / math.sqrt(n) else ''))

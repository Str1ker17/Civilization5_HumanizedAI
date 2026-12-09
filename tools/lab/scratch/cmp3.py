import collections, glob, json, math, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.path.join(ROOT, 'runs')
SP = os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), '')
SETS = sys.argv[1:]


def keys(pre):
    return {d.split('-', 2)[2] for d in glob.glob(R + '/h8-%s-*' % pre)}


def paired(name, fx, base, other, ks):
    d = [fx(other, k) - fx(base, k) for k in ks]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((v - m) ** 2 for v in d) / (len(d) - 1))
    return '%+.2f se %.2f' % (m, sd / math.sqrt(len(d)))


def tactics(pre):
    out = {}
    for d in glob.glob(R + '/h8-%s-*' % pre):
        c = collections.Counter()
        f = d + '/HumanizedTacticsLog.csv'
        if os.path.exists(f):
            for l in open(f, encoding='utf-8', errors='replace'):
                p = l.split(', ')
                if len(p) > 3 and p[1] == '1' and p[3].startswith('capture') and p[3] != 'capture plan':
                    c[p[3] + (' ' + p[4].split(' ', 5)[-1].split(',')[0] if p[3] == 'capture skip' else '')] += 1
        out[d.split('-', 2)[2]] = c
    return out


def war(path):
    d = {}
    cur = None
    for l in open(path, encoding='utf-8'):
        m = re.match(r'^(hun\w+)-(\S+) turn', l)
        if m:
            cur = (m.group(1), m.group(2))
            continue
        m = re.match(r'\s+p1\s+huns\s+cities\s+(\d+) \+(\d+) -(\d+) cap \+(\d+) -(\d+).*lost\s+(\d+) \(\s*(\d+) h\).*sci (\d+)/(\d+)/(\d+)', l)
        if m and cur:
            d[cur] = dict(cities=int(m.group(1)), won=int(m.group(2)), capitals=int(m.group(4)), lost=int(m.group(6)), lostcost=int(m.group(7)), sci200=int(m.group(10)))
    return d


ks = sorted(set.intersection(*[keys(s) for s in SETS]))
print('paired games', len(ks))
rec = {s: json.load(open(SP + 'rec%s.json' % s[3:])) for s in SETS}
per = {s: collections.defaultdict(collections.Counter) for s in SETS}
for s in SETS:
    for x in rec[s]:
        k = x['game'].split('-', 1)[1]
        per[s][k]['all'] += 1
        per[s][k][x['cat']] += 1
for cat in ('all', 'захват гражданского', 'вне тактики', 'отход', 'расстановка', 'атака: выстрел'):
    line = '%-22s' % cat + ''.join(' %s %.2f' % (s, sum(per[s][k][cat] for k in ks) / len(ks)) for s in SETS)
    line += ''.join(' | %s-%s %s' % (o, SETS[0], paired(cat, lambda S, k: per[S][k][cat], SETS[0], o, ks)) for o in SETS[1:])
    print(line)
tac = {s: tactics(s) for s in SETS}
kinds = sorted({kk for s in SETS for c in tac[s].values() for kk in c})
for kk in kinds:
    print('%-40s' % kk + ''.join(' %s %.2f' % (s, sum(tac[s].get(k, {}).get(kk, 0) for k in ks) / len(ks)) for s in SETS))
w = war(SP + 'war3.txt')
for f in ('cities', 'won', 'capitals', 'lost', 'lostcost', 'sci200'):
    ok = [k for k in ks if all((s, k) in w for s in SETS)]
    line = '%-9s n %d' % (f, len(ok)) + ''.join(' %s %.2f' % (s, sum(w[(s, k)][f] for k in ok) / len(ok)) for s in SETS)
    line += ''.join(' | %s-%s %s' % (o, SETS[0], paired(f, lambda S, k: w[(S, k)][f], SETS[0], o, ok)) for o in SETS[1:])
    print(line)

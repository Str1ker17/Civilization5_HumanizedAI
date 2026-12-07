import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
FACTS = re.compile(r'volley (-?\d+) heal (-?\d+) hp (-?\d+) incoming (-?\d+) guards (-?\d+) pool (-?\d+) fall (-?\d+) hold (-?\d+) capture (-?\d+) units (-?\d+) missing (-?\d+) field (-?\d+) strike (-?\d+) approach (-?\d+)')
UNIT = re.compile(r'(UNIT_\w+) hp (\d+) dist (\d+) volley (\d+)')
KEYS = ('volley', 'heal', 'hp', 'incoming', 'guards', 'pool', 'fall', 'hold', 'capture', 'units', 'missing', 'field', 'strike', 'approach')

def parse(line):
    m = FACTS.search(line)
    if not m:
        return None
    f = dict(zip(KEYS, map(int, m.groups())))
    f['list'] = [(u, int(h), int(d), int(v)) for u, h, d, v in UNIT.findall(line[m.end():])]
    return f

P = sys.argv[1]
flip = collections.Counter()
margins = collections.Counter()
after = []
far4 = 0
n = 0
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log):
        continue
    lines = [l.split(', ') + [l] for l in open(log, encoding='utf-8', errors='replace')]
    lines = [(int(x[0]), int(x[1]), x[3], x[-1]) for x in lines if len(x) > 5]
    last = {}
    for i, (t, pl, kind, line) in enumerate(lines):
        if kind in ('campaign assault', 'campaign siege'):
            last[pl] = parse(line)
        if kind != 'campaign regroup':
            continue
        f = parse(line)
        p = last.get(pl)
        n += 1
        if any(u[2] > 4 for u in f['list']):
            far4 += 1
        if f['capture'] and f['fall'] > 0:
            margins[min(f['fall'] - f['hold'], 5)] += 1
        if p and f['capture'] and f['fall'] > 0:
            why = []
            if f['units'] < p['units']: why.append('unit lost')
            if f['guards'] > p['guards']: why.append('guard appeared')
            if f['strike'] > p['strike'] and f['units'] >= p['units']: why.append('city strike estimate up')
            if f['volley'] < p['volley'] and f['units'] >= p['units']: why.append('volley down, same units')
            if f['pool'] < p['pool'] and f['units'] >= p['units']: why.append('pool down, same units')
            flip[' + '.join(why) or 'nothing changed'] += 1
        nxt = None
        for t2, pl2, k2, l2 in lines[i + 1:]:
            if pl2 == pl and k2 in ('campaign assault', 'campaign won', 'campaign lost', 'campaign ended', 'campaign regroup'):
                nxt = (t2, k2, parse(l2)); break
        after.append((f['hp'], nxt[0] - t if nxt else None, nxt[1] if nxt else 'none', nxt[2]['hp'] if nxt and nxt[2] else None))
print('%s: %d regroups, with a unit farther than 4 from the city: %d' % (P, n, far4))
print('fall - hold at regroup (force breaks first):', dict(sorted(margins.items())))
print('what changed since the previous check:')
for k, v in flip.most_common():
    print('  %-60s %d' % (k, v))
nx = collections.Counter(a[2] for a in after)
print('next event after regroup:', dict(nx))
re_ = [a for a in after if a[2] == 'campaign assault' and a[3] is not None]
if re_:
    print('regroup -> next assault: %d cases, mean turns %.1f, city hp at regroup %.0f, at next assault %.0f' % (len(re_), sum(a[1] for a in re_) / len(re_), sum(a[0] for a in re_) / len(re_), sum(a[3] for a in re_) / len(re_)))

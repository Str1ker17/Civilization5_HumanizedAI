import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.path.join(ROOT, 'runs')
P = sys.argv[1]
ONLY = int(sys.argv[2]) if len(sys.argv) > 2 else None
SHOW = int(os.environ.get('SHOW', '0'))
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

def reason(f):
    if f['capture'] == 0:
        return 'no capture unit'
    if f['fall'] < 0:
        return 'city never falls'
    if f['hold'] == 0:
        return 'force breaks now (hold 0)'
    return 'force breaks first (fall > hold)'

reasons = collections.Counter()
detail = collections.Counter()
rows = []
for d in sorted(os.listdir(RUNS)):
    if not d.startswith('h8-%s-' % P):
        continue
    log = os.path.join(RUNS, d, 'HumanizedWarLog.csv')
    if not os.path.exists(log):
        continue
    last = {}
    start = {}
    for line in open(log, encoding='utf-8', errors='replace'):
        parts = line.split(', ')
        if len(parts) < 5:
            continue
        t, pl, kind = int(parts[0]), int(parts[1]), parts[3]
        if ONLY is not None and pl != ONLY:
            continue
        if kind in ('campaign assault', 'campaign siege'):
            last[pl] = (t, kind, parse(line))
            if kind == 'campaign assault' and last[pl][2]:
                start[pl] = last[pl][2]['hp']
        elif kind == 'campaign regroup':
            f = parse(line)
            if f is None:
                continue
            r = reason(f)
            reasons[r] += 1
            prev = last.get(pl)
            wounded = sum(1 for u in f['list'] if u[1] < 40)
            far = sum(1 for u in f['list'] if u[2] > 2)
            rams = [u for u in f['list'] if 'RAM' in u[0]]
            if f['guards']:
                detail['with guards'] += 1
            if f['approach']:
                detail['approach 1 (city-attack-only unit)'] += 1
            if wounded:
                detail['has unit below 40 hp'] += 1
            if far:
                detail['has unit farther than 2'] += 1
            if prev and prev[2] and prev[2]['units'] > f['units']:
                detail['lost a unit since last check'] += 1
            if prev and prev[2] and prev[2]['guards'] < f['guards']:
                detail['new guards since last check'] += 1
            if pl in start and f['hp'] * 2 <= start[pl]:
                detail['city at half its assault hp'] += 1
            rows.append((d, t, pl, r, f, prev, wounded, far, rams))
            last.pop(pl, None)

print('%s: %d regroups' % (P, sum(reasons.values())))
for k, v in reasons.most_common():
    print('  %-34s %d' % (k, v))
print('flags:')
for k, v in detail.most_common():
    print('  %-34s %d' % (k, v))
if SHOW:
    for d, t, pl, r, f, prev, wounded, far, rams in rows[:SHOW]:
        print('\n%s T%d p%d: %s' % (d, t, pl, r))
        if prev and prev[2]:
            p = prev[2]
            print('  prev T%d %s: volley %d heal %d hp %d incoming %d strike %d guards %d pool %d fall %d hold %d units %d approach %d' % (prev[0], prev[1], p['volley'], p['heal'], p['hp'], p['incoming'], p['strike'], p['guards'], p['pool'], p['fall'], p['hold'], p['units'], p['approach']))
        print('  now  T%d: volley %d heal %d hp %d incoming %d strike %d guards %d pool %d fall %d hold %d units %d approach %d' % (t, f['volley'], f['heal'], f['hp'], f['incoming'], f['strike'], f['guards'], f['pool'], f['fall'], f['hold'], f['units'], f['approach']))
        print('  units: ' + '; '.join('%s %d/%d/%d' % (u[0][5:], u[1], u[2], u[3]) for u in f['list']))

import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
RUNS = os.path.join(ROOT, 'runs')
P = sys.argv[1]
SHOW = int(os.environ.get('SHOW', '0'))
RX = re.compile(r'melee at low city, (UNIT_\w+) (\d+) hp (\d+) moves (\d+) attacks (\d) dist (\d+) city hp (\d+), adjacent free (\d+) own (\d+) enemy (\d+) closed (\d+), reach (\d+) with moves (\d+), best adjacent score (-?\d+) exposure (-?\d+), here exposure (-?\d+), chosen dist (-?\d+), (-?\d+)')
K = ('unit', 'id', 'hp', 'moves', 'attacks', 'dist', 'cityhp', 'free', 'own', 'enemy', 'closed', 'reach', 'reachmoves', 'adjscore', 'adjexp', 'hereexp', 'chosen', 'score')
c = collections.Counter(); ex = collections.defaultdict(list); n = 0
for d in sorted(os.listdir(RUNS)):
    log = os.path.join(RUNS, d, 'HumanizedTacticsLog.csv')
    if not d.startswith('h8-%s-' % P) or not os.path.exists(log):
        continue
    for l in open(log, encoding='utf-8', errors='replace'):
        m = RX.search(l)
        if not m:
            continue
        f = dict(zip(K, [m.group(1)] + [int(x) for x in m.groups()[1:]]))
        f['t'] = int(l.split(', ')[0]); f['game'] = d
        if f['cityhp'] > 20:
            continue
        n += 1
        if f['dist'] == 1:
            k = 'already adjacent, attacks %d moves %d' % (f['attacks'], 1 if f['moves'] else 0)
        elif f['free'] == 0:
            k = 'no free plot next to city (own %d enemy %d closed %d)' % (min(f['own'], 3), min(f['enemy'], 1), min(f['closed'], 3))
        elif f['reach'] == 0:
            k = 'free plot next to city exists, not reachable this turn'
        elif f['chosen'] == 1:
            k = 'moves next to city'
        else:
            k = 'reachable, but stays: adjacent score lower'
        c[k] += 1
        ex[k].append(f)
print('%s: %d melee placements at a city with 20 hp or less' % (P, n))
for k, v in c.most_common():
    print('  %-62s %d' % (k, v))
for k in ex:
    if SHOW:
        print('\n' + k)
        for f in ex[k][:SHOW]:
            print('  %s T%d %s hp %d moves %d dist %d city %d free %d own %d enemy %d closed %d reach %d/%d adj score %d exp %d here exp %d chosen %d score %d' % (f['game'][3:], f['t'], f['unit'][5:], f['hp'], f['moves'], f['dist'], f['cityhp'], f['free'], f['own'], f['enemy'], f['closed'], f['reach'], f['reachmoves'], f['adjscore'], f['adjexp'], f['hereexp'], f['chosen'], f['score']))

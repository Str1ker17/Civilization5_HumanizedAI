import sys, os, re, collections
UU = {'UNIT_ROMAN_LEGION', 'UNIT_ROMAN_BALLISTA', 'UNIT_CHINESE_CHUKONU', 'UNIT_ENGLISH_LONGBOWMAN', 'UNIT_OTTOMAN_JANISSARY', 'UNIT_OTTOMAN_SIPAHI', 'UNIT_ARABIAN_CAMEL_ARCHER', 'UNIT_FRENCH_MUSKETEER', 'UNIT_POLISH_WINGED_HUSSAR', 'UNIT_SWEDISH_CAROLEAN', 'UNIT_SWEDISH_HAKKAPELIITTA'}
SKIP = re.compile(r'SETTLER|WORKER|SCOUT|GREAT|GENERAL|ADMIRAL|PROPHET|MISSIONARY|INQUISITOR|CARAVAN|CARGO|WORKBOAT|TRIREME|GALLEASS|FRIGATE|CARAVEL|SHIP|ARTIST|WRITER|MUSICIAN|MERCHANT|ENGINEER|SCIENTIST|EXPLORER')
def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b):
    p, q = cube(*a), cube(*b)
    return max(abs(p[0] - q[0]), abs(p[1] - q[1]), abs(p[2] - q[2]))
for d in sys.argv[1:]:
    war = os.path.join(d, 'HumanizedWarLog.csv')
    if not os.path.exists(war):
        continue
    launches = []
    windows = []
    for line in open(war, errors='replace'):
        f = [s.strip() for s in line.split(',')]
        if len(f) < 5:
            continue
        if f[3] == 'campaign launched':
            m = re.search(r'at (\d+):(\d+)', f[4])
            launches.append((int(f[0]), int(f[1]), (int(m.group(1)), int(m.group(2))), int(f[5]) if len(f) > 5 and f[5] else 0, f[4]))
        elif f[3] == 'unique unit window':
            windows.append((int(f[0]), int(f[1]), f[4]))
    if not launches and not windows:
        continue
    want = set((t, p) for t, p, _, _, _ in launches)
    units = collections.defaultdict(list)
    for line in open(os.path.join(d, 'HumanizedUnitLog.csv'), errors='replace'):
        f = line.split(', ')
        if len(f) < 9 or f[1] != 'start':
            continue
        key = (int(f[0]), int(f[2]))
        if key in want and 'combat=1' in f[8] and not SKIP.search(f[4]):
            units[key].append((int(f[6]), int(f[7]), f[4]))
    print(os.path.basename(d))
    for t, p, w in windows:
        print('  T%d p%d window %s' % (t, p, w))
    for t, p, tgt, n, info in launches:
        near = sorted(units[(t, p)], key=lambda u: dist((u[0], u[1]), tgt))[:n]
        c = collections.Counter(u[2] for u in near)
        uu = sum(v for k, v in c.items() if k in UU)
        print('  T%d p%d n%d uu%d %s | %s' % (t, p, n, uu, ' '.join('%s:%d' % (k.replace('UNIT_', ''), v) for k, v in c.most_common()), re.sub(r'TXT_KEY_CITY_NAME_', '', info)[:90]))

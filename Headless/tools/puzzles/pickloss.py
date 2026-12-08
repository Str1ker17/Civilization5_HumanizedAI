import json, os, sys, glob, collections, hashlib
recs_path, out_path = sys.argv[1], sys.argv[2]
cands = [os.path.expanduser(c) for c in sys.argv[3].split(',')]
ngames = int(sys.argv[4])
cover = sys.argv[5:] == ['all']
recs = json.load(open(recs_path))


def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y


def dist(a, b, W, wrap):
    best = 99
    for dx in ((0, W, -W) if wrap else (0,)):
        a1, b1 = cube(a[0] + dx, a[1]), cube(b[0], b[1])
        best = min(best, max(abs(a1[i] - b1[i]) for i in range(3)))
    return best


snaps = {}
for c in cands:
    for f in glob.glob(os.path.join(c, '*.json')):
        g, _, t = os.path.basename(f).rpartition('-p1-t')
        snaps[(g, int(t[:3]))] = f
loaded = {}


def snap(g, t):
    f = snaps.get((g, t))
    if f is None:
        return None, None
    if f not in loaded:
        loaded[f] = json.load(open(f))
    return f, loaded[f]


def nearest_snap(g, t):
    for dt in range(0, 6):
        f, p = snap(g, t - dt)
        if p:
            return p
    return None


def arm(r):
    t = r['typ']
    if any(k in t for k in ('CATAPULT', 'TREBUCHET', 'CANNON', 'ARTILLERY', 'BATTERING_RAM')):
        return 'осадный'
    if any(k in t for k in ('ARCHER', 'BOWMAN', 'CROSSBOW', 'HWACHA')):
        return 'стрелок'
    if any(k in t for k in ('HORSE', 'KNIGHT', 'LANCER', 'CAVALRY', 'CHARIOT', 'HUSSAR')):
        return 'конный ближний'
    if any(k in t for k in ('TRIREME', 'GALLEY', 'CARAVEL', 'FRIGATE', 'GALLEASS')):
        return 'корабль'
    if 'SCOUT' in t or 'EXPLORER' in t:
        return 'разведчик'
    return 'пеший ближний'


def context(r):
    r['near_city'] = None
    p = nearest_snap(r['game'], r['turn'])
    if p is None:
        return 'нет снимка'
    s = p['snapshot']
    W, wrap = s['width'], s.get('wrapx', 0)
    wars = {pl['id'] for pl in s['players'] if pl['war']}
    goal = next((c for c in s['cities'] if [c['x'], c['y']] == list(s['target'])), None)
    if s['kind'] in ('siege', 'defense') and goal is not None:
        d = dist((r['x'], r['y']), (goal['x'], goal['y']), W, wrap)
        r['near_city'] = (goal['name'], goal['hp'], goal['maxhp'])
        r['goal_dist'] = d
        if s['kind'] == 'siege':
            return 'у вражеского города' if d <= 3 else 'осада, в стороне от города'
        return 'оборона своего города' if d <= 3 else 'оборона, в стороне от города'
    best = None
    for c in s['cities']:
        d = dist((r['x'], r['y']), (c['x'], c['y']), W, wrap)
        if d <= 3 and (best is None or d < best[0]):
            best = (d, c)
    if best is None:
        return 'поле'
    c = best[1]
    r['near_city'] = (c['name'], c['hp'], c['maxhp'])
    if c['owner'] == s['player']:
        return 'оборона своего города'
    if c['owner'] in wars:
        return 'у вражеского города'
    return 'у чужого города'


for r in recs:
    r['arm'] = arm(r)
    r['ctx'] = context(r)
    r['hpb'] = 'HP<40' if r['hp'] < 40 else 'HP 40-70' if r['hp'] < 70 else 'HP 70+'

N = ngames


def table(title, keyf, rows=recs, top=None):
    c = collections.Counter(keyf(r) for r in rows)
    print('\n' + title)
    for k, v in sorted(c.items(), key=lambda kv: -kv[1])[:top]:
        print('  %-48s %5.2f  %4.1f%%' % (k if isinstance(k, str) else ' / '.join(k), v / N, 100 * v / len(rows)))


print('games', N, 'losses', len(recs), 'per game %.2f' % (len(recs) / N))
table('ТИП (что юнит делал в последний ход)', lambda r: r['cat'])
table('ПРИЧИНА', lambda r: r['why'])
table('КОНТЕКСТ', lambda r: r['ctx'])
table('РОД ВОЙСК', lambda r: r['arm'])
table('HP В КОНЦЕ НАШЕГО ХОДА', lambda r: r['hpb'])
tact = [r for r in recs if not r['cat'].startswith('разведка')]
table('ТИП x ПРИЧИНА (без разведчиков)', lambda r: (r['cat'], r['why']), tact)
table('ТИП x КОНТЕКСТ (без разведчиков)', lambda r: (r['cat'], r['ctx']), tact, 25)
table('ТИП x РОД ВОЙСК (без разведчиков)', lambda r: (r['cat'], r['arm']), tact, 25)

cells = collections.defaultdict(list)
for r in recs if cover else tact:
    cells[(r['cat'], r['why'], r['phase']) if cover else (r['cat'], r['why'])].append(r)
starts = {}


def survived(g, t, uid):
    if g not in starts:
        st = set()
        for l in open(os.path.join('/projects/personal/civ5_humanized_ai/runs', 'h8-' + g, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
            x = l.split(', ')
            if len(x) > 4 and x[1] == 'start' and x[2] == '1':
                st.add((int(x[0]), x[3]))
        starts[g] = st
    return (t + 1, uid) in starts[g]


def typical(pool):
    hps = sorted(r['hp'] for r in pool)
    mid_hp = hps[len(hps) // 2] if hps else 0
    ds = sorted(r['goal_dist'] for r in pool if r.get('goal_dist') is not None)
    mid_d = ds[len(ds) // 2] if ds else None
    return lambda r: abs(r['hp'] - mid_hp) / 10 + (abs(r['goal_dist'] - mid_d) if mid_d is not None and r.get('goal_dist') is not None else 0)


def pick(r, f, p, rows, nmode):
    nc = r.get('near_city')
    return dict(r, file=f, id=p['id'], share=len(rows) / N, cellshare=nmode / max(1, len(rows)), cat_ru=r['cat'], cat='loss-cell', kind=p['snapshot']['kind'],
                city=nc[0] if nc else None, hp=nc[1] if nc else None, maxhp=nc[2] if nc else None, dumb=['UNIT_' + r['typ']], risky=[])


picked = []
used_games = collections.Counter()
keep = json.load(open(sys.argv[5])) if len(sys.argv) > 5 and not cover else None
if keep is not None:
    byid = {(r['game'], r['turn'], r['uid']): r for r in recs}
    for k in keep:
        r = byid[(k['game'], k['turn'], k['uid'])]
        f, p = snap(r['game'], r['turn'])
        rows = cells.get((r['cat'], r['why'], r['phase']) if cover else (r['cat'], r['why']), [])
        picked.append(pick(r, f, p, rows, len([x for x in rows if x['arm'] == r['arm'] and x['ctx'] == r['ctx']])))
for cell, rows in sorted(cells.items(), key=lambda kv: -len(kv[1])) if keep is None else ():
    if len(rows) / N < 0.1 and not cover:
        continue
    want = min(4, 1 + int(len(rows) / N / 0.4)) if cover else 2 if len(rows) / N >= 0.5 else 1
    modes = collections.Counter((r['arm'], r['ctx']) for r in rows if r['ctx'] != 'нет снимка')
    got = 0
    for (k, ctx), _ in modes.most_common():
        pool = [r for r in rows if r['arm'] == k and r['ctx'] == ctx]
        far = typical(pool)
        pool = sorted(pool, key=lambda r: (used_games[r['game']], far(r), hashlib.md5(('%s-%d' % (r['game'], r['turn'])).encode()).hexdigest()))
        for r in pool:
            f, p = snap(r['game'], r['turn'])
            if p is None or survived(r['game'], r['turn'], r['uid']) or used_games[r['game']] >= 2 or any(x['game'] == r['game'] and abs(x['turn'] - r['turn']) < 8 for x in picked) or any(x is r for x in picked):
                continue
            s = p['snapshot']
            u = next((u for u in s['units'] if u['owner'] == s['player'] and str(u['id']) == r['uid']), None)
            if u is None or (not any(o['id'] == u['id'] for o in s['options']) and r['phase'] != 'att'):
                continue
            picked.append(pick(r, f, p, rows, modes[(k, ctx)]))
            used_games[r['game']] += 1
            got += 1
            break
        if got >= want:
            break
for cell, rows in sorted(cells.items(), key=lambda kv: -len(kv[1])) if cover and keep is None else ():
    if any((x['cat_ru'], x['why'], x['phase']) == cell for x in picked):
        continue
    for r in sorted(rows, key=lambda r: hashlib.md5(('%s-%d' % (r['game'], r['turn'])).encode()).hexdigest()):
        f, p = snap(r['game'], r['turn'])
        if p is None or survived(r['game'], r['turn'], r['uid']) or any(x is r for x in picked):
            continue
        s = p['snapshot']
        u = next((u for u in s['units'] if u['owner'] == s['player'] and str(u['id']) == r['uid']), None)
        if u is None or (not any(o['id'] == u['id'] for o in s['options']) and r['phase'] != 'att'):
            continue
        picked.append(pick(r, f, p, rows, len(rows)))
        break
print('\nPICKED', len(picked))
for x in picked:
    print('  %-20s %-28s %-15s %-24s %-18s %5.2f %s' % (x['cat_ru'], x['why'], x['arm'], x['ctx'], x['typ'], x['share'], x['id']))
json.dump(picked, open(out_path, 'w'), ensure_ascii=False)

import json, glob, os, sys, collections, re
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
src, prefix = sys.argv[1], sys.argv[2]
R = os.path.join(ROOT, 'runs')

def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b, W):
    best = 99
    for dx in (0, W, -W):
        a1, b1 = cube(a[0] + dx, a[1]), cube(b[0], b[1])
        best = min(best, max(abs(a1[i] - b1[i]) for i in range(3)))
    return best

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from losses import game_losses
losses = collections.defaultdict(list)
for d in glob.glob(R + '/h8-%s-*' % prefix):
    game = os.path.basename(d)[3:]
    for t, lst in game_losses(game).items():
        losses[(game, t)] = [x.replace('UNIT_', '') for x in lst]

seen = set()
for name in ('site/index1.json', 'site/index2.json'):
    for e in json.load(open(name)):
        m = re.match(r'^hun[A-Z0-9]+-(.*)$', e['id']); seen.add(m.group(1))
rows = []
for f in sorted(glob.glob(os.path.join(src, '*.json'))):
    p = json.load(open(f)); s = p['snapshot']; W = s['width']
    if re.match(r'^hun[A-Z0-9]+-(.*)$', p['id']).group(1) in seen: continue
    kind = s.get('kind', 'siege')
    t = tuple(s['target'])
    ours = [u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]
    near = [u for u in ours if dist((u['x'], u['y']), t, W) <= 3]
    wars = {pl['id'] for pl in s['players'] if pl['war']}
    foes = [u for u in s['units'] if u['owner'] in wars and not u['civilian'] and u.get('seen') and dist((u['x'], u['y']), t, W) <= 4]
    kinds = collections.Counter(a['kind'] for a in p['ai'])
    city = next((c for c in s['cities'] if (c['x'], c['y']) == t), None)
    lost = losses.get((p['game'], p['turn']), [])
    barb = all(pl.get('barbarian') for pl in s['players'] if pl['id'] in {u['owner'] for u in foes}) if foes else False
    cat = None
    if kind == 'defense':
        cat = 'defense'
    elif kind == 'battle':
        if lost and len(near) >= 2: cat = 'battle-loss'
        elif len(foes) >= 2 and len(near) >= 3: cat = 'battle'
    else:
        frac = city['hp'] / city['maxhp'] if city else 1
        melee = [u for u in ours if not u['ranged'] and u['canatk'] and not u['defonly'] and dist((u['x'], u['y']), t, W) <= 4]
        if kinds['capture plan'] or kinds['make room']: cat = 'siege-plan'
        elif frac <= .25 and melee: cat = 'siege-capture'
        elif frac <= .15 and not melee and len(near) >= 2: cat = 'siege-nomelee'
        elif lost and len(near) >= 3: cat = 'siege-loss'
        elif frac >= .8 and len(near) >= 4: cat = 'siege-opening'
    if cat:
        rows.append(dict(id=p['id'], game=p['game'], turn=p['turn'], kind=kind, cat=cat, city=city['name'] if city else None, owner=city['owner'] if city else None, hp=city['hp'] if city else None, maxhp=city['maxhp'] if city else None, near=len(near), foes=len(foes), lost=lost, barb=barb, kinds=dict(kinds), target=t, foe0=(foes[0]['type'] if foes else None)))

print('candidates', len(rows), collections.Counter(r['cat'] for r in rows))
want = [('siege-plan', 2), ('siege-capture', 1), ('siege-nomelee', 1), ('siege-loss', 1), ('siege-opening', 1), ('battle-loss', 4), ('battle', 2), ('defense', 3)]
picked = []
for cat, n in want:
    pool = [r for r in rows if r['cat'] == cat]
    pool.sort(key=lambda r: (r['barb'], -(len(r['lost']) * 3 + r['near'] + r['foes']), r['id']))
    got = 0
    for r in pool:
        if any(r['game'] == x['game'] and abs(r['turn'] - x['turn']) < 8 for x in picked): continue
        if sum(1 for x in picked if x['game'] == r['game']) >= 2: continue
        picked.append(r); got += 1
        if got >= n: break
for r in picked:
    print(r['cat'], r['id'], r['city'], r['hp'], 'near', r['near'], 'foes', r['foes'], 'lost', r['lost'], 'barb', r['barb'], r['kinds'])
json.dump(picked, open(os.path.join(src, '..', 'picked3.json'), 'w'), ensure_ascii=False)

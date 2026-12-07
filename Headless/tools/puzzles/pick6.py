import json, glob, os, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from losses import game_lost_ids
from addafter import after_for
src, out = sys.argv[1], sys.argv[2]
skip = set(open(sys.argv[3]).read().split()) if len(sys.argv) > 3 else set()
capturable = set()
if len(sys.argv) > 4:
    for line in open(sys.argv[4]):
        if line.strip() and ' | direct: none | after clearing: none' not in line:
            capturable.add(line.split('.json')[0])

def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b, W):
    best = 99
    for dx in (0, W, -W):
        a1, b1 = cube(a[0] + dx, a[1]), cube(b[0], b[1])
        best = min(best, max(abs(a1[i] - b1[i]) for i in range(3)))
    return best

lost_ids = {}
rows = []
for f in sorted(glob.glob(os.path.join(src, '*.json'))):
    p = json.load(open(f)); s = p['snapshot']; W = s['width']
    if p['id'] in skip:
        continue
    game, turn = p['game'], p['turn']
    if turn >= 196:
        continue
    if game not in lost_ids:
        lost_ids[game] = game_lost_ids(game)
    t = tuple(s['target'])
    city = next((c for c in s['cities'] if (c['x'], c['y']) == t), None)
    kind = s.get('kind', 'siege')
    if kind == 'battle' and city and city['owner'] != s['player']:
        kind = 'siege'
    if kind == 'battle' and not city:
        wars0 = {pl['id'] for pl in s['players'] if pl['war']}
        near_city = min((c for c in s['cities'] if c['owner'] in wars0 and dist((c['x'], c['y']), t, W) <= 2), key=lambda c: dist((c['x'], c['y']), t, W), default=None)
        if near_city:
            kind, city = 'siege', near_city
    ours = [u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]
    ourids = {u['id'] for u in ours}
    near = [u for u in ours if dist((u['x'], u['y']), t, W) <= 3]
    wars = {pl['id'] for pl in s['players'] if pl['war']}
    foes = [u for u in s['units'] if u['owner'] in wars and not u['civilian'] and u.get('seen') and dist((u['x'], u['y']), t, W) <= 4]
    barb = all(pl.get('barbarian') for pl in s['players'] if pl['id'] in {u['owner'] for u in foes}) if foes else False
    land = {u['id'] for u in ours if not u.get('sea') and 'SCOUT' not in u['type']}
    lost = [(uid, typ) for uid, typ in lost_ids[game].get(turn, []) if uid in land]
    risk = {r['id']: r for r in p.get('risk', [])}
    last_act = {}
    for a in p['ai']:
        if a.get('id') is not None:
            last_act[a['id']] = a['kind']
    risky = [(uid, typ) for uid, typ in lost if uid in risk]
    dumb = [(uid, typ) for uid, typ in lost if uid not in risk]
    cat = None
    if kind == 'siege' and city:
        frac = city['hp'] / city['maxhp']
        melee = [u for u in ours if not u['ranged'] and u['canatk'] and not u['defonly'] and dist((u['x'], u['y']), t, W) <= 4]
        if frac <= .25 and melee and len(near) >= 3:
            a = after_for(p)
            if a.get('capture') != turn:
                cat = 'siege-missed' if p['id'] in capturable else 'siege-prep' if a.get('capture') is None or a['capture'] > turn + 1 else None
    shot = [(uid, typ) for uid, typ in lost if last_act.get(uid) == 'ranged']
    hit = [(uid, typ) for uid, typ in lost if last_act.get(uid) in ('melee', 'last strike')]
    if cat is None and shot and len(near) >= 2:
        cat = 'loss-shot'
        dumb = shot + [x for x in dumb if x not in shot]
    if cat is None and hit and len(near) >= 2:
        cat = 'loss-melee'
        dumb = hit + [x for x in dumb if x not in hit]
    placed = [(uid, typ) for uid, typ in dumb if last_act.get(uid) in ('place melee', 'place ranged')]
    fled = [(uid, typ) for uid, typ in dumb if last_act.get(uid) == 'retreat']
    if cat is None and placed:
        cat = 'loss-place'
        dumb = placed + [x for x in dumb if x not in placed]
    if cat is None and fled:
        cat = 'loss-retreat'
        dumb = fled + [x for x in dumb if x not in fled]
    if cat is None and dumb and len(near) >= 2:
        cat = 'loss-' + kind
    if cat is None and risky and len(near) >= 2:
        cat = 'risk'
    if cat is None and kind == 'battle' and len(foes) >= 2 and len(near) >= 3:
        cat = 'battle'
    if cat is None and kind == 'defense' and len(foes) >= 2:
        cat = 'defense'
    if cat:
        rows.append(dict(id=p['id'], file=f, game=game, turn=turn, kind=kind, cat=cat, city=city['name'] if city else None, hp=city['hp'] if city else None, maxhp=city['maxhp'] if city else None, near=len(near), foes=len(foes), barb=barb, dumb=[x[1] for x in dumb], risky=[(x[1], risk[x[0]]['death'], risk[x[0]]['after']) for x in risky]))

print('candidates', len(rows), collections.Counter(r['cat'] for r in rows))
json.dump(rows, open(out + '.rows.json', 'w'), ensure_ascii=False)
want = [(w.split(':')[0], int(w.split(':')[1])) for w in sys.argv[5].split(',')] if len(sys.argv) > 5 else [('siege-missed', 2), ('siege-prep', 1), ('loss-place', 4), ('loss-retreat', 3), ('loss-siege', 2), ('loss-battle', 1), ('risk', 1), ('defense', 1)]
picked = []
for cat, n in want:
    pool = [r for r in rows if r['cat'] == cat]
    if cat in ('siege-missed', 'siege-prep'):
        pool.sort(key=lambda r: (r['barb'], round(r['hp'] / r['maxhp'] * 20), -r['near'], r['id']))
    else:
        pool.sort(key=lambda r: (r['barb'], -(len(r['dumb']) * 3 + len(r['risky']) * 3 + r['near'] + r['foes']), r['id']))
    got = 0
    for r in pool:
        if any(r['game'] == x['game'] and abs(r['turn'] - x['turn']) < 8 for x in picked): continue
        if sum(1 for x in picked if x['game'] == r['game']) >= 2: continue
        if r['city'] and sum(1 for x in picked if x['city'] == r['city']) >= 2: continue
        picked.append(r); got += 1
        if got >= n: break
for r in picked:
    print(r['cat'], r['id'], r['city'], r['hp'], 'near', r['near'], 'foes', r['foes'], 'dumb', r['dumb'], 'risky', r['risky'], 'barb', r['barb'])
json.dump(picked, open(out, 'w'), ensure_ascii=False)

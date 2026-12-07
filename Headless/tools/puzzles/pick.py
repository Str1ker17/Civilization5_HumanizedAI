import json, glob, os, sys, collections
src, n_per = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 2

def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y
def dist(a, b, W):
    best = 99
    for dx in (0, W, -W):
        a1, b1 = cube(a[0] + dx, a[1]), cube(b[0], b[1])
        best = min(best, max(abs(a1[i] - b1[i]) for i in range(3)))
    return best

rows = []
for f in sorted(glob.glob(os.path.join(src, '*.json'))):
    p = json.load(open(f)); s = p['snapshot']; W = s['width']
    t = tuple(s['target'])
    city = next((c for c in s['cities'] if (c['x'], c['y']) == t), None)
    if not city:
        continue
    ours = [u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]
    near = [u for u in ours if dist((u['x'], u['y']), t, W) <= 3]
    melee = [u for u in ours if not u['ranged'] and u['canatk'] and not u['defonly'] and (not u['nocap'] or u['cao']) and dist((u['x'], u['y']), t, W) <= 4]
    ranged = [u for u in near if u['ranged']]
    enemies = [u for u in s['units'] if u['owner'] != s['player'] and not u['civilian'] and u.get('seen') and any(dist((u['x'], u['y']), (o['x'], o['y']), W) <= 3 for o in near) and (u['x'], u['y']) != t]
    wars = {pl['id'] for pl in s['players'] if pl['war']}
    enemies = [u for u in enemies if u['owner'] in wars]
    lethal = 0
    for o in s['options']:
        u = next((x for x in ours if x['id'] == o['id']), None)
        if not u:
            continue
        d = next((d for d in o.get('danger', []) if (d[0], d[1]) == (u['x'], u['y'])), None)
        if not d:
            continue
        units = sum(e[3] for e in d[2] if e[0] == 1); cityd = max([e[3] for e in d[2] if e[0] == 0] or [0])
        if units + cityd >= u['hp']:
            lethal += 1
    kinds = collections.Counter(a['kind'] for a in p['ai'])
    frac = city['hp'] / city['maxhp']
    cats = []
    if frac <= .25 and melee: cats.append('capture')
    if frac <= .15 and not melee and len(near) >= 2: cats.append('nomelee')
    if frac >= .8 and len(near) >= 4: cats.append('opening')
    if lethal and len(near) >= 3: cats.append('danger')
    if len(enemies) >= 2 and len(near) >= 3: cats.append('field')
    if kinds['make room'] or kinds['last strike']: cats.append('newrule')
    if cats:
        rows.append(dict(id=p['id'], game=p['game'], turn=p['turn'], city=city['name'], hp=city['hp'], maxhp=city['maxhp'], near=len(near), melee=len(melee), ranged=len(ranged), enemies=len(enemies), lethal=lethal, cats=cats, kinds=dict(kinds)))

print('candidates', len(rows), collections.Counter(c for r in rows for c in r['cats']))
picked, used = [], set()
for cat in ['newrule', 'capture', 'nomelee', 'danger', 'field', 'opening']:
    pool = [r for r in rows if cat in r['cats'] and r['id'] not in {x['id'] for x in picked}]
    pool.sort(key=lambda r: (-(r['near'] + r['enemies'] + r['lethal']), r['id']))
    got = 0
    for r in pool:
        if any(r['game'] == x['game'] and abs(r['turn'] - x['turn']) < 6 for x in picked):
            continue
        if sum(1 for x in picked if x['game'] == r['game']) >= 2:
            continue
        r['why'] = cat
        picked.append(r); got += 1
        if got >= n_per:
            break
for r in picked:
    print(r['why'], r['id'], r['city'], '%d/%d' % (r['hp'], r['maxhp']), 'near', r['near'], 'melee', r['melee'], 'ranged', r['ranged'], 'enemies', r['enemies'], 'lethal', r['lethal'], r['kinds'])
json.dump(picked, open(os.path.join(src, '..', 'picked.json'), 'w'), ensure_ascii=False)

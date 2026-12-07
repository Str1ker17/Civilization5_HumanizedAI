import json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from addafter import after_for

picked_path, site, name = sys.argv[1], sys.argv[2], sys.argv[3]
names = json.load(open(os.path.join(site, 'names.json')))


def unit(t):
    n = names['unit'].get(t, t.replace('UNIT_', '').replace('_', ' ').lower())
    return n[:1].lower() + n[1:]


def title(r):
    hp = '%s на %d HP' % (r['city'], r['hp']) if r['city'] else ''
    place = {'siege': hp, 'battle': 'Бой в поле', 'defense': 'Оборона: %s' % r['city']}[r['kind']]
    cat = r['cat']
    if cat == 'siege-missed':
        return hp + ', взятие было, ИИ не взял'
    if cat == 'siege-capture':
        return hp + ', взятие за ход'
    if cat == 'siege-prep':
        return hp + ', за ход не взять: подготовь взятие'
    if cat == 'loss-shot':
        return place + ', выстрел, потеря: ' + unit(r['dumb'][0])
    if cat == 'loss-melee':
        return place + ', удар, потеря: ' + unit(r['dumb'][0])
    if cat == 'loss-place':
        return place + ', расстановка, потеря: ' + unit(r['dumb'][0])
    if cat == 'loss-retreat':
        return place + ', отход, потеря: ' + unit(r['dumb'][0])
    if cat == 'rule4':
        return hp + ', путь ближника к стене занят своими'
    if cat == 'rule5-lone':
        return hp + ', ИИ вошёл в зону города одиночкой' + (', потеря: ' + unit(r['lost'][0]) if r.get('lost') else '')
    if cat == 'rule5-edge':
        return hp + ', отряд у края зоны города'
    if cat == 'defense':
        return place + (', потеря: ' + unit(r['lost'][0]) if r.get('lost') else '')
    if cat == 'battle':
        return 'Бой в поле'
    if cat == 'city-lost':
        return 'Оборона: %s на %d HP, враг отбил город в свой ход' % (r['city'], r['hp'])
    if cat.startswith('loss-'):
        return place + ', потеря: ' + unit(r['dumb'][0])
    if cat == 'risk':
        return place + ', потеря: ' + unit(r['risky'][0][0]) + ' (оценка гибели %d%%)' % r['risky'][0][1]
    return place


picked = json.load(open(picked_path))
os.makedirs(os.path.join(site, 'puzzles'), exist_ok=True)
idx = []
for r in picked:
    p = json.load(open(r['file']))
    s = p['snapshot']
    s['kind'] = r['kind']
    p['title'] = title(r)
    p['after'] = after_for(p)
    json.dump(p, open(os.path.join(site, 'puzzles', r['id'] + '.json'), 'w'), ensure_ascii=False, separators=(',', ':'))
    idx.append({'id': r['id'], 'title': p['title'], 'kind': r['kind'], 'turn': s['turn'], 'city': r['city'], 'hp': r['hp'], 'maxhp': r['maxhp'], 'ours': len([u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]), 'game': p['game']})
    print(len(idx), r['cat'], p['title'], '|', r['id'], p['after'])
packs_path = os.path.join(site, 'packs.json')
packs = json.load(open(packs_path))
index = 'index%d.json' % (len([x for x in packs if x['name'] != name]) + 1)
packs = [x for x in packs if x['name'] != name] + [{'name': name, 'index': index}]
json.dump(idx, open(os.path.join(site, index), 'w'), ensure_ascii=False)
json.dump(packs, open(packs_path, 'w'), ensure_ascii=False)
print(index, packs)

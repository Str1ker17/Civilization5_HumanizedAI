import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from addafter import after_for
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'bench'))
import lossmap

picked_path, site, name = sys.argv[1], sys.argv[2], sys.argv[3]
names = json.load(open(os.path.join(site, 'names.json')))


def unit(t):
    n = names['unit'].get(t, t.replace('UNIT_', '').replace('_', ' ').lower())
    return n[:1].lower() + n[1:]


RUNS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'runs')
PLAN = re.compile(r'^(\d+), (\d+), plan, (?:prepare dropped, \S+ at|campaign lost, target) (\d+):(\d+)')
MODE = re.compile(r'^(\d+), (\d+), plan, mode, \w+ -> (\w+)')


def dropped(game, player, turn, target):
    path = os.path.join(RUNS, 'h8-' + game, 'HumanizedPlanLog.csv')
    if not os.path.exists(path):
        return None
    mode, event, latest = None, None, -1
    for l in open(path, encoding='utf-8', errors='replace'):
        p = l.split(', ')
        if len(p) < 4 or p[1] != str(player) or p[2] != 'plan' or not p[0].isdigit() or int(p[0]) > turn:
            continue
        if p[3] in ('mode', 'prepare dropped', 'campaign lost', 'campaign won'):
            latest = int(p[0])
        m = MODE.match(l)
        if m:
            mode = m.group(3)
        m = PLAN.match(l)
        if m:
            event = (int(m.group(1)), 'подготовка отменена' if 'prepare dropped' in l else 'поход проигран', [int(m.group(3)), int(m.group(4))])
    if mode in ('prepare', 'campaign') or event is None or event[2] != list(target) or event[0] != latest:
        return None
    return event


DEATHS = {}


def disbanded(game, uid, typ, turn):
    d = os.path.join(RUNS, 'h8-' + game)
    if game not in DEATHS:
        DEATHS[game] = lossmap.deaths(d)
    dead = DEATHS[game]
    path = os.path.join(d, 'HumanizedEconomyLog.csv')
    if dead is None or uid in dead or not os.path.exists(path):
        return None
    last = None
    for l in open(os.path.join(d, 'HumanizedUnitLog.csv'), encoding='utf-8', errors='replace'):
        p = l.split(', ')
        if len(p) > 4 and p[2] == '1' and p[3] == uid:
            last = (int(p[0]), p[1])
    if last is None:
        return None
    when = last[0] if last[1] == 'start' else last[0] + 1
    for l in open(path, encoding='utf-8', errors='replace'):
        p = l.split(', ')
        if len(p) > 3 and p[1] == '1' and p[2] == 'disband' and p[3] == 'UNIT_' + typ and int(p[0]) == when:
            m = re.search(r'net gold (-?\d+)', l)
            return when, int(m.group(1)) if m else None
    return None


def title(r, s):
    hp = '%s на %d HP' % (r['city'], r['hp']) if r['city'] else ''
    place = {'siege': hp, 'battle': 'Бой в поле', 'defense': 'Оборона: %s' % r['city']}[r['kind']]
    cat = r['cat']
    if cat == 'loss-cell':
        tc = next((c['name'] for c in s['cities'] if [c['x'], c['y']] == list(s['target'])), None)
        goal = {'siege': 'Осада', 'defense': 'Оборона'}.get(r['kind'])
        goal = '%s: %s' % (goal, tc) if goal and tc else goal or 'Бой в поле'
        if r['kind'] == 'battle' and tc:
            ev = dropped(r['game'], s['player'], s['turn'], s['target'])
            if ev:
                goal = 'Отход: цель %s, %s (ход %d)' % (tc, ev[1], ev[0])
        ongoal = 'goal_dist' in r
        ctx = r['ctx']
        if ctx == 'у вражеского города':
            extra = 'город %d HP' % r['hp'] if ongoal else 'у города %s, %d HP' % (r['city'], r['hp'])
        elif ctx == 'оборона своего города':
            extra = '' if ongoal else 'у своего города %s' % r['city']
        elif ctx == 'у чужого города':
            extra = 'у чужого города %s' % r['city']
        elif ctx == 'поле':
            extra = '' if r['kind'] == 'battle' else 'в поле'
        elif ctx in ('осада, в стороне от города', 'оборона, в стороне от города'):
            extra = 'в %d клетках от города' % r['goal_dist']
        else:
            extra = ctx
        why = r['why'][len(r['cat_ru']) + 2:] if r['why'].startswith(r['cat_ru'] + ', ') else r['why']
        gone = disbanded(r['game'], r['uid'], r['typ'], s['turn'])
        if gone:
            fate = 'не потеря: экономика распустила отряд (%s) на ходу %d' % (unit('UNIT_' + r['typ']), gone[0]) + (', доход %d' % gone[1] if gone[1] is not None else '')
            parts = ['ход %d' % s['turn'], goal, r['cat_ru'].replace('атака: ', ''), extra, fate]
        else:
            parts = ['ход %d' % s['turn'], goal, r['cat_ru'].replace('атака: ', ''), extra, why, 'потеря: ' + unit('UNIT_' + r['typ'])]
        return ', '.join(x for x in parts if x)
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
    p['title'] = title(r, s)
    if r['cat'] == 'loss-cell' and not disbanded(r['game'], r['uid'], r['typ'], s['turn']):
        p['doomed'] = [int(r['uid'])]
    p['after'] = after_for(p)
    json.dump(p, open(os.path.join(site, 'puzzles', r['id'] + '.json'), 'w'), ensure_ascii=False, separators=(',', ':'))
    idx.append({'id': r['id'], 'title': p['title'], 'kind': r['kind'], 'turn': s['turn'], 'city': r['city'], 'hp': r['hp'], 'maxhp': r['maxhp'], 'ours': len([u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]), 'game': p['game']})
    print(len(idx), r['cat'], p['title'], '|', r['id'], p['after'])
packs_path = os.path.join(site, 'packs.json')
packs = json.load(open(packs_path))
mine = next((x for x in packs if x['name'] == name), None)
if mine is None:
    mine = {'num': max([x['num'] for x in packs], default=0) + 1, 'name': name}
    mine['index'] = 'index%d.json' % mine['num']
    packs.append(mine)
index = mine['index']
json.dump(idx, open(os.path.join(site, index), 'w'), ensure_ascii=False)
json.dump(packs, open(packs_path, 'w'), ensure_ascii=False)
print(index, packs)

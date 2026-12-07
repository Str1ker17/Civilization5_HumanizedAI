import os, sys, re, glob, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
AI = ['UNKNOWN', 'SETTLE', 'WORKER', 'ATTACK', 'CITY_BOMBARD', 'FAST_ATTACK', 'DEFENSE', 'COUNTER', 'RANGED', 'CITY_SPECIAL', 'EXPLORE', 'ARTIST', 'SCIENTIST', 'GENERAL', 'MERCHANT', 'ENGINEER', 'ICBM', 'WORKER_SEA', 'ATTACK_SEA', 'RESERVE_SEA', 'ESCORT_SEA', 'EXPLORE_SEA', 'ASSAULT_SEA']
ACT = re.compile(r'^(ranged|melee at low city|melee|last strike|place melee|place ranged|march stay|march|retreat|garrison|camp hunt|camp|make room|stay|hunt|clear way|evacuate|capture civilian|capture approach|capture leave|capture plan|pillage|rotate|risk accepted), (.*), (-?\d+)$')
UID = re.compile(r'UNIT_\w+ (\d+)')
GROUP = {'ranged': 'атака: выстрел', 'melee': 'атака: ближний бой', 'last strike': 'атака: последний удар', 'make room': 'расстановка', 'place melee': 'расстановка', 'place ranged': 'расстановка', 'march': 'марш к цели', 'retreat': 'отход', 'garrison': 'гарнизон', 'camp hunt': 'охота на лагерь', 'camp': 'охота на лагерь', 'hunt': 'охота на лагерь', 'stay': 'стоял на месте', 'clear way': 'путь к стене', 'evacuate': 'эвакуация', 'melee at low city': 'атака: ближний бой', 'march stay': 'марш к цели', 'capture civilian': 'захват гражданского', 'capture approach': 'захват гражданского', 'capture leave': 'захват гражданского', 'capture plan': 'взятие города', 'pillage': 'грабёж', 'rotate': 'ротация'}


def game(d):
    f = d + '/HumanizedUnitLog.csv'
    if not os.path.exists(f):
        return None
    last, first, info = {}, {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l or x[1] != 'end':
            continue
        t, uid, typ = int(x[0]), x[3], x[4]
        last[uid] = (t, typ, x[6], x[7])
        info[uid] = (int(x[5]), 'hp=' in l and int(l.split('hp=')[1].split('/')[0]))
        if uid not in first:
            first[uid] = (t, typ, x[6], x[7])
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items():
        born[(px, py)].append((t, typ, uid))
    lost = {}
    tend = max((v[0] for v in last.values()), default=0)
    for uid, (t, typ, px, py) in last.items():
        if t >= 198 or t >= tend or any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)]):
            continue
        lost[uid] = (t, typ)
    acts = {}
    tl = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(tl):
        for l in open(tl, encoding='utf-8', errors='replace'):
            p = l.split(', ', 3)
            if len(p) < 4 or p[1] != '1':
                continue
            m = ACT.match(p[3].strip())
            if not m:
                continue
            kind = m.group(1)
            after = m.group(2).split(' after ')[-1] if ' after ' in m.group(2) else None
            if kind == 'stay':
                kind = 'retreat' if after == 'retreat' else 'stay'
            elif kind in ('pillage', 'risk accepted') and after in GROUP:
                kind = after
            elif kind == 'risk accepted':
                continue
            ids = UID.findall(m.group(2))
            for uid in ids if kind == 'rotate' else ids[:1]:
                if lost.get(uid, (None,))[0] == int(p[0]):
                    acts[uid] = kind
    out = []
    for uid, (t, typ) in lost.items():
        ai, hp = info[uid]
        role = AI[ai] if ai < len(AI) else str(ai)
        if uid in acts:
            cat = GROUP.get(acts[uid], acts[uid])
        elif role == 'EXPLORE':
            cat = 'разведка (сухопутная)'
        elif role == 'EXPLORE_SEA':
            cat = 'разведка (морская)'
        else:
            cat = 'вне тактики'
        out.append((cat, typ.replace('UNIT_', ''), t, hp))
    return out


if __name__ == '__main__':
    pres = sys.argv[1:]
    data = {}
    for pre in pres:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(4) as p:
            rs = [r for r in p.map(game, ds) if r is not None]
        data[pre] = (len(rs), collections.Counter(c for r in rs for c, _, _, _ in r), rs)
    cats = sorted({c for pre in pres for c in data[pre][1]}, key=lambda c: -sum(data[pre][1][c] / max(1, data[pre][0]) for pre in pres))
    print('%-26s' % 'потери за партию' + ''.join('%14s' % ('%s (%d)' % (pre, data[pre][0])) for pre in pres))
    for c in cats:
        print('%-26s' % c + ''.join('%14.2f' % (data[pre][1][c] / max(1, data[pre][0])) for pre in pres))
    print('%-26s' % 'всего' + ''.join('%14.2f' % (sum(data[pre][1].values()) / max(1, data[pre][0])) for pre in pres))

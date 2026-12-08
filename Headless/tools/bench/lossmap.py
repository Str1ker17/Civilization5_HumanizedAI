import os, sys, re, glob, collections
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
import journal
AI = ['UNKNOWN', 'SETTLE', 'WORKER', 'ATTACK', 'CITY_BOMBARD', 'FAST_ATTACK', 'DEFENSE', 'COUNTER', 'RANGED', 'CITY_SPECIAL', 'EXPLORE', 'ARTIST', 'SCIENTIST', 'GENERAL', 'MERCHANT', 'ENGINEER', 'ICBM', 'WORKER_SEA', 'ATTACK_SEA', 'RESERVE_SEA', 'ESCORT_SEA', 'EXPLORE_SEA', 'ASSAULT_SEA']
ACT = re.compile(r'^(ranged|melee at low city|melee|last strike|place melee|place ranged|march stay|march|retreat|garrison|camp hunt|camp|make room|stay|hunt|clear way|evacuate|capture civilian|capture approach|capture leave|capture plan|pillage|rotate|risk accepted), (.*), (-?\d+)$')
UID = re.compile(r'UNIT_\w+ (\d+)')
GROUP = {'ranged': 'атака: выстрел', 'melee': 'атака: ближний бой', 'last strike': 'атака: последний удар', 'make room': 'расстановка', 'place melee': 'расстановка', 'place ranged': 'расстановка', 'march': 'марш к цели', 'retreat': 'отход', 'garrison': 'гарнизон', 'camp hunt': 'охота на лагерь', 'camp': 'охота на лагерь', 'hunt': 'охота на лагерь', 'stay': 'стоял на месте', 'clear way': 'путь к стене', 'evacuate': 'эвакуация', 'melee at low city': 'атака: ближний бой', 'march stay': 'марш к цели', 'capture civilian': 'захват гражданского', 'capture approach': 'захват гражданского', 'capture leave': 'захват гражданского', 'capture plan': 'взятие города', 'pillage': 'грабёж', 'rotate': 'ротация'}


KV = re.compile(r'(\w+)=(-?\d+)')


def deaths(d, player=1):
    path = d + '/journal.hj.gz'
    if not os.path.exists(path):
        return None
    out = {}
    for kind, ints, blob in journal.parse(journal.load(path)):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == player and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
            out[str(c['attacker_id'])] = (c['turn'], 'att', player)
        if c['defender'] == player and c['defender_unit'] >= 0 and c['defender_final'] >= c['defender_max']:
            out[str(c['defender_id'])] = (c['turn'], 'def', c['attacker'])
    return out


def disbands(d, player=1):
    f = d + '/HumanizedEconomyLog.csv'
    out = collections.Counter()
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            p = l.split(', ')
            if len(p) > 3 and p[1] == str(player) and p[2] == 'disband':
                out[p[3]] += 1
    return out


def game(d):
    f = d + '/HumanizedUnitLog.csv'
    dead = deaths(d)
    if not os.path.exists(f) or dead is None:
        return None
    rows = collections.defaultdict(dict)
    military = set()
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] not in ('start', 'end'):
            continue
        if 'combat=1' in l:
            military.add(x[3])
        rows[x[3]][(int(x[0]), x[1])] = (x[4], int(x[5]), int(x[6]), int(x[7]), dict(KV.findall(l)))
    lost = {}
    for uid, (td, phase, killer) in dead.items():
        if uid not in military:
            continue
        t = td if phase == 'att' or killer > 1 else td - 1
        row = rows[uid].get((t, 'end')) or rows[uid].get((t, 'start'))
        if row is None:
            before = [k for k in rows[uid] if k[0] <= t]
            if not before:
                continue
            row = rows[uid][max(before, key=lambda k: (k[0], k[1] == 'end'))]
        lost[uid] = (t, row[0], td, phase, row)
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
    for uid, (t, typ, td, phase, row) in lost.items():
        ai, kv = row[1], row[4]
        hp = int(kv.get('hp', 0))
        role = AI[ai] if ai < len(AI) else str(ai)
        if uid in acts:
            cat = GROUP.get(acts[uid], acts[uid])
        elif role == 'EXPLORE':
            cat = 'разведка (сухопутная)'
        elif role == 'EXPLORE_SEA':
            cat = 'разведка (морская)'
        else:
            cat = 'вне тактики'
        out.append((cat, typ.replace('UNIT_', ''), t, hp, uid, dict(death=td, phase=phase, x=row[2], y=row[3], kv=kv)))
    return out


if __name__ == '__main__':
    pres = sys.argv[1:]
    data = {}
    for pre in pres:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(4) as p:
            rs = [r for r in p.map(game, ds) if r is not None]
        data[pre] = (len(rs), collections.Counter(x[0] for r in rs for x in r), rs)
    cats = sorted({c for pre in pres for c in data[pre][1]}, key=lambda c: -sum(data[pre][1][c] / max(1, data[pre][0]) for pre in pres))
    print('%-26s' % 'потери за партию' + ''.join('%14s' % ('%s (%d)' % (pre, data[pre][0])) for pre in pres))
    for c in cats:
        print('%-26s' % c + ''.join('%14.2f' % (data[pre][1][c] / max(1, data[pre][0])) for pre in pres))
    print('%-26s' % 'всего' + ''.join('%14.2f' % (sum(data[pre][1].values()) / max(1, data[pre][0])) for pre in pres))

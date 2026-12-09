import collections, glob, math, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'journal'))
from multiprocessing import Pool
import journal
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
FATES = ['погиб, атакуя сам', 'убит атакой врага', 'погиб при взятии своего города', 'распущен экономикой', 'подарен городу-государству', 'дожил до конца']


def cube(x, y):
    q = x - (y - (y & 1)) // 2
    return q, y, -q - y


def dist(a, b):
    A, B = cube(*a), cube(*b)
    return max(abs(A[i] - B[i]) for i in range(3))


def one(d):
    rows = collections.defaultdict(list)
    military = set()
    end = 0
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] not in ('start', 'end', 'barb'):
            continue
        t = int(x[0])
        end = max(end, t)
        rows[x[3]].append((t, x[1], x[4], (int(x[6]), int(x[7]))))
        if 'combat=1' in l:
            military.add(x[3])
    dead, falls = {}, set()
    for kind, ints, blob in journal.parse(journal.load(d + '/journal.hj.gz')):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['attacker'] == 1 and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
            dead[str(c['attacker_id'])] = (c['turn'], 'att')
        if c['defender'] == 1 and c['defender_final'] >= c['defender_max']:
            if c['defender_unit'] >= 0:
                dead[str(c['defender_id'])] = (c['turn'], 'def')
            else:
                falls.add(c['turn'])
    disb, gift = collections.Counter(), collections.Counter()
    f = d + '/HumanizedEconomyLog.csv'
    if os.path.exists(f):
        for l in open(f, encoding='utf-8', errors='replace'):
            p = l.split(', ')
            if len(p) > 3 and p[1] == '1' and p[0].isdigit() and p[2] in ('disband', 'gift unit'):
                (disb if p[2] == 'disband' else gift)[(int(p[0]), p[3])] += 1
    first = {u: (r[0][0], r[0][2], r[0][3]) for u, r in rows.items()}
    fate = collections.Counter()
    upgrades = 0
    used_new = set()
    for uid in military:
        r = rows[uid]
        lt, lk, typ, lp = r[-1]
        if uid in dead:
            fate['погиб, атакуя сам' if dead[uid][1] == 'att' else 'убит атакой врага'] += 1
            continue
        if lt >= end - 1:
            fate['дожил до конца'] += 1
            continue
        when = lt if lk == 'start' else lt + 1
        if disb[(when, typ)] > 0:
            disb[(when, typ)] -= 1
            fate['распущен экономикой'] += 1
            continue
        if gift[(when, typ)] > 0:
            gift[(when, typ)] -= 1
            fate['подарен городу-государству'] += 1
            continue
        new = next((u for u, (ft, ftyp, fp) in first.items() if u not in used_new and u != uid and u in military and ft in (lt, lt + 1) and ftyp != typ and dist(fp, lp) <= 3), None)
        if new:
            used_new.add(new)
            upgrades += 1
            continue
        if when in falls or lt in falls:
            fate['погиб при взятии своего города'] += 1
            continue
        if disb[(lt, typ)] + disb[(lt + 2, typ)] + gift[(lt, typ)] + gift[(lt + 2, typ)] > 0:
            fate['прочее: роспуск или подарок того же типа на соседнем ходу'] += 1
        elif any(ft in (lt, lt + 1) and ftyp != typ and u != uid and u in military for u, (ft, ftyp, fp) in first.items()):
            fate['прочее: в этот ход появился отряд другого типа дальше 3 клеток (возможно улучшение)'] += 1
        else:
            fate['прочее: исчез без боя, причина неизвестна (%s)' % typ.replace('UNIT_', '').lower()] += 1
    return os.path.basename(d).split('-', 2)[2], fate, upgrades


def load(pre):
    with Pool(12) as p:
        return {k: (f, u) for k, f, u in p.map(one, sorted(glob.glob(R + '/h8-%s-*' % pre)))}


def paired(a, b, ks, fx):
    d = [fx(b[k]) - fx(a[k]) for k in ks]
    m = sum(d) / len(d)
    sd = math.sqrt(sum((v - m) ** 2 for v in d) / (len(d) - 1))
    return m, sd / math.sqrt(len(d))


if __name__ == '__main__':
    A, B = load(sys.argv[1]), load(sys.argv[2])
    ks = sorted(set(A) & set(B))
    print('paired games', len(ks))
    print('%-24s %8s %8s %16s' % ('куда делись отряды', sys.argv[1], sys.argv[2], 'разница'))
    other = sorted({k for v in list(A.values()) + list(B.values()) for k in v[0] if k.startswith('прочее')})
    for fz in FATES + other + ['всего отрядов']:
        fx = (lambda v: sum(v[0].values())) if fz == 'всего отрядов' else (lambda v, fz=fz: v[0][fz])
        m, se = paired(A, B, ks, fx)
        print('%-24s %8.2f %8.2f %+8.2f ± %.2f' % (fz, sum(fx(A[k]) for k in ks) / len(ks), sum(fx(B[k]) for k in ks) / len(ks), m, se))
    m, se = paired(A, B, ks, lambda v: v[1])
    print('%-24s %8.2f %8.2f %+8.2f ± %.2f' % ('улучшения (отдельно)', sum(A[k][1] for k in ks) / len(ks), sum(B[k][1] for k in ks) / len(ks), m, se))

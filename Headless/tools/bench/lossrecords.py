import os, sys, re, glob, json, collections
from multiprocessing import Pool
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lossmap
R = lossmap.R
KV = re.compile(r'(\w+)=(-?\d+)')
RISK = re.compile(r'^(\d+), 1, tactics, risk accepted, \S+ (\d+) at ')
CITY = re.compile(r'"cities":\[(.*?)\],"', re.S)


def reason(cat, risk, vis):
    if cat.startswith('разведка'):
        return 'разведчик'
    if cat == 'вне тактики':
        return 'вне тактики, враг в тумане' if vis >= 99 else 'вне тактики, враг виден'
    if risk:
        return 'знал и рискнул'
    if vis <= 2:
        return 'не ждал, враг рядом'
    if vis <= 4:
        return 'не ждал, враг в 3-4'
    return 'враг из тумана'


def game(d):
    res = lossmap.game(d)
    if res is None:
        return []
    name = os.path.basename(d)[3:]
    rows = {}
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] != 'end' or 'combat=1' not in l:
            continue
        rows[(int(x[0]), x[4], x[3])] = (int(x[6]), int(x[7]), dict(KV.findall(l)))
    risk = set()
    tl = d + '/HumanizedTacticsLog.csv'
    if os.path.exists(tl):
        for l in open(tl, encoding='utf-8', errors='replace'):
            m = RISK.match(l)
            if m:
                risk.add((int(m.group(1)), m.group(2)))
    lastend = {}
    for (t, typ, uid) in rows:
        if lastend.get(uid, (-1,))[0] < t:
            lastend[uid] = (t, typ)
    out = []
    used = set()
    for cat, typ, t, hp in res:
        uid = next((u for u, (tt, ty) in lastend.items() if tt == t and ty == 'UNIT_' + typ and u not in used), None)
        if uid is None:
            continue
        used.add(uid)
        x, y, kv = rows[(t, 'UNIT_' + typ, uid)]
        vis = int(kv.get('nearestvis', 99))
        out.append(dict(game=name, turn=t, uid=uid, typ=typ, x=x, y=y, cat=cat, why=reason(cat, (t, uid) in risk, vis), vis=vis,
                        hp=int(kv.get('hp', 0)), own=kv.get('own') == '1', alone=int(kv.get('friends1', 0)) == 0))
    return out


if __name__ == '__main__':
    pres = sys.argv[1:]
    ds = [d for pre in pres for d in sorted(glob.glob(R + '/h8-%s-*' % pre))]
    with Pool(12) as p:
        recs = [x for r in p.map(game, ds) for x in r]
    json.dump(recs, sys.stdout, ensure_ascii=False)

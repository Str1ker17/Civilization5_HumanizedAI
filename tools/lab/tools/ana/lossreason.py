import os, sys, re, glob, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
from multiprocessing import Pool
R = os.path.join(ROOT, 'runs')
KV = re.compile(r'(\w+)=(-?\d+)')
RISK = re.compile(r'^(\d+), 1, tactics, risk accepted, \S+ (\d+) at ')


def game(d):
    res = lossmap.game(d)
    if res is None:
        return None
    rows = {}
    for l in open(d + '/HumanizedUnitLog.csv', encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or x[1] != 'end' or 'combat=1' not in l:
            continue
        rows[(int(x[0]), x[4], x[3])] = dict(KV.findall(l))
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
        kv = rows[(t, 'UNIT_' + typ, uid)]
        vis = int(kv.get('nearestvis', 99))
        maxhp = 100
        hpv = int(kv.get('hp', hp or 0)) if 'hp' in kv else (hp or 0)
        out.append(dict(cat=cat, typ=typ, risk=(t, uid) in risk, fog=vis >= 99, near=vis <= 2, vis=vis, own=kv.get('own') == '1', hp=hpv, enemy2=int(kv.get('enemy2', 0)), friends1=int(kv.get('friends1', 0))))
    return out


def why(r):
    if r['cat'].startswith('разведка'):
        return 'разведчик'
    if r['risk']:
        return 'знал и рискнул'
    if r['cat'] == 'вне тактики':
        return 'вне тактики: враг в тумане' if r['fog'] else 'вне тактики: враг был виден'
    if r['fog']:
        return 'враг из тумана'
    return 'модель не ждала смерти'


if __name__ == '__main__':
    pres = sys.argv[1:]
    data = {}
    for pre in pres:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(12) as p:
            rs = [r for r in p.map(game, ds) if r is not None]
        data[pre] = (len(rs), [x for r in rs for x in r])
    print('ПО ПРИЧИНЕ (за партию)')
    ws = ['знал и рискнул', 'модель не ждала смерти', 'враг из тумана', 'вне тактики: враг в тумане', 'вне тактики: враг был виден', 'разведчик']
    print('%-30s' % '' + ''.join('%12s' % pre for pre in pres))
    for w in ws:
        print('%-30s' % w + ''.join('%12.2f' % (sum(1 for x in data[pre][1] if why(x) == w) / data[pre][0]) for pre in pres))
    print('%-30s' % 'всего' + ''.join('%12.2f' % (len(data[pre][1]) / data[pre][0]) for pre in pres))
    last = pres[-1]
    n, xs = data[last]
    cats = sorted({x['cat'] for x in xs}, key=lambda c: -sum(1 for x in xs if x['cat'] == c))
    print()
    print('КАТЕГОРИЯ x ПРИЧИНА, %s, за партию' % last)
    print('%-24s%8s' % ('', 'всего') + ''.join('%10s' % w.split(':')[-1].strip()[:9] for w in ws[:3]) + '%8s%8s%8s' % ('HP<40', 'один', 'свои'))
    for c in cats:
        sub = [x for x in xs if x['cat'] == c]
        cells = ''.join('%10.2f' % (sum(1 for x in sub if why(x) == w) / n) for w in ws[:3]) if not c.startswith('разведка') and c != 'вне тактики' else ''.join('%10s' % '-' for _ in ws[:3])
        print('%-24s%8.2f' % (c, len(sub) / n) + cells + '%7d%%%7d%%%7d%%' % (100 * sum(1 for x in sub if x['hp'] < 40) / len(sub), 100 * sum(1 for x in sub if x['friends1'] == 0) / len(sub), 100 * sum(1 for x in sub if x['own']) / len(sub)))
    print()
    print('ТИПЫ, %s, за партию' % last)
    for t, k in collections.Counter(x['typ'] for x in xs).most_common(10):
        print('%-26s%6.2f' % (t, k / n))

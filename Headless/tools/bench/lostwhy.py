import os, sys, re, glob, collections, subprocess
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
J = os.path.join(ROOT, 'Headless', 'tools', 'journal', 'journal.py')
ACT = re.compile(r'^(ranged|melee|city strike|camp|place melee|place ranged|march|retreat|garrison|camp hunt|hunt|make room|last strike|place general|capture plan|risk accepted), (.*), (-?\d+)$')
UID = re.compile(r'(?:UNIT_\w+|\S+) (-?\d+) (?:from|at) ')
def game(d):
    f = d + '/HumanizedUnitLog.csv'
    if not os.path.exists(f): return None
    last, first, hp = {}, {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l: continue
        t, uid, typ, px, py = int(x[0]), x[3], x[4], x[6], x[7]
        last[uid] = (t, typ, px, py)
        hp[uid] = int(l.split('hp=')[1].split('/')[0])
        if uid not in first: first[uid] = (t, typ, px, py)
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items(): born[(px, py)].append((t, typ, uid))
    lost = {}
    for uid, (t, typ, px, py) in last.items():
        if t >= 198: continue
        if any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)]): continue
        lost[uid] = t
    acts, counts = {}, collections.Counter()
    out = subprocess.run([sys.executable, J, 'ailog', d + '/journal.hj.gz', '1'], capture_output=True, text=True).stdout
    for line in out.splitlines():
        p = line.split(', ', 3)
        if len(p) < 4 or p[2] != 'tactics': continue
        m = ACT.match(p[3])
        if not m: continue
        counts[m.group(1)] += 1
        u = UID.search(m.group(2))
        if u and lost.get(u.group(1)) == int(p[0]):
            k = (u.group(1), int(p[0]))
            if m.group(1) == 'risk accepted': acts[k + ('risk',)] = 1
            else: acts[k] = m.group(1)
    why = collections.Counter()
    for uid, t in lost.items():
        why[acts.get((uid, t), 'none')] += 1
    return len(lost), why, counts
if __name__ == '__main__':
    for pre in sys.argv[1:]:
        ds = sorted(glob.glob(R + '/h8-%s-*' % pre))
        with Pool(12) as p: res = [r for r in p.map(game, ds) if r]
        n = sum(r[0] for r in res); why = sum((r[1] for r in res), collections.Counter()); cnt = sum((r[2] for r in res), collections.Counter())
        print('%s games %d real losses %d (%.1f/game)' % (pre, len(res), n, n / len(res)))
        print('  last action: ' + ', '.join('%s %d' % kv for kv in why.most_common()))
        print('  actions/game: ' + ', '.join('%s %.1f' % (k, v / len(res)) for k, v in cnt.most_common()))

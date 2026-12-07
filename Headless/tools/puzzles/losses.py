import os, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
def game_losses(game):
    f = os.path.join(R, 'h8-' + game, 'HumanizedUnitLog.csv')
    out = collections.defaultdict(list)
    if not os.path.exists(f): return out
    last, first, recs = {}, {}, collections.defaultdict(list)
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l: continue
        t, uid, typ, px, py = int(x[0]), x[3], x[4], x[6], x[7]
        last[uid] = (t, typ, px, py)
        if uid not in first: first[uid] = (t, typ, px, py)
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items(): born[(px, py)].append((t, typ, uid))
    tend = max((v[0] for v in last.values()), default=0)
    for uid, (t, typ, px, py) in last.items():
        if t >= 198 or t >= tend: continue
        upgraded = any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)])
        if not upgraded:
            out[t].append(typ)
    return out


def game_lost_ids(game):
    f = os.path.join(R, 'h8-' + game, 'HumanizedUnitLog.csv')
    out = collections.defaultdict(list)
    if not os.path.exists(f): return out
    last, first = {}, {}
    for l in open(f, encoding='utf-8', errors='replace'):
        x = l.split(', ')
        if len(x) < 9 or x[2] != '1' or 'combat=1' not in l: continue
        t, uid, typ, px, py = int(x[0]), x[3], x[4], x[6], x[7]
        last[uid] = (t, typ, px, py)
        if uid not in first: first[uid] = (t, typ, px, py)
    born = collections.defaultdict(list)
    for uid, (t, typ, px, py) in first.items(): born[(px, py)].append((t, typ, uid))
    tend = max((v[0] for v in last.values()), default=0)
    for uid, (t, typ, px, py) in last.items():
        if t >= 198 or t >= tend: continue
        if not any(bt in (t, t + 1) and btyp != typ and buid != uid for bt, btyp, buid in born[(px, py)]):
            out[t].append((int(uid), typ))
    return out

import os, re, sys, collections
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
R = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'bench'))
import lossmap
_lost = {}


def game_lost_ids(game):
    if game not in _lost:
        out = collections.defaultdict(list)
        for cat, typ, t, hp, uid, ex in lossmap.game(os.path.join(R, 'h8-' + game)) or []:
            out[t].append((int(uid), 'UNIT_' + typ))
        _lost[game] = out
    return _lost[game]


def game_losses(game):
    out = collections.defaultdict(list)
    for t, units in game_lost_ids(game).items():
        out[t] = [typ for uid, typ in units]
    return out


def game_disbands(game):
    f = os.path.join(R, 'h8-' + game, 'HumanizedEconomyLog.csv')
    out = collections.defaultdict(list)
    if not os.path.exists(f):
        return out
    for l in open(f, encoding='utf-8', errors='replace'):
        p = l.split(', ')
        if len(p) > 3 and p[1] == '1' and p[2] == 'disband' and p[0].isdigit():
            m = re.search(r'net gold (-?\d+)', l)
            out[int(p[0]) - 1].append({'unit': p[3], 'turn': int(p[0]), 'gold': int(m.group(1)) if m else None})
    return out

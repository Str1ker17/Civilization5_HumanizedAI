import json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from losses import game_losses, game_lost_ids, game_disbands, R
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal'))
import journal
F_RANGED = 1
_combats = {}


def combats(game):
    if game not in _combats:
        path = os.path.join(R, 'h8-' + game, 'journal.hj.gz')
        recs = journal.parse(journal.load(path)) if os.path.exists(path) else []
        _combats[game] = [dict(zip(journal.COMBAT_FIELDS, ints)) for kind, ints, _ in recs if kind == 12]
    return _combats[game]


def ai_combat(p):
    s = p['snapshot']
    W = s['width']
    area = {(q[0], q[1]) for q in s['plots']}
    out = {'attacks': 0, 'units': 0, 'city': 0, 'kills': 0, 'lost': 0}
    for c in combats(p['game']):
        if c['turn'] != p['turn'] or c['attacker'] != s['player'] or c['plot'] < 0 or (c['plot'] % W, c['plot'] // W) not in area:
            continue
        dealt = max(0, c['defender_final'] - c['defender_damage'])
        out['attacks'] += 1
        if c['defender_unit'] >= 0:
            out['units'] += dealt
            if c['defender_final'] >= c['defender_max']:
                out['kills'] += 1
        else:
            out['city'] += dealt
        if not c['flags'] & F_RANGED and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
            out['lost'] += 1
    return out


def after_for(p):
    s = p['snapshot']; game = p['game']; t = p['turn']; tx, ty = s['target']
    d = os.path.join(R, 'h8-' + game)
    cap = None
    wl = os.path.join(d, 'HumanizedWarLog.csv')
    if os.path.exists(wl):
        for l in open(wl, encoding='utf-8', errors='replace'):
            m = re.match(r'^(\d+), 1, war, campaign won, captured target (\d+):(\d+)', l)
            if m and int(m.group(1)) - 1 >= t and (int(m.group(2)), int(m.group(3))) == (tx, ty):
                cap = int(m.group(1)) - 1; break
    W = s['width']
    for c in combats(game):
        if c['turn'] >= t and c['attacker'] == s['player'] and c['defender_unit'] < 0 and not c['flags'] & F_RANGED and (c['plot'] % W, c['plot'] // W) == (tx, ty) and c['defender_final'] >= c['defender_max']:
            if cap is None or c['turn'] < cap:
                cap = c['turn']
            break
    lost = list(game_losses(game).get(t, []))
    city = next((c for c in s['cities'] if (c['x'], c['y']) == (tx, ty)), None)
    out = {'lost': lost, 'combat': ai_combat(p)}
    marks = {r['id']: r for r in p.get('risk', [])}
    risk = [{'unit': typ, 'death': marks[uid]['death'], 'after': marks[uid]['after']} for uid, typ in game_lost_ids(game).get(t, []) if uid in marks]
    if risk:
        out['risk'] = risk
    gone = game_disbands(game).get(t)
    if gone:
        out['disbanded'] = gone
    if city and city['owner'] != s['player']:
        out['capture'] = cap
    return out
if __name__ == '__main__':
    for f in sys.argv[1:]:
        p = json.load(open(f))
        p['after'] = after_for(p)
        json.dump(p, open(f, 'w'), ensure_ascii=False, separators=(',', ':'))
        print(os.path.basename(f), p['after'])

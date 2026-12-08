import os
import re
import sqlite3
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal'))
import journal

RUNS = os.environ.get('RUNS', '/projects/personal/civ5_humanized_ai/runs')
F_RANGED, F_BOMB, F_SWEEP, F_NUKE, F_CITY_DEF, F_CITY_ATT = 1, 2, 4, 8, 16, 32
CHECK_TURNS = (100, 150, 200)


def unit_costs(db_path):
    db = sqlite3.connect('file:%s?mode=ro' % db_path, uri=True)
    return {row[0]: (row[1], row[2]) for row in db.execute('select ID, Cost, Type from Units')}


def read_run(path):
    info = {}
    run_txt = os.path.join(path, 'run.txt')
    if os.path.exists(run_txt):
        for line in open(run_txt, encoding='utf-8'):
            key, _, value = line.rstrip('\n').partition(' ')
            info[key] = value
    return info


def mask_of(info, name):
    m = re.search(name + r'=(\d+)', info.get('options', ''))
    return int(m.group(1)) if m else 0


def analyze(path, costs):
    records = journal.parse(journal.load(os.path.join(path, 'journal.hj.gz')))
    info = read_run(path)
    civs = info.get('civs', '').split(',')
    stock = mask_of(info, 'GAMEOPTION_HUMANIZED_STOCK_AI') | mask_of(info, 'GAMEOPTION_HUMANIZED_WAR_STOCK')
    players = {}
    cities = {}
    capitals = {}
    last_turn = 0

    def pl(p):
        if p not in players:
            name = civs[p - 1].replace('CIVILIZATION_', '').lower() if 0 < p <= len(civs) and civs[p - 1] else 'p%d' % p
            players[p] = {'name': name + ('*' if (stock >> p) & 1 else ''), 'attacks': 0, 'ranged': 0, 'city_attacks': 0,
                          'dealt': 0, 'taken': 0, 'kills': 0, 'lost': 0, 'kill_cost': 0, 'lost_cost': 0, 'suicide': 0,
                          'zero_shots': 0, 'captured': 0, 'city_lost': 0, 'capitals_taken': 0, 'capital_lost': 0,
                          'siege_turns': [], 'stats': {}, 'last': None}
        return players[p]

    first_strike = {}
    last_record = {}
    captures = []
    for i, (kind, ints, blob) in enumerate(records):
        if kind == 10 and ints[2] == 0 and ints[0] >= 0:
            fields = dict(zip(journal.PLAYER_FIELDS, ints[4:]))
            if fields.get('human'):
                continue
            p = pl(ints[1])
            p['last'] = (ints[0], fields)
            if ints[0] in CHECK_TURNS:
                p['stats'][ints[0]] = fields
            last_turn = max(last_turn, ints[0])
        elif kind == 10 and ints[2] == 1:
            fields = dict(zip(journal.CITY_FIELDS, ints[4:]))
            cities[(ints[1], fields['city'])] = (fields['x'], fields['y'])
            last_record[(ints[1], fields['city'])] = i
            if fields['capital'] and ints[1] not in capitals:
                capitals[ints[1]] = (fields['x'], fields['y'])
        elif kind == 12:
            c = dict(zip(journal.COMBAT_FIELDS, ints))
            flags = c['flags']
            if flags & (F_BOMB | F_SWEEP | F_NUKE):
                continue
            att = c['attacker']
            dfn = c['defender']
            if att < 0 or dfn < 0:
                continue
            a = pl(att)
            d = pl(dfn)
            dealt = max(0, c['defender_final'] - c['defender_damage'])
            taken = 0 if flags & F_RANGED else max(0, c['attacker_final'] - c['attacker_damage'])
            a['attacks'] += 1
            a['dealt'] += dealt
            d['taken'] += dealt
            a['taken'] += taken
            d['dealt'] += taken
            if flags & F_RANGED:
                a['ranged'] += 1
                if dealt == 0:
                    a['zero_shots'] += 1
            if flags & F_CITY_DEF:
                a['city_attacks'] += 1
                key = (dfn, c['defender_id'])
                first_strike.setdefault(key, c['turn'])
                if not flags & F_RANGED and c['defender_final'] >= c['defender_max']:
                    captures.append((i, a, d, key, c['turn'] - first_strike[key]))
                continue
            if c['defender_final'] >= c['defender_max'] and c['defender_unit'] >= 0:
                cost = costs.get(c['defender_unit'], (0, ''))[0]
                a['kills'] += 1
                a['kill_cost'] += cost
                d['lost'] += 1
                d['lost_cost'] += cost
            if not flags & F_RANGED and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']:
                cost = costs.get(c['attacker_unit'], (0, ''))[0]
                a['suicide'] += 1
                a['lost'] += 1
                a['lost_cost'] += cost
                d['kills'] += 1
                d['kill_cost'] += cost
    for i, a, d, key, siege in captures:
        if last_record.get(key, -1) > i:
            continue
        a['captured'] += 1
        d['city_lost'] += 1
        a['siege_turns'].append(siege)
        if cities.get(key) is not None and capitals.get(key[0]) == cities[key]:
            a['capitals_taken'] += 1
            d['capital_lost'] += 1
    return info, players, last_turn


def row(name, p):
    last = p['last'][1] if p['last'] else {}
    sci = '/'.join(str(p['stats'].get(t, {}).get('science', '-')) for t in CHECK_TURNS)
    siege = p['siege_turns']
    upkeep = last.get('unit_upkeep', 0)
    gpt = last.get('gpt', 0)
    return ('%-28s %-10s cities %2d +%d -%d cap +%d -%d | att %4d (rng %3d, city %3d, zero %2d, suicide %2d) '
            'dmg %5d/%5d kills %3d (%4d h) lost %3d (%4d h) | siege %s | sci %s gpt %d upkeep %d might %d' % (
                name, p['name'], last.get('cities', 0), p['captured'], p['city_lost'], p['capitals_taken'], p['capital_lost'],
                p['attacks'], p['ranged'], p['city_attacks'], p['zero_shots'], p['suicide'], p['dealt'], p['taken'],
                p['kills'], p['kill_cost'], p['lost'], p['lost_cost'],
                ('%.1f' % (sum(siege) / len(siege))) if siege else '-', sci, gpt, upkeep, last.get('might', 0)))


def runs_for(prefix):
    out = {}
    for d in sorted(os.listdir(RUNS)):
        if not d.startswith('h8-%s-' % prefix):
            continue
        rest = d[len('h8-%s-' % prefix):]
        if re.match(r'^[a-z]+-[a-z]+-s\d+$', rest) and os.path.exists(os.path.join(RUNS, d, 'journal.hj.gz')):
            out[rest] = os.path.join(RUNS, d)
    return out


def totals(players, keys):
    return {k: sum(p[k] for p in players.values()) for k in keys}


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: warstat.py PREFIX [PREFIX2] (runs h8-PREFIX-MODE-MAP-sN under $RUNS)')
    costs = unit_costs(os.environ.get('JOURNAL_DB', journal.DEFAULT_DB))
    prefixes = sys.argv[1:]
    sets = [runs_for(p) for p in prefixes]
    keys = ['attacks', 'captured', 'capitals_taken', 'kills', 'lost', 'kill_cost', 'lost_cost', 'suicide', 'zero_shots', 'dealt']
    summary = []
    for prefix, runs in zip(prefixes, sets):
        agg = dict.fromkeys(keys, 0)
        group = {}
        for rest, path in sorted(runs.items()):
            info, players, last_turn = analyze(path, costs)
            print('%s-%s turn %d' % (prefix, rest, last_turn))
            for pid in sorted(players):
                if players[pid]['last'] is None:
                    continue
                print('  ' + row('p%d' % pid, players[pid]))
                t = group.setdefault(players[pid]['name'].endswith('*'), dict.fromkeys(keys + ['n', 'sci100'], 0))
                for k in keys:
                    t[k] += players[pid][k]
                t['n'] += 1
                t['sci100'] += players[pid]['stats'].get(100, {}).get('science', 0)
            for k, v in totals(players, keys).items():
                agg[k] += v
        summary.append((prefix, len(runs), agg, group))
    print()
    for prefix, n, agg, group in summary:
        print('%-12s runs %3d  ' % (prefix, n) + ' '.join('%s %d' % (k, agg[k]) for k in keys))
        for is_stock, t in sorted(group.items()):
            print('  %-10s players %3d ' % ('stock' if is_stock else 'humanized', t['n']) +
                  ' '.join('%s %.1f' % (k, t[k] / t['n']) for k in keys + ['sci100'] if t['n']))
    if len(sets) == 2:
        common = sorted(set(sets[0]) & set(sets[1]))
        print('\npaired %d runs (%s vs %s): per-run difference of totals' % (len(common), prefixes[0], prefixes[1]))
        diff = dict.fromkeys(keys, 0)
        for rest in common:
            a = totals(analyze(sets[0][rest], costs)[1], keys)
            b = totals(analyze(sets[1][rest], costs)[1], keys)
            for k in keys:
                diff[k] += b[k] - a[k]
        if common:
            print('  ' + ' '.join('%s %+.1f' % (k, diff[k] / len(common)) for k in keys))


if __name__ == '__main__':
    main()

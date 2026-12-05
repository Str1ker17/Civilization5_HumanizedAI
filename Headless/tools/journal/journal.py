import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'save'))

MAGIC = b'HJRNL001'
RECORDS = {1: 'START', 2: 'COMMAND', 3: 'QUERY', 4: 'TURN', 5: 'LOAD', 6: 'SAVE', 7: 'RNG', 8: 'FLOW', 9: 'AILOG', 10: 'STATS', 11: 'INITIAL', 12: 'COMBAT'}
PLAYER_FIELDS = ['human', 'cities', 'pop', 'food', 'production', 'science', 'gold', 'gpt', 'culture', 'faith', 'happiness',
                 'unhappiness', 'excess', 'luxuries', 'happy_res', 'happy_cities', 'happy_buildings', 'happy_policies',
                 'happy_minors', 'techs', 'policies', 'workers', 'military', 'era', 'golden_turns', 'trade_routes', 'worked',
                 'specialists', 'research', 'unit_upkeep', 'might', 'melee', 'ranged', 'siege', 'mounted', 'naval', 'air']
COMBAT_FIELDS = ['turn', 'attacker', 'attacker_unit', 'attacker_id', 'attacker_plot', 'attacker_damage', 'attacker_final',
                 'attacker_max', 'defender', 'defender_unit', 'defender_id', 'defender_damage', 'defender_final',
                 'defender_max', 'plot', 'flags']
MAP_FIELDS = ['owner', 'improvement', 'pillaged', 'route', 'feature']
CITY_FIELDS = ['city', 'x', 'y', 'capital', 'pop', 'food_diff', 'food', 'food_needed', 'production', 'science', 'gold',
               'culture', 'faith', 'local_happiness', 'worked', 'specialists', 'focus', 'order', 'item', 'prod_stored',
               'prod_needed']
ORDER_TABLES = {1: 'Units', 2: 'Buildings', 3: 'Projects', 4: 'Processes'}
DEFAULT_DB = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', 'runs', 'headless', 'db', 'Civ5DebugDatabase.db')
COMMANDS = [
    'AdvancedStartAction', 'AutoMission', 'BarbarianRansom', 'ChangeWar', 'IgnoreWarning', 'CityBuyPlot', 'CityDoTask',
    'CityPopOrder', 'CityPurchase', 'CityPurchaseYield', 'CityPushOrder', 'CitySwapOrder', 'ChooseElection', 'DestroyUnit',
    'DiplomacyFromUI', 'DiploVote', 'DoCommand', 'ExtendedGame', 'FoundPantheon', 'FoundReligion', 'EnhanceReligion',
    'MoveSpy', 'StageCoup', 'FaithPurchase', 'LeagueVoteEnact', 'LeagueVoteRepeal', 'LeagueVoteAbstain',
    'LeagueProposeEnact', 'LeagueProposeRepeal', 'LeagueEditName', 'SetSwappableGreatWork', 'SwapGreatWorks',
    'MoveGreatWorks', 'ChangeIdeology', 'GiftUnit', 'LaunchSpaceship', 'LiberatePlayer', 'MinorBullyGold',
    'MinorBullyUnit', 'MinorGiftGold', 'MinorGiftTile', 'MinorBuyout', 'MinorNoUnitSpawning', 'PlayerDealFinalized',
    'PlayerOption', 'PledgeMinorProtection', 'PushMission', 'GreatPersonChoice', 'MayaBonusChoice',
    'FaithGreatPersonChoice', 'GoodyChoice', 'ArchaeologyChoice', 'IdeologyChoice', 'RenameCity', 'RenameUnit',
    'Research', 'ResearchSteal', 'ReturnCivilian', 'SellBuilding', 'SetCityAIFocus', 'SetCityAvoidGrowth', 'SwapUnits',
    'UpdateCityCitizens', 'UpdatePolicies', 'DealProposed', 'DealFinalize', 'SetTurnActive', 'Disconnected',
    'Reconnected', 'DiploRequestComplete', 'BusyUnitUpdates', 'UnitDoCommand', 'ChangeNumGameTurnActive',
    'SetPausePlayer', 'SetLastTurnAIProcessed', 'SetForceEndingTurn', 'LuaRand',
]
QUERIES = ['CanAdvanceTurn', 'TurnComplete', 'TurnAllComplete', 'TurnAllCompleteFromAll', 'AICivsProcessed',
           'SentTurnComplete', 'DiploActive', 'CanEndTurn', 'MPAutoEndTurn', 'TurnUnready']


def var(data, pos):
    value = 0
    shift = 0
    while True:
        b = data[pos]
        pos += 1
        value |= (b & 0x7F) << shift
        if not b & 0x80:
            return value, pos
        shift += 7


def parse(data):
    records = []
    pos = 0
    while pos < len(data):
        kind = data[pos]
        pos += 1
        count, pos = var(data, pos)
        ints = []
        for _ in range(count):
            u, pos = var(data, pos)
            ints.append((u >> 1) ^ -(u & 1))
        size, pos = var(data, pos)
        records.append((kind, ints, data[pos:pos + size]))
        pos += size
    return records


def from_save(path):
    import c5s
    body = c5s.split(path)[2]
    at = body.rfind(MAGIC)
    if at < 0:
        raise SystemExit('no journal in ' + path)
    enabled, update, step, size = (int.from_bytes(body[at + 8 + 4 * i:at + 12 + 4 * i], 'little') for i in range(4))
    return enabled, update, body[at + 24:at + 24 + size]


def load(path):
    if path.lower().endswith('.civ5save'):
        return from_save(path)[2]
    if path.endswith('.gz'):
        import gzip
        return gzip.open(path, 'rb').read()
    return open(path, 'rb').read()


def describe(kind, ints, blob):
    name = RECORDS.get(kind, str(kind))
    if kind == 2:
        what = COMMANDS[ints[3]] if 0 <= ints[3] < len(COMMANDS) else str(ints[3])
        text = (' "%s"' % blob.decode('utf-8', 'replace')) if blob else ''
        return 'U%-8d %s%s %s %s%s' % (ints[0], 'in ' if ints[1] else '', name, what, ints[4:], text)
    if kind == 3:
        return 'S%-8d %s %s(%d) #%d = %d' % (ints[0], name, QUERIES[ints[1]] if ints[1] < len(QUERIES) else ints[1], ints[2], ints[3], ints[4])
    if kind == 4:
        return 'U%-8d %s %d hash %08x seed %08x calls %d' % (ints[0], name, ints[1], ints[2] & 0xFFFFFFFF, ints[3] & 0xFFFFFFFF, ints[4])
    if kind == 8:
        f = ints[1]
        names = ['active', 'endturn', 'automoves', 'processed', 'busyunit', 'busycity', 'diplo', 'readyunit']
        return 'U%-8d %s %s turnactive %d' % (ints[0], name, '+'.join(n for i, n in enumerate(names) if f & (1 << i)) or '-', ints[2])
    if kind == 7:
        return 'U%-8d %s seed %08x calls %d' % (ints[0], name, ints[1] & 0xFFFFFFFF, ints[2])
    if kind == 1:
        return '%s format %d pregame %d bytes' % (name, ints[0], len(blob))
    if kind == 9:
        return 'T%03d %s p%d %s' % (ints[0], name, ints[1], blob.decode('utf-8', 'replace'))
    if kind == 10 and ints[2] == 2:
        return 'T%03d %s p%d worked city=%d plots %s' % (ints[0], name, ints[1], ints[4], ' '.join(str(v) for v in ints[5:]))
    if kind == 10 and ints[2] == 3:
        width = ints[4]
        groups = [ints[i:i + 1 + len(MAP_FIELDS)] for i in range(5, len(ints), 1 + len(MAP_FIELDS))]
        return 'T%03d %s map width %d changed %d: %s' % (ints[0], name, width, len(groups), ' '.join('%d:%d=%s' % ((g[0] % width, g[0] // width, ','.join(str(v) for v in g[1:]))) for g in groups))
    if kind == 10 and ints[2] == 4:
        units = [ints[i:i + 4] for i in range(4, len(ints), 4)]
        return 'T%03d %s p%d units %d: %s' % (ints[0], name, ints[1], len(units), ' '.join('%d/%d@%d-%d' % tuple(u) for u in units))
    if kind == 10:
        fields = PLAYER_FIELDS if ints[2] == 0 else CITY_FIELDS
        text = (' "%s"' % blob.decode('utf-8', 'replace')) if blob else ''
        return 'T%03d %s p%d %s%s' % (ints[0], name, ints[1], ' '.join('%s=%d' % kv for kv in zip(fields, ints[4:])), text)
    if kind == 12:
        return 'T%03d %s %s' % (ints[0], name, ' '.join('%s=%d' % kv for kv in zip(COMBAT_FIELDS[1:], ints[1:])))
    if kind == 11:
        return 'U%-8d %s turn %d pregame %d body %d bytes, %d packed' % (ints[0], name, ints[3], ints[1], ints[2], ints[4])
    return 'U%-8d %s %s' % (ints[0] if ints else -1, name, ints[1:])


def type_names(db_path):
    names = {}
    if not db_path or not os.path.exists(db_path):
        return names
    import sqlite3
    db = sqlite3.connect(db_path)
    for order, table in ORDER_TABLES.items():
        for row_id, row_type in db.execute('select ID, Type from %s' % table):
            names[(order, row_id)] = row_type
    for row_id, row_type in db.execute('select ID, Type from Technologies'):
        names[('tech', row_id)] = row_type
    for key, table in (('improvement', 'Improvements'), ('route', 'Routes'), ('feature', 'Features')):
        for row_id, row_type in db.execute('select ID, Type from %s' % table):
            names[(key, row_id)] = row_type
    return names


def write_tables(records, out_dir, db_path):
    import csv
    names = type_names(db_path)
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, 'players.csv'), 'w', newline='', encoding='utf-8') as fp, \
            open(os.path.join(out_dir, 'cities.csv'), 'w', newline='', encoding='utf-8') as fc:
        wp = csv.writer(fp)
        wc = csv.writer(fc)
        wp.writerow(['turn', 'player'] + PLAYER_FIELDS + ['research_type'])
        wc.writerow(['turn', 'player'] + CITY_FIELDS + ['item_type', 'name'])
        rows = [0, 0]
        for kind, ints, blob in records:
            if kind != 10:
                continue
            if ints[2] not in (0, 1):
                continue
            if ints[2] == 0:
                values = ints[4:4 + len(PLAYER_FIELDS)]
                research = values[PLAYER_FIELDS.index('research')] if len(values) > PLAYER_FIELDS.index('research') else -1
                wp.writerow(ints[:2] + values + [''] * (len(PLAYER_FIELDS) - len(values)) + [names.get(('tech', research), '')])
                rows[0] += 1
            else:
                values = ints[4:4 + len(CITY_FIELDS)]
                item = names.get((values[CITY_FIELDS.index('order')], values[CITY_FIELDS.index('item')]), '')
                wc.writerow(ints[:2] + values + [item, blob.decode('utf-8', 'replace')])
                rows[1] += 1
    width = next((ints[4] for kind, ints, _ in records if kind == 10 and ints[2] == 3), 0)
    def xy(plot):
        return (plot % width, plot // width) if width and plot >= 0 else ('', '')
    with open(os.path.join(out_dir, 'worked.csv'), 'w', newline='', encoding='utf-8') as fw:
        ww = csv.writer(fw)
        ww.writerow(['turn', 'player', 'city', 'plot', 'x', 'y'])
        for kind, ints, blob in records:
            if kind == 10 and ints[2] == 2:
                for plot in ints[5:]:
                    ww.writerow([ints[0], ints[1], ints[4], plot] + list(xy(plot)))
    with open(os.path.join(out_dir, 'map.csv'), 'w', newline='', encoding='utf-8') as fm:
        wm = csv.writer(fm)
        wm.writerow(['turn', 'plot', 'x', 'y'] + MAP_FIELDS + ['improvement_type', 'route_type', 'feature_type'])
        for kind, ints, blob in records:
            if kind == 10 and ints[2] == 3:
                n = 1 + len(MAP_FIELDS)
                for i in range(5, len(ints), n):
                    g = ints[i:i + n]
                    v = dict(zip(MAP_FIELDS, g[1:]))
                    wm.writerow([ints[0], g[0]] + list(xy(g[0])) + g[1:] + [names.get(('improvement', v['improvement']), ''), names.get(('route', v['route']), ''), names.get(('feature', v['feature']), '')])
    with open(os.path.join(out_dir, 'units.csv'), 'w', newline='', encoding='utf-8') as fu:
        wu = csv.writer(fu)
        wu.writerow(['turn', 'player', 'unit', 'unit_type', 'plot', 'x', 'y', 'damage', 'type_name'])
        for kind, ints, blob in records:
            if kind == 10 and ints[2] == 4:
                for i in range(4, len(ints), 4):
                    u = ints[i:i + 4]
                    wu.writerow([ints[0], ints[1], u[0], u[1], u[2]] + list(xy(u[2])) + [u[3], names.get((1, u[1]), '')])
    with open(os.path.join(out_dir, 'combat.csv'), 'w', newline='', encoding='utf-8') as fb:
        wb = csv.writer(fb)
        wb.writerow(COMBAT_FIELDS)
        rows.append(0)
        for kind, ints, blob in records:
            if kind == 12:
                wb.writerow(ints[:len(COMBAT_FIELDS)])
                rows[2] += 1
    with open(os.path.join(out_dir, 'ailog.txt'), 'w', encoding='utf-8') as fa:
        for kind, ints, blob in records:
            if kind == 9:
                fa.write('%03d, %d, %s\n' % (ints[0], ints[1], blob.decode('utf-8', 'replace')))
    return rows


def turns(records):
    return [ints[1:] for kind, ints, _ in records if kind == 4]


def main():
    cmd = sys.argv[1]
    if cmd == 'dump':
        for kind, ints, blob in parse(load(sys.argv[2])):
            print(describe(kind, ints, blob))
    elif cmd == 'extract':
        open(sys.argv[3], 'wb').write(load(sys.argv[2]))
    elif cmd == 'cmp':
        a = turns(parse(load(sys.argv[2])))
        b = turns(parse(load(sys.argv[3])))
        same = 0
        for i, (x, y) in enumerate(zip(a, b)):
            if x != y:
                print('turn %d differs: %08x vs %08x' % (x[0], x[1] & 0xFFFFFFFF, y[1] & 0xFFFFFFFF))
                for j in range(5, min(len(x), len(y)) - 1, 2):
                    if x[j:j + 2] != y[j:j + 2]:
                        print('  player %d %08x vs player %d %08x' % (x[j], x[j + 1] & 0xFFFFFFFF, y[j], y[j + 1] & 0xFFFFFFFF))
                break
            same += 1
        print('turns %d vs %d, identical %d' % (len(a), len(b), same))
    elif cmd == 'stats':
        records = parse(load(sys.argv[2]))
        counts = {}
        for kind, ints, _ in records:
            key = RECORDS.get(kind, str(kind))
            if kind == 2:
                key += ' ' + (COMMANDS[ints[3]] if 0 <= ints[3] < len(COMMANDS) else str(ints[3]))
            counts[key] = counts.get(key, 0) + 1
        for key, n in sorted(counts.items(), key=lambda x: -x[1]):
            print('%6d %s' % (n, key))
    elif cmd == 'ailog':
        player = int(sys.argv[3]) if len(sys.argv) > 3 else None
        for kind, ints, blob in parse(load(sys.argv[2])):
            if kind == 9 and (player is None or ints[1] == player):
                print('%03d, %d, %s' % (ints[0], ints[1], blob.decode('utf-8', 'replace')))
    elif cmd == 'table':
        db_path = sys.argv[4] if len(sys.argv) > 4 else os.environ.get('JOURNAL_DB', DEFAULT_DB)
        rows = write_tables(parse(load(sys.argv[2])), sys.argv[3], db_path)
        print('players.csv %d rows, cities.csv %d rows, combat.csv %d rows, ailog.txt in %s' % (rows[0], rows[1], rows[2], sys.argv[3]))
    else:
        raise SystemExit('usage: journal.py dump|stats FILE | extract SAVE OUT | cmp A B | ailog FILE [PLAYER] | table FILE OUTDIR [DB]')


if __name__ == '__main__':
    main()

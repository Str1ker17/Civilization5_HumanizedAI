import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal'))
import journal

RUNS = os.environ.get('RUNS', '/projects/personal/civ5_humanized_ai/runs')
F_RANGED, F_CITY_DEF = 1, 16
KEYS = ['first_dmg', 'dmg', 'taken', 'kills', 'lost', 'city_dmg', 'captured', 'capture_turn']


def scenario(path):
    units = {}
    cities = {}
    start = None
    for line in open(os.path.join(path, 'Lua.log'), encoding='utf-8', errors='replace'):
        m = re.search(r'SCEN unit (\S+) p(\d+) id (\d+)', line)
        if m:
            units[(int(m.group(2)), int(m.group(3)))] = m.group(1)
        m = re.search(r'SCEN city (\S+) p(\d+) id (\d+)', line)
        if m:
            cities[(int(m.group(2)), int(m.group(3)))] = m.group(1)
        m = re.search(r'SCEN start \S+ turn (\d+) players (\d+) (\d+) war (\S+)', line)
        if m:
            start = (int(m.group(1)), int(m.group(2)), int(m.group(3)), m.group(4))
        if 'SCEN error' in line:
            print('  ' + line.strip().split('SCEN ', 1)[1] + ' in ' + path)
    return units, cities, start


def analyze(path):
    units, cities, start = scenario(path)
    if start is None:
        return None
    t0, us, them, war = start
    r = dict.fromkeys(KEYS, 0)
    r['capture_turn'] = -1
    r['war'] = war
    for kind, ints, _ in journal.parse(journal.load(os.path.join(path, 'journal.hj.gz'))):
        if kind != 12:
            continue
        c = dict(zip(journal.COMBAT_FIELDS, ints))
        if c['turn'] < t0:
            continue
        a = (c['attacker'], c['attacker_id'])
        flags = c['flags']
        is_city = bool(flags & F_CITY_DEF)
        d = (c['defender'], c['defender_id'])
        if a not in units and not (is_city and d in cities) and d not in units:
            continue
        dealt = max(0, c['defender_final'] - c['defender_damage'])
        taken = 0 if flags & F_RANGED else max(0, c['attacker_final'] - c['attacker_damage'])
        died_def = c['defender_final'] >= c['defender_max']
        died_att = not flags & F_RANGED and c['attacker_unit'] >= 0 and c['attacker_final'] >= c['attacker_max']
        if c['attacker'] == us:
            r['dmg'] += dealt
            r['taken'] += taken
            if c['turn'] == t0 + 1:
                r['first_dmg'] += dealt
            if is_city:
                r['city_dmg'] += dealt
                if died_def and not flags & F_RANGED and r['captured'] == 0:
                    r['captured'] = 1
                    r['capture_turn'] = c['turn'] - t0
            elif died_def:
                r['kills'] += 1
            if died_att:
                r['lost'] += 1
        elif c['defender'] == us:
            r['taken'] += dealt
            r['dmg'] += taken
            if died_def and not is_city:
                r['lost'] += 1
            if died_att:
                r['kills'] += 1
    return r


def collect(prefix):
    out = {}
    for d in sorted(os.listdir(RUNS)):
        m = re.match(r'^h8-%s-scenr?-(s\d+)-s(\d+)$' % re.escape(prefix), d)
        if m and os.path.exists(os.path.join(RUNS, d, 'journal.hj.gz')):
            r = analyze(os.path.join(RUNS, d))
            if r is not None:
                out[(m.group(1), int(m.group(2)))] = r
    return out


def mean(rows, key):
    if key == 'capture_turn':
        vals = [r[key] for r in rows if r[key] >= 0]
        return (sum(vals) / len(vals)) if vals else -1
    return sum(r[key] for r in rows) / len(rows)


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: scenstat.py PREFIX [PREFIX2] (runs h8-PREFIX-scen-SCEN-sRESEED under $RUNS)')
    data = [collect(p) for p in sys.argv[1:]]
    scens = sorted({k[0] for d in data for k in d}, key=lambda s: int(s[1:]))
    print('%-6s %-10s %4s ' % ('scen', 'prefix', 'n') + ' '.join('%12s' % k for k in KEYS))
    for s in scens:
        for prefix, d in zip(sys.argv[1:], data):
            rows = [v for k, v in d.items() if k[0] == s]
            if not rows:
                continue
            nowar = sum(1 for r in rows if r['war'] != 'true')
            print('%-6s %-10s %4d ' % (s, prefix, len(rows)) + ' '.join('%12.1f' % mean(rows, k) for k in KEYS) +
                  ('  (no war in %d)' % nowar if nowar else ''))


if __name__ == '__main__':
    main()

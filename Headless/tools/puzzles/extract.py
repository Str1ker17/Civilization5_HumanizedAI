import json, os, re, subprocess, sys

JOURNAL = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'journal', 'journal.py')
ACT = re.compile(r'^(?P<kind>ranged|melee|city strike|camp|place melee|place ranged|march|retreat|garrison|camp hunt|hunt|make room|last strike|place general|capture plan|clear way|evacuate)\b, (?P<what>.*), (?P<value>-?\d+)$')
RISK = re.compile(r'^risk accepted, (\S+) (-?\d+) at (\d+):(\d+) death (\d+) after ([a-z ]+), -?\d+$')
UNIT_AT = re.compile(r'(?P<unit>UNIT_\w+|\S+) (?P<id>-?\d+) from (?P<fx>\d+):(?P<fy>\d+) (?:at|to) (?P<tx>\d+):(?P<ty>\d+)(?: dealt (?P<dealt>-?\d+) taken (?P<taken>-?\d+))?')


def ailog(run, player):
    out = subprocess.run([sys.executable, JOURNAL, 'ailog', os.path.join(run, 'journal.hj.gz'), str(player)], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        parts = line.split(', ', 3)
        if len(parts) < 4:
            continue
        yield int(parts[0]), parts[2], parts[3]


def puzzles(run, player):
    game = os.path.basename(run)[3:]
    snaps = []
    cur = None
    early = {'war': [], 'plan': [], 'turn': -1}
    for turn, module, rest in ailog(run, player):
        if early['turn'] != turn:
            early = {'war': [], 'plan': [], 'turn': turn}
        if module == 'tactics' and rest.startswith('puzzle, '):
            body = rest[len('puzzle, '):]
            body = body[:body.rindex(', ')]
            cur = {'id': '%s-p%d-t%03d' % (game, player, turn), 'game': game, 'turn': turn, 'snapshot': json.loads(body), 'ai': [], 'war': list(early['war']), 'plan': list(early['plan'])}
            snaps.append(cur)
            continue
        if module == 'war' and rest.startswith('campaign'):
            early['war'].append(rest)
        elif module == 'plan':
            early['plan'].append(rest)
        if cur is None or turn != cur['turn']:
            continue
        if module == 'tactics' and rest.startswith('risk accepted, '):
            r = RISK.match(rest)
            if r:
                cur.setdefault('risk', []).append({'unit': r.group(1), 'id': int(r.group(2)), 'at': [int(r.group(3)), int(r.group(4))], 'death': int(r.group(5)), 'after': r.group(6)})
            continue
        if module == 'tactics':
            m = ACT.match(rest)
            if not m:
                continue
            u = UNIT_AT.search(m.group('what'))
            act = {'kind': m.group('kind'), 'text': m.group('what'), 'value': int(m.group('value'))}
            if u:
                act.update({'unit': u.group('unit'), 'id': int(u.group('id')), 'from': [int(u.group('fx')), int(u.group('fy'))], 'to': [int(u.group('tx')), int(u.group('ty'))]})
                if u.group('dealt') is not None:
                    act['dealt'] = int(u.group('dealt'))
                    act['taken'] = int(u.group('taken'))
            cur['ai'].append(act)
        elif module == 'war' and rest.startswith('campaign'):
            cur['war'].append(rest)
    return snaps


if __name__ == '__main__':
    outdir = sys.argv[1]
    os.makedirs(outdir, exist_ok=True)
    for arg in sys.argv[2:]:
        run, player = arg.rsplit(':', 1)
        for p in puzzles(run, int(player)):
            with open(os.path.join(outdir, p['id'] + '.json'), 'w', encoding='utf-8') as f:
                json.dump(p, f, ensure_ascii=False, separators=(',', ':'))
            s = p['snapshot']
            tx, ty = s['target']
            city = next((c for c in s['cities'] if c['x'] == tx and c['y'] == ty), None)
            ours = [u for u in s['units'] if u['owner'] == s['player'] and not u['civilian']]
            print('%s stage %d city %s %s/%s ours %d options %d ai %d' % (p['id'], s['stage'], city['name'] if city else '?', city['hp'] if city else '?', city['maxhp'] if city else '?', len(ours), len(s['options']), len(p['ai'])))

import copy, json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..'))

sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
from extract import puzzles

RUNS = os.path.join(ROOT, 'runs')
src, dst, old_name, new_name = sys.argv[1:5]
bundle = json.load(open(src))


def strip(s):
    s = copy.deepcopy(s)
    s.pop('kind', None)
    for u in s.get('units', []):
        u.pop('promos', None)
    for o in s.get('options', []):
        o.pop('fighth', None)
    for o in s.get('options', []):
        for key in ('danger', 'dangerfort'):
            if key not in o:
                continue
            if key == 'danger':
                o[key] = [[x, y, [e for e in l if e[0] != 2]] for x, y, l in o[key]]
                o[key] = [d for d in o[key] if d[2]]
            else:
                o[key] = [e for e in o[key] if e[0] != 2]
    return s


def kind2(s):
    n = 0
    for o in s.get('options', []):
        n += sum(1 for d in o.get('danger', []) for e in d[2] if e[0] == 2)
        n += sum(1 for e in o.get('dangerfort', []) if e[0] == 2)
    return n


def fighth(s):
    return sum(len(o.get('fighth', [])) for o in s.get('options', []))


cache = {}
ok, bad, added = [], [], 0
for pid, p in bundle.items():
    game = p['game']
    assert game.startswith(old_name + '-'), game
    run = os.path.join(RUNS, 'h8-' + new_name + game[len(old_name):])
    if run not in cache:
        cache[run] = puzzles(run, 1) if os.path.isdir(run) else []
    snaps = [x['snapshot'] for x in cache[run] if x['turn'] == int(p['turn'])]
    if len(snaps) != 1:
        bad.append((pid, 'snapshots at turn: %d' % len(snaps)))
        continue
    new = snaps[0]
    old = p['snapshot']
    if strip(new) != strip(old):
        diff = [k for k in set(new) | set(old) if k != 'kind' and strip(new).get(k) != strip(old).get(k)]
        bad.append((pid, 'differs in ' + ','.join(sorted(diff))))
        continue
    kind = old.get('kind')
    p['snapshot'] = new
    if kind is not None:
        new['kind'] = kind
    added += kind2(new)
    ok.append((pid, kind2(new), fighth(new)))
json.dump(bundle, open(dst, 'w'), ensure_ascii=False, separators=(',', ':'))
print('ok %d bad %d kind2 entries %d fighth entries %d' % (len(ok), len(bad), added, sum(x[2] for x in ok)))
for pid, n, f in ok:
    print('  ok', pid, n, f)
for pid, why in bad:
    print('  BAD', pid, why)

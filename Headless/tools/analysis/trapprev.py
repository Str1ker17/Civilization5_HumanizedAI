import os
import json, sys, subprocess, collections, re
from multiprocessing import Pool
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.environ.get('OUT', os.path.join(ROOT, 'runs', 'analysis'))
J = os.path.join(ROOT, 'Headless', 'tools', 'journal', 'journal.py')
RUNS = os.environ.get('RUNS', os.path.join(ROOT, 'runs'))
ACT = re.compile(r'^(ranged|melee|city strike|place melee|place ranged|march|retreat|garrison|hunt|make room|last strike|rotate|heal spot|capture plan|clear way|evacuate|pillage|risk accepted|step aside|scout safe|consolidate)\b')


def one(item):
    game, cases = item
    out = subprocess.run(['python3', J, 'ailog', RUNS + '/h8-' + game + '/journal.hj.gz', '1'], capture_output=True, text=True).stdout.splitlines()
    res = []
    for r in cases:
        prev = []
        for l in out:
            p = l.split(', ', 3)
            if len(p) < 4 or not p[0].isdigit() or int(p[0]) != r['turn'] - 1 or p[2] != 'tactics':
                continue
            if (' ' + str(r['uid']) + ' ') in (' ' + p[3] + ' ') and ACT.match(p[3]):
                prev.append(p[3].split(',')[0])
        res.append((r, prev))
    return res


res = json.load(open(os.path.join(OUT, 'retreatcheck.json')))
trapped = [r for r, i in res if isinstance(i, dict) and i['best'] and (i['best'][1] > 0 or i['best'][0] >= r['hp'])]
by = collections.defaultdict(list)
for r in trapped:
    by[r['game']].append(r)
with Pool(4) as p:
    rows = [x for part in p.map(one, sorted(by.items())) for x in part]
c = collections.Counter(tuple(sorted(set(a))) if a else ('no tactics action',) for r, a in rows)
print(len(rows))
for k, v in c.most_common(12):
    print('%4d %s' % (v, ' + '.join(k)))

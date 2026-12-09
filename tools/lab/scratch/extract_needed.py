import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'Headless', 'tools', 'puzzles'))
from multiprocessing import Pool
import extract
recs = json.load(open(sys.argv[1]))
out = sys.argv[2]
need = {}
for r in recs:
    need.setdefault(r['game'], set()).add(r['turn'])


def one(game):
    n = 0
    for p in extract.puzzles(os.path.join(ROOT, 'runs', 'h8-') + game, 1):
        if p['turn'] in need[game]:
            with open(os.path.join(out, p['id'] + '.json'), 'w', encoding='utf-8') as f:
                json.dump(p, f, ensure_ascii=False, separators=(',', ':'))
            n += 1
    return n


if __name__ == '__main__':
    os.makedirs(out, exist_ok=True)
    with Pool(6) as pool:
        print('snapshots written', sum(pool.map(one, sorted(need))))

import sys, json
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2


def short(x, d=0):
    if isinstance(x, dict):
        return {k: short(v, d + 1) for k, v in list(x.items())[:12]}
    if isinstance(x, list):
        return [short(v, d + 1) for v in x[:3]] + (['...%d' % len(x)] if len(x) > 3 else [])
    if isinstance(x, tuple):
        return 'arr(n=%d)' % x[2]
    if isinstance(x, float):
        return round(x, 3)
    return x


g = gr2.load(sys.argv[1])
r = list(g.root().values())
what = sys.argv[2]
if what == 'skel':
    s = list(r[5][0].values())
    for i, b in enumerate(s[1][:6]):
        print(i, short(b))
    print('lodtype', s[2:])
elif what == 'anim':
    for a in r[11]:
        print(json.dumps(short(a), indent=1)[:3000])
    for tg in r[10]:
        tv = list(tg.values())
        print('trackgroup', tv[0], 'vector', len(tv[1]), 'transform', len(tv[2]))
        for t in tv[2][:3]:
            print(json.dumps(short(t), indent=1)[:1500])
elif what == 'meshbones':
    m = list(r[8][0].values())
    print(short(m[5][:3]))

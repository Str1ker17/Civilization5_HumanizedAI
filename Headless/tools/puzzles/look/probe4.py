import sys
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2

g = gr2.load(sys.argv[1])
r = g.root()


def tex_of(mt, depth=0):
    out = []
    if not mt or depth > 4:
        return out
    t = mt.get('Texture')
    if t:
        out.append((mt.get('Name'), t.get('FromFileName')))
    for mp in mt.get('Maps') or []:
        for x in tex_of(mp.get('Material'), depth + 1):
            out.append((mp.get('Usage'),) + x)
    return out


for m in r['Meshes']:
    for mb in m['MaterialBindings']:
        print(m['Name'], '|', (mb['Material'] or {}).get('Name'), '|', tex_of(mb['Material']))

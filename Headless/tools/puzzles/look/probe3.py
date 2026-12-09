import sys
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2

g = gr2.load(sys.argv[1])
r = g.root()
for mo in r['Models']:
    tr = mo['InitialPlacement']
    print('model', mo['Name'], 'pos', [round(x, 1) for x in tr['pos']], 'meshes', [mb['Mesh']['Name'] for mb in mo['MeshBindings']])
for m in r['Meshes']:
    mats = []
    for mb in m['MaterialBindings']:
        mt = mb['Material']
        tex = None
        if mt:
            for mp in mt.get('Maps') or []:
                t = mp['Material'].get('Texture') if mp.get('Material') else None
                tex = (mp.get('Usage'), t['FromFileName'] if t else None)
            if mt.get('Texture'):
                tex = ('self', mt['Texture']['FromFileName'])
        mats.append((mt['Name'] if mt else None, tex))
    print('mesh', m['Name'], mats)

import os, sys, collections
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2
from fpk import entries

G = os.path.expanduser("~/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V")
data, items = entries(G + '/Resource/Common/UnitModels.fpk')
want = [(n, s, o) for n, s, o in items if n.lower().endswith('_idlea.gr2')][:int(sys.argv[1])]
fmt = collections.Counter()
for n, s, o in want:
    g = gr2.load(data[o:o + s])
    r = list(g.root().values())
    for a in r[11]:
        av = list(a.values())
        for tg in av[4]:
            for tt in list(tg.values())[2]:
                tv = list(tt.values())
                for slot, c in zip(('rot', 'pos', 'ss'), tv[2:5]):
                    cd = list(c.values())[0]
                    if cd['value'] is None:
                        fmt[(slot, 'none')] += 1
                        continue
                    hdr = list(cd['value'].values())[0]
                    f = list(hdr.values())
                    fmt[(slot, f[0], f[1])] += 1
print(len(want))
for k, v in sorted(fmt.items(), key=lambda kv: -kv[1]):
    print(k, v)

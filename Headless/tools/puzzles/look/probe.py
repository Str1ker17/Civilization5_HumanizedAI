import sys
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import gr2

g = gr2.load(sys.argv[1])
r = g.root()
v = list(r.values())
print('textures', len(v[3]), 'materials', len(v[4]), 'skeletons', len(v[5]), 'vdatas', len(v[6]), 'topo', len(v[7]), 'meshes', len(v[8]), 'models', len(v[9]), 'anims', len(v[11]))
for m in v[8]:
    mv = list(m.values())
    vd = list(mv[1].values())
    tag, ptr, cnt, vt = vd[0]
    lay, stride = g.layout(vt)
    topo = list(mv[3].values())
    groups = topo[0]
    idx32, idx16 = topo[1], topo[2]
    print('mesh', mv[0], 'verts', cnt, 'stride', stride, [(k, w) for n, k, w, o in lay], 'groups', groups if not isinstance(groups, tuple) else g.array_values(groups), 'i32', idx32[2] if isinstance(idx32, tuple) else len(idx32), 'i16', idx16[2] if isinstance(idx16, tuple) else len(idx16), 'mats', len(mv[4]), 'bones', len(mv[5]))
for s in v[5]:
    sv = list(s.values())
    print('skeleton', sv[0], 'bones', len(sv[1]))
for mo in v[9]:
    print('model', list(mo.values())[0], 'meshbindings', len(list(mo.values())[3]))
for t in v[3]:
    print('texture', list(t.values())[:8])
for mt in v[4]:
    print('material', list(mt.values())[:3])

import sys
sys.path.insert(0, '/projects/personal/civ5_humanized_ai/Headless/tools/puzzles')
import model3d

g, r, ms = model3d.meshes(sys.argv[1])
for m in ms[:int(sys.argv[2]) if len(sys.argv) > 2 else 99]:
    lo, hi = m['pos'].min(0), m['pos'].max(0)
    print(m['name'], [round(float(x), 1) for x in lo], [round(float(x), 1) for x in hi], 'size', [round(float(x), 1) for x in hi - lo], 'uv', None if m['uv'] is None else [round(float(x), 2) for x in list(m['uv'].min(0)) + list(m['uv'].max(0))])

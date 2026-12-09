import sys, json
import numpy as np
P = json.loads(sys.argv[1])
SQ3 = 3 ** .5
R3 = 74
e, f, D, tx, tz = np.radians(P['elev']), np.radians(P['fov']), P['D'], P['tx'], P['tz']
foc = 1080 / np.tan(f / 2)
P['hexw'] = round(float(SQ3 * R3 * foc / D), 2)
print(json.dumps(P))

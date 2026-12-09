import json, sys
import numpy as np
from PIL import Image, ImageDraw
P = json.loads(sys.argv[1]); src, out = sys.argv[2], sys.argv[3]
SQ3 = 3 ** .5; R3 = 74
FW, FH = P.get('W', 3840), P.get('H', 2160)
FOC, CX, CY = P.get('foc', FH / 2 / np.tan(np.radians(P['fov']) / 2)), P.get('cx', FW / 2), P.get('cy', FH / 2)
def proj(X, Z):
    e, D, tx, tz = np.radians(P['elev']), P['D'], P['tx'], P['tz']
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    d = np.array([X, 0, Z]) - cam; z = d @ fwd
    return (d @ right) / z * FOC + CX, CY - (d @ up) / z * FOC
im = Image.open(src).convert('RGB'); dr = ImageDraw.Draw(im)
cx0, cz0 = P['tx'], P['tz']
for y in range(-40, 80):
    for x in range(-10, 60):
        X = (x + (.5 if y & 1 else 0)) * SQ3 * R3; Z = -y * 1.5 * R3
        if abs(X - cx0) > 2500 or abs(Z - cz0) > 2500: continue
        pts = [proj(X + R3 * np.sin(np.radians(60 * k)), Z + R3 * np.cos(np.radians(60 * k))) for k in range(7)]
        if all(-50 < p[0] < FW + 50 and -50 < p[1] < FH + 50 for p in pts):
            dr.line(pts, fill=(255, 0, 255), width=1)
im.save(out, quality=98, subsampling=0)

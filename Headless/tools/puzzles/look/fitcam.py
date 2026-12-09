import numpy as np
SQ3 = 3 ** .5
R3 = 74
pts = {(21, 25): (840, 200), (22, 25): (1200, 190), (24, 23): (1900, 590), (24, 21): (1960, 1040), (25, 22): (2100, 830), (24, 20): (1700, 1400), (25, 20): (2150, 1320), (24, 19): (1975, 1700)}
def W(x, y):
    return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
def proj(par, pw, w=3840, h=2160):
    e, f, D, tx, tz = par
    e = np.radians(e); f = np.radians(f)
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)])
    up = np.array([0, np.cos(e), -np.sin(e)])
    right = np.cross(fwd, up)
    out = []
    for X, Z in pw:
        d = np.array([X, 0, Z]) - cam
        z = d @ fwd
        px = (d @ right) / z / np.tan(f / 2) * h / 2 + w / 2
        py = h / 2 - (d @ up) / z / np.tan(f / 2) * h / 2
        out.append((px, py))
    return np.array(out)
keys = list(pts)
pw = [W(*k) for k in keys]
obs = np.array([pts[k] for k in keys], float)
def lsq(par):
    par = np.array(par, float)
    lam = 1e-3
    res = lambda q: (proj(q, pw) - obs).ravel()
    for it in range(300):
        r0 = res(par)
        J = np.zeros((len(r0), len(par)))
        for i in range(len(par)):
            dp = np.zeros(len(par)); dp[i] = 1e-4 * max(1, abs(par[i]))
            J[:, i] = (res(par + dp) - r0) / dp[i]
        A = J.T @ J
        step = np.linalg.solve(A + lam * np.diag(np.diag(A) + 1e-9), -J.T @ r0)
        new = par + step
        if np.sum(res(new) ** 2) < np.sum(r0 ** 2):
            par = new; lam /= 3
        else:
            lam *= 5
    return par, np.sum(res(par) ** 2)
best = None
for e0 in (40, 50, 60, 70):
    for f0 in (20, 30, 40):
        c = W(24, 21)
        x, cost = lsq([e0, f0, 1500, c[0], c[1]])
        if 5 < x[1] < 90 and 10 < x[0] < 90 and (best is None or cost < best[1]):
            best = (x, cost)
x = best[0]
print('elev %.1f vfov %.1f D %.0f' % tuple(x[:3]), 'rms', np.sqrt(np.mean((proj(x, pw) - obs) ** 2)).round(1))
for k, a, b in zip(keys, obs, proj(x, pw)):
    print(k, a, b.round())
a, b = proj(x, [W(24, 21), W(25, 21)])
print('hexw at Seoul row', round(b[0] - a[0], 1), 'seoul', a.round(), 'busan', proj(x, [W(21, 25)])[0].round())

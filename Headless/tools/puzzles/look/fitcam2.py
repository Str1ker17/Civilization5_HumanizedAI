import sys, json
import numpy as np
SQ3 = 3 ** .5
R3 = 74
fix_fov = float(sys.argv[2]) if len(sys.argv) > 2 else None
pts = {tuple(map(int, k.split(','))): tuple(v) for k, v in json.loads(sys.argv[1]).items()}
W_, H_ = 3840, 2160
def W(x, y):
    return np.array([(x + (.5 if y & 1 else 0)) * SQ3 * R3, -y * 1.5 * R3])
def proj(par, pw):
    e, f, D, tx, tz = par
    e = np.radians(e); f = np.radians(f)
    cam = np.array([tx, D * np.sin(e), tz + D * np.cos(e)])
    fwd = -np.array([0, np.sin(e), np.cos(e)]); up = np.array([0, np.cos(e), -np.sin(e)]); right = np.cross(fwd, up)
    out = []
    for X, Z in pw:
        d = np.array([X, 0, Z]) - cam; z = d @ fwd
        out.append(((d @ right) / z / np.tan(f / 2) * H_ / 2 + W_ / 2, H_ / 2 - (d @ up) / z / np.tan(f / 2) * H_ / 2))
    return np.array(out)
keys = list(pts); pw = [W(*k) for k in keys]; obs = np.array([pts[k] for k in keys], float)
def lsq(par):
    par = np.array(par, float); lam = 1e-3
    full = (lambda q: q) if not fix_fov else (lambda q: np.r_[q[0], fix_fov, q[1:]])
    if fix_fov: par = np.r_[par[0], par[2:]]
    res = lambda q: (proj(full(q), pw) - obs).ravel()
    for it in range(400):
        r0 = res(par); J = np.zeros((len(r0), len(par)))
        for i in range(len(par)):
            dp = np.zeros(len(par)); dp[i] = 1e-4 * max(1, abs(par[i])); J[:, i] = (res(par + dp) - r0) / dp[i]
        A = J.T @ J; step = np.linalg.solve(A + lam * np.diag(np.diag(A) + 1e-9), -J.T @ r0); new = par + step
        if np.sum(res(new) ** 2) < np.sum(r0 ** 2): par = new; lam /= 3
        else: lam *= 5
    return full(par), np.sum(res(par) ** 2)
best = None
c = np.mean(pw, 0)
for e0 in (40, 50, 60, 70):
    for f0 in ((fix_fov,) if fix_fov else (20, 26, 35)):
        x, cost = lsq([e0, f0, 2500, c[0], c[1]])
        if 5 < x[1] < 90 and 10 < x[0] < 90 and (best is None or cost < best[1]): best = (x, cost)
x = best[0]
print(json.dumps({'elev': round(x[0], 2), 'fov': round(x[1], 2), 'D': round(x[2]), 'tx': round(x[3], 1), 'tz': round(x[4], 1), 'rms': round(float(np.sqrt(np.mean((proj(x, pw) - obs) ** 2))), 1)}))
for k, a, b in zip(keys, obs, proj(x, pw)): print(k, a, b.round())

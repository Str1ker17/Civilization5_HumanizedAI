import re
import numpy as np
C = 'xyzw'
def run(text, inputs, cbs, n, samples=None):
    R = {}
    def reg(name):
        if name not in R:
            R[name] = np.zeros((n, 4))
        return R[name]
    def src(tok):
        tok = tok.strip()
        neg = tok.startswith('-')
        if neg:
            tok = tok[1:]
        if tok.startswith('l('):
            v = [float(x) for x in tok[2:-1].split(',')]
            a = np.tile(np.array(v + [v[-1]] * (4 - len(v))), (n, 1))
            sw = 'xyzw'
        else:
            m = re.match(r'(cb\d+\[\d+\]|[rvo]\d+)(?:\.([xyzw]+))?', tok)
            base, sw = m.group(1), m.group(2) or 'xyzw'
            if base.startswith('cb'):
                k, i = re.match(r'cb(\d+)\[(\d+)\]', base).groups()
                a = np.tile(np.array(cbs[int(k)][int(i)], float), (n, 1))
            elif base.startswith('v'):
                a = inputs[base]
            else:
                a = reg(base)
        if len(sw) == 1:
            sw = sw * 4
        out = np.stack([a[:, C.index(c)] for c in sw], 1)
        return -out if neg else out
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith(('dcl', 'ps_', 'vs_', '//', 'ret')):
            continue
        op, _, rest = line.partition(' ')
        args = []
        d = 0; cur = ''
        for ch in rest:
            if ch == '(':
                d += 1
            if ch == ')':
                d -= 1
            if ch == ',' and d == 0:
                args.append(cur); cur = ''
            else:
                cur += ch
        args.append(cur)
        dst = args[0].strip()
        sat = op.endswith('_sat')
        op = op.replace('_sat', '')
        if op.startswith('sample'):
            if samples:
                val = samples(op, args, src)
            else:
                val = np.zeros((n, 4))
        else:
            s = [src(a) for a in args[1:]]
            if op == 'mov': val = s[0]
            elif op == 'add' or op == 'iadd': val = s[0] + s[1]
            elif op == 'mul': val = s[0] * s[1]
            elif op == 'mad': val = s[0] * s[1] + s[2]
            elif op == 'div': val = s[0] / s[1]
            elif op == 'round_ni': val = np.floor(s[0])
            elif op == 'frc': val = s[0] - np.floor(s[0])
            elif op == 'lt': val = np.where(s[0] < s[1], -1.0, 0.0)
            elif op == 'ge': val = np.where(s[0] >= s[1], -1.0, 0.0)
            elif op == 'itof': val = s[0]
            elif op == 'min': val = np.minimum(s[0], s[1])
            elif op == 'max': val = np.maximum(s[0], s[1])
            elif op == 'sqrt': val = np.sqrt(np.maximum(s[0], 0))
            elif op == 'dp2': val = np.repeat((s[0][:, :2] * s[1][:, :2]).sum(1, keepdims=True), 4, 1)
            elif op == 'dp3': val = np.repeat((s[0][:, :3] * s[1][:, :3]).sum(1, keepdims=True), 4, 1)
            elif op == 'dp4': val = np.repeat((s[0] * s[1]).sum(1, keepdims=True), 4, 1)
            else: raise ValueError(op)
        if sat:
            val = np.clip(val, 0, 1)
        m = re.match(r'([ro]\d+)\.([xyzw]+)', dst)
        r = reg(m.group(1))
        for c in m.group(2):
            i = C.index(c)
            r[:, i] = val[:, i]
    return R

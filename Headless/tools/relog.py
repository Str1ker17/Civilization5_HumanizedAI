#!/usr/bin/env python3
import os
import subprocess
import sys

MASK = (1 << 64) - 1


def murmur64a(data, seed=0xDECAFBADDECAFBAD):
    m = 0xc6a4a7935bd1e995
    r = 47
    h = (seed ^ (len(data) * m)) & MASK
    n = len(data) // 8
    for i in range(n):
        k = int.from_bytes(data[i * 8:i * 8 + 8], 'little')
        k = (k * m) & MASK
        k ^= k >> r
        k = (k * m) & MASK
        h ^= k
        h = (h * m) & MASK
    rem = data[n * 8:]
    if rem:
        for i in range(len(rem) - 1, -1, -1):
            h ^= rem[i] << (8 * i)
        h = (h * m) & MASK
    h ^= h >> r
    h = (h * m) & MASK
    h ^= h >> r
    return h


def main():
    root, log = sys.argv[1], sys.argv[2]
    lines = open(log).read().splitlines()
    out = [lines[0]]
    changed = 0
    for ln in lines[1:]:
        parts = ln.split('\t')
        target = parts[3]
        if target.endswith('.dll'):
            out.append(ln)
            continue
        cmd = subprocess.run(['ninja', '-f', 'BuildTemp/VS2013_CvGameCoreDLL_Expansion2ModWin32/build.ninja', '-t', 'commands', '-s', target],
                             capture_output=True, check=True, cwd=root).stdout
        cmd = cmd.rstrip(b'\n').split(b'\n')[-1]
        parts[4] = '%016x' % murmur64a(cmd)
        out.append('\t'.join(parts))
        changed += 1
    open(log, 'w').write('\n'.join(out) + '\n')
    print('rehashed', changed)


main()

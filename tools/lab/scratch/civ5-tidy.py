import os, re, sys, glob, subprocess
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))

T = os.path.expanduser('~/tmp/claude')
apply = len(sys.argv) > 1 and sys.argv[1] == 'apply'

moves = []


def mv(src, dst):
    moves.append((src, dst))


mv('civ5-work-queue.md', 'civ5/work-queue.md')
mv('civ5-answers-backup-2026-12-06', 'civ5/answers-backup-2026-12-06')
mv('civ5-tg-send.sh', 'civ5/telegram/tg-send.sh')
for f in glob.glob(T + '/civ5-tg-*.txt'):
    b = os.path.basename(f)
    mv(b, 'civ5/telegram/' + b[len('civ5-tg-'):])
mv('civ5-dlls', 'civ5/dlls')
for f in glob.glob(T + '/civ5-dlls/build*.log'):
    b = os.path.basename(f)
    mv('civ5-dlls/' + b, 'civ5/dlls/build-logs/' + b)
mv('civ5-saves', 'civ5/saves')
for f in glob.glob(T + '/*.Civ5Save') + glob.glob(T + '/*.Civ5Save.hdr0'):
    b = os.path.basename(f)
    mv(b, 'civ5/saves/' + b)
for n in ('pos-save', 'seat', 'seat2', 'resave', 'load-test'):
    mv('civ5-%s.sh' % n, 'civ5/scripts/saves/%s.sh' % n)
for n in ('play', 'play-best', 'play-hap1', 'play-run', 'babylon-dump', 'egypt-dump', 'england-dump', 'germany-dump', 'japan-dump', 'japan-replay'):
    mv('civ5-%s.sh' % n, 'civ5/scripts/play/%s.sh' % n)
for f in glob.glob(T + '/civ5-repro*.sh'):
    b = os.path.basename(f)
    mv(b, 'civ5/scripts/repro/' + b[len('civ5-'):])
for n in ('perf', 'perf-g'):
    mv('civ5-%s.sh' % n, 'civ5/scripts/repro/%s.sh' % n)
for n in ('pack', 'pack-runs', 'share-upload'):
    mv('civ5-%s.sh' % n, 'civ5/scripts/release/%s.sh' % n)
mv('civ5-runs-prune.sh', 'civ5/scripts/bench/runs-prune.sh')
mv('civ5-tools', 'civ5/tools')
for f in glob.glob(T + '/civ5-tools/q-*.txt'):
    b = os.path.basename(f)
    mv('civ5-tools/' + b, 'civ5/bench/queues/' + b)
for f in glob.glob(T + '/civ5-queue/*'):
    b = os.path.basename(f)
    mv('civ5-queue/' + b, 'civ5/bench/queues/' + b)
for f in glob.glob(T + '/civ5-tools/cand*') + glob.glob(T + '/civ5-tools/siege6.list'):
    b = os.path.basename(f)
    mv('civ5-tools/' + b, 'civ5/bench/cand/' + b)
for b in ('picked6-base.json', 'picked6-base.json.rows.json', 'picked6.json', 'picked6-try.json', 'picked6-try.json.rows.json',
          'picked6-U7-try.json', 'picked6-U7-try.json.rows.json', 'check55.txt', 'check6.txt', 'modbases.txt', 'p6test'):
    mv('civ5-tools/' + b, 'civ5/puzzles/pack6/' + b)
mv('civ5-tools/civart', 'civ5/puzzles/civart-old')
for b in ('citytest.js', 'reachdbg.js'):
    mv('civ5-tools/' + b, 'civ5/puzzles/tests/' + b)
mv('coasttest', 'civ5/puzzles/tests/coasttest')
mv('uitest', 'civ5/puzzles/tests/uitest')
mv('emb', 'civ5/puzzles/emb')
for b in ('pathdbg.py', 'pdbsym.py', 'peexp.py', 'perfagg.py', 'perfcat.py'):
    mv('civ5-tools/' + b, 'civ5/tools/debug/' + b)
for n in ('strategy', 'graphs', 'eliz', 'cyr', 'rules', 'shots'):
    mv('civ5-' + n, 'civ5/research/' + n)
mv('ailog-s7.txt', 'civ5/research/ailog-s7.txt')
for f in glob.glob(T + '/civ5-*.log') + [T + '/headless-build.log']:
    b = os.path.basename(f)
    mv(b, 'civ5/logs/' + (b[len('civ5-'):] if b.startswith('civ5-') else b))
for n in ('old-wip-20261204', 'war-wip-20261204-0008', 'war-wip-20261204-0420', 'backup'):
    mv('civ5-' + n, 'civ5/archive/' + n)
for b in ('civ5-noastar.diff', 'civ5-tc-files.diff', 'civ5-config.ini.bak', 'civ5-play-best.sh.bak', 'Headless-bin-3c74f06c.exe'):
    mv(b, 'civ5/archive/' + (b[len('civ5-'):] if b.startswith('civ5-') else b))
mv('civ5-wt-noastar', 'civ5/archive/wt-noastar')

keys = sorted(moves, key=lambda m: -len(m[0]))
srcs = {s for s, _ in moves}
for s, d in moves:
    if not os.path.lexists(os.path.join(T, s)):
        sys.exit('missing ' + s)
left = [b for b in os.listdir(T) if b.startswith('civ5') and b not in srcs and b != 'civ5']
print('civ5* not mapped:', left)

PAT = re.compile(r'((?:~|\$HOME|\$\{HOME\}|/home/striker|Z:\\\\home\\\\striker|Z:\\home\\striker)[/\\]+tmp[/\\]+claude[/\\]+)([^\s\'"`)\]|;,<>*?{}$]+)')


def remap(rest):
    sep = '\\' if '\\' in rest and '/' not in rest else '/'
    r = rest.replace('\\', '/')
    for s, d in keys:
        if r == s or r.startswith(s + '/'):
            return (d + r[len(s):]).replace('/', sep)
        if '*' not in s and r.startswith(s) and s.endswith(('.sh', '.txt', '.log', '.md', '.diff', '.bak', '.exe', '.Civ5Save')) and not re.match(r'[A-Za-z0-9_.-]', r[len(s):len(s) + 1] or ' '):
            return (d + r[len(s):]).replace('/', sep)
    return None


def rewrite(text):
    n = 0

    def sub(m):
        nonlocal n
        new = remap(m.group(2))
        if new is None:
            return m.group(0)
        n += 1
        return m.group(1) + new
    return PAT.sub(sub, text), n


roots = [(T, True), (os.path.expanduser('~/.claude/projects/-projects-personal-civ5-humanized-ai/memory'), False),
         (os.path.join(ROOT, 'Headless', 'tools'), False), (os.path.join(ROOT, 'tools'), False),
         (os.path.join(os.environ.get('CIV5_WORK', os.path.expanduser('~/tmp/claude/civ5')), 'puzzles', 'civart-old'), False)]
EXT = ('.sh', '.py', '.js', '.md', '.lua', '.txt', '.html')
SKIP = ('/cand-', '/cand6', '/civ5-saves', '/civ5-dlls/src-', '/civ5-wt-noastar', '/civ5-shots', 'chrome-mob', '/backup-extra', '/answers', '/civ5-answers')
targets = []
for root, onlyciv in roots:
    for dp, dn, fn in os.walk(root):
        if any(k in dp + '/' for k in SKIP):
            dn[:] = []
            continue
        if root == T and dp == T:
            dn[:] = [d for d in dn if d.startswith('civ5') or d in ('coasttest', 'uitest', 'emb')]
        for f in fn:
            p = os.path.join(dp, f)
            if not f.endswith(EXT) or os.path.islink(p) or os.path.getsize(p) > 2_000_000:
                continue
            if root == T and dp == T and not (f.startswith('civ5') or f == 'ailog-s7.txt'):
                continue
            targets.append(p)
targets.append(os.path.expanduser('~/.claude/projects/-projects-personal-civ5-humanized-ai/memory/MEMORY.md'))
changes = []
for p in sorted(set(targets)):
    try:
        t = open(p, encoding='utf-8').read()
    except UnicodeDecodeError:
        continue
    nt, n = rewrite(t)
    if n:
        changes.append((p, n, nt))
BARE = re.compile(r'(?<![/\\\w-])civ5-(?:tg-send|pack|pack-runs|seat2?|pos-save|resave|load-test|play[\w-]*|repro[\w-]*|perf[\w-]*|runs-prune|share-upload|\w+-dump|japan-replay)\.sh')
for p in sorted(set(targets)):
    try:
        t = open(p, encoding='utf-8').read()
    except UnicodeDecodeError:
        continue
    for m in BARE.finditer(t):
        print('BARE', p, t[max(0, m.start() - 40):m.end() + 10].replace('\n', ' '))
print('files to rewrite', len(changes), 'refs', sum(c[1] for c in changes))
for p, n, _ in changes:
    print('  %3d %s' % (n, p))
if not apply:
    for s, d in moves[:]:
        pass
    print('moves', len(moves))
    sys.exit()
for p, n, nt in changes:
    open(p, 'w', encoding='utf-8').write(nt)
for s, d in sorted(moves, key=lambda m: -m[0].count('/')):
    src, dst = os.path.join(T, s), os.path.join(T, d)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.isdir(dst) and not os.path.islink(dst) and os.path.isdir(src):
        for c in os.listdir(src):
            if os.path.lexists(os.path.join(dst, c)):
                sys.exit('exists ' + os.path.join(dst, c))
            os.rename(os.path.join(src, c), os.path.join(dst, c))
        os.rmdir(src)
        continue
    if os.path.lexists(dst):
        sys.exit('exists ' + dst)
    if s == 'civ5-wt-noastar':
        subprocess.run(['git', '-C', ROOT, 'worktree', 'move', src, dst], check=True)
    else:
        os.rename(src, dst)
print('moved', len(moves))

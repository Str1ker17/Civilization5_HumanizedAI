import json, os, re, sys
src, tag, out = sys.argv[1], sys.argv[2], sys.argv[3]
last = None
with open(src, encoding='utf-8') as f:
    for line in f:
        if tag in line and "\"tool_result\"" in line:
            last = line
o = json.loads(last)
def texts(x):
    if isinstance(x, str):
        yield x
    elif isinstance(x, list):
        for y in x:
            yield from texts(y)
    elif isinstance(x, dict):
        for v in x.values():
            yield from texts(v)
body = None
for t in texts(o):
    if '<' + tag + '>' in t:
        body = t
        break
seg = body.split('<' + tag + '>', 1)[1].split('</' + tag + '>', 1)[0]
os.makedirs(out, exist_ok=False)
n = 0
for l in seg.strip().split('\n'):
    d = json.loads(l)
    with open(os.path.join(out, d['id'] + '.json'), 'w', encoding='utf-8') as g:
        json.dump(d, g, ensure_ascii=False)
    n += 1
print(n)

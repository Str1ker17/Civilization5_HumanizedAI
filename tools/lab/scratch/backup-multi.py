import json, os, sys
src, out, tags = sys.argv[1], sys.argv[2], sys.argv[3:]
lines = open(src, encoding='utf-8').read().splitlines()


def texts(x):
    if isinstance(x, str):
        yield x
    elif isinstance(x, list):
        for y in x:
            yield from texts(y)
    elif isinstance(x, dict):
        for v in x.values():
            yield from texts(v)


os.makedirs(out, exist_ok=False)
n = 0
for tag in tags:
    last = [l for l in lines if tag in l and '"tool_result"' in l][-1]
    body = next(t for t in texts(json.loads(last)) if '<' + tag + '>' in t)
    seg = body.split('<' + tag + '>', 1)[1].split('</' + tag + '>', 1)[0]
    for l in seg.strip().split('\n'):
        d = json.loads(l)
        json.dump(d, open(os.path.join(out, d['id'] + '.json'), 'w', encoding='utf-8'), ensure_ascii=False)
        n += 1
print(n)

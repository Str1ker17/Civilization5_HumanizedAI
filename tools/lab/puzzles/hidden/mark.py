import json, os, sys

src, dst, marks_path = sys.argv[1], sys.argv[2], sys.argv[3]
packs = [int(a) for a in sys.argv[4:]]
marks = json.load(open(marks_path))
MARK = '❗ '
for n in packs:
    name = 'index%d.json' % n
    idx = json.load(open(os.path.join(src, name)))
    hit = 0
    for it in idx:
        if it['id'] in marks and not it['title'].startswith(MARK):
            it['title'] = MARK + it['title']
            hit += 1
    json.dump(idx, open(os.path.join(dst, name), 'w'), ensure_ascii=False)
    print('%s: %d of %d marked' % (name, hit, len(idx)))

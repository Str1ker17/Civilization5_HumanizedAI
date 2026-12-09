import io, json, os, re, sqlite3, struct, sys
import numpy as np
from PIL import Image
import fpk

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
DB = os.environ.get('DBDIR', os.path.join(ROOT, 'runs', 'headless', 'db'))
GAME = os.environ.get('GAME', os.path.expanduser("~/snap/steam/common/.local/share/Steam/steamapps/common/Sid Meier's Civilization V"))
SIZE, PER_ROW = 64, 16


def text(ru, tag):
    t = ru.get(tag) or ''
    t = t.split('|')[0].replace('[NEWLINE]', '\n')
    t = re.sub(r'\[[^\]]*\]', '', t)
    return re.sub(r'[ \t]+', ' ', t).strip()


def dds_index():
    out = {}
    for base, _, files in os.walk(GAME):
        for f in files:
            p = os.path.join(base, f)
            if f.lower().endswith('.dds'):
                out.setdefault(f.lower(), ('file', p, 0, 0))
            elif f.lower().endswith('.fpk'):
                try:
                    _, items = fpk.entries(p)
                except SystemExit:
                    continue
                for name, size, offset in items:
                    out.setdefault(os.path.basename(name).lower(), ('fpk', p, offset, size))
    return out


def raw(hit):
    kind, p, off, size = hit
    with open(p, 'rb') as f:
        if kind == 'file':
            return f.read()
        f.seek(off)
        return f.read(size)


def unpack(packed, index):
    h, w = struct.unpack_from('<II', index, 12)
    ids = np.frombuffer(index[128:128 + w * h * 2], dtype=np.uint16).reshape(h, w)
    src = np.asarray(packed)
    per = src.shape[1] // 4
    out = np.zeros((h * 4, w * 4, 4), np.uint8)
    by, bx = ids // per * 4, ids % per * 4
    for y in range(4):
        for x in range(4):
            out[y::4, x::4] = src[by + y, bx + x]
    return Image.fromarray(out, 'RGBA')


def load(idx, name, cache):
    k = name.lower()
    if k in cache:
        return cache[k]
    hit = idx.get(k)
    img = None
    if hit:
        img = Image.open(io.BytesIO(raw(hit))).convert('RGBA')
        ihit = idx.get(k[:-4] + '-index.dds')
        if ihit:
            img = unpack(img, raw(ihit))
    cache[k] = img
    return img


if __name__ == '__main__':
    out_dir = sys.argv[1]
    gdb = sqlite3.connect(os.path.join(DB, 'Civ5DebugDatabase.db'))
    ldb = sqlite3.connect(os.path.join(DB, 'Localization-Merged.db'))
    ru = dict(ldb.execute("select Tag, Text from LocalizedText where Language = 'ru_RU'").fetchall())
    atlases = {}
    for atlas, size, fname, per in gdb.execute('select Atlas, IconSize, Filename, IconsPerRow from IconTextureAtlases'):
        atlases.setdefault(atlas, {})[int(size)] = (fname, int(per))
    idx = dds_index()
    cache = {}
    rows = gdb.execute('select Type, Description, Help, IconAtlas, PortraitIndex from UnitPromotions order by ID').fetchall()
    icons, meta, missing = [], {}, []
    for typ, desc, hlp, atlas, port in rows:
        sizes = atlases.get(atlas or '', {})
        icon = None
        for s in (64, 45, 32, 128, 256):
            if s in sizes:
                fname, per = sizes[s]
                img = load(idx, fname, cache)
                if img is None:
                    continue
                x, y = (port % per) * s, (port // per) * s
                if x + s <= img.width and y + s <= img.height:
                    icon = img.crop((x, y, x + s, y + s)).resize((SIZE, SIZE), Image.LANCZOS) if s != SIZE else img.crop((x, y, x + s, y + s))
                    break
        if icon is None:
            missing.append(typ)
            k = -1
        else:
            k = len(icons)
            icons.append(icon)
        meta[typ] = [text(ru, desc) or typ, text(ru, hlp), k]
    rows_n = (len(icons) + PER_ROW - 1) // PER_ROW
    sheet = Image.new('RGBA', (PER_ROW * SIZE, max(1, rows_n) * SIZE), (0, 0, 0, 0))
    for i, ic in enumerate(icons):
        sheet.paste(ic, ((i % PER_ROW) * SIZE, (i // PER_ROW) * SIZE))
    os.makedirs(out_dir, exist_ok=True)
    sheet.save(os.path.join(out_dir, 'promos.png'), optimize=True)
    json.dump({'size': SIZE, 'perRow': PER_ROW, 'promos': meta}, open(os.path.join(out_dir, 'promos.json'), 'w'), ensure_ascii=False, separators=(',', ':'))
    print('promos', len(meta), 'icons', len(icons), 'missing', len(missing), missing[:10])

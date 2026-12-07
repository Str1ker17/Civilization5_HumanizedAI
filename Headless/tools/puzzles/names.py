import json, os, re, sqlite3, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
DB = os.environ.get('DBDIR', os.path.join(ROOT, 'runs', 'headless', 'db'))
TABLES = [('unit', 'Units', 'Description'), ('imp', 'Improvements', 'Description'), ('feat', 'Features', 'Description'), ('ter', 'Terrains', 'Description'), ('civ', 'Civilizations', 'ShortDescription'), ('route', 'Routes', 'Description')]


def loc(ru, tag):
    t = ru.get(tag)
    if not t:
        return None
    t = re.sub(r'\[[^\]]*\]', '', t.split('|')[0]).strip()
    return t or None


if __name__ == '__main__':
    out_path = sys.argv[1]
    gdb = sqlite3.connect(os.path.join(DB, 'Civ5DebugDatabase.db'))
    ldb = sqlite3.connect(os.path.join(DB, 'Localization-Merged.db'))
    ru = dict(ldb.execute("select Tag, Text from LocalizedText where Language = 'ru_RU'").fetchall())
    out = {}
    for name, table, col in TABLES:
        out[name] = {typ: v for typ, key in gdb.execute('select Type, %s from %s' % (col, table)) for v in [loc(ru, key)] if v}
    json.dump(out, open(out_path, 'w'), ensure_ascii=False, separators=(',', ':'))
    print(out_path, {k: len(v) for k, v in out.items()})

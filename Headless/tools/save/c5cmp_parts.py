import sys, os, struct
sys.path.insert(0, os.path.dirname(__file__))
import c5s, c5head

def parts(path):
    d = open(path, 'rb').read()
    h = c5head.parse(d)
    s = c5s.find_body(d)
    head, comp, body, o = c5s.split(path)
    pre = d[h['pregame_at']:s - 4]
    return d, h, pre, body, comp


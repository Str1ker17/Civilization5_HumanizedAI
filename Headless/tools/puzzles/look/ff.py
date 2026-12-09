import base64, json, os, sys, time, urllib.request

WD = os.environ.get('WD', 'http://127.0.0.1:4444')
W, H = int(os.environ.get('W', 1600)), int(os.environ.get('H', 1000))
LOADWAIT = float(os.environ.get('LOADWAIT', 6))


def call(method, path, body=None, timeout=900):
    data = json.dumps(body).encode() if body is not None else None
    req = urllib.request.Request(WD + path, data=data, method=method, headers={'Content-Type': 'application/json'})
    try:
        with urllib.request.urlopen(req, timeout=timeout) as r:
            return json.loads(r.read())['value']
    except urllib.error.HTTPError as e:
        return {'error': json.loads(e.read()).get('value')}


url, out, exprs = sys.argv[1], sys.argv[2], sys.argv[3:]
caps = {'capabilities': {'alwaysMatch': {'browserName': 'firefox', 'moz:firefoxOptions': {'args': ['-headless', '--width=%d' % W, '--height=%d' % H], 'prefs': dict({'webgl.force-enabled': True}, **json.loads(os.environ.get('FFPREFS', '{}')))}}}}
s = call('POST', '/session', caps)
sid = s['sessionId']
try:
    call('POST', '/session/%s/window/rect' % sid, {'width': W, 'height': H})
    call('POST', '/session/%s/timeouts' % sid, {'script': 900000, 'pageLoad': 120000})
    call('POST', '/session/%s/url' % sid, {'url': url})
    time.sleep(LOADWAIT)
    for e in exprs:
        js = 'const done = arguments[arguments.length - 1]; try { Promise.resolve(eval(arguments[0])).then(v => done(typeof v === "string" ? v : JSON.stringify(v)), x => done("ERR " + x)); } catch (x) { done("ERR " + x); }'
        v = call('POST', '/session/%s/execute/async' % sid, {'script': js, 'args': [e]})
        print('eval', repr(v)[:4000])
    shot = call('POST' if False else 'GET', '/session/%s/screenshot' % sid)
    if isinstance(shot, str):
        open(out, 'wb').write(base64.b64decode(shot))
    else:
        print('screenshot failed', shot)
finally:
    call('DELETE', '/session/%s' % sid)

import base64, json, os, socket, struct, subprocess, sys, time, urllib.request

PORT = 9333


class WS:
    def __init__(self, url):
        host, rest = url[len('ws://'):].split('/', 1)
        h, p = host.split(':')
        self.s = socket.create_connection((h, int(p)))
        key = base64.b64encode(os.urandom(16)).decode()
        self.s.sendall(('GET /%s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n' % (rest, host, key)).encode())
        buf = b''
        while b'\r\n\r\n' not in buf:
            buf += self.s.recv(4096)
        self.rest = buf.split(b'\r\n\r\n', 1)[1]
        self.id = 0
        self.events = []

    def _recv(self, n):
        while len(self.rest) < n:
            chunk = self.s.recv(1 << 20)
            if not chunk:
                raise EOFError
            self.rest += chunk
        out, self.rest = self.rest[:n], self.rest[n:]
        return out

    def recv(self):
        data = b''
        while True:
            b0, b1 = self._recv(2)
            n = b1 & 0x7f
            if n == 126:
                n = struct.unpack('>H', self._recv(2))[0]
            elif n == 127:
                n = struct.unpack('>Q', self._recv(8))[0]
            data += self._recv(n)
            if b0 & 0x80:
                return json.loads(data)

    def send(self, method, params=None):
        self.id += 1
        msg = json.dumps({'id': self.id, 'method': method, 'params': params or {}}).encode()
        hdr = bytes([0x81])
        n = len(msg)
        if n < 126:
            hdr += bytes([0x80 | n])
        elif n < 65536:
            hdr += bytes([0x80 | 126]) + struct.pack('>H', n)
        else:
            hdr += bytes([0x80 | 127]) + struct.pack('>Q', n)
        mask = os.urandom(4)
        self.s.sendall(hdr + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(msg)))
        want = self.id
        while True:
            m = self.recv()
            if m.get('id') == want:
                return m.get('result', m)
            self.events.append(m)


def start(w, h):
    prof = os.path.expanduser('~/tmp/claude/civ5/work/3d/chrome-profile')
    os.makedirs(prof, exist_ok=True)
    args = ['/snap/bin/chromium', '--headless=new', '--remote-debugging-port=%d' % PORT, '--user-data-dir=' + prof, '--window-size=%d,%d' % (w, h),
            '--use-angle=' + os.environ.get('ANGLE', 'swiftshader'), '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--proxy-server=http://127.0.0.1:1080', '--proxy-bypass-list=127.0.0.1;localhost', 'about:blank']
    p = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    for _ in range(100):
        try:
            tabs = json.load(urllib.request.urlopen(urllib.request.Request('http://127.0.0.1:%d/json' % PORT), timeout=1))
            page = next(t for t in tabs if t['type'] == 'page')
            return p, WS(page['webSocketDebuggerUrl'])
        except Exception:
            time.sleep(.2)
    stop(p)
    raise RuntimeError('chromium did not start')


def stop(p):
    p.terminate()
    try:
        p.wait(20)
    except subprocess.TimeoutExpired:
        p.kill()
        p.wait()


def ev(ws, expr, wait=True):
    r = ws.send('Runtime.evaluate', {'expression': expr, 'awaitPromise': wait, 'returnByValue': True})
    return r.get('result', {}).get('value'), r.get('exceptionDetails')


if __name__ == '__main__':
    url, out = sys.argv[1], sys.argv[2]
    w, h = int(os.environ.get('W', 1500)), int(os.environ.get('H', 950))
    os.environ['no_proxy'] = '127.0.0.1,localhost'
    p, ws = start(w, h)
    try:
        ws.send('Runtime.enable')
        ws.send('Log.enable')
        ws.send('Network.enable')
        ws.send('Network.setCacheDisabled', {'cacheDisabled': True})
        ws.send('Page.enable')
        ws.send('Page.navigate', {'url': url})
        time.sleep(float(os.environ.get('LOADWAIT', 4)))
        for n, expr in enumerate(sys.argv[3:]):
            if expr.startswith('wheel:'):
                x, y, dy = map(float, expr[6:].split(','))
                ws.send('Input.dispatchMouseEvent', {'type': 'mouseMoved', 'x': x, 'y': y})
                ws.send('Input.dispatchMouseEvent', {'type': 'mouseWheel', 'x': x, 'y': y, 'deltaX': 0, 'deltaY': dy})
                print('wheel', x, y, dy)
                time.sleep(float(os.environ.get('STEPWAIT', 2)))
                continue
            if expr.startswith(('click:', 'move:', 'rclick:')):
                kind, xy = expr.split(':', 1)
                x, y = map(float, xy.split(','))
                ws.send('Input.dispatchMouseEvent', {'type': 'mouseMoved', 'x': x, 'y': y})
                if kind != 'move':
                    btn = 'right' if kind == 'rclick' else 'left'
                    ws.send('Input.dispatchMouseEvent', {'type': 'mousePressed', 'x': x, 'y': y, 'button': btn, 'clickCount': 1})
                    ws.send('Input.dispatchMouseEvent', {'type': 'mouseReleased', 'x': x, 'y': y, 'button': btn, 'clickCount': 1})
                print(kind, x, y)
                time.sleep(float(os.environ.get('STEPWAIT', 2)))
                continue
            val = ev(ws, expr)
            if isinstance(val[0], str) and val[0].startswith('data:image/png;base64,'):
                open(out + '.%d.png' % n, 'wb').write(base64.b64decode(val[0].split(',', 1)[1]))
                val = ('saved', val[1])
            print('eval', val)
            time.sleep(float(os.environ.get('STEPWAIT', 2)))
        shot = ws.send('Page.captureScreenshot', {'format': 'png'})
        open(out, 'wb').write(base64.b64decode(shot['data']))
        for m in ws.events:
            if m.get('method') in ('Runtime.exceptionThrown',):
                print('EXC', json.dumps(m['params']['exceptionDetails'])[:600])
            if m.get('method') == 'Log.entryAdded' and m['params']['entry']['level'] in ('error', 'warning'):
                print('LOG', m['params']['entry']['source'], m['params']['entry']['text'][:300])
            if m.get('method') == 'Runtime.consoleAPICalled' and m['params']['type'] in ('error', 'warning'):
                print('CONSOLE', m['params']['type'], json.dumps([a.get('value', a.get('description')) for a in m['params']['args']])[:400])
    finally:
        stop(p)

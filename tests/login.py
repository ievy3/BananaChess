#!/usr/bin/env python3
"""Signing in, start to end: the whole app (no window), the stand-in Lichess, and this script as the phone.
python3 -I tests/login.py [part...]   (WSL; the parts run at the same time, under a minute). SHOTS=<folder>: keeps pictures"""
import http.client, json, os, re, signal, socket, subprocess, sys, tempfile, threading, time, urllib.parse
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = re.search(r'^APP_ID=(\w+)', open(here + '/packaging/names.sh').read(), re.M)[1]

NET = f'127.{os.getpid() % 250 + 1}.'    # each run its own addresses: several may go at once

class Handheld:
    def __init__(self, name, ip, steps='', files={}, seconds=None, mode=''):
        self.name, self.ip, self.bad, self.n = name, ip, 0, 0
        self.t = tempfile.mkdtemp(); self.dir = f'{self.t}/{APP}'; os.mkdir(self.dir)
        for f, s in {'settings.conf': 'text=' + (os.environ.get('TEXT') or ('ko' if os.environ.get('SHOTS') else 'en')) + '\n', **files}.items(): open(f'{self.dir}/{f}', 'w').write(s)
        self.mock = subprocess.Popen([sys.executable, '-I', here + '/tests/mock_lichess.py'], stdout=subprocess.PIPE, text=True)
        self.port = int(self.mock.stdout.readline())
        if mode: self.lichess('/set?' + mode)
        self.address(ip); self.steps = steps; self.app = None; self.start()
    def start(self):
        self.runs = getattr(self, 'runs', 0) + 1
        open(self.t + '/script.txt', 'w').write('wait 300\n' + '\n'.join(f'for {self.t}/go{self.runs}-{i}\n{s}' for i, s in enumerate(self.steps.split('|'))) + '\nwait 86400000\n')
        self.n = 0
        shots = os.environ.get('SHOTS', self.t) + '/' + self.name; os.makedirs(shots, exist_ok=True)
        env = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', XDG_CONFIG_HOME=self.t, APP_TEST_API=f'http://127.0.0.1:{self.port}', APP_TEST_ADDRESS=self.t + '/address',
            APP_TEST_LOGIN=self.t + '/url', APP_SCRIPT=self.t + '/script.txt', APP_SHOTS=shots)
        self.app = subprocess.Popen(['bash', here + '/tools/wsl-run.sh', 'app'], env=env, stdout=open(self.t + '/out.txt', 'a'), stderr=subprocess.STDOUT)
    def stop(self):
        self.app.send_signal(signal.SIGTERM); self.check('ends', self.app.wait(15) == 0)
    def end(self):
        self.check('still runs', self.app.poll() is None)
        if self.app.poll() is None: self.stop()
        self.mock.kill()
        told = self.log() + open(self.t + '/out.txt').read()
        for secret in self.secrets: self.check('nothing secret in the log', secret not in told)
        self.check('no sanitizer', not re.search('ERROR: |runtime error|WARNING: Thread', told))
        if os.environ.get('SHOTS'):    # (what the panels had no room for)
            for l in sorted(set(re.findall('cut: .*', told))): print(self.name, l)
        if self.bad: print(f'--- {self.name}\n', told[-5000:])
        return self.bad
    secrets = ()
    def go(self): open(f'{self.t}/go{self.runs}-{self.n}', 'w'); self.n += 1    # the script's next step
    def address(self, a): open(self.t + '/new', 'w').write(a + '\n'); os.replace(self.t + '/new', self.t + '/address')
    def log(self): return open(self.dir + '/log.txt').read() if os.path.exists(self.dir + '/log.txt') else ''
    def file(self, f): return open(f'{self.dir}/{f}').read() if os.path.isfile(f'{self.dir}/{f}') else ''
    def check(self, what, ok):
        if not ok: print('FAILED ', self.name + ':', what); self.bad += 1
        self.checks = getattr(self, 'checks', 0) + 1; return ok
    def until(self, what, f, seconds=8):
        t = time.time()
        while time.time() - t < seconds:
            if f(): return self.check(what, True)
            time.sleep(.05)
        return self.check(what, False)
    def lichess(self, path):
        c = http.client.HTTPConnection('127.0.0.1', self.port, timeout=10); c.request('GET', path); return json.loads(c.getresponse().read())
    def state(self): return self.lichess('/state')
    def url(self, old=''):    # what the QR code says, once it's a new one
        self.until('a new code', lambda: os.path.exists(self.t + '/url') and open(self.t + '/url').read().strip() not in ('', old))
        return open(self.t + '/url').read().strip()

def get(url, method='GET', host=None, raw=None):
    u = urllib.parse.urlsplit(url)
    c = http.client.HTTPConnection(u.hostname, u.port, timeout=8)
    c.request(method, u.path + ('?' + u.query if u.query else ''), headers={'Host': host} if host else {})
    r = c.getresponse(); return r.status, r.getheader('Location'), r.read().decode()
def phone(url):    # as a browser goes, from page to page
    way = [url]
    while True:
        s, to, body = get(way[-1])
        if s != 303: return way, s, body
        way.append(to)
def closed(url):
    try: get(url); return False
    except OSError: return True

OPEN = 'press Start\nwait 100\npress Up\npress Up\npress Up\npress A'    # settings, its first tile

def whole(h):
    h.go(); u = h.url(); h.secrets = [u.rsplit('/', 1)[1], 'liu_code', 'lio_token']
    base = u.split('/')[2]
    h.check('address', re.fullmatch(r'http://127\.\d+\.1\.1:\d+/[2-9a-z]{8}', u))
    for bad in (u + 'x', u[:-1], f'http://{base}/', f'http://{base}/favicon.ico', u + '/cb?code=a&state=b', u + '/cb'): h.check('404 ' + bad[-12:], get(bad)[0] == 404)
    h.check("another site's name", get(u, host='evil.example:8090')[0] == 404)
    h.check('POST', get(u, 'POST')[0] == 405)
    h.go(); time.sleep(.3)
    s, to, _ = get(u); h.check('on to Lichess', s == 303 and '/oauth?' in to)
    h.go(); time.sleep(.3)
    s, back, _ = get(to); h.check('and back', s == 303 and back.startswith(u + '/cb?'))
    h.check('a look ahead uses nothing up', get(back, 'HEAD')[0] == 303 and 'exchange' not in h.state()['seen'])
    h.check('twice the same name', get(back + '&code=x')[0] == 400)
    s, done, _ = get(back); h.check('taken', s == 303 and done == u + '/done')
    s, _, body = get(done); h.check('the last page', s == 200 and '<h1>' in body and 'script' not in body)
    h.check('loaded again', get(back)[1] == done)
    h.until('signed in', lambda: 'name=SomeBody' in h.file('account.conf'))
    h.go(); time.sleep(.2)
    a = dict(l.split('=', 1) for l in h.file('account.conf').splitlines())
    h.check('what is kept', a['token'] in h.state()['tokens'] and a['id'] == 'somebody' and a['puzzles'] == 'yes' and abs(int(a['expires']) - time.time() - 31536000) < 30)
    h.check('one exchange', h.state()['seen'].count('exchange') == 1)
    h.until('the server closes', lambda: closed(u), 5)
    time.sleep(.3); h.go(); time.sleep(.5); h.stop()
    # another start: the account is there, and asked about once
    n = len(h.state()['seen']); h.steps = 'shot start|press Start\nwait 100\npress Up\npress Up\npress Up\npress A\nwait 100\nshot account\npress Up|press A\nwait 100\nshot sure|press A'; h.start()
    h.until('asked about', lambda: h.state()['seen'][n:] == ['account']); time.sleep(.3); h.go(); time.sleep(.3); h.go(); time.sleep(1); h.go(); time.sleep(.5)
    h.check('not signed out by one press', h.file('account.conf') and not h.state()['taken']); h.go()
    h.until('signed out', lambda: not h.file('account.conf')); h.check('taken back', h.state()['taken'] == [a['token']])
def refused(h):
    h.go(); u = h.url(); way, s, body = phone(u); h.check('the way', s == 200 and len(way) == 4)
    n = h.url(u); h.check('nothing kept', not h.file('account.conf') and h.state()['tokens'].keys() == {'lip_goodtoken', 'lip_puzzletoken', 'lip_widetoken'})
    h.go(); h.lichess('/set?oauth=access_denied'); way, s, body = phone(n); h.check('told so', s == 200 and (os.environ.get('TEXT') or 'Not signed in' in body or '로그인 안 함' in body))
    m = h.url(n); h.lichess('/set?'); phone(m); h.until('then it works', lambda: h.file('account.conf'))
def nameless(h):    # a token, but no name to it: taken back
    h.go(); phone(h.url()); h.until('taken back', lambda: len(h.state()['taken']) == 1, 10)
    h.check('asked three times', h.state()['seen'].count('account') == 3 and not h.file('account.conf'))
def called_off(h):
    h.go(); u = h.url(); phone(u); h.until('under way', lambda: 'exchange' in h.state()['seen']); h.go()
    h.until('taken back', lambda: len(h.state()['taken']) == 1, 10); h.check('nothing kept', not h.file('account.conf')); h.check('closed', closed(u))
def lid(h):    # shut while the token is on its way: it still arrives
    h.go(); u = h.url(); phone(u); h.until('under way', lambda: 'exchange' in h.state()['seen']); h.go(); time.sleep(.5); h.check('closed', closed(u))
    h.until('signed in', lambda: h.file('account.conf'), 10); h.check('kept', not h.state()['taken'])
def reopened(h):
    h.go(); u = h.url(); h.go(); time.sleep(.6); h.check('closed', closed(u)); h.go(); n = h.url(u); h.go(); m = h.url(n); h.check('new after a sleep', m != n)
    phone(m); h.until('signed in', lambda: h.file('account.conf'))
def moved(h):
    h.go(); u = h.url(); h.address(''); time.sleep(2.6); h.address(h.ip); time.sleep(2.6)
    h.check('none for a moment: the same code', open(h.t + '/url').read().strip() == u and get(u)[0] == 303)
    h.address(NET + '99.9'); n = h.url(u); h.check('another address', f'//{NET}99.9:' in n and closed(u)); phone(n); h.until('signed in', lambda: h.file('account.conf'))
def by_file(h):
    h.go(); time.sleep(.3); h.go(); time.sleep(.5); h.check('nothing asked without one', not h.state()['seen']); h.go(); time.sleep(.3)
    h.until('shown', lambda: 'shot nofile' in h.log()); shots = 1
    for token in ('lip_widetoken', 'lip_unknowntoken', 'no token at all'):
        open(h.dir + '/token.txt', 'w').write(token + '\r\n'); h.go(); h.until('shown', lambda: h.log().count('script: shot') > shots); shots += 1; h.check(token, not h.file('account.conf') and h.file('token.txt')); h.go(); time.sleep(.3)
    open(h.dir + '/token.txt', 'w').write('\ufefflip_goodtoken\r\n'); h.go()
    h.until('signed in', lambda: 'token=lip_goodtoken\n' in h.file('account.conf')); h.until('the file is gone', lambda: not os.path.exists(h.dir + '/token.txt'))
    h.check('no end, and no puzzles', 'expires=\npuzzles=no\n' in h.file('account.conf')); h.secrets = ['lip_goodtoken']
def at_start(h):    # the file is read by itself, and takes the old account's place
    h.until('signed in', lambda: 'token=lip_goodtoken\n' in h.file('account.conf')); h.until('the old one is taken back', lambda: 'revoke' in h.state()['seen'])
    h.until('the file is gone', lambda: not os.path.exists(h.dir + '/token.txt'))
def ended(h):    # Lichess doesn't know the token any more
    h.until('signed out', lambda: not h.file('account.conf'))
def not_ended(h):    # an error of another kind says nothing against it
    h.until('asked', lambda: 'account' in h.state()['seen']); time.sleep(.5); h.check('still there', 'lio_oldtoken' in h.file('account.conf'))
def unwritable(h):    # a card that takes nothing (here: a folder in the file's place)
    os.makedirs(h.dir + '/account.conf/x'); h.go(); phone(h.url()); h.until('signed in all the same', lambda: "can't be saved" in h.log()); time.sleep(3); h.go(); time.sleep(.3)
def lid_file(h):    # shut and opened while the file is asked about, which then fails: a new code
    open(h.dir + '/token.txt', 'w').write('lip_unknowntoken'); h.go(); u = h.url(); h.go(); h.until('under way', lambda: 'test' in h.state()['seen']); h.go(); time.sleep(.4); h.go(); h.url(u)
def file_off(h):    # called off: not read again by itself
    open(h.dir + '/token.txt', 'w').write('lip_goodtoken'); h.go(); h.url(); h.go(); h.until('under way', lambda: 'test' in h.state()['seen']); h.go(); time.sleep(33)
    h.check('stays off', not h.file('account.conf') and h.file('token.txt') and h.state()['seen'].count('test') == 1)
def again(h):    # signed in already: the new one takes the old one's place
    h.go(); phone(h.url()); h.until('the new one', lambda: 'lio_token' in h.file('account.conf')); h.until('the old one is taken back', lambda: 'revoke' in h.state()['seen'])
def offline(h):
    time.sleep(1); h.mock.kill(); h.go(); time.sleep(.5); h.go(); h.until('signed out here', lambda: not h.file('account.conf')); time.sleep(.3); h.go(); time.sleep(.3)

OLD = {'account.conf': 'token=lio_oldtoken\nid=old\nname=Old\nexpires=2000000000\n'}
OUT = 'press Start\nwait 100\npress Up\npress Up\npress Up\npress A\nwait 100\npress Up\npress A\nwait 200'
FILE = 'press A\nwait 700\nshot '
PARTS = {'whole': (whole, OPEN + '|shot qr|shot phone|shot in|shot home', {}, ''),
    'refused': (refused, OPEN + '|shot failed', {}, 'exchange=400'), 'nameless': (nameless, OPEN, {}, 'account=500'), 'called_off': (called_off, OPEN + '|press B', {}, 'slow=2'),
    'lid': (lid, OPEN + '|lid', {}, 'slow=2'), 'reopened': (reopened, OPEN + '|lid|open|wake', {}, ''), 'moved': (moved, OPEN, {}, ''),
    'by_file': (by_file, OPEN + '|' + FILE + 'nofile|wait 50|' + FILE + 'wide|wait 50|' + FILE + 'unknown|wait 50|' + FILE + 'none|wait 50|press A', {}, ''),
    'at_start': (at_start, '', {**OLD, 'token.txt': 'lip_goodtoken'}, 'old=1'), 'ended': (ended, '', OLD, ''), 'not_ended': (not_ended, '', OLD, 'account=403&old=1'),
    'unwritable': (unwritable, OPEN + '|shot unwritable', {}, ''), 'lid_file': (lid_file, OPEN + '|press A|lid|open', {}, 'slowtest=2'),
    'file_off': (file_off, OPEN + '|press A|press B', {}, 'slowtest=1'), 'again': (again, OUT[:-len('press A\nwait 200')] + 'press Right\npress A', {'account.conf': OLD['account.conf'].replace('lio_oldtoken', 'lip_goodtoken')}, ''),
    'offline': (offline, OUT + '|press A|shot offline', {'account.conf': OLD['account.conf'].replace('lio_oldtoken', 'lip_oldtoken')}, 'account=500')}

if __name__ == '__main__':
    results = {}
    def run(i, name):
        f, steps, files, mode = PARTS[name]
        h = Handheld(name, f'{NET}{i}.1', steps, files, mode=mode)
        try: f(h)
        except Exception as e: h.check(f'{type(e).__name__}: {e}', False)
        results[name] = h.end(); print(f'{name}: {h.checks} checks, {h.bad} failed')
    names = sys.argv[1:] or list(PARTS)
    ts = [threading.Thread(target=run, args=(i + 1, n)) for i, n in enumerate(names)]
    for t in ts: t.start(); time.sleep(.1)
    for t in ts: t.join()
    sys.exit(any(results.get(n, 1) for n in names))

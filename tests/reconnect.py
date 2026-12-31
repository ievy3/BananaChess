#!/usr/bin/env python3
"""Does TV come back by itself? Runs the whole app (no window) with the stand-in server and takes things away from it: the
server, the Wi-Fi's address, and the app's own time (a sleep). python3 -I tests/reconnect.py   (WSL, about 45 s)"""
import os, re, signal, socket, subprocess, sys, tempfile, time
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
app_id = re.search(r'^APP_ID=(\w+)', open(here + '/packaging/names.sh').read(), re.M)[1]
with socket.socket() as s: s.bind(('127.0.0.1', 0)); port = s.getsockname()[1]
mock = lambda: subprocess.Popen([sys.executable, '-I', here + '/tests/mock_lichess.py', str(port)], stdout=subprocess.DEVNULL)
bad = 0
with tempfile.TemporaryDirectory() as t:
    address, log = t + '/address', t + f'/{app_id}/log.txt'
    open(address, 'w').write('10.0.0.5\n')
    text = lambda: open(log).read() if os.path.exists(log) else ''
    server = mock(); time.sleep(.5)
    env = dict(os.environ, SDL_VIDEODRIVER='offscreen', SDL_AUDIODRIVER='dummy', XDG_CONFIG_HOME=t, APP_TEST_API=f'http://127.0.0.1:{port}', APP_TEST_ADDRESS=address, APP_SCRIPT=here + '/tests/scripts/watch.txt')
    app = subprocess.Popen(['bash', here + '/tools/wsl-run.sh', 'app'], env=env, stdout=open(t + '/out.txt', 'w'), stderr=subprocess.STDOUT)
    def expect(what, pattern, seconds, since=0):
        global bad
        t0 = time.time()
        while time.time() - t0 < seconds:
            if re.search(pattern, text()[since:]): print(f'ok      {what}: {time.time() - t0:.1f} s'); return
            time.sleep(.1)
        print('FAILED ', what); bad += 1
    OPEN = r'tv best: open, connection'
    try:
        expect('opens', OPEN, 10)
        time.sleep(1); at = len(text()); server.kill(); server.wait()
        expect('sees that the server is gone', r'tv best: (lost|the server closed it) after', 5, at)
        time.sleep(4); server = mock()
        expect('comes back once the server does', OPEN, 14, at)
        # the address goes and the connection dies with it, without a word; a new one is made when it's back
        at = len(text()); open(address, 'w').close()
        expect('sees that the address is gone', 'wifi: the address is gone', 5, at)
        time.sleep(2); open(address, 'w').write('10.0.0.5\n')
        expect('sees the address again', 'wifi: the address is back', 5, at)
        expect('comes back with the address', OPEN, 5, at)
        at = len(text()); app.send_signal(signal.SIGSTOP); time.sleep(3); app.send_signal(signal.SIGCONT)
        expect('wakes', r'\] wake', 3, at)
        expect('comes back after a sleep', OPEN, 5, at)
        # a sleep with the server away as it wakes: every second for the first 15
        at = len(text()); app.send_signal(signal.SIGSTOP); server.kill(); server.wait(); app.send_signal(signal.SIGCONT); time.sleep(6); server = mock()
        expect('comes back soon when the Wi-Fi is late after a sleep', OPEN, 3, at)
        app.send_signal(signal.SIGTERM); app.wait(10)
        print('ok      ends' if re.search(r'bye \(0 threads left\)', text()) else 'FAILED  ends cleanly'); bad += not re.search(r'bye \(0 threads left\)', text())
    finally:
        if app.poll() is None: app.kill()
        server.kill()
        if bad: print(text()[-6000:], open(t + '/out.txt').read()[-2000:])
sys.exit(bad > 0)

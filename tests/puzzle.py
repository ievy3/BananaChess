#!/usr/bin/env python3
"""Puzzles, today's and one after another: the whole app (no window) and the stand-in Lichess. python3 -I tests/puzzle.py [part...]   (WSL; the parts run
at the same time, some 15 s). tests/scripts/puzzle.txt is for its looks. SHOTS=<folder>: keeps pictures"""
import os, sys, threading, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import login
from login import NET
HOME, TRY, AGAIN, NEXT, HINT = 'tap 160 290\nwait 300', 'tap 560 360', 'tap 520 360', 'tap 600 360', 'press Y\nwait 500'
OPEN, BEGIN, FINE = HOME + '\ntap 160 420', HOME + '\ntap 470 420', 'puzzle: mOcK1, 1234'
tap = lambda a, b: f'tap {a % 8 * 60 + 30} {(7 - a // 8) * 60 + 30}\nwait 80\ntap {b % 8 * 60 + 30} {(7 - b // 8) * 60 + 30}'
at = lambda s: 'abcdefgh'.index(s[0]) + 8 * (int(s[1]) - 1)
turned = lambda m: ''.join('hgfedcba'['abcdefgh'.index(c)] if c.isalpha() else str(9 - int(c)) for c in m)    # (Black sits below)
move = lambda m: tap(at(m[:2]), at(m[2:]))

asked = lambda h: h.lichess('/count').get('puzzle', 0)
def solved(h):    # a wrong move first, and a tap while the answer is on its way; then once more without one
    h.go(); h.until('there', lambda: FINE in h.log()); time.sleep(1.3); h.go()
    h.until('solved', lambda: 'puzzle: solved, 1 wrong' in h.log(), 15); time.sleep(.6); h.go()
    h.until('once more', lambda: 'puzzle: solved, 0 wrong' in h.log(), 15); h.check('asked for once', asked(h) == 1)
def signed(h):    # nothing of the account's goes along
    h.go(); h.until('there', lambda: FINE in h.log()); h.check('without the token', h.lichess('/count').get('puzzle with a token', 0) == 0)
def refused(h):    # said, and asked for again by the button and by A
    h.go(); h.until('refused', lambda: 'puzzle: 503' in h.log()); time.sleep(.6); h.check('not over and over', asked(h) == 1); h.go(); h.until('the button', lambda: asked(h) == 2); time.sleep(.6)
    h.lichess('/set?'); h.go(); h.until('there', lambda: FINE in h.log())
def paused(h):    # 429: nothing more is asked for a minute, and one can leave
    h.go(); h.until('refused', lambda: 'puzzle: 429' in h.log()); time.sleep(.6); h.go(); time.sleep(1.5); h.check('rests', asked(h) == 1); h.go(); time.sleep(.5)
def odd(h): h.go(); h.until('said', lambda: "puzzle: can't be read" in h.log()); time.sleep(.6)
def offline(h):    # no Wi-Fi: not asked for; it comes by itself once there's one
    h.go(); h.until('said', lambda: 'shot offline' in h.log()); time.sleep(.3); h.check('not asked', asked(h) == 0); h.address(f'{NET}200.1'); h.until('by itself', lambda: FINE in h.log())
def moved(h):    # the Wi-Fi goes away while it's on its way and comes back: one answer counts
    h.go(); h.until('asked', lambda: asked(h) == 1); h.address(''); h.until('gone', lambda: 'the address is gone' in h.log()); h.lichess('/set?'); h.address(h.ip)
    h.until('there', lambda: FINE in h.log(), 12); time.sleep(3.5); h.check('once', h.log().count(FINE) == 1)
def left(h):    # gone before the answer: it's dropped
    h.go(); h.until('asked', lambda: asked(h) == 1); h.go(); time.sleep(2.5); h.check('dropped', FINE not in h.log())

here = lambda h, i, s=8: h.until(f'number {i}', lambda: f'puzzle: next{i}, ' in h.log(), s)
def after(h):    # one after another, as it's set: the next ones are asked for while one is left
    h.go(); here(h, 0); h.check('as chosen', h.lichess('/batches') == ['/api/puzzle/batch/fork?nb=5&difficulty=hardest']); time.sleep(1.3); h.go(); here(h, 1, 12); time.sleep(1.3); h.go(); here(h, 2); time.sleep(1.3)
    h.go(); h.until('three', lambda: h.log().count('puzzle: solved, 0 wrong') == 3); h.check('asked once so far', h.lichess('/count')['batch'] == 1); time.sleep(.6)
    h.go(); here(h, 3); h.until('more', lambda: h.lichess('/count')['batch'] == 2); time.sleep(.3); h.check('no more than that', h.lichess('/count')['batch'] == 2 and h.lichess('/count').get('puzzle with a token', 0) == 0)
def helped(h):    # the piece, then the solution by itself; a double tap doesn't do both
    h.go(); here(h, 0); time.sleep(1.3); h.go(); time.sleep(1); h.check('not solved by itself', 'solution shown' not in h.log())
    h.go(); h.until('shown', lambda: 'puzzle: solution shown' in h.log(), 12); time.sleep(.6); h.go(); here(h, 1)
def dry(h):    # Lichess refuses while there are some left: nothing is said till they run out
    h.go(); here(h, 0); h.lichess('/set?puzzle=503'); time.sleep(1.2)
    for i in range(1, 5): h.go(); h.until('shown', lambda: h.log().count('solution shown') == i, 12); time.sleep(.6); h.go(); here(h, i); time.sleep(1.2)
    h.go(); h.until('shown', lambda: h.log().count('solution shown') == 5, 12); time.sleep(.6); n = h.lichess('/count')['batch']; h.go(); h.until('asked', lambda: h.lichess('/count')['batch'] == n + 1); time.sleep(.6)
    h.lichess('/set?'); h.go(); here(h, 5)
def same(h):    # few of a kind: the ones before come again rather than none
    h.go(); here(h, 0); time.sleep(1.2)
    for i in range(1, 6): h.go(); h.until('shown', lambda: h.log().count('solution shown') == i, 12); time.sleep(.6); h.go(); h.until('another', lambda: h.log().count(', 100') >= i + 1); time.sleep(1.2)
def fromday(h):    # after today's the others
    h.go(); h.until('there', lambda: FINE in h.log()); time.sleep(1.2); h.go(); h.until('shown', lambda: 'solution shown' in h.log(), 12); time.sleep(.6); h.go(); here(h, 0)

LINE = [move('f3e5'), move('c4f7'), move('c3d5')]
ALL = '\nwait 1000\n'.join(LINE)
PARTS = {'solved': (solved, [OPEN, move('a2a3') + '\nwait 200\n' + move('f3e5') + '\nwait 1100\n' + LINE[0] + '\nwait 100\n' + move('a2a3') + '\nwait 1000\n' + LINE[1] + '\nwait 1000\n' + LINE[2], AGAIN + '\nwait 1300\n' + ALL], {}, ''),
    'signed': (signed, [OPEN], {'account.conf': 'token=lip_goodtoken\nid=somebody\nname=SomeBody\n'}, ''), 'refused': (refused, [OPEN + '\nwait 500\nshot refused', TRY, 'press A'], {}, 'puzzle=503'),
    'paused': (paused, [OPEN + '\nwait 500\nshot paused', TRY + '\nwait 500\nshot rests', 'press B\nwait 200\nshot home'], {}, 'puzzle=429'), 'odd': (odd, [OPEN + '\nwait 500\nshot odd'], {}, 'puzzle=odd'),
    'offline': (offline, [OPEN + '\nwait 300\nshot offline'], {}, ''), 'moved': (moved, [OPEN], {}, 'slow=3'), 'left': (left, [OPEN + '\nwait 200\nshot waiting', 'press B'], {}, 'slow=1.5'),
    'after': (after, [BEGIN, ALL + '\nwait 700\npress A', move('h5f7') + '\nwait 700\nshot next\n' + NEXT, move(turned('d8h4')) + '\nwait 300\nshot third', NEXT], {'settings.conf': 'text=en\npuzzle=4,4\n'}, ''),
    'helped': (helped, [BEGIN, 'tap 560 360\nwait 90\ntap 560 360\nwait 300\nshot hint', 'tap 560 360\nwait 2200\nshot showing', 'shot given\npress A'], {}, ''),
    'dry': (dry, [BEGIN] + [HINT + '\n' + HINT, NEXT] * 5 + [TRY], {}, ''), 'same': (same, [BEGIN] + [HINT + '\n' + HINT, NEXT] * 5, {}, 'puzzle=same'), 'fromday': (fromday, [OPEN, HINT + '\n' + HINT, NEXT], {}, '')}

if __name__ == '__main__':
    results = {}
    def run(i, name):
        f, steps, files, mode = PARTS[name]
        h = login.Handheld(name, '' if name == 'offline' else f'{NET}{i}.1', '|'.join(steps), files, mode=mode)
        try: f(h)
        except Exception as e: h.check(f'{type(e).__name__}: {e}', False)
        results[name] = (h.end(), h.checks)
    names = sys.argv[1:] or list(PARTS)
    ts = [threading.Thread(target=run, args=a) for a in enumerate(names)]
    for t in ts: t.start()
    for t in ts: t.join()
    for n, (bad, checks) in results.items(): print(f'{n}: {checks} checks, {bad} failed')
    sys.exit(any(b for b, _ in results.values()) or len(results) < len(names))

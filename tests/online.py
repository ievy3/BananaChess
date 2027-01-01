#!/usr/bin/env python3
"""Games against the computer, start to end: the whole app (no window) and the stand-in Lichess, which goes wrong in every way that's
known. python3 -I tests/online.py [part...]   (WSL; the parts run at the same time, half a minute). SHOTS=<folder>: keeps pictures"""
import importlib.util, os, signal, sys, threading, time
spec = importlib.util.spec_from_file_location('login', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'login.py'))
login = importlib.util.module_from_spec(spec); spec.loader.exec_module(login)
NET = f'127.{os.getpid() % 250 + 1}.'

def at(square, black=False):
    f, r = ord(square[0]) - 97, int(square[1]) - 1
    return f'tap {(7 - f if black else f) * 60 + 30} {(r if black else 7 - r) * 60 + 30}'
def mv(uci, black=False): return at(uci[:2], black) + '\n' + at(uci[2:4], black)
ACCOUNT = {'account.conf': 'token=lip_goodtoken\nid=somebody\nname=SomeBody\nexpires=\n'}
def conf(ai='3,0,0', more=''): return {**ACCOUNT, 'settings.conf': f'text={os.environ.get("TEXT") or ("ko" if os.environ.get("SHOTS") else "en")}\nai={ai}\n{more}'}
BEGIN = 'tap 470 120\nwait 300\ntap 320 420'  # (home, no game going on: against the computer, begin)
YES = 'wait 700\ntap 600 360'
BACK, RESIGN, MENU = 'tap 520 280', 'tap 600 280', 'tap 600 200'
FULL = 'e2e4 e7e5 f1c4 b8c6 d1h5 g8f6 h5f7'

class Hand(login.Handheld):
    secrets = ('lip_goodtoken',)
    def __init__(h, name, ip, steps, files, mode, make):
        h.make = make; super().__init__(name, ip, '|'.join(steps), files, mode=mode)
    def start(h):
        if h.make: h.lichess('/make?' + h.make); h.make = None
        super().start()
    def games(h): return h.lichess('/games')
    def game(h): g = h.games()['games']; return g[-1] if g else {'moves': [], 'status': '', 'requests': [], 'opened': 0, 'listening': 0}
    def moves(h, want, seconds=8):
        ok = h.until('moves: ' + want, lambda: ' '.join(h.game()['moves']) == want, seconds)
        if not ok: print('   there are:', h.game())
        time.sleep(.35); return ok    # (for the line to reach the app)
    def requests(h, *want): return h.check(f'asked for {h.game()["requests"]}, not {want}', tuple(h.game()['requests']) == want)

def whole(h):    # to the mate, and another one
    h.go(); h.until('a game', lambda: h.game()['listening']); h.check('as chosen', h.games()['made'] == ['level=3&color=white']); time.sleep(.4)
    for n in (2, 4, 6): h.go(); h.moves(' '.join(FULL.split()[:n]))
    h.go(); h.moves(FULL); h.requests('move/e2e4', 'move/f1c4', 'move/d1h5', 'move/h5f7')
    h.until('over', lambda: 'game: over, mate, 1, 7 half-moves' in h.log()); time.sleep(1.8); h.go(); h.until('shown', lambda: 'shot qr' in h.log()); time.sleep(.2)
    h.go(); h.until('another one', lambda: len(h.games()['games']) == 2 and h.game()['listening']); h.check('the first one is let go', not h.games()['games'][0]['listening'])
def black(h):    # the computer begins, the board is turned; dragged, and by the d-pad
    h.go(); h.until('a game', lambda: h.game()['listening']); h.moves('e2e4'); h.go(); h.moves('e2e4 e7e5 f1c4'); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6 d1h5')
    h.until('turned', lambda: 'shot black' in h.log())
def faults(h):    # every fault of a move's answer, one after another: each move is played once, whatever is said of it
    h.until('gone to by itself', lambda: h.game()['listening']); time.sleep(.4)
    line = 'e2e4 e7e5 f1c4 b8c6 d1h5 g8f6 h5f7'.split()
    for n in (2, 4, 6): h.go(); h.moves(' '.join(line[:n]), 14)
    h.go(); h.moves(' '.join(line), 14)
def lost(h): faults(h); h.requests('move/e2e4 lost', 'move/f1c4 gone', 'move/f1c4', 'move/d1h5 late', 'move/h5f7')
def broken(h): faults(h); h.requests('move/e2e4 500', 'move/e2e4 500', 'move/e2e4', 'move/f1c4 lost', 'move/f1c4', 'move/d1h5 500', 'move/d1h5', 'move/h5f7')
def refused(h):    # taken back on the board, and said
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(2); h.check('not sent again', h.game()['requests'] == ['move/e2e4 400'])
    h.go(); h.moves('e2e4 e7e5'); h.requests('move/e2e4 400', 'move/e2e4')
def deaf(h):    # "ok", but it never turns up: asked for the whole game after 5 s, and given up
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(4); h.check('waits', h.game()['opened'] == 1)
    h.until('looks', lambda: h.game()['opened'] == 2, 4); time.sleep(.6); h.go(); h.moves('e2e4 e7e5'); h.requests('move/e2e4 deaf', 'move/e2e4')
def cut(h):    # the stream closes, says nonsense, closes at once again and again
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5')
    h.lichess('/do?kick=1'); h.until('at once again', lambda: h.game()['opened'] == 2 and h.game()['listening'], 1); time.sleep(.3); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6')
    h.lichess('/do?junk=1'); h.until('told anew', lambda: h.game()['opened'] == 3 and h.game()['listening'], 7); time.sleep(.3)
    for _ in range(3): h.lichess('/do?kick=1'); time.sleep(.2)
    h.check('not over and over', h.game()['opened'] <= 5); h.until('back', lambda: h.game()['listening'], 6); time.sleep(.4); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6 d1h5 g8f6')
def quiet(h):    # not even a blank line
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.lichess('/set?hush=1'); h.until('seen after 20 s', lambda: h.game()['opened'] == 2, 24); h.lichess('/set'); time.sleep(.5); h.go(); h.moves('e2e4 e7e5')
def slept(h):    # with a move on its way
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(.5); h.app.send_signal(signal.SIGSTOP); time.sleep(3); h.app.send_signal(signal.SIGCONT)
    h.moves('e2e4 e7e5'); h.until('again', lambda: h.game()['opened'] >= 2); time.sleep(.6); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6')
    r = h.game()['requests']; h.check(f'played once: {r}', r.count('move/f1c4') == 1)
def woke(h):    # and with another address
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.address(''); h.until('gone', lambda: 'the address is gone' in h.log()); time.sleep(.5); h.address(h.ip); h.until('back', lambda: h.game()['opened'] == 2, 5); time.sleep(.5)
    h.go(); h.moves('e2e4 e7e5')
def hung(h):    # a move that nobody answers while the address changes: again at once, not when the old request gives up
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.until('asked', lambda: h.game()['requests']); h.address('127.250.99.9'); h.moves('e2e4 e7e5', 5); h.requests('move/e2e4 hang', 'move/e2e4')
def unsent(h):    # the same with moves back, twice: the first one is never heard of again
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5'); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6'); h.go(); h.until('asked', lambda: len(h.game()['requests']) == 3); h.address('127.250.99.9')
    h.until('told', lambda: h.game()['opened'] == 2 and h.game()['listening'], 5); time.sleep(.5); h.go(); h.moves('e2e4 e7e5'); time.sleep(1); h.moves('e2e4 e7e5')
def mash(h):    # A, again and again, as the game ends: no new one
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(.5); h.lichess('/do?end=resign&winner=white'); time.sleep(4.5); h.check('one game', len(h.games()['games']) == 1)
def older(h):    # an old game is told of while the new one is being made
    h.go(); h.until('the new one', lambda: len(h.games()['games']) == 2 and h.game()['listening'], 9); h.check('only that one', not h.games()['games'][0]['listening'])
def quits(h):    # right after a move
    h.until('told of', lambda: 'a game goes on' in h.log()); time.sleep(.2); h.go(); h.until('there', lambda: h.game()['listening']); time.sleep(.5); h.go(); h.until('gone', lambda: h.app.poll() is not None); h.check('sent', h.game()['moves'][:1] == ['e2e4']); h.steps = ''; h.start(); time.sleep(1)
def taken(h):    # back: ours and the computer's; from there on again; once more while it thinks; the first move of all can't be
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5'); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6'); h.go(); h.moves('e2e4 e7e5')
    h.lichess('/set?think=3'); h.go(); h.moves('e2e4 e7e5 f1c4'); h.go(); h.moves('e2e4 e7e5'); h.lichess('/set'); time.sleep(.4); h.go(); h.moves(''); time.sleep(.4); h.go(); time.sleep(2); h.check('nothing to take, and none twice', sum('takeback' in r for r in h.game()['requests']) == 3)
    h.go(); h.moves('e2e4 e7e5')
def given(h):    # called off, resigned, and No
    h.go(); h.until('a game', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.until('off', lambda: h.game()['status'] == 'aborted'); h.requests('abort'); time.sleep(2.5)
    h.go(); h.until('another', lambda: len(h.games()['games']) == 2 and h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5'); h.go(); time.sleep(1.6); h.check('No means no', h.game()['status'] == 'started')
    h.go(); h.until('resigned', lambda: h.game()['status'] == 'resign'); h.until('seen', lambda: 'over, resign, -1' in h.log())
def later(h):    # left, and gone on with from the first page; and after a restart
    h.go(); h.until('a game', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5'); h.go(); h.until('left', lambda: not h.game()['listening'], 7); time.sleep(.3)
    h.go(); h.until('there again', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6'); h.stop(); h.steps = 'tap 320 60'; h.start()
    time.sleep(2); h.check('not by itself', not h.game()['listening']); h.go(); h.until('gone on with', lambda: h.game()['listening']); h.check('one game', len(h.games()['games']) == 1)
def clocked(h):    # one with a clock: straight into it, once. Leaving asks; so does quitting
    h.until('by itself', lambda: h.game()['listening']); time.sleep(.5); h.go(); h.until('asked', lambda: 'script: leave' in h.log()); time.sleep(.4); h.check('still there', h.app.poll() is None and h.game()['listening'] == 1)
    h.go(); h.until('left', lambda: not h.game()['listening'], 7); time.sleep(1.5); h.check('not back by itself', not h.game()['listening']); h.go(); h.until('from the first page', lambda: h.game()['listening']); time.sleep(.4)
    h.lichess('/do?end=outoftime&winner=black'); h.until('over', lambda: 'over, outoftime, -1' in h.log()); time.sleep(1.8)
def ended(h):    # while a piece is held: nothing is sent, and the finger presses nothing on the next page
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(.3); h.lichess('/do?end=resign&winner=white'); h.until('over', lambda: 'over, resign, 1' in h.log()); time.sleep(1.8); h.go(); time.sleep(.5)
    h.requests(); h.check('one game', len(h.games()['games']) == 1)
def asked(h):    # "ask before each move": No, Yes, and an end while it's being asked
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); time.sleep(.8); h.requests(); h.go(); h.moves('e2e4 e7e5'); h.go(); time.sleep(.6)
    h.lichess('/do?end=resign&winner=white'); h.until('over', lambda: 'over, resign, 1' in h.log()); h.go(); time.sleep(.8); h.requests('move/e2e4')
def away(h):    # over while there was no Wi-Fi: the whole game is all that's sent, once
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.go(); h.moves('e2e4 e7e5'); h.address(''); h.until('gone', lambda: 'the address is gone' in h.log()); h.lichess('/do?end=outoftime&winner=black')
    time.sleep(.5); h.address(h.ip); h.until('over', lambda: 'over, outoftime, -1, 2' in h.log(), 6); n = h.game()['opened']; time.sleep(1.5); h.check('not asked for again', h.game()['opened'] == n)
def castled(h):
    line = 'e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 e1g1 g8f6'.split(); h.until('there', lambda: h.game()['listening']); time.sleep(.4)
    for n in (2, 4, 6, 8): h.go(); h.moves(' '.join(line[:n]))
def unanswered(h):    # the game is made, but nobody says so
    h.go(); h.until('found all the same', lambda: h.game()['listening']); h.check('one', len(h.games()['games']) == 1)
def notmade(h):
    h.go(); h.until('asked', lambda: h.games()['made']); time.sleep(.5); h.lichess('/set'); h.go(); h.until('then it works', lambda: h.game()['listening'])
def often(h):    # four in a minute, not more
    h.go(); h.until('asked', lambda: len(h.games()['made']) == 4); h.go(); time.sleep(.8); h.check('no fifth', len(h.games()['made']) == 4)
def signedout(h):    # the token is taken back elsewhere
    h.until('there', lambda: h.game()['listening']); time.sleep(.4); h.lichess('/do?forget=1&kick=1'); h.until('signed out', lambda: not h.file('account.conf')); time.sleep(.5); h.check('said once', h.log().count('no more') == 1)
def rival(h):    # another device takes the events away again and again
    h.until('three times', lambda: h.games()['events'] == 3, 14); time.sleep(3); h.check('and no more', h.games()['events'] == 3)
def strange(h):    # chess960
    h.until('there', lambda: 'game: can\'t be shown' in h.log()); h.until('let go', lambda: not h.game()['listening'], 4); h.go(); time.sleep(.3)
def several(h):
    h.until('told of', lambda: h.log().count('a game goes on') == 2); time.sleep(.2); h.go(); time.sleep(.3); h.go(); h.until('the chosen one', lambda: any(g['listening'] for g in h.games()['games']))
def tv(h):    # the events rest while TV is on, but not at once
    h.until('heard', lambda: h.games()['events'] == 1); h.go(); time.sleep(1); h.go(); time.sleep(1); h.check('the same connection', h.games()['events'] == 1)

# against somebody
SEEK = 'tap 160 120\nwait 300\nshot seek\ntap 320 420'  # (home: quick game, begin)
P = 'id=abcd1234&human=1&level=0&color=white&clock.limit=600&clock.increment=0'
def human(h): h.until('there', lambda: h.game()['listening']); time.sleep(.4)
def met(h):    # found, played to the mate, rated: what the rating did; and another one
    h.go(); h.until('asked for', lambda: h.games()['seeks'] == ['time=10&increment=0&rated=true&color=random']); h.until('a game', lambda: h.game()['listening']); time.sleep(.4)
    for n in (2, 4, 6): h.go(); h.moves(' '.join(FULL.split()[:n]))
    h.go(); h.moves(FULL); time.sleep(2.5); h.go(); h.until('another one', lambda: len(h.games()['games']) == 2 and h.game()['listening']); g = h.games(); h.check('one at a time', not g['twice'] and len(g['seeks']) == 2)
def rating(h):    # the event says nothing about the rating: the game is opened once more
    human(h); h.lichess('/do?end=resign&winner=white'); h.until('once more', lambda: h.game()['opened'] == 2, 6); time.sleep(.5); h.go(); time.sleep(.8); h.check('and not again', h.game()['opened'] == 2)
def called(h):    # called off and begun again, three times, at once: never two of them, never a 429
    for i in range(3): h.go(); h.until('looks', lambda: len(h.games()['seeks']) == i + 1 and h.games()['seeking'] == 1); time.sleep(.4)
    h.go(); h.until('off', lambda: not h.games()['seeking']); g = h.games(); h.check(f'none twice: {g["withdrawn"]}', not g['twice'] and g['withdrawn'] == 3)
def crossed(h):    # the game begins as it's called off, and TV is on by then
    h.go(); h.until('looks', lambda: h.games()['seeking'] == 1); time.sleep(.4); h.go(); h.until('taken there', lambda: h.game()['listening'])
def expired(h):    # nobody: said after 5 s and a look at the list
    h.go(); h.until('looks', lambda: h.games()['seeks']); h.until('not yet', lambda: not h.games()['seeking'], 4); time.sleep(6); h.go(); h.until('another try', lambda: len(h.games()['seeks']) == 2)
def dropped(h): expired(h); h.check('withdrawn', h.games()['withdrawn'] >= 1)
def untold(h):    # no event tells of it: the list does
    h.go(); h.until('found all the same', lambda: h.game()['listening'], 12)
def oldgame(h):    # one from before, just like the one that's looked for, is told of again meanwhile
    h.until('events', lambda: h.games()['events']); time.sleep(.5); h.go(); h.until('looks', lambda: h.games()['seeking']); h.until('the new one', lambda: len(h.games()['games']) == 2 and h.game()['listening']); h.check('not the old one', not h.games()['games'][0]['listening'])
def barred(h):
    h.go(); h.until('asked', lambda: h.games()['seeks']); time.sleep(.8); h.go(); time.sleep(.5); h.check('goes on', not h.game()['listening'])
def lidshut(h):
    h.go(); h.until('looks', lambda: h.games()['seeking']); time.sleep(.4); h.go(); h.until('off', lambda: not h.games()['seeking']); h.check('said so', h.games()['withdrawn'] == 1); time.sleep(.3); h.go(); time.sleep(.4)
def seekslept(h):    # the connection is dead, and Lichess may go on looking
    h.go(); h.until('looks', lambda: h.games()['seeking']); time.sleep(.4); h.address('127.250.99.8'); h.until('withdrawn', lambda: h.games()['withdrawn'] == 1 and not h.games()['seeking']); time.sleep(6); h.go(); h.until('again', lambda: len(h.games()['seeks']) == 2)
def seekquit(h):    # quitting tells Lichess
    h.go(); h.until('looks', lambda: h.games()['seeking']); time.sleep(.4); h.go(); h.until('gone', lambda: h.app.poll() is not None); h.check('withdrawn', h.games()['withdrawn'] == 1); h.steps = ''; h.start(); time.sleep(1)
def draws(h):    # offered: No, then a move is a no too, then Yes; by hand and from the menu
    human(h); h.go(); h.moves('e2e4 e7e5'); h.lichess('/do?offer=draw'); time.sleep(.6); h.go(); h.until('no', lambda: h.game()['requests'][-1] == 'draw/no'); time.sleep(.6); h.go(); time.sleep(.3)
    h.lichess('/do?offer=none'); h.lichess('/do?offer=draw'); time.sleep(.6); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6'); h.go(); time.sleep(.4); h.lichess('/do?offer=draw'); time.sleep(.6); h.go(); h.until('drawn', lambda: h.game()['status'] == 'draw'); h.requests('move/e2e4', 'draw/no', 'move/f1c4', 'draw/yes'); time.sleep(2.5); h.go(); time.sleep(.4)
def offers(h):    # ours: asked about, sent, and not again
    human(h); h.go(); h.moves('e2e4 e7e5'); h.go(); h.until('offered', lambda: h.game()['requests'][-1] == 'draw/yes'); time.sleep(.5); h.go(); time.sleep(1); h.requests('move/e2e4', 'draw/yes'); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6')
def backs(h):    # they want a move back: Yes with the buttons alone, then No by hand
    human(h); h.go(); h.moves('e2e4 e7e5'); h.lichess('/do?offer=back'); time.sleep(.6); h.go(); h.moves('e2e4'); h.moves('e2e4 e7e5'); h.lichess('/do?offer=back'); time.sleep(.6); h.go(); h.until('no', lambda: h.game()['requests'][-1] == 'takeback/no'); time.sleep(.4); h.go(); h.moves('e2e4 e7e5 f1c4 b8c6')
def left(h):    # gone, back, gone for good; the win is claimed
    human(h); h.go(); h.moves('e2e4'); h.lichess('/do?gone=3'); time.sleep(.5); h.go(); time.sleep(.5); h.lichess('/do?gone=no'); time.sleep(4); h.go(); time.sleep(.5); h.check('nothing sent', h.game()['requests'] == ['move/e2e4'])
    h.lichess('/do?gone=1'); time.sleep(2.6); h.go(); h.until('won', lambda: h.game()['status'] == 'timeout'); h.until('seen', lambda: 'over, timeout, 1' in h.log())
def early(h):    # Lichess says no to the claim; by the menu
    human(h); h.go(); h.moves('e2e4'); h.lichess('/do?gone=0'); h.lichess('/set?think=99&cmd=400'); time.sleep(.7); h.go(); h.until('asked', lambda: len(h.game()['requests']) == 2); time.sleep(.6); h.go(); time.sleep(.5); h.check('only once', len(h.game()['requests']) == 2)
def menued(h):    # an offer comes while the menu is open: A right then is for what was chosen, or for nothing
    human(h); h.go(); h.moves('e2e4 e7e5'); h.go(); time.sleep(.3); h.lichess('/do?offer=draw'); time.sleep(.15); h.go(); time.sleep(1); h.check('nothing sent', h.game()['requests'] == ['move/e2e4'])
    h.lichess('/do?offer=none'); h.go(); time.sleep(.6); h.lichess('/do?offer=draw'); time.sleep(.7); h.go(); time.sleep(1); h.check('nor from the last line', h.game()['requests'] == ['move/e2e4'] and h.game()['status'] == 'started')
def swapped(h):    # their offer in place of our own question has buttons that work; and one that takes another's place isn't agreed to by a tap meant for that
    human(h); h.go(); h.moves('e2e4 e7e5'); h.go(); time.sleep(.5); h.lichess('/do?offer=draw'); time.sleep(.7); h.go(); h.until('no', lambda: h.game()['requests'][-1] == 'draw/no'); time.sleep(.5)
    h.lichess('/do?offer=none'); h.lichess('/do?offer=back'); time.sleep(.6); h.lichess('/do?offer=draw'); h.go(); time.sleep(.8); h.check('not agreed to', h.game()['status'] == 'started' and h.game()['requests'] == ['move/e2e4', 'draw/no'])
def present(h):    # a draw is offered while we look back: a double tap on the way to the present isn't a yes
    human(h); h.go(); h.moves('e2e4 e7e5'); h.go(); time.sleep(.4); h.lichess('/do?offer=draw'); time.sleep(.7); h.go(); time.sleep(.8); h.requests('move/e2e4'); h.go(); h.until('drawn', lambda: h.game()['status'] == 'draw')
def twice(h):    # a double tap on Stop, or on A: neither another search nor another kind of game
    h.go(); h.until('looks', lambda: h.games()['seeking']); time.sleep(.6); h.go(); h.until('off', lambda: not h.games()['seeking']); time.sleep(.6); h.go(); h.until('again', lambda: h.games()['seeking']); time.sleep(.6); h.go(); h.until('off', lambda: not h.games()['seeking']); time.sleep(1)
    g = h.games(); h.check('two, both casual', len(g['seeks']) == 2 and all('rated=false' in s for s in g['seeks']) and not g['twice'])
def unheard(h):    # Lichess doesn't hear that it's called off: said again; the next search waits for that
    h.go(); h.until('looks', lambda: h.games()['seeking']); time.sleep(.6); h.go(); time.sleep(.6); h.go(); h.until('again', lambda: len(h.games()['seeks']) == 2 and h.games()['seeking'] == 1, 15); g = h.games(); h.check(f'after it was heard: {g["withdrawn"]}', g['withdrawn'] == 3 and not g['twice'])
def firstmove(h):
    human(h); h.go(); time.sleep(.5); h.go(); h.moves('e2e4 e7e5')

T = 'id=abcd1234&level=3&color=white&clock.limit=300&clock.increment=3'
M = [mv(FULL.split()[i]) for i in (0, 2, 4, 6)]
OPP, NOB, YESB = f'{MENU}\nwait 450', 'wait 100\ntap 520 360', 'wait 100\ntap 600 360'
HUMAN = {'met': (met, ['shot home\n' + SEEK + '\nwait 150\nshot looking', M[0], M[1], M[2], M[3], 'shot result\ntap 160 160'], conf(more='seek=0,1\n'), 'seek=1.5', ''), 'rating': (rating, ['shot rated'], conf(), 'nodiff=1', P + '&rated=true'),
    'called': (called, [SEEK, 'press B\nwait 450\npress A', 'press B\nwait 450\npress A', 'press B'], conf(), 'seek=never', ''), 'crossed': (crossed, [SEEK, 'press B\nwait 450\npress B\nwait 60\ntap 160 350'], conf(), 'seek=cross', ''),
    'expired': (expired, [SEEK, 'shot notfound\npress A'], conf(), 'seek=expire', ''), 'dropped': (dropped, [SEEK, 'press A'], conf(), 'seek=drop', ''), 'untold': (untold, [SEEK], conf(), 'seek=quiet', ''),
    'oldgame': (oldgame, ['press B\nwait 100\ntap 320 420' if 0 else 'tap 160 190\nwait 300\ntap 320 420'], conf(), 'seek=1', 'id=abcd1234&human=1&level=0&color=white&speed=rapid'), 'barred': (barred, [SEEK, 'shot barred'], conf(), 'seek=403', ''),
    'lidshut': (lidshut, [SEEK, 'lid', 'open\nwait 100\nshot lidshut'], conf(), 'seek=never', ''), 'seekslept': (seekslept, [SEEK, 'press A'], conf(), 'seek=never', ''), 'seekquit': (seekquit, [SEEK, 'quit'], conf(), 'seek=never', ''),
    'draws': (draws, [M[0], 'shot offered\n' + NOB, 'shot refused', M[1], f'press Start\nwait 450\nshot menu\npress B', f'press Start\nwait 450\nshot menuoffer\npress Up\npress A', 'shot drawn'], conf(), '', P),
    'offers': (offers, [M[0], f'{BACK}\nwait 100\nshot askdraw\n{YES}', f'shot sent\npress Y\nwait 700\npress A', M[1]], conf(), '', P), 'backs': (backs, [M[0], 'shot asked\npress Start\nwait 450\nshot menuback\npress Up\npress A', NOB, M[1]], conf(), '', P),
    'left': (left, [M[0], 'shot leaving', 'shot back\ntap 560 360', 'shot claim\ntap 560 360'], conf(), 'think=99', P), 'early': (early, [M[0], 'press Start\nwait 450\nshot menuclaim\npress Left\npress A', 'shot early\ntap 560 360'], conf(), 'think=99', P),
    'swapped': (swapped, [M[0], 'press Y', NOB, 'tap 600 360'], conf(), '', P), 'present': (present, [M[0], 'press L', 'tap 600 360\nwait 60\ntap 600 360', YESB], conf(), '', P),
    'twice': (twice, [SEEK, 'tap 420 300\nwait 60\ntap 420 300', 'press A', 'press A\nwait 60\npress A'], conf(), 'seek=never', ''), 'unheard': (unheard, [SEEK, 'press B', 'press A'], conf(), 'seek=never&undelete=2', ''),
    'menued': (menued, [M[0], 'press Start', 'press A', 'press B\nwait 450\ntap 600 200\nwait 450\npress Down\npress Down\npress Down', 'press A'], conf(), '', P), 'firstmove': (firstmove, ['shot first', M[0]], conf(), 'first=20', P)}
PARTS = {**HUMAN, 'whole': (whole, ['shot home|'.rstrip('|') + '\n' + BEGIN.replace('tap 320', 'shot setup\ntap 320'), 'shot begins\n' + M[0], 'shot second\n' + M[1], M[2], M[3], 'shot result\ntap 160 360\nwait 100\nshot qr', 'tap 160 160'], conf(), '', ''),
    'black': (black, [BEGIN, 'drag ' + at('e7', True)[4:] + ' ' + at('e5', True)[4:], 'press Up\npress A\npress Up\nshot black\n' + mv('b8c6', True)], conf('1,0,2'), '', ''),
    'lost': (lost, M, conf(), 'move=lost.gone..late', T), 'broken': (broken, M, conf(), 'move=500.500..lost..500', T),
    'refused': (refused, [M[0] + '\nwait 1700\nshot refused', M[0]], conf(), 'move=400', T), 'deaf': (deaf, [M[0], M[0]], conf(), 'move=deaf', T), 'cut': (cut, M, conf(), '', T), 'quiet': (quiet, M, conf(), '', T),
    'slept': (slept, M, conf(), 'move=slow', T), 'woke': (woke, M, conf(), '', T),
    'hung': (hung, M, conf(), 'move=hang', T), 'unsent': (unsent, [M[0], M[1], f'{BACK}\n{YES}', f'{BACK}\n{YES}'], conf(), 'cmd=hang', T),
    'mash': (mash, ['press A\nwait 70\n' * 45], conf(), '', T), 'older': (older, [BEGIN], conf('5,1,0'), 'late=2.4&create=slow', T), 'quits': (quits, ['tap 320 60', M[0] + '\nquit'], conf(), '', 'id=abcd1234&level=3&color=white'),
    'taken': (taken, [M[0], M[1], f'{BACK}\nwait 100\nshot askback\n{YES}', M[1], f'press Y\nwait 700\npress A', f'{BACK}\n{YES}', f'{BACK}\n{YES}\npress Y\nwait 700\npress A', M[0]], conf(), 'cmd=lost', T),
    'given': (given, [BEGIN, f'{RESIGN}\n{YES}', 'tap 160 160', M[0], f'{RESIGN}\nwait 700\ntap 520 360', f'{RESIGN}\n{YES}'], conf(), '', ''),
    'later': (later, [BEGIN, M[0], f'{MENU}\nwait 450\nshot menu\ntap 160 420', 'shot goeson\ntap 320 60', M[1]], conf(), '', ''),
    'clocked': (clocked, ['shot clocks\npress Select\nwait 100\nshot big\nleave\nwait 100\nshot quit', f'{MENU}\nwait 700\ntap 160 420\n{YES}', 'tap 320 60'], conf(), '', T + '&moves=e2e4.e7e5&left=15000'),
    'ended': (ended, ['down 270 390\nmove 270 300\nmove 160 200\nwait 100\nshot held', 'up 160 160\nwait 200\nshot won'], conf(), '', T), 'unanswered': (unanswered, [BEGIN], conf(), 'create=lost', ''),
    'asked': (asked, [M[0] + '\nwait 450\nshot asked\ntap 520 360', M[0] + '\n' + YES, M[1], 'wait 700\npress A'], conf(more='confirm=on\n'), '', T), 'away': (away, [M[0]], conf(), '', T),
    'castled': (castled, [mv(m) for m in ('e2e4', 'g1f3', 'f1c4', 'e1g1')], conf(), 'line=e2e4.e7e5.g1f3.b8c6.f1c4.f8c5.e1g1.g8f6', T),
    'notmade': (notmade, [BEGIN + '\nwait 300\nshot notmade', 'tap 320 420'], conf(), 'create=400', ''), 'often': (often, ['tap 470 120\nwait 300' + '\ntap 320 420\nwait 300' * 4 + '\nshot often', 'tap 320 420'], conf(), 'create=400', ''),
    'signedout': (signedout, [], conf(), '', T), 'rival': (rival, [], conf(), 'rival=1', ''), 'strange': (strange, ['shot strange'], conf(), 'variant=chess960', T),
    'several': (several, ['tap 320 60\nwait 200\nshot several', 'press Right\npress A'], conf(), '', 'level=3&color=white'), 'tv': (tv, ['tap 160 410', 'press B'], conf(), '', '')}

if __name__ == '__main__':
    results = {}
    def run(i, name):
        f, steps, files, mode, make = PARTS[name]
        h = Hand(name, f'{NET}{i}.1', steps, files, mode, make)
        if name == 'several': h.lichess('/make?level=5&color=black')
        try: f(h)
        except Exception as e: h.check(f'{type(e).__name__}: {e}', False)
        results[name] = (h.end(), h.checks)
    names = sys.argv[1:] or list(PARTS)
    ts = [threading.Thread(target=run, args=a) for a in enumerate(names)]
    for i in range(0, len(ts), 12):    # (a dozen at a time: each is a whole app)
        for t in ts[i:i + 12]: t.start()
        for t in ts[i:i + 12]: t.join()
    for n, (bad, checks) in results.items(): print(f'{n}: {checks} checks, {bad} failed')
    sys.exit(any(b for b, _ in results.values()) or len(results) < len(names))

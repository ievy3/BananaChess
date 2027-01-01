#!/usr/bin/env python3
"""A stand-in for Lichess on this computer: python3 -I tests/mock_lichess.py [port] (0: any free one; it prints it).
/api/tv/<channel>/feed plays a short game over and over. Other channels go wrong on purpose:
  drop    closes after 4 lines        cut     breaks off in the middle of a chunk     quiet  one line, then nothing
  blank   one line, then only blank lines   mute   takes the request and never answers     endless  a line without an end
  400 401 403 404 429 500 503   answers with that       moved   a redirect       empty  a 200 that says nothing for 3 s and ends
/count gives how often each was asked for.
Signing in: /oauth allows it at once and sends the phone back; /api/token, /api/token/test, /api/account and DELETE /api/token as
Lichess answers them. Games against the computer: /api/challenge/ai, /api/board/game/..., /api/stream/event, by class Game below; /games tells what became of
them, /do?kick=1 closes their streams, /do?end=resign&winner=black ends them. /set?exchange=400&account=500&slow=3&oauth=access_denied makes them go wrong; /state tells what they hold."""
import re, base64, collections, hashlib, http.server, json, queue, random, sys, threading, time, urllib.parse
SIGN = {'codes': {}, 'tokens': {'lip_goodtoken': {'scopes': 'board:play', 'expires': None}, 'lip_puzzletoken': {'scopes': 'board:play,puzzle:read,puzzle:write', 'expires': None}, 'lip_widetoken': {'scopes': 'board:play,email:read', 'expires': None}}, 'taken': [], 'seen': []}
MODE = {}
DRIPS = []

GAME = [('rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2', 'e7e5'), ('rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2', 'g1f3'),
    ('r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3', 'b8c6'), ('r1bqkbnr/pppp1ppp/2n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3', 'f1b5'),
    ('r1bqkb1r/pppp1ppp/2n2n2/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4', 'g8f6'), ('r1bqkb1r/pppp1ppp/2n2n2/1B2p3/4P3/5N2/PPPP1PPP/RNBQ1RK1 b kq - 5 4', 'e1h1')]
count = collections.Counter()
# (five moves to a mate: f3e5 h5d1 c4f7 e8e7 c3d5; the queen taken on the first isn't what counts)
PUZZLE = {'game': {'id': 'puzzgame', 'pgn': 'e4 e5 Nf3 Nc6 Bc4 d6 Nc3 Bg4 h3 Bh5'}, 'puzzle': {'id': 'mOcK1', 'rating': 1234, 'plays': 5678, 'solution': ['f3e5', 'h5d1', 'c4f7', 'e8e7', 'c3d5'],
    'themes': ['mateIn3'], 'initialPly': 9, 'lastMove': 'g4h5', 'fen': 'r2qkbnr/ppp2ppp/2np4/4p2b/2B1P3/2N2N1P/PPPP1PP1/R1BQK2R w KQkq - 1 6'}}

def featured(n):
    # (its seconds are wrong for one of the two, as Lichess's are)
    return {'t': 'featured', 'd': {'id': f'game{n:04}', 'orientation': 'black' if n % 2 else 'white', 'players': [
        {'color': 'white', 'user': {'name': 'AVeryLongPlayerName20', 'title': 'WGM', 'id': 'x'}, 'rating': 2874, 'seconds': 75},
        {'color': 'black', 'ai': 7, 'seconds': 75} if n % 2 else {'color': 'black', 'user': {'name': 'guest', 'id': 'guest'}, 'rating': 2650, 'seconds': 75}],
        'fen': 'rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1'}}
def moves():
    for i, (fen, lm) in enumerate(GAME): yield {'t': 'fen', 'd': {'fen': fen, 'lm': lm, 'wc': 75 - i, 'bc': 24 - i}}

SEEK = {'open': [], 'made': [], 'withdrawn': 0, 'twice': 0}
BATCHES = []
# (the account's puzzle rating; what was told of which puzzle: the first time counts, 8 up or down. MODE told=<status>: refused; told=lost: taken, but no answer)
RATING = {'now': 1500, 'rounds': {}, 'posts': []}
glicko = lambda: {'rating': RATING['now'] + .2, 'deviation': 80.1, 'provisional': True}
def another(i):    # (by turns a long one, one for White and one for Black, both mates; ?puzzle=same: the same ones again)
    if MODE.get('puzzle') != 'same': i = count['made']; count['made'] += 1
    pgn, ply, line = (PUZZLE['game']['pgn'], 9, PUZZLE['puzzle']['solution']) if i % 3 == 0 else ('e4 e5 Bc4 Nc6 Qh5 Nf6', 5, ['h5f7']) if i % 3 == 1 else ('f3 e5 g4', 2, ['d8h4'])
    return {'game': {'pgn': pgn}, 'puzzle': {'id': f'next{i}', 'rating': 1000 + i, 'plays': 9, 'solution': line, 'themes': [], 'initialPly': ply}}
class Game:
    """One against the computer. There are no rules here: both sides play a line that's known before (/set?line=...), and any other move is
    refused. MODE: think (s before the computer moves), move=<faults for the coming move requests, one each, with dots between them>,
    cmd=<one for the next of the others>:
      lost     played, but the connection breaks before the answer     gone  not played, and the connection breaks     500  429  400  refused so
      late     the answer comes a second after the stream has told it  deaf  "ok", but it isn't played                slow  2 s, then as usual
      hang     not played, and nothing comes at all
    With "human" in the form: against somebody. /do?offer=draw|back|none: what they want; /do?gone=<s till the win can be claimed>, gone=no;
    first=<s> in MODE: the first move's limit. Looking for one, /api/board/seek, MODE seek=<s till a game begins>, or: never; expire (closed
    after 1 s); drop (cut off after 1 s); cross (the game begins just as it's called off); quiet (a game, but no event tells it) and a status"""
    LINE = 'e2e4 e7e5 f1c4 b8c6 d1h5 g8f6 h5f7'  # (mate)
    all, lock, listeners, seen = {}, threading.RLock(), [], []
    def __init__(g, form, id=None, moves=''):
        g.id = id or ''.join(random.choice('abcdefghijkmnopqrstuvwxyzABCDEFGH23456789') for _ in range(8)); g.white = form.get('color', 'random') != 'black'; g.level = int(form['level'])
        g.initial = int(form['clock.limit']) * 1000 if 'clock.limit' in form else 0; g.inc = int(form.get('clock.increment', 0)) * 1000
        g.line = MODE.get('line', Game.LINE).replace('.', ' ').split(); g.moves = moves.split(); g.status, g.winner, g.streams, g.requests = 'started', None, [], []
        g.time = [g.initial, g.initial]; g.at = time.time(); g.runs = len(g.moves) > 1; g.opened = 0; g.human = 'human' in form; g.rated = form.get('rated') == 'true'; g.want = {'draw': [False, False], 'back': [False, False]}; g.gone = None; g.source = form.get('source', 'lobby' if g.human else 'ai')
        g.quiet = 'quiet' in form; g.speed = form.get('speed') or ('rapid' if g.human else 'blitz' if g.initial else 'correspondence')
        Game.all[g.id] = g; g.quiet or Game.tell(g, 'gameStart'); g.think()
    mine = property(lambda g: (len(g.moves) % 2 == 0) == g.white)
    def about(g):
        return {'fullId': g.id + 'abcd', 'gameId': g.id, 'id': g.id, 'fen': 'rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1' if not g.moves else 'rnbqkbnr/pppp1ppp/8/4p3/4P3/8/PPPP1PPP/RNBQKBNR w KQkq - 0 2',
            'color': 'white' if g.white else 'black', 'lastMove': g.moves[-1] if g.moves else '', 'source': g.source, 'status': {'id': 20, 'name': g.status}, 'variant': {'key': 'standard', 'name': 'Standard'}, 'speed': g.speed,
            'rated': g.rated, 'opponent': {'id': 'other', 'username': 'OtherOne', 'rating': 1490} if g.human else {'id': None, 'username': 'Stockfish', 'ai': g.level}, **({'ratingDiff': 7} if g.rated and g.status != 'started' and 'nodiff' not in MODE else {}), 'isMyTurn': g.mine, **({'secondsLeft': g.initial // 1000} if g.initial else {}), 'compat': {'bot': False, 'board': True}}
    def tell(g, type):
        for q in Game.listeners: q.put({'type': type, 'game': g.about()})
    def left(g):
        t = list(g.time)
        if g.runs and g.initial and g.status == 'started': t[len(g.moves) % 2] -= int((time.time() - g.at) * 1000)
        return t
    def state(g):
        w, b = g.left() if g.initial else (2147483647, 2147483647)
        return {'type': 'gameState', 'moves': ' '.join(g.moves), 'wtime': max(0, w), 'btime': max(0, b), 'winc': g.inc, 'binc': g.inc, 'status': g.status, **({'winner': g.winner} if g.winner else {}),
            **{k: True for k, on in zip(('wdraw', 'bdraw', 'wtakeback', 'btakeback'), g.want['draw'] + g.want['back']) if on},
            **({'expiration': {'idleMillis': int((time.time() - g.at) * 1000), 'millisToMove': int(MODE['first']) * 1000}} if 'first' in MODE and len(g.moves) < 2 and g.status == 'started' else {})}
    def full(g):
        me = {'id': 'somebody', 'name': 'SomeBody', 'title': None, 'rating': 1512, 'provisional': True}; ai = {'id': 'other', 'name': 'OtherOne', 'title': None, 'rating': 1490} if g.human else {'aiLevel': g.level}
        if g.rated and g.status != 'started': me['ratingDiff'] = 7
        return {'id': g.id, 'variant': {'key': MODE.get('variant', 'standard'), 'name': 'Standard', 'short': 'Std'}, 'speed': 'blitz', 'perf': {'name': 'Blitz'}, 'rated': g.rated, 'createdAt': 1796185037532, 'white': me if g.white else ai, 'black': ai if g.white else me,
            'initialFen': 'startpos', **({'clock': {'initial': g.initial, 'increment': g.inc}} if g.initial else {}), 'type': 'gameFull', 'state': g.state()}
    def push(g, *more):
        for q in g.streams:
            q.put(g.state())
            for m in more: q.put(m)
    def play(g, m):
        side = len(g.moves) % 2; g.want['draw'][1 - side] = g.want['back'][1 - side] = False; g.time = g.left(); g.moves.append(m); g.at = time.time()
        if g.runs: g.time[side] += g.inc
        g.runs = g.runs or len(g.moves) > 1
        if g.moves == g.line: g.end('mate', 'black' if side else 'white')
        else: g.push(); g.think()
    def think(g):
        if g.status != 'started' or g.mine or len(g.moves) >= len(g.line): return
        n = len(g.moves)
        def go():
            time.sleep(float(MODE.get('think', .1)))
            with Game.lock:
                if g.status == 'started' and len(g.moves) == n: g.play(g.line[n])
        threading.Thread(target=go, daemon=True).start()
    def end(g, status, winner=None): g.time = g.left(); g.status, g.winner = status, winner; g.push(None); g.tell('gameFinish')
    def kick(g):
        for q in g.streams: q.put(None)

class H(http.server.BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *a): pass
    def answer(self, code, body, kind='application/json', extra=()):
        b = body.encode()
        self.send_response(code)
        for k, v in (('Content-Type', kind), ('Content-Length', str(len(b))), *extra): self.send_header(k, v)
        self.end_headers(); self.wfile.write(b)
    def chunk(self, b): self.wfile.write(b'%x\r\n%s\r\n' % (len(b), b)); self.wfile.flush()
    def say(self, o): self.chunk(json.dumps(o, separators=(',', ':')).encode() + b'\n')
    def puzzles(self, what):    # (a token that doesn't allow them gets nothing, where none at all would)
        t = self.bearer()
        if not t: self.answer(401, '{"error":"No such token"}')
        elif f'puzzle:{what}' not in t['scopes']: self.answer(403, '{"error":"Missing scope: puzzle:%s"}' % what)
        else: return True
    def bearer(self): return SIGN['tokens'].get((self.headers.get('Authorization') or '').replace('Bearer ', ''))
    def stream(self, first, listeners, beat=1):
        q = queue.Queue()
        with Game.lock: rows = first(); listeners.append(q)
        try:
            self.send_response(200); self.send_header('Content-Type', 'application/x-ndjson'); self.send_header('Transfer-Encoding', 'chunked'); self.end_headers(); self.wfile.flush()
            for r in rows: self.say(r)
            while True:
                try: r = q.get(timeout=beat)
                except queue.Empty:
                    if 'hush' not in MODE: self.chunk(b'\n')
                    continue
                if r is None: break
                if isinstance(r, bytes): self.chunk(r)
                else: self.say(r)
            self.wfile.write(b'0\r\n\r\n')
        except (BrokenPipeError, ConnectionResetError): self.close_connection = True
        finally:
            with Game.lock: listeners.remove(q)
    def game(self, w, form):  # POST /api/board/game/<id>/<what>[/<how>]
        g = Game.all.get(w[3]); what = w[4]
        if not g: return self.answer(404, '{"error":"No such game"}')
        fault = None
        if what == 'move' and MODE.get('move'): fault, _, MODE['move'] = MODE['move'].partition('.')
        if what != 'move' and MODE.get('cmd'): fault = MODE.pop('cmd')
        g.requests.append('/'.join(w[4:]) + (f' {fault}' if fault else ''))
        def cut(): self.close_connection = True; self.connection.shutdown(2)
        if fault == 'gone': return cut()
        if fault == 'deaf': return self.answer(200, '{"ok":true}')
        if fault and fault.isdigit(): return self.answer(int(fault), json.dumps({'error': f'this is a {fault}'}))
        if fault == 'slow': time.sleep(2)
        if fault == 'hang': time.sleep(12); return cut()
        with Game.lock:
            if what == 'move':
                if g.status != 'started' or not g.mine: return self.answer(400, '{"error":"Not your turn, or game already over"}')
                if len(g.moves) >= len(g.line) or w[5] != g.line[len(g.moves)]: return self.answer(400, '{"error":"Illegal move on purpose"}')
                g.play(w[5])
            elif g.human and what in ('draw', 'takeback'):
                k, us = ('draw', 'back')[what == 'takeback'], 0 if g.white else 1; w5, theirs = w[5] == 'yes', g.want[k][1 - us]
                if not w5: g.want[k][1 - us] = False; k == 'back' and g.push()    # (a refused draw isn't told)
                elif theirs and k == 'draw': g.end('draw')
                elif theirs: g.want[k][1 - us] = False; n = 1 if g.mine else 2; g.time = g.left(); g.at = time.time(); del g.moves[-n:]; g.push(); g.think()
                elif k == 'draw' and len(g.moves) > 1: g.want[k][us] = True; g.push()
            elif what == 'claim-victory':
                if g.gone is None or g.mine or time.time() < g.gone: return self.answer(400, '{"error":"This is not the time to claim victory"}')
                g.end('timeout', 'white' if g.white else 'black')
            elif what == 'takeback':
                if len(g.moves) > 1: g.time = g.left(); g.at = time.time(); del g.moves[-2 if g.mine else -1:]; g.push()
            elif what in ('resign', 'abort'):
                if what == 'abort' and len(g.moves) > 1: return self.answer(400, '{"error":"This game can no longer be aborted"}')
                g.end('aborted' if len(g.moves) < 2 else 'resign', None if len(g.moves) < 2 else 'black' if g.white else 'white')
            else: return self.answer(404, '{"error":"No such command"}')
        if fault == 'lost': return cut()
        if fault == 'late': time.sleep(1)
        self.answer(200, '{"ok":true}')
    def seek(self, form):  # POST /api/board/seek
        how = MODE.get('seek', '.5'); SEEK['made'].append(form)
        if how.isdigit() and int(how) >= 400: return self.answer(int(how), '{"error":"No seeking on purpose"}')
        if SEEK['open']: SEEK['twice'] += 1; return self.answer(429, '{"error":"Please only run 1 request(s) at a time"}')
        q = queue.Queue(); SEEK['open'].append(q); f = dict(urllib.parse.parse_qsl(form))
        def pair(**more):
            with Game.lock: Game({'human': '1', 'level': '0', 'color': MODE.get('side', 'white'), 'rated': f['rated'], 'speed': 'rapid' if int(f['time']) * 60 + 40 * int(f['increment']) < 1500 else 'classical', 'clock.limit': int(f['time']) * 60, 'clock.increment': f['increment'], **more}, None)
        try:
            self.send_response(200); self.send_header('Content-Type', 'application/x-ndjson'); self.send_header('Transfer-Encoding', 'chunked'); self.end_headers(); self.wfile.flush()
            wait = {'never': 999, 'expire': 1, 'drop': 1, 'cross': 999, 'quiet': 1}.get(how) or float(how); t = time.time()
            while time.time() < t + wait:
                try: q.get(timeout=min(1, max(.01, t + wait - time.time()))); break
                except queue.Empty: self.chunk(b'\n')
            else:
                if how == 'drop': self.close_connection = True; return self.connection.shutdown(2)
                if how == 'quiet': pair(quiet='1')
                elif how != 'expire': pair()
            if how == 'cross': pair()
            self.wfile.write(b'0\r\n\r\n')
        except (BrokenPipeError, ConnectionResetError): self.close_connection = True
        finally: SEEK['open'].remove(q)
    def do_DELETE(self):
        if self.path == '/api/board/seek':
            SEEK['withdrawn'] += 1
            if SEEK['withdrawn'] <= int(MODE.get('undelete', 0)): self.close_connection = True; return self.connection.shutdown(2)    # (never heard of, that many times)
            for q in list(SEEK['open']): q.put(1)
            time.sleep(.1); return self.answer(204, '')
        if self.path == '/api/token':
            t = (self.headers.get('Authorization') or '').replace('Bearer ', ''); SIGN['seen'].append('revoke')
            if not SIGN['tokens'].pop(t, None): return self.answer(401, '{"error":"No such token"}')
            SIGN['taken'].append(t); self.send_response(204); return self.end_headers()
        self.answer(200, json.dumps({'method': 'DELETE', 'auth': self.headers.get('Authorization')}))
    def do_POST(self):
        body = self.rfile.read(int(self.headers.get('Content-Length', 0))).decode()
        if self.path == '/api/token':
            SIGN['seen'].append('exchange'); time.sleep(float(MODE.get('slow', 0)))
            f = dict(urllib.parse.parse_qsl(body, strict_parsing=True)); c = SIGN['codes'].pop(f.get('code'), None)  # (used up, whatever comes of it)
            if 'exchange' in MODE: return self.answer(int(MODE['exchange']), '{"error":"invalid_grant","error_description":"on purpose"}')
            digest = base64.urlsafe_b64encode(hashlib.sha256(f.get('code_verifier', '').encode()).digest()).rstrip(b'=').decode()
            if not c or f['grant_type'] != 'authorization_code' or len(f['code_verifier']) < 43 or (digest, f['redirect_uri'], f['client_id']) != c:
                return self.answer(400, '{"error":"invalid_grant","error_description":"authorization code invalid, expired or consumed"}')
            t = f"lio_token{len(SIGN['tokens'])}"; SIGN['tokens'][t] = {'scopes': 'board:play,puzzle:read,puzzle:write', 'expires': None}
            return self.answer(200, json.dumps({'token_type': 'Bearer', 'access_token': t, 'refresh_token': 'invalid_for_bc', 'expires_in': int(MODE.get('expires', 31536000))}))
        if self.path == '/api/token/test':
            assert self.headers['Content-Type'] == 'text/plain'; SIGN['seen'].append('test'); time.sleep(float(MODE.get('slowtest', 0)))
            t = SIGN['tokens'].get(body); return self.answer(200, json.dumps({body: t and dict(t, userId='somebody')}))
        if self.path == '/api/board/seek': return self.seek(body) if self.bearer() else self.answer(401, '{"error":"No such token"}')
        if self.path == '/api/challenge/ai':
            if not self.bearer(): return self.answer(401, '{"error":"No such token"}')
            how = MODE.get('create'); Game.seen.append(body)
            if how and how.isdigit(): return self.answer(int(how), json.dumps({'error': {'clock': ['on purpose']}}))
            if how == 'slow': time.sleep(3)
            with Game.lock: g = Game(dict(urllib.parse.parse_qsl(body)))
            if how == 'lost': self.close_connection = True; return self.connection.shutdown(2)
            return self.answer(201, json.dumps({'id': g.id, 'fullId': g.id + 'abcd', 'player': 'white', 'source': 'ai', 'status': {'id': 20, 'name': 'started'}}))
        w = self.path.strip('/').split('/')
        if w[:3] == ['api', 'board', 'game']:
            if not self.bearer(): return self.answer(401, '{"error":"No such token"}')
            return self.game(w, body)
        if w[:3] == ['api', 'puzzle', 'batch']:
            if not self.puzzles('write'): return
            assert self.headers['Content-Type'] == 'application/json' and w[3].endswith('?nb=0')
            said = json.loads(body)['solutions']; RATING['posts'].append([w[3][:-5], said]); how = MODE.get('told', '')
            if 'slowtold' in MODE: time.sleep(float(MODE['slowtold']))
            if how.isdigit(): return self.answer(int(how), '{"error":"on purpose"}')
            rounds = []
            for s in said:
                assert set(s) == {'id', 'win', 'rated'}
                by = (8 if s['win'] else -8) if s['rated'] and s['id'] not in RATING['rounds'] else 0
                RATING['rounds'].setdefault(s['id'], [s['win'], s['rated']]); RATING['now'] += by; rounds.append({'id': s['id'], 'win': s['win'], 'ratingDiff': by})
            if how == 'lost': self.close_connection = True; return self.connection.shutdown(2)
            return self.answer(200, json.dumps({'puzzles': [], 'glicko': glicko(), 'rounds': rounds}))
        self.answer(200, json.dumps({'method': 'POST', 'body': body, 'agent': self.headers.get('User-Agent'), 'type': self.headers.get('Content-Type')}))
    def do_GET(self):
        w = self.path.strip('/').split('/')
        u = urllib.parse.urlsplit(self.path); q = dict(urllib.parse.parse_qsl(u.query))
        if u.path == '/set' and 'old' in q: SIGN['tokens']['lio_oldtoken'] = {'scopes': 'board:play', 'expires': None}  # (signed in with before)
        if u.path == '/drip':    # 200 kB in two seconds, from any place on; /drips tells from where it was asked for
            whole = b'banana ' * 28572; r = re.match(r'bytes=(\d+)-', self.headers.get('Range') or ''); at = int(r[1]) if r else 0; DRIPS.append(at)
            self.send_response(206 if r else 200); self.send_header('Content-Length', len(whole) - at)
            if r: self.send_header('Content-Range', f'bytes {at}-{len(whole) - 1}/{len(whole)}')
            self.end_headers()
            try:
                for i in range(at, len(whole), 5000): self.wfile.write(whole[i:i + 5000]); self.wfile.flush(); time.sleep(.05)
            except OSError: self.close_connection = True
            return
        if u.path == '/drips': return self.answer(200, json.dumps({'n': len(DRIPS), 'last': DRIPS[-1] if DRIPS else -1}))
        if u.path == '/set': MODE.clear(); MODE.update(q); return self.answer(200, '{}')
        if u.path == '/games': return self.answer(200, json.dumps({'made': Game.seen, 'events': count['events'], 'seeks': SEEK['made'], 'seeking': len(SEEK['open']), 'withdrawn': SEEK['withdrawn'], 'twice': SEEK['twice'], 'games': [{'id': g.id, 'moves': g.moves, 'status': g.status, 'requests': g.requests, 'opened': g.opened, 'listening': len(g.streams)} for g in Game.all.values()]}))
        if u.path == '/make':
            with Game.lock: g = Game(q, q.get('id'), q.get('moves', '').replace('.', ' '))
            if 'left' in q: g.time = [int(q['left'])] * 2
            return self.answer(200, '{}')
        if u.path == '/do':
            with Game.lock:
                for g in Game.all.values():
                    if 'kick' in q: g.kick()
                    if 'offer' in q:
                        for k in g.want: g.want[k][1 if g.white else 0] = q['offer'] == k
                        g.push()
                    if 'gone' in q:
                        g.gone = None if q['gone'] == 'no' else time.time() + float(q['gone'])
                        for s in g.streams: s.put({'type': 'opponentGone', 'gone': g.gone is not None, **({'claimWinInSeconds': int(q['gone'])} if g.gone else {})})
                    if 'junk' in q:
                        for s in g.streams: s.put(b'{"type":"gameState","moves"\n')
                    if 'end' in q and g.status == 'started': g.end(q['end'], q.get('winner'))
            if 'forget' in q: SIGN['tokens'].clear()
            return self.answer(200, '{}')
        if u.path == '/api/account/playing':
            if not self.bearer(): return self.answer(401, '{"error":"No such token"}')
            return self.answer(200, json.dumps({'nowPlaying': [{k: v for k, v in g.about().items() if k != 'compat'} for g in Game.all.values() if g.status == 'started'], 'nbMyTurn': 0}))
        if u.path == '/api/stream/event' or w[:4] == ['api', 'board', 'game', 'stream']:
            if not self.bearer(): return self.answer(401, '{"error":"No such token"}')
            if u.path == '/api/stream/event':
                count['events'] += 1
                if 'rival' in MODE: return self.answer(200, '\n', 'application/x-ndjson')
                if 'late' in MODE: time.sleep(float(MODE['late']))
                return self.stream(lambda: [{'type': 'gameStart', 'game': g.about()} for g in Game.all.values() if g.status == 'started' and not g.quiet], Game.listeners)
            g = Game.all.get(w[4])
            if not g: return self.answer(404, '{"error":"No such game"}')
            g.opened += 1
            if g.status != 'started': return self.answer(200, json.dumps(g.full()) + '\n', 'application/x-ndjson')
            return self.stream(lambda: [g.full()], g.streams)
        if u.path == '/state': return self.answer(200, json.dumps(SIGN))
        if u.path == '/api/puzzle/daily':
            count['puzzle'] += 1; count['puzzle with a token'] += 'Authorization' in self.headers
            if 'slow' in MODE: time.sleep(float(MODE['slow']))
            how = MODE.get('puzzle', '')
            return self.answer(int(how), '{"error":"on purpose"}') if how.isdigit() else self.answer(200, '{"game":{},"puzzle":{}}' if how else json.dumps(PUZZLE))
        if w[:3] == ['api', 'puzzle', 'batch']:
            count['batch'] += 1; count['puzzle with a token'] += 'Authorization' in self.headers; BATCHES.append(self.path)
            if 'slow' in MODE: time.sleep(float(MODE['slow']))
            if 'Authorization' in self.headers and not self.puzzles('read'): return
            how = MODE.get('puzzle', '')
            if how.isdigit(): return self.answer(int(how), '{"error":"on purpose"}')
            return self.answer(200, '{"puzzles":[{}]}' if how == 'odd' else json.dumps({'puzzles': [another(i) for i in range(int(q['nb']))], **({'glicko': glicko()} if 'Authorization' in self.headers else {})}))
        if u.path == '/rating': return self.answer(200, json.dumps(RATING))
        if u.path == '/batches': return self.answer(200, json.dumps(BATCHES))
        if u.path == '/oauth':
            if q.get('response_type') != 'code' or q.get('scope') != 'board:play puzzle:read puzzle:write' or q.get('code_challenge_method') != 'S256' or not q.get('state'): return self.answer(400, 'bad request', 'text/html')
            if 'oauth' in MODE: r = {'error': MODE['oauth'], 'error_description': 'on purpose', 'state': q['state']}
            else:
                c = f"liu_code{len(SIGN['seen'])}{len(SIGN['codes'])}"; SIGN['codes'][c] = (q['code_challenge'], q['redirect_uri'], q['client_id']); r = {'code': c, 'state': q['state']}
            return self.answer(303, '', extra=(('Location', q['redirect_uri'] + '?' + urllib.parse.urlencode(r)),))
        if u.path == '/api/account':
            SIGN['seen'].append('account')
            if 'account' in MODE: return self.answer(int(MODE['account']), '{"error":"on purpose"}')
            if not self.bearer(): return self.answer(401, '{"error":"No such token"}')
            return self.answer(200, json.dumps({'id': 'somebody', 'username': 'SomeBody', 'perfs': {'rapid': {'games': 3, 'rating': 1512, 'rd': 150, 'prov': True}, 'classical': {'games': 0, 'rating': 1500}, 'puzzle': {'games': 9, 'rating': RATING['now'], 'rd': 80, 'prov': True}}}))
        if self.path == '/count': return self.answer(200, json.dumps(count))
        if w[:2] == ['slow', 'answer']: time.sleep(4); return self.answer(200, 'late')
        if len(w) != 4 or w[:2] != ['api', 'tv']: return self.answer(404, '{"error":"Not found"}')
        c = w[2]; count[c] += 1
        try: self.feed(c)
        except (BrokenPipeError, ConnectionResetError): pass
    def feed(self, c):
        if c == 'mute': time.sleep(30); return
        if c.isdigit(): return self.answer(int(c), json.dumps({'error': f'this is a {c}'}))
        if c == 'moved': return self.answer(303, '', extra=(('Location', '/api/tv/best/feed'),))
        self.send_response(200)
        self.send_header('Content-Type', 'application/x-ndjson'); self.send_header('Transfer-Encoding', 'chunked'); self.end_headers(); self.wfile.flush()
        if c == 'empty': time.sleep(3); return self.wfile.write(b'0\r\n\r\n')
        if c == 'endless':
            while True: self.chunk(b'x' * 65536)
        n = 0
        while True:
            self.say(featured(n)); n += 1
            if c == 'quiet': time.sleep(30); return
            if c == 'blank':
                for _ in range(60): time.sleep(.5); self.chunk(b'\n')
                return
            for i, m in enumerate(moves()):
                if c in ('drop', 'cut') and i == 3:
                    if c == 'drop': self.wfile.write(b'0\r\n\r\n')
                    else: self.wfile.write(b'ff\r\n{"t":'); self.close_connection = True
                    return
                if i == 1:  # (a line in two pieces, and two lines in one)
                    b = json.dumps(m).encode() + b'\n'
                    self.chunk(b[:40]); time.sleep(.05); self.chunk(b[40:])
                else: self.say(m)
                time.sleep(.1 if c == 'drop' else .5)

if __name__ == '__main__':
    s = http.server.ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1]) if len(sys.argv) > 1 else 0), H)
    s.daemon_threads = True
    s.handle_error = lambda *a: None  # (a client that leaves is what's being tested)
    print(s.server_port, flush=True)
    s.serve_forever()

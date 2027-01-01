#!/usr/bin/env python3
"""The app's own chess pieces, drawn by code: each set's twelve drawings as SVG in assets/pieces/<set>.
    python3 tools/draw-pieces.py [folder to write the sets to, from the project's]
Nothing but Python's own library is needed; tools/make-pieces.py makes the pictures out of them. A piece stands in a square
of 100 by 100, y downwards. Most are the same left and right: only the right half is given, from the middle at 50."""
import importlib, os, sys

sys.dont_write_bytecode = True
logo = importlib.import_module('make-logo')  # (it also goes to the project's folder)


def P(*parts):
    """A path: the first point, then lines (x, y) and curves (x1, y1, x2, y2, x, y)."""
    out = 'M%g %g' % parts[0]
    for p in parts[1:]: out += ('L' if len(p) == 2 else 'C') + ' '.join('%g' % round(v, 2) for v in p)
    return out + 'Z'


def both(*half):
    """A path from its right half, from the top's middle to the bottom's, x from the middle."""
    at, back = half[0], []
    for p in half[1:]:
        back.append((*p[2:4], *p[0:2], *at) if len(p) == 6 else at)
        at = p[-2:]
    mirror = [tuple(-v if i % 2 == 0 else v for i, v in enumerate(p)) for p in reversed(back)]
    move = lambda p: tuple(v + 50 if i % 2 == 0 else v for i, v in enumerate(p))
    return P(*map(move, half), *map(move, mirror))


def disc(x, y, r): return f'M{x - r:g} {y:g}a{r:g} {r:g} 0 1 0 {2 * r:g} 0a{r:g} {r:g} 0 1 0 {-2 * r:g} 0Z'
def bar(w, y, h, r=3): return both((0, y), (w - r, y), (w - r / 2, y, w, y + r / 2, w, y + r), (w, y + h - r), (w, y + h - r / 2, w - r / 2, y + h, w - r, y + h), (0, y + h))
def cross(y, w, h, t): return both((0, y), (t, y), (t, y + h * .3 - t), (w, y + h * .3 - t), (w, y + h * .3 + t), (t, y + h * .3 + t), (t, y + h), (0, y + h))


class Draw:
    def __init__(s, name, line, width): s.name, s.line, s.width, s.out, s.n, s.rim = name, line, width, [], 0, []
    def shape(s, d, fill, shade=None, edge=57):
        """Filled, darker right of the edge, and with the line around it."""
        s.rim.append(d)
        s.out.append(f'<path fill="{fill}" d="{d}"/>')
        if shade:
            s.n += 1; i = f'{s.name}{s.n}'
            s.out.append(f'<clipPath id="{i}"><path d="{d}"/></clipPath><path clip-path="url(#{i})" fill="{shade}" d="M{edge} 0H100V100H{edge - 3}Q{edge + 5} 60 {edge} 0Z"/>')
        s.out.append(f'<path fill="none" stroke="{s.line}" stroke-width="{s.width:g}" d="{d}"/>')
    def flat(s, d, fill): s.out.append(f'<path fill="{fill}" d="{d}"/>')
    def stroke(s, d, colour, width): s.out.append(f'<path fill="none" stroke="{colour}" stroke-width="{width:g}" d="{d}"/>')
    def svg(s):
        # (Black's have a light rim, or they would sink into a dark square)
        rim = f'<path fill="none" stroke="#fff" stroke-opacity=".5" stroke-width="{s.width + 2.6:g}" d="{"".join(s.rim)}"/>' if '-b' in s.name else ''
        # (with as much left free around it as the classic set has, so that all sets are of a size on the board)
        return '<svg xmlns="http://www.w3.org/2000/svg" viewBox="-6 -7.5 112 112"><g stroke-linecap="round" stroke-linejoin="round">' + rim + ''.join(s.out) + '</g></svg>\n'


def horse(dx, dy, k):
    """The logo's horse (tools/make-logo.py), looking left: its head and neck, and the chest in the shade."""
    m = lambda *v: tuple((dx if i % 2 == 0 else dy) + k * x for i, x in enumerate(v))
    head = P(m(-.15, -.72), m(-.07, -.66, -.03, -.58, .00, -.50), m(.22, -.38, .38, -.06, .38, .50), m(-.46, .50), m(-.44, .26, -.17, .20, -.14, -.03),
             m(-.22, .05, -.31, .07, -.40, .08), m(-.44, .14, -.49, .19, -.55, .18), m(-.66, .16, -.72, .05, -.67, -.04), m(-.59, -.16, -.54, -.26, -.49, -.35), m(-.44, -.46, -.34, -.52, -.23, -.54))
    mane = P(m(.00, -.50), m(.22, -.38, .38, -.06, .38, .50), m(.20, .50), m(.20, .02, .12, -.22, -.06, -.34))
    return head, mane, m


def club(p, c):
    """Turned wood, as in a club room: soft forms with a side in the shade."""
    w = c == 'w'
    body, shade, line, mark = ('#fffaf0', '#dccfb4', '#2c241d', '#2c241d') if w else ('#4a4650', '#2e2b34', '#121015', '#f2e9d8')
    d = Draw(f'club-{c}{p}-', line, 3)
    s = lambda path, edge=57: d.shape(path, body, shade, edge)
    foot = lambda a=25, b=30: (s(bar(a, 73, 9, 4), 60), s(bar(b, 81, 10, 4), 62))
    neck = lambda top, a, b: s(both((0, top), (a, top), (a, top + 12, b - 5, 66, b, 74), (0, 74)))
    if p == 'P':
        neck(50, 7, 17); s(disc(50, 35, 13)); s(bar(14, 47, 6)); foot(20, 25)
    if p == 'R':
        s(both((0, 38), (15, 38), (15, 55, 16, 64, 20, 74), (0, 74)))
        s(both((0, 18), (6, 18), (6, 25), (12, 25), (12, 18), (22, 18), (22, 33), (16, 41), (0, 41))); foot()
    if p == 'B':
        neck(58, 8, 18); s(both((0, 19), (13, 28, 21, 42, 13, 56), (0, 56))); d.stroke('M53 41L61 31', mark, 3.2)
        s(disc(50, 15, 5)); s(bar(16, 54, 7)); foot()
    if p == 'N':
        head, mane, m = horse(56, 48, 52)
        d.shape(head, body); d.flat(mane, shade); d.stroke(head, line, 3); d.flat(disc(*m(-.33, -.25), 2.7), mark); d.flat(disc(*m(-.58, .03), 1.6), mark); foot()
    if p == 'Q':
        s(both((0, 62), (13, 62), (14, 68, 17, 70, 20, 74), (0, 74)))
        s(both((0, 20), (7, 43), (16, 22), (18, 45), (31, 29), (20, 59), (0, 59)))
        for x, y in ((0, 16), (16, 19), (-16, 19), (31, 26), (-31, 26)): s(disc(50 + x, y, 4.3), 50 + x + 1)
        s(bar(21, 57, 7)); foot()
    if p == 'K':
        s(both((0, 62), (13, 62), (14, 68, 17, 70, 20, 74), (0, 74))); s(cross(6, 9, 22, 3.2))
        s(both((0, 33), (4, 24, 29, 21, 29, 38), (29, 48, 21, 52, 19, 59), (0, 59))); d.stroke('M50 34V52', mark, 2.4); s(bar(21, 57, 7)); foot()
    return d.svg()


def simple(p, c):
    """Few and large forms, to be told apart at a glance: one line, one colour, a golden sign."""
    w = c == 'w'
    body, line, gold = ('#ffffff', '#1d2f33', '#e8a820') if w else ('#2c4148', '#0b1518', '#f7cd63')
    d = Draw(f'simple-{c}{p}-', line, 4)
    s = lambda path: d.shape(path, body)
    cone = lambda top, a, b: (s(both((0, top), (a, top), (b, 90), (0, 90))), d.stroke(f'M{50 - b + 7} 80H{50 + b - 7}', gold, 4.5))
    if p == 'P': cone(46, 8, 21); s(disc(50, 34, 15))
    if p == 'R': s(both((0, 20), (7, 20), (7, 29), (14, 29), (14, 20), (25, 20), (25, 40), (18, 47), (23, 90), (0, 90))); d.stroke('M34 80H66', gold, 4.5)
    if p == 'B': cone(54, 10, 25); s(both((0, 9), (13, 20, 24, 42, 15, 58), (0, 58))); d.stroke('M50 25V45', gold, 4.5)
    if p == 'N':
        s(P((27, 90), (75, 90), (76, 62, 72, 36, 54, 24), (48, 10), (40, 22), (18, 46), (17, 58), (27, 62), (46, 52), (40, 66, 28, 70, 27, 90)))
        d.flat(disc(42, 35, 3.6), gold); d.stroke('M36 80H67', gold, 4.5)
    if p == 'Q': cone(50, 15, 25); s(both((0, 12), (10, 36), (29, 17), (21, 58), (0, 58))); d.flat(disc(50, 46, 4.5), gold)
    if p == 'K': cone(50, 15, 25); s(cross(6, 11, 32, 4.5)); s(both((0, 32), (25, 32), (19, 58), (0, 58))); d.flat(disc(50, 45, 4.5), gold)
    return d.svg()


def banana(p, c):
    """Peeled bananas: White's as they grow, Black's dipped in chocolate."""
    w = c == 'w'
    flesh, dusk, peel, low, inside, line, mark = ('#fff6dc', '#ecdcae', '#fbcb3a', '#e0a21c', '#ffeaa0', '#4a3012', '#4a3012') if w else ('#6b4029', '#4a2a1a', '#3a2a3c', '#271b2a', '#5d4660', '#160d10', '#ffd766')
    d = Draw(f'banana-{c}{p}-', line, 3)
    s = lambda path, edge=57: d.shape(path, flesh, dusk, edge)
    def skin(top, wide, drop=0):
        d.shape(both((0, top), (wide, top), (wide + 2, top + 14, wide + 2, 82, wide - 4, 91), (0, 91)), peel, low)
        for k in (-1, 1):
            q = lambda *v: tuple(50 + k * x if i % 2 == 0 else x for i, x in enumerate(v))
            d.shape(P(q(wide - 6, top), q(wide + 10, top - 3, wide + 17, top + 8 + drop, wide + 15, top + 22 + drop), q(wide + 7, top + 15 + drop, wide + 3, top + 14, wide - 2, top + 15)), inside if k < 0 else peel)
        d.shape(both((0, top + 25), (-.1, top + 25), (4, top + 19, wide - 5, top + 12, wide - 5, top), (0, top)), inside)
    if p == 'P': s(both((0, 22), (12, 22, 16, 32, 15, 44), (14, 66), (0, 66))); skin(57, 15)
    if p == 'R': s(both((0, 18), (6, 18), (6, 26), (12, 26), (12, 18), (22, 18), (21, 38), (16, 44), (16, 64), (0, 64))); skin(56, 17)
    if p == 'B': s(both((0, 9), (12, 20, 21, 38, 15, 62), (0, 62))); d.stroke('M52 38L60 27', mark, 3.4); skin(56, 16)
    if p == 'N':    # the app's icon itself, with the line around its parts
        path = lambda pts: P(*((51 + 52 * x, 50 + 52 * y) for x, y in pts))
        mane = lambda *a, **k: path(logo.banana(*logo.ARC, *a, **k))
        d.shape(path(logo.head), flesh); d.flat(path(logo.chest), dusk); d.stroke(path(logo.head), line, 3)
        d.shape(path(logo.rounded([(.055, -.425), (.20, -.40), (.215, -.70), (.115, -.70)], .03)), '#768e30')
        d.shape(mane(), '#fbcb3a'); d.flat(mane(hi=-.30), '#e0a21c'); d.flat(mane(.22, .50, .22, .80, 16), '#ffe27a')
        d.flat(mane(t1=.12, steps=6), '#96aa3a'); d.flat(mane(t0=.95, steps=3), '#5c3c1e'); d.stroke(mane(), line, 3)
        d.shape(path(logo.rounded([(.085, -.77), (.245, -.77), (.245, -.67), (.085, -.67)], .025)), '#5c3c1e')
        d.flat(path(logo.circle(-.31, -.24, .055)), mark); d.flat(path(logo.circle(-.585, .035, .034)), mark)
        d.shape(bar(26, 74, 9), dusk); d.shape(bar(31, 81, 10, 4), flesh)
    if p == 'Q':
        s(both((0, 17), (8, 38), (17, 19), (19, 40), (32, 26), (19, 64), (0, 64)))
        for x, y in ((0, 13), (17, 16), (-17, 16), (32, 23), (-32, 23)): d.shape(disc(50 + x, y, 4.6), '#fbcb3a')
        skin(58, 18)
    if p == 'K':
        d.shape(cross(4, 10, 26, 3.6), '#fbcb3a'); s(both((0, 32), (4, 22, 29, 20, 28, 38), (27, 50, 20, 54, 18, 64), (0, 64))); d.stroke('M50 33V49', mark, 2.6); skin(58, 18)
    return d.svg()


SETS = {'club': club, 'simple': simple, 'banana': banana}
if __name__ == '__main__':
    root = sys.argv[1] if sys.argv[1:] else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../assets/pieces')
    for name, draw in SETS.items():
        os.makedirs(f'{root}/{name}', exist_ok=True)
        for c in 'wb':
            for p in 'PNBRQK':
                with open(f'{root}/{name}/{c}{p}.svg', 'w', encoding='utf-8', newline='\n') as f: f.write(draw(p, c))

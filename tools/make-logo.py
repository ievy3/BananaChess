#!/usr/bin/env python3
"""The logo, drawn by code: a chess knight whose mane is a banana. Run it after changing a shape or a colour:
    python3 tools/make-logo.py
It writes the pictures BananaOS shows (packaging/tile.png and packaging/store/icon.png, the sizes of Twinana's), the app's
own (assets/logo/*.png) and the vector file (packaging/logo/logo.svg). Nothing but Python's own library is needed. The
banana and the drawing are from Twinana's tools/make-logo.py. Coordinates run from -1 to 1 across the picture, y downwards."""
import math, os, struct, zlib
from math import cos, sin, pi, radians

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
YELLOW, SHADE, SHINE = (250, 204, 60), (228, 168, 30), (255, 226, 122)
GREEN, STEM, BROWN = (150, 170, 58), (118, 142, 48), (92, 60, 30)
GROUND, CREAM, DUSK, DARK = (27, 84, 62), (250, 244, 228), (221, 208, 178), (34, 48, 41)


def banana(cx, cy, radius, start, end, thick, lo=-1.0, hi=1.0, t0=0.0, t1=1.0, steps=30):
    """A stroke along an arc, thick in the middle. t0..t1: the part of its length from the neck to the tip; lo..hi: the
    part of its thickness from the outer edge to the inner."""
    outer, inner = [], []
    for i in range(steps + 1):
        t = t0 + (t1 - t0) * i / steps
        a = radians(start + (end - start) * t)
        half = .05 + thick * sin(pi * min(1, t * 1.02)) ** .85 if 0 < t < .98 else .05
        for line, k in ((outer, lo), (inner, hi)):
            r = radius - k * half
            line.append((cx + r * cos(a), cy + r * sin(a)))
    return outer + inner[::-1]


def rounded(points, r, steps=8):
    """A polygon with round corners."""
    out, m = [], len(points)
    for i, c in enumerate(points):
        p, q = points[i - 1], points[(i + 1) % m]
        u = [(p[k] - c[k]) / math.dist(p, c) for k in (0, 1)]
        v = [(q[k] - c[k]) / math.dist(q, c) for k in (0, 1)]
        half = math.acos(u[0] * v[0] + u[1] * v[1]) / 2
        middle = math.hypot(u[0] + v[0], u[1] + v[1])
        o = [c[k] + (u[k] + v[k]) / middle * r / sin(half) for k in (0, 1)]
        from_, to = [math.atan2(c[1] + w[1] * r / math.tan(half) - o[1], c[0] + w[0] * r / math.tan(half) - o[0]) for w in (u, v)]
        turn = (to - from_ + pi) % (2 * pi) - pi
        out += [(o[0] + r * cos(from_ + turn * k / steps), o[1] + r * sin(from_ + turn * k / steps)) for k in range(steps + 1)]
    return out


def curve(start, *parts, steps=14):
    """A polygon out of lines (one point) and cubic curves (two handles and a point)."""
    out = [start]
    for part in parts:
        a = out[-1]
        if len(part) == 2 and not isinstance(part[0], tuple): out.append(part); continue
        b, c, d = part
        for i in range(1, steps + 1):
            t = i / steps; s = 1 - t
            out.append(tuple(s ** 3 * a[k] + 3 * s * s * t * b[k] + 3 * s * t * t * c[k] + t ** 3 * d[k] for k in (0, 1)))
    return out


def circle(x, y, r, steps=28): return [(x + r * cos(2 * pi * i / steps), y + r * sin(2 * pi * i / steps)) for i in range(steps)]


ARC = (-.13, .04, .575, 296, 403, .118)  # the mane: from behind the ears down the back
ground = rounded([(-1, -1), (1, -1), (1, 1), (-1, 1)], .44, 16)
head = curve((-.15, -.70), ((-.07, -.64), (-.03, -.57), (.00, -.49)), ((.20, -.38), (.36, -.06), (.36, .50)), (-.44, .50),
             ((-.44, .26), (-.17, .20), (-.14, -.03)), ((-.22, .05), (-.31, .07), (-.40, .08)), ((-.44, .14), (-.49, .19), (-.55, .18)),
             ((-.66, .16), (-.72, .05), (-.67, -.04)), ((-.59, -.16), (-.54, -.26), (-.49, -.35)), ((-.44, -.46), (-.34, -.52), (-.23, -.54)))
chest = curve((-.44, .50), ((-.44, .26), (-.17, .20), (-.14, -.03)), ((-.07, .10), (-.15, .26), (-.25, .50)))
mark = [(head, CREAM), (chest, DUSK),
        (banana(*ARC), YELLOW), (banana(*ARC, hi=-.30), SHADE), (banana(*ARC, .22, .50, .22, .80, 16), SHINE),
        (banana(*ARC, t1=.12, steps=6), GREEN), (banana(*ARC, t0=.95, steps=3), BROWN),
        (rounded([(.055, -.425), (.20, -.40), (.215, -.70), (.115, -.70)], .03), STEM),
        (rounded([(.095, -.755), (.235, -.755), (.235, -.675), (.095, -.675)], .025), BROWN),
        (circle(-.31, -.24, .055), DARK), (circle(-.585, .035, .032), DARK),
        (rounded([(-.52, .49), (.48, .49), (.48, .62), (-.52, .62)], .05), DUSK),
        (rounded([(-.62, .58), (.58, .58), (.58, .76), (-.62, .76)], .07), CREAM)]
mark = [([(x + .03, y) for x, y in pts], colour) for pts, colour in mark]


def fill(picture, pts, colour):
    """One polygon, in pixels, over the picture (rows of [r, g, b, a], the colour multiplied by the cover): four lines in
    each row of pixels, each line's cover exact from its left end to its right."""
    n, edges = len(picture[0]), list(zip(pts, pts[1:] + pts[:1]))
    for row in range(max(0, int(min(y for _, y in pts))), min(len(picture), int(max(y for _, y in pts)) + 1)):
        cover = {}
        for line in range(4):
            y = row + (line + .5) / 4
            cuts = sorted(a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]) for a, b in edges if (a[1] <= y) != (b[1] <= y))
            for left, right in zip(cuts[::2], cuts[1::2]):
                left, right = max(0, left), min(n, right)
                for x in range(int(left), min(n, int(right) + 1)): cover[x] = cover.get(x, 0) + max(0, min(right, x + 1) - max(left, x)) / 4
        for x, c in cover.items():
            p = picture[row][x]
            for k in range(3): p[k] = colour[k] * c + p[k] * (1 - c)
            p[3] = 255 * c + p[3] * (1 - c)


def png(path, n, layers, size=1.0):
    """size: how much of the picture's width it takes, the rest left clear around it."""
    picture = [[[0.0] * 4 for _ in range(n)] for _ in range(n)]
    for points, colour in layers: fill(picture, [((x * size + 1) * n / 2, (y * size + 1) * n / 2) for x, y in points], colour)
    raw = bytearray()
    for row in picture:
        raw.append(0)
        for r, g, b, a in row: raw += bytes([min(255, round(c * 255 / a)) if a else 0 for c in (r, g, b)] + [round(a)])
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))


def svg(path, layers):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">\n')
        for points, colour in layers:
            f.write('<path fill="#%02x%02x%02x" d="M%sZ"/>\n' % (*colour, 'L'.join('%.1f %.1f' % ((x + 1) * 256, (y + 1) * 256) for x, y in points)))
        f.write('</svg>\n')


if __name__ == '__main__':
    whole = [(ground, GROUND)] + mark
    png('packaging/tile.png', 256, whole, .72)  # (as Twinana's: the Store apps' covers take 67-84% of theirs, the square icons 30 of 32)
    png('packaging/store/icon.png', 32, whole, 30 / 32)
    svg('packaging/logo/logo.svg', whole)
    for n in (96, 140, 154, 224): png(f'assets/logo/{n}.png', n, whole)

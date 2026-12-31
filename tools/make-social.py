#!/usr/bin/env python3
"""The picture shown where a link to the project is pasted (GitHub's social preview), 1280x640:
    python tools/make-social.py
It writes packaging/social.png, out of the logo and docs/img/game.png. Needs Pillow. The letters (strokes, a small letter
1 high, y upwards) and the handheld are from Twinana's tools/make-banner.py."""
import importlib, os, sys
from math import cos, sin, radians
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
logo = importlib.import_module('make-logo')  # (it also goes to the project's folder)
W, H, K = 1280, 640, 3  # K: drawn this much larger, then made smaller
TONE, SOFT = (35, 99, 74), (190, 220, 203)
BODY, EDGE, DARK, KEY = (240, 245, 241), (184, 207, 194), (20, 32, 26), (62, 104, 84)


def arc(cx, cy, rx, ry, a, b, steps=30):
    return [(cx + rx * cos(radians(a + (b - a) * i / steps)), cy + ry * sin(radians(a + (b - a) * i / steps))) for i in range(steps + 1)]
def stem(x, a, b): return [(x, a), (x, b)]
def ring(cx, cy, rx, ry): return arc(cx, cy, rx, ry, 0, 360, 60)
def arch(x, w): return [(x, .5)] + arc(x + w / 2, 1 - w / 2, w / 2, w / 2, 180, 0) + [(x + w, 0)]


S, R, O = .17, .09, .02  # the room beside a straight side, a round one and an open one
LETTERS = {  # its strokes, its width, the room on its left and on its right
    'a': ([ring(.48, .5, .48, .5), stem(.96, 0, 1)], .96, R, S),
    'c': ([arc(.48, .5, .48, .5, 48, 312)], .82, R, O),
    'e': ([[(.02, .52), (.95, .52)] + arc(.48, .5, .48, .5, 2, 312, 50)], .96, R, O),
    'f': ([[(.26, 0), (.26, 1.2)] + arc(.56, 1.2, .3, .3, 180, 80), [(0, 1), (.56, 1)]], .6, O, O),
    'h': ([stem(0, 0, 1.5), arch(0, .86)], .86, S, S),
    'i': ([stem(0, 0, 1), 'dot'], 0, S, S),
    'l': ([stem(0, 0, 1.5)], 0, S, S),
    'n': ([stem(0, 0, 1), arch(0, .86)], .86, S, S),
    'o': ([ring(.5, .5, .5, .5)], 1, R, R),
    'p': ([ring(.48, .5, .48, .5), stem(0, -.5, 1)], .96, S, R),
    'r': ([stem(0, 0, 1), [(0, .5)] + arc(.42, .58, .42, .42, 180, 70)], .52, S, O),
    's': ([arc(.36, .75, .34, .25, 40, 270) + arc(.36, .25, .36, .25, 90, -140)], .72, R, R),
    'B': ([stem(0, 0, 1.5), [(0, 1.5), (.5, 1.5)] + arc(.5, 1.14, .36, .36, 90, -90) + [(0, .78)],
           [(0, .78), (.54, .78)] + arc(.54, .39, .39, .39, 90, -90) + [(0, 0)]], .93, S, R),
    'C': ([arc(.7, .75, .7, .75, 48, 312, 40)], 1.2, R, O),
    'L': ([[(0, 1.5), (0, 0), (.74, 0)]], .74, S, O),
    'O': ([ring(.7, .75, .7, .75)], 1.4, R, R),
    'S': ([arc(.48, 1.12, .44, .38, 35, 270) + arc(.48, .37, .48, .37, 90, -145)], .96, R, R),
    'U': ([[(0, 1.5)] + arc(.53, .53, .53, .53, 180, 360) + [(1.06, 1.5)]], 1.06, S, S),
}


def write(d, text, x, y, size, weight, colour):
    """x: the left edge; y: the line it stands on; weight: the stroke's, a small letter's height being 1."""
    at, last, r = weight / 2, '', weight * size * K / 2
    def dot(px, py, r): d.ellipse((px - r, py - r, px + r, py + r), fill=colour)
    for ch in text:
        if ch == ' ': at, last = at + .62 + weight, ''; continue
        strokes, width, left, right = LETTERS[ch]
        if last: at += LETTERS[last][3] + left + weight
        for line in strokes:
            big = line == 'dot'
            pts = [((x + (at + px) * size) * K, (y - (py + weight / 2) * size) * K) for px, py in ([(0, 1.5)] if big else line)]
            if big: dot(*pts[0], r * 1.24)
            for (ax, ay), (bx, by) in zip(pts, pts[1:]):  # (a round pen drawn along it: Pillow's own thick lines have rough bends)
                n = int(max(abs(bx - ax), abs(by - ay))) + 1
                for i in range(n + 1): dot(ax + (bx - ax) * i / n, ay + (by - ay) * i / n, r)
        at, last = at + width, ch


def handheld(size):
    """With a game on its screens; its hinge in the middle of the picture."""
    k, n = size * K, 230
    im = Image.new('RGBA', (round(2 * n * k),) * 2, (*BODY, 0)); d = ImageDraw.Draw(im)
    def box(x, y, w, h, r, c): d.rounded_rectangle([round((v + n) * k) for v in (x, y, x + w, y + h)], r * k, fill=c)
    def disc(x, y, r, c): d.ellipse([(v + n) * k for v in (x - r, y - r, x + r, y + r)], fill=c)
    w, h, top, bottom = 224, 168, -190, 18
    box(-174, -200, 348, 196, 24, EDGE); box(-174, -200, 348, 189, 24, BODY); box(-174, 6, 348, 202, 24, EDGE); box(-174, 6, 348, 195, 24, BODY)
    box(-140, -13, 280, 24, 8, EDGE); box(-34, -13, 68, 24, 6, KEY)
    game = Image.open('docs/img/game.png').convert('RGB')
    for y, part in ((top, (0, 0, 640, 480)), (bottom, (0, 496, 640, 976))):
        box(-w / 2 - 6, y - 6, w + 12, h + 12, 10, DARK)
        im.paste(game.crop(part).resize((round(w * k), round(h * k)), Image.LANCZOS), (round((n - w / 2) * k), round((n + y) * k)))
    x, y = -146, bottom + 44
    box(x - 7, y - 20, 14, 40, 4, KEY); box(x - 20, y - 7, 40, 14, 4, KEY)
    for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)): disc(-x + a * 13.5, y + b * 13.5, 7.2, KEY)
    for side in (-146, 146):
        for i in range(4): disc(side, top + 74 + i * 9, 2.2, EDGE)
        disc(side, bottom + 118, 17, EDGE); disc(side, bottom + 118, 12.5, KEY)
    return im.rotate(9, Image.BICUBIC)


if __name__ == '__main__':
    im = Image.new('RGB', (W * K, H * K), logo.GROUND); d = ImageDraw.Draw(im)
    def place(layers, x, y, size):
        for pts, c in layers: d.polygon([((x + px * size) * K, (y + py * size) * K) for px, py in pts], fill=c)
    place([(logo.banana(*logo.ARC, steps=90), TONE)], 760, 290, 760)
    h = handheld(1.3); im.paste(h, (960 * K - h.width // 2, 320 * K - h.height // 2), h)
    place(logo.mark, 172, 142, 128)
    write(d, 'Banana', 80, 372, 62, .33, logo.YELLOW)
    write(d, 'Chess', 80, 500, 62, .33, logo.YELLOW)
    write(d, 'Unofficial Lichess app for BananaOS', 82, 568, 15.5, .19, SOFT)
    im.resize((W, H), Image.LANCZOS).save('packaging/social.png', optimize=True)

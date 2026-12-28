#!/usr/bin/env python3
"""Авторские шрифты 4SAD: Sad Display (жирный, с контрастным пером и точками-слезами)
и Sad Text (ровный, для подписей). Глифы заданы скелетными штрихами, контуры строятся из поля расстояний.
Запуск: python3 tools/make_fonts.py   (нужны fontTools, numpy, contourpy)"""
import math, os
import numpy as np
from contourpy import contour_generator
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

def L(*v):   return [(v[i], v[i+1]) for i in range(0, len(v), 2)]
def A(cx, cy, rx, ry, a0, a1): return ('arc', cx, cy, rx, ry, a0, a1)
def O(cx, cy, rx, ry): return A(cx, cy, rx, ry, 0, 360)
def S(*parts): return ('join', parts)
def D(x, y): return ('dot', x, y)

def sample(st, n):
    if isinstance(st, list): return st
    if st[0] == 'join':
        out = []
        for p in st[1]: out += sample(p, n)
        return out
    _, cx, cy, rx, ry, a0, a1 = st
    steps = max(6, int(abs(a1 - a0) / 5))
    pts = []
    for i in range(steps + 1):
        t = math.radians(a0 + (a1 - a0) * i / steps)
        c, s = math.cos(t), math.sin(t)
        pts.append((cx + rx * math.copysign(abs(c) ** (2 / n), c), cy + ry * math.copysign(abs(s) ** (2 / n), s)))
    return pts

G = {}
def g(ch, w, *strokes): G[ch] = (w, list(strokes))

g(' ', 150)
g('A', 420, L(0,0,210,700,420,0), L(78,225,342,225))
g('B', 380, L(0,0,0,700), S(L(0,700,215,700), A(215,537,145,163,90,-90), L(215,374,0,374)), S(L(0,374,220,374), A(220,187,160,187,90,-90), L(220,0,0,0)))
g('C', 390, A(200,350,200,350,42,318))
g('D', 400, L(0,0,0,700), S(L(0,700,150,700), A(150,350,250,350,90,-90), L(150,0,0,0)))
g('E', 340, L(335,700,0,700,0,0,340,0), L(0,362,285,362))
g('F', 330, L(330,700,0,700,0,0), L(0,362,280,362))
g('G', 420, S(A(210,350,210,350,42,360), L(420,350,250,350)))
g('H', 390, L(0,0,0,700), L(390,0,390,700), L(0,362,390,362))
g('I', 0, L(0,0,0,700))
g('J', 280, S(L(280,700,280,175), A(140,175,140,175,0,-175)))
g('K', 380, L(0,0,0,700), L(365,700,0,290), L(128,430,380,0))
g('L', 320, L(0,700,0,0,320,0))
g('M', 500, L(0,0,0,700,250,270,500,700,500,0))
g('N', 400, L(0,0,0,700,400,0,400,700))
g('O', 430, O(215,350,215,350))
g('P', 370, L(0,0,0,700), S(L(0,700,205,700), A(205,512,165,188,90,-90), L(205,324,0,324)))
g('Q', 430, O(215,350,215,350), L(265,165,450,-30))
g('R', 380, L(0,0,0,700), S(L(0,700,205,700), A(205,515,165,185,90,-90), L(205,330,0,330)), L(210,330,380,0))
g('S', 370, A(188,525,175,175,22,270), A(185,175,185,175,90,-158))
g('T', 380, L(0,700,380,700), L(190,700,190,0))
g('U', 390, S(L(0,700,0,200), A(195,200,195,200,180,360), L(390,200,390,700)))
g('V', 420, L(0,700,210,0,420,700))
g('W', 600, L(0,700,145,0,300,500,455,0,600,700))
g('X', 390, L(8,700,382,0), L(0,0,390,700))
g('Y', 400, L(0,700,200,355,400,700), L(200,355,200,0))
g('Z', 360, L(0,700,355,700,0,0,360,0))

g('a', 320, O(160,250,160,250), L(320,500,320,0))
g('b', 340, L(0,700,0,0), O(170,250,170,250))
g('c', 310, A(165,250,165,250,45,315))
g('d', 340, O(170,250,170,250), L(340,700,340,0))
g('e', 330, L(0,262,330,262), A(165,250,165,250,3,318))
g('f', 230, S(A(185,575,105,125,35,180), L(80,575,80,0)), L(0,465,215,465))
g('g', 340, O(170,250,170,250), S(L(340,500,340,-10), A(185,-10,155,170,0,-145)))
g('h', 320, L(0,700,0,0), S(L(0,320,0,330), A(160,330,160,170,180,0), L(320,330,320,0)))
g('i', 0, L(0,0,0,480), D(0,660))
g('j', 130, S(L(130,480,130,-40), A(30,-40,100,140,0,-150)), D(130,660))
g('k', 300, L(0,700,0,0), L(285,500,0,195), L(100,295,305,0))
g('l', 95, S(L(0,700,0,100), A(95,100,95,100,180,270)))
g('m', 520, L(0,0,0,500), S(A(130,360,130,140,180,0), L(260,360,260,0)), S(A(390,360,130,140,180,0), L(520,360,520,0)))
g('n', 320, L(0,0,0,500), S(A(160,330,160,170,180,0), L(320,330,320,0)))
g('o', 340, O(170,250,170,250))
g('p', 340, L(0,500,0,-180), O(170,250,170,250))
g('q', 340, O(170,250,170,250), L(340,500,340,-180))
g('r', 220, L(0,0,0,500), A(170,330,170,170,180,62))
g('s', 300, A(153,375,138,125,25,270), A(148,125,150,125,90,-155))
g('t', 230, S(L(80,640,80,125), A(185,125,105,125,180,300)), L(0,478,215,478))
g('u', 320, S(L(0,500,0,170), A(160,170,160,170,180,360)), L(320,500,320,0))
g('v', 340, L(0,500,170,0,340,500))
g('w', 500, L(0,500,125,0,250,370,375,0,500,500))
g('x', 320, L(5,500,315,0), L(0,0,320,500))
g('y', 340, L(0,500,175,20), L(340,500,130,-100,80,-175,25,-180))
g('z', 300, L(0,500,295,500,0,0,300,0))

g('0', 370, O(185,350,185,350))
g('1', 200, L(10,555,200,700,200,0))
g('2', 360, S(A(180,515,170,185,165,-25), L(0,0,360,0)))
g('3', 350, A(172,525,165,175,148,-90), A(172,175,178,175,90,-150))
g('4', 390, L(285,0,285,700,0,205,390,205))
g('5', 360, S(L(325,700,45,700,30,395), A(178,225,182,225,128,-148)))
g('6', 370, O(185,215,185,215), S(A(225,350,225,350,68,180), L(0,350,0,215)))
g('7', 350, L(0,700,350,700,115,0))
g('8', 370, O(185,528,155,172), O(185,178,185,178))
g('9', 370, O(185,485,185,215), S(L(370,485,370,350), A(145,350,225,350,0,-112)))

g('.', 0, D(0,30)); g(',', 40, D(40,40), L(40,30,0,-105))
g(':', 0, D(0,30), D(0,390)); g(';', 40, D(40,390), D(40,40), L(40,30,0,-105))
g('!', 0, L(0,700,0,230), D(0,30))
g('?', 300, S(A(150,528,150,172,165,-90), L(150,356,150,225)), D(150,30))
g("'", 0, L(0,700,0,530)); g('"', 130, L(0,700,0,530), L(130,700,130,530))
g('’', 40, L(40,700,0,530)); g('‘', 40, L(0,700,40,530))
g('“', 180, L(0,700,40,530), L(140,700,180,530)); g('”', 180, L(40,700,0,530), L(180,700,140,530))
g('„', 180, L(40,100,0,-80), L(180,100,140,-80))
g('-', 180, L(0,285,180,285)); g('–', 300, L(0,285,300,285)); g('—', 520, L(0,285,520,285)); g('−', 280, L(0,300,280,300))
g('(', 110, A(190,320,190,460,126,234)); g(')', 110, A(-80,320,190,460,54,-54))
g('[', 120, L(120,740,0,740,0,-80,120,-80)); g(']', 120, L(0,740,120,740,120,-80,0,-80))
g('/', 290, L(0,-40,290,730)); g('\\', 290, L(0,730,290,-40))
g('+', 300, L(0,300,300,300), L(150,150,150,450)); g('=', 300, L(0,390,300,390), L(0,210,300,210))
g('*', 220, L(110,700,110,450), L(2,637,218,513), L(2,513,218,637))
g('%', 420, L(30,0,390,700), O(85,560,85,130), O(335,140,85,130))
g('#', 380, L(75,40,140,660), L(245,40,310,660), L(10,235,360,235), L(25,465,375,465))
g('<', 260, L(260,520,0,300,260,80)); g('>', 260, L(0,520,260,300,0,80))
g('&', 420, L(420,0,100,470), O(180,575,100,125), S(L(100,470,20,330), A(170,185,170,185,180,330), L(318,95,420,290)))
g('@', 560, O(300,250,120,150), L(420,400,420,180), S(A(490,180,70,80,180,360), A(285,260,285,330,0,305)))
g('_', 320, L(0,-90,320,-90)); g('|', 0, L(0,-110,0,760))
g('~', 320, S(A(85,290,85,80,180,0), A(245,290,75,80,180,360)))
g('^', 240, L(0,470,120,700,240,470)); g('°', 150, O(75,605,75,95))
g('«', 320, L(140,450,0,265,140,80), L(320,450,180,265,320,80))
g('»', 320, L(0,450,140,265,0,80), L(180,450,320,265,180,80))
g('…', 420, D(0,30), D(210,30), D(420,30))
g('→', 440, L(0,300,440,300), L(285,455,440,300,285,145))
g('←', 440, L(440,300,0,300), L(155,455,0,300,155,145))
g('↑', 300, L(150,0,150,620), L(0,470,150,620,300,470))
g('↓', 300, L(150,620,150,0), L(0,150,150,0,300,150))
g('•', 0, D(0,300)); g('·', 0, D(0,300))
g('×', 240, L(0,180,240,420), L(0,420,240,180))
g('÷', 300, L(0,300,300,300), D(150,460), D(150,140))
g('±', 300, L(0,370,300,370), L(150,520,150,220), L(0,60,300,60))
g('№', 660, L(0,0,0,700,330,0,330,700), O(560,490,100,150), L(460,200,660,200))
g('$', 370, A(188,500,175,160,22,270), A(185,180,185,160,90,-158), L(185,740,185,-40))
g('€', 420, A(250,350,190,350,40,320), L(0,420,260,420), L(0,280,230,280))
g('♯', 280, L(70,20,70,640), L(210,60,210,680), L(0,210,280,280), L(0,430,280,500))

# ---- кириллица
for cyr, lat in zip('АВЕКМНОРСТХ', 'ABEKMHOPCTX'): G[cyr] = G[lat]
G['Н'] = G['H']; G['М'] = G['M']
g('Б', 370, S(L(325,700,0,700,0,0,200,0), A(200,202,170,202,-90,90), L(200,404,0,404)))
g('Г', 310, L(310,700,0,700,0,0))
g('Д', 460, L(75,95,150,400,155,700,385,700,385,95), L(0,-100,0,95,460,95,460,-100))
g('Ё', 340, *G['E'][1], D(80,860), D(260,860))
g('Ж', 580, L(290,0,290,700), L(20,700,185,370,290,370,395,370,560,700), L(0,0,185,370), L(580,0,395,370))
g('З', 350, A(170,525,162,175,148,-90), A(170,175,180,175,90,-150))
g('И', 400, L(0,700,0,0,400,700,400,0))
g('Й', 400, L(0,700,0,0,400,700,400,0), A(200,900,110,100,200,340))
g('Л', 420, L(0,0,55,30,100,150,150,700,420,700,420,0))
g('П', 390, L(0,0,0,700,390,700,390,0))
g('У', 400, L(0,700,215,230), L(400,700,165,95,95,5,30,0))
g('Ф', 500, L(250,-10,250,710), O(250,360,250,240))
g('Ц', 450, L(0,700,0,0,385,0), L(385,700,385,0,450,0,450,-150))
g('Ч', 370, S(L(0,700,0,470), A(160,470,160,150,180,270), L(160,320,370,320)), L(370,700,370,0))
g('Ш', 560, L(0,700,0,0,560,0,560,700), L(280,700,280,0))
g('Щ', 630, L(0,700,0,0,560,0,560,700), L(280,700,280,0), L(560,0,630,0,630,-150))
g('Ъ', 450, S(L(0,700,100,700,100,0,295,0), A(295,202,155,202,-90,90), L(295,404,100,404)))
g('Ы', 510, S(L(0,700,0,0,160,0), A(160,202,140,202,-90,90), L(160,404,0,404)), L(510,700,510,0))
g('Ь', 340, S(L(0,700,0,0,185,0), A(185,202,155,202,-90,90), L(185,404,0,404)))
g('Э', 380, A(180,350,200,350,138,-138), L(120,356,380,356))
g('Ю', 570, L(0,0,0,700), L(0,362,190,362), O(380,350,190,350))
g('Я', 380, L(380,0,380,700), S(L(380,700,175,700), A(175,515,165,185,90,270), L(175,330,380,330)), L(170,330,0,0))

for cyr, lat in zip('аеорсху', 'aeopcxy'): G[cyr] = G[lat]
g('ё', 330, *G['e'][1], D(85,665), D(245,665))
g('б', 340, O(170,228,170,228), S(L(0,228,0,450), A(170,450,170,190,180,90), L(170,640,315,705)))
g('ф', 460, L(230,660,230,-180), O(115,250,115,250), O(345,250,115,250))

def shrunk(upper, sx=0.82, sy=500/700, extra=()):
    w, strokes = G[upper]
    out = []
    for st in strokes:
        if not isinstance(st, list) and st[0] == 'dot': continue
        out.append(('scaled', st, sx, sy))
    return (w * sx, out + list(extra))

for lo in 'вгджзиклмнптцчшщъыьэюя': G[lo] = shrunk(lo.upper())
G['й'] = (G['и'][0], G['и'][1] + [A(164,665,95,90,200,340)])

def polylines(strokes, n):
    lines, dots = [], []
    for st in strokes:
        if not isinstance(st, list) and st[0] == 'dot': dots.append((st[1], st[2]))
        elif not isinstance(st, list) and st[0] == 'scaled':
            _, inner, sx, sy = st
            lines.append([(x * sx, y * sy) for x, y in sample(inner, n)])
        else: lines.append(sample(st, n))
    return lines, dots

def simplify(pts, eps):
    if len(pts) < 3: return pts
    a, b = np.array(pts[0]), np.array(pts[-1])
    d = b - a; p = np.array(pts)
    ln = np.hypot(*d)
    dist = np.hypot(*(p - a).T) if ln < 1e-9 else np.abs(d[0] * (p[:, 1] - a[1]) - d[1] * (p[:, 0] - a[0])) / ln
    i = int(np.argmax(dist))
    if dist[i] > eps: return simplify(pts[:i+1], eps)[:-1] + simplify(pts[i:], eps)
    return [pts[0], pts[-1]]

def area(p): return 0.5 * sum(p[i][0] * p[(i+1) % len(p)][1] - p[(i+1) % len(p)][0] * p[i][1] for i in range(len(p)))

def inside(pt, poly):
    x, y = pt; c = False
    for i in range(len(poly)):
        x1, y1 = poly[i]; x2, y2 = poly[(i+1) % len(poly)]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1: c = not c
    return c

def outline(ch, st):
    w, strokes = G[ch]
    rx, ry, n, sb = st['rx'], st['ry'], st['n'], st['sb']
    lines, dots = polylines(strokes, n)
    ky = (700 - 2 * ry) / 700.0
    mx = lambda x: x + rx + sb
    my = lambda y: ry + y * ky
    lines = [[(mx(x), my(y)) for x, y in l] for l in lines]
    dots = [(mx(x), my(y)) for x, y in dots]
    adv = int(round(w + 2 * rx + 2 * sb)) if ch != ' ' else 240
    if not lines and not dots: return adv, []
    xs_all = [p[0] for l in lines for p in l] + [d[0] for d in dots]
    ys_all = [p[1] for l in lines for p in l] + [d[1] for d in dots]
    pad = rx * 3
    step = 3.0
    xs = np.arange(min(xs_all) - pad, max(xs_all) + pad, step) + 0.137
    ys = np.arange(min(ys_all) - pad, max(ys_all) + pad, step) + 0.071
    X, Y = np.meshgrid(xs, ys)
    k = rx / ry
    F = np.full(X.shape, 1e9)
    for l in lines:
        for (x0, y0), (x1, y1) in zip(l[:-1], l[1:]):
            ax, ay, bx, by = x0, y0 * k, x1, y1 * k
            dx, dy = bx - ax, by - ay
            l2 = dx * dx + dy * dy
            t = 0 if l2 < 1e-9 else np.clip(((X - ax) * dx + (Y * k - ay) * dy) / l2, 0, 1)
            F = np.minimum(F, np.hypot(X - ax - t * dx, Y * k - ay - t * dy) - rx)
    R = st['dot']
    for cx, cy in dots:
        if st['tear']:
            for i in range(17):
                t = i / 16.0
                F = np.minimum(F, np.hypot(X - cx - t * R * 0.35, Y - cy - t * R * 1.55) - R * (1 - t * 0.93))
        else:
            F = np.minimum(F, np.hypot(X - cx, Y - cy) - R)
    cg = contour_generator(x=xs, y=ys, z=F)
    conts = []
    for line in cg.lines(0.0):
        p = [(float(a), float(b)) for a, b in line]
        if len(p) < 8: continue
        if p[0] == p[-1]: p = p[:-1]
        half = len(p) // 2
        s = simplify(p[:half+1], 0.9)[:-1] + simplify(p[half:] + [p[0]], 0.9)[:-1]
        if len(s) >= 3: conts.append(s)
    result = []
    for i, c in enumerate(conts):
        depth = sum(inside(c[0], o) for j, o in enumerate(conts) if j != i)
        cw_wanted = depth % 2 == 0
        if (area(c) < 0) != cw_wanted: c = c[::-1]
        result.append([(int(round(x)), int(round(y))) for x, y in c])
    return adv, result

STYLES = {
    'SadDisplay': dict(family='Sad Display', rx=66, ry=47, n=2.7, sb=26, dot=74, tear=True),
    'SadText':    dict(family='Sad Text',    rx=38, ry=35, n=2.35, sb=36, dot=50, tear=False),
}

def build(file, st, outdir):
    order = ['.notdef']; cmap = {}; glyphs = {}; metrics = {}
    def add(name, adv, conts):
        pen = TTGlyphPen(None)
        for c in conts:
            pen.moveTo(c[0])
            for p in c[1:]: pen.lineTo(p)
            pen.closePath()
        glyphs[name] = pen.glyph()
        lsb = min((p[0] for c in conts for p in c), default=0)
        metrics[name] = (adv, lsb)
    add('.notdef', 500, [[(60,0),(60,700),(440,700),(440,0)], [(120,60),(380,60),(380,640),(120,640)]])
    for ch in sorted(G):
        name = 'uni%04X' % ord(ch)
        order.append(name); cmap[ord(ch)] = name
        add(name, *outline(ch, st))
    cmap[0xA0] = 'uni0020'
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=800, descent=-200)
    fb.setupNameTable(dict(familyName=st['family'], styleName='Regular', uniqueFontIdentifier=file + '-1.0',
                           fullName=st['family'], psName=file + '-Regular', version='Version 1.0',
                           copyright='Original typeface made for the 4SAD plugin'))
    fb.setupOS2(sTypoAscender=800, sTypoDescender=-200, sTypoLineGap=0, usWinAscent=800, usWinDescent=200,
                sCapHeight=700, sxHeight=500)
    fb.setupPost()
    path = os.path.join(outdir, file + '.ttf')
    fb.save(path)
    print(path, len(order), 'glyphs', os.path.getsize(path) // 1024, 'KB')

if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'fonts')
    os.makedirs(out, exist_ok=True)
    for f, s in STYLES.items(): build(f, s, out)

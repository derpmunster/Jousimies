"""The pad as an anime background: the sky that follows the pad, the land with its fox, and on the sill a lamp and a violin with ink lines.
sky(px, py, level, t, k) and front(k) give skia images of the field 328 x 328 whose corner is (476, 132) of the design; k = pixels per unit."""
import math, sys, numpy as np, skia
from scipy.interpolate import splprep, splev
X0, Y0, N = 476., 132., 328.
def C(h, a=1.): v = int(h[1:], 16); return skia.Color((v >> 16) & 255, (v >> 8) & 255, v & 255, int(255 * a))
def fill(h, a=1., blur=0, shader=None, add=False):
    p = skia.Paint(AntiAlias=True, Color=C(h, a))
    if blur: p.setMaskFilter(skia.MaskFilter.MakeBlur(skia.kNormal_BlurStyle, blur))
    if shader: p.setShader(shader)
    if add: p.setBlendMode(skia.BlendMode.kPlus)
    return p
def ink(w, h='#1b0f1e', a=1.): return skia.Paint(AntiAlias=True, Style=skia.Paint.kStroke_Style, StrokeWidth=w, Color=C(h, a), StrokeCap=skia.Paint.kRound_Cap, StrokeJoin=skia.Paint.kRound_Join)
def lin(a, b, stops): return skia.GradientShader.MakeLinear([skia.Point(*a), skia.Point(*b)], [C(*s[1:]) for s in stops], [s[0] for s in stops])
def rad(c, r, stops): return skia.GradientShader.MakeRadial(skia.Point(*c), r, [C(*s[1:]) for s in stops], [s[0] for s in stops])
def poly(p, close=True):
    q = skia.Path(); q.moveTo(*p[0]); [q.lineTo(*a) for a in p[1:]]
    if close: q.close()
    return q
def curve(p, n=60, close=False):
    """A smooth line through points."""
    p = np.array(p + ([p[0]] if close else []), float); t, _ = splprep(p.T, s=0, k=min(3, len(p) - 1), per=close); return list(zip(*splev(np.linspace(0, 1, n), t)))
def svg(d):
    """A path from M, L, C and Z, in absolute places."""
    p = skia.Path(); q = d.split(); i = 0
    while i < len(q):
        m = q[i]; i += 1; v = []
        while i < len(q) and q[i] not in 'MLCZ': v.append(float(q[i])); i += 1
        if m == 'Z': p.close()
        n = {'M': 2, 'L': 2, 'C': 6, 'Z': 9}[m]
        for a in range(0, len(v), n): {'M': p.moveTo, 'L': p.lineTo, 'C': p.cubicTo}[m](*v[a:a + n])
    return p
def wave(x, seed, cells, t=0.):
    r = np.random.default_rng(seed); k = int(cells) + 3; a = np.sin(r.uniform(0, 6.28, k) + t); u = x * cells; i = np.clip(u.astype(int), 0, k - 2); f = u - i; f = f * f * (3 - 2 * f); return a[i] * (1 - f) + a[i + 1] * f

def curtain(c, seed, base, amp, tall, fold, rays, t, voices, grain, n=900):
    """One curtain of the northern lights: a ribbon that folds, in upright strips of flat color, the near folds light and the far ones deep."""
    r = np.random.default_rng(seed); s = np.linspace(0, 1, n + 1)
    x = X0 - 60 + s * (N + 120) + fold * (np.sin(s * 11 + seed + t) + .45 * np.sin(s * 23 + seed * 2 + t * 1.3)); y = base + 16 * wave(s, seed + 1, 3, t) + 9 * wave(s, seed + 2, 7, t) - fold * .35 * np.cos(s * 11 + seed + t)
    strip = np.cumsum(r.random(n + 1) < rays / n); tone = r.random(strip.max() + 1)[strip]; y = y + 9 * (r.random(strip.max() + 1)[strip] - .5); h = tall * (.62 + .22 * wave(s, seed + 3, 6, t) + .42 * r.random(strip.max() + 1)[strip])
    order = sorted(range(n), key=lambda i: x[i + 1] > x[i])                                        # what folds back lies behind
    for i in order:
        near = x[i + 1] > x[i]
        if grain and r.random() < .55 * grain: continue
        a = amp * (.45 + .55 * tone[i]) * (1 if near else .6) * min(1, 6 * s[i], 6 * (1 - s[i])); hh = h[i]; b = y[i]
        st = ((0, '#58ffa4', 0), (.05, '#c9ffd9', a * .9), (.10, '#7dffb4', a * .92), (.24, '#2fe598', a * .74), (.44, '#1fb9a4', a * .46), (.64, '#3a7ee0', a * .30), (.84, '#8a5cf2', a * .22), (1, '#b06cf5', 0)) if near else \
             ((0, '#2bbf94', 0), (.06, '#4be0a8', a), (.18, '#1f9f8e', a * .7), (.5, '#2468b0', a * .4), (.8, '#5b42c0', a * .2), (1, '#5b42c0', 0))
        p = skia.Paint(AntiAlias=False); p.setShader(lin((0, b), (0, b - hh), st)); x1, x2 = sorted((x[i], x[i + 1]))
        c.drawRect(skia.Rect.MakeLTRB(x1, b - hh, x2 + .02, b), p)

def star4(c, x, y, r, a):
    p = skia.Path(); q = r * .13
    for i in range(8): u = i * math.pi / 4; d = r if i % 2 == 0 else q; (p.moveTo if i == 0 else p.lineTo)(x + d * math.sin(u) * (.72 if i in (2, 6) else 1), y - d * math.cos(u))
    p.close(); c.drawCircle(x, y, r * .8, fill('#9fd8ff', a * .30, r * .45)); c.drawPath(p, fill('#ffffff', a))

def spruce(c, x, foot, h, rng, near):
    """A tree in tiers, each with its cap of snow: two flat tones and no line, as backgrounds are painted."""
    w = h * .40; n = 5 if h > 40 else 4; dark, mid, snow, shade = ('#0a1838', '#122a55', '#a9d9ee', '#5f9ac6') if near else ('#17346a', '#1d427c', '#7fb6d8', '#4d86b6')
    c.drawRect(skia.Rect.MakeLTRB(x - h * .02, foot - h * .1, x + h * .02, foot + 1), fill(dark))
    for i in range(n):
        u = i / n; top = foot - h + h * .80 * u ** 1.05; bot = top + h * (.30 + .10 * u); ww = w * (.30 + .70 * (i + 1) / n) * .5; lean = rng.normal(0, .02) * h
        z = [(x + lean * .3, top)] + [(x + ww * (v if j % 2 == 0 else v * .80), top + (bot - top) * (v ** 1.15) + (0 if j % 2 == 0 else -h * .012)) for j, v in enumerate((.35, .42, .68, .74, 1.0))]
        zl = [(x - ww * (v if j % 2 == 0 else v * .80), top + (bot - top) * (v ** 1.15) + (0 if j % 2 == 0 else -h * .012)) for j, v in enumerate((.38, .44, .66, .75, 1.0))][::-1]
        hem = [(x + ww * q, bot - h * (.035 if j % 2 == 0 else .0)) for j, q in enumerate((.72, .45, .15, -.15, -.45, -.72))]
        c.drawPath(poly(z + hem + zl), fill(dark)); c.drawPath(poly([z[0]] + z[1:4] + [(x + ww * .25, bot - h * .05), (x + ww * .1, top + h * .08)]), fill(mid))
        cap = [z[0], (x + ww * .42, top + (bot - top) * .40), (x + ww * .62, top + (bot - top) * .66), (x + ww * .30, top + (bot - top) * .50), (x + ww * .08, top + (bot - top) * .62), (x - ww * .2, top + (bot - top) * .42), (x - ww * .5, top + (bot - top) * .60), (x - ww * .38, top + (bot - top) * .36)]
        c.drawPath(poly(cap), fill(snow)); c.drawPath(poly([z[0], cap[-1], cap[-2], cap[-3], (x - ww * .08, top + (bot - top) * .3)]), fill(shade))

def cottage(c, x, y, s):
    """The next house in the village, with its lights on."""
    c.save(); c.translate(x, y); c.scale(s, s)
    c.drawRect(skia.Rect.MakeLTRB(-15, -13, 15, 1), fill('#1a1f45')); c.drawRect(skia.Rect.MakeLTRB(3, -13, 15, 1), fill('#262c5c'))
    c.drawRect(skia.Rect.MakeLTRB(7, -30, 11.5, -18), fill('#1a1f45')); c.drawRect(skia.Rect.MakeLTRB(6.4, -31.5, 12.1, -29.4), fill('#cfeaf5'))
    c.drawPath(poly([(-19, -11.5), (-3, -25.5), (13, -25.5), (19, -11.5)]), fill('#9fcfe6')); c.drawPath(poly([(-19, -11.5), (-3, -25.5), (1, -25.5), (-9, -11.5)]), fill('#5f98c4')); c.drawPath(poly([(-19, -11.5), (19, -11.5), (18, -9.6), (-18, -9.6)]), fill('#5387b4'))
    for a in (-11, -3, 7): c.drawRect(skia.Rect.MakeXYWH(a - 3, -10, 11, 11), fill('#ffb347', .35, 4)); c.drawRect(skia.Rect.MakeXYWH(a, -7.6, 4.6, 5), fill('#ffd977')); c.drawLine(a + 2.3, -7.6, a + 2.3, -2.6, ink(.6, '#7a3f22'))
    for i in range(6): c.drawCircle(9.5 + 1.8 * math.sin(i * 1.1) + i * 1.0, -34 - i * 5.2, 1.6 + i * .75, fill('#b9d8ee', .34 - .05 * i))
    c.restore()

def fox(c, x, y, s):
    """Revontulet: the fox whose tail throws sparks into the sky. It sits with its back to us, looking up at them."""
    c.save(); c.translate(x, y); c.scale(s, s)
    c.drawOval(skia.Rect.MakeLTRB(-19, -3, 17, 4), fill('#2f5f98', .55))
    tail = svg('M -5 -1 C -18 3 -30 -5 -29 -19 C -28.4 -29 -22 -36 -24.5 -46 C -14 -40 -11 -29 -13.5 -20 C -15 -13 -10 -9 -4 -8 Z'); tip = svg('M -28.2 -25.5 C -26.4 -32 -22.4 -37 -24.5 -46 C -14 -40 -11.4 -31 -12.8 -23.4 L -16.5 -27.5 L -19 -22.8 L -22.4 -28 L -25 -23 Z')
    c.drawPath(tail, fill('#b8ffe0', .55, 5)); c.drawPath(tail, fill('#f0813a')); c.drawPath(svg('M -5 -1 C -18 3 -30 -5 -29 -19 C -26 -8 -17 -3 -4 -4 Z'), fill('#b94a2c')); c.drawPath(tip, fill('#f4fff8')); c.drawPath(tail, ink(1.5))
    body = svg('M -10 0 C -14.5 -8 -11 -18 -4 -28 L 7 -28 C 10.4 -20 10.6 -12 9.4 -6 L 11 0 Z'); c.drawPath(body, fill('#f0813a')); c.save(); c.clipPath(body, True); c.drawPath(svg('M -14 2 C -15 -8 -11 -18 -4 -28 L -1 -28 C -7 -17 -8 -8 -2 2 Z'), fill('#c4532d')); c.drawPath(svg('M 4 -29 C 3 -20 4 -12 7.4 -6 L 12 -12 L 9 -29 Z'), fill('#fff4e6')); c.drawRect(skia.Rect.MakeLTRB(4.4, -4.6, 12, 1), fill('#3a2130')); c.restore()
    c.drawPath(body, ink(1.4)); c.drawPath(svg('M 3.4 -.6 C 5.4 -8 -1 -13.6 -6.6 -10.6'), ink(1.2)); c.drawPath(svg('M 4.6 -1 L 4.8 -7'), ink(1.0))
    ear = svg('M 1.6 -40 L 4.4 -49.4 L 9 -40.4 Z'); c.drawPath(ear, fill('#a9442a')); c.drawPath(ear, ink(1.3))
    head = svg('M -3.6 -26.4 C -6.4 -31 -5.4 -36 -2.4 -38.6 L -4.6 -49 L 4.6 -41.8 C 8 -42.2 11 -41.6 13.4 -40.4 L 20.6 -40.2 C 21.8 -38.6 20.6 -37 18.4 -35.8 C 14.6 -33.6 12 -30.6 8.6 -27.8 C 5 -24.6 -.6 -23.8 -3.6 -26.4 Z')
    c.drawPath(head, fill('#f58d43')); c.save(); c.clipPath(head, True); c.drawPath(svg('M 22 -38.4 C 15 -37.4 10 -36.4 6.4 -33 C 4 -30.6 2.4 -27 3.4 -23 L 12 -24 L 24 -36 Z'), fill('#fff4e6')); c.drawPath(svg('M -7 -22 L -7 -38 L -1.6 -38 C -3.4 -33 -2.4 -28 1 -23 Z'), fill('#c4532d')); c.restore()
    c.drawPath(svg('M -2.2 -39.6 L -3.4 -45.8 L 1.6 -41.8 Z'), fill('#3a2130')); c.drawPath(head, ink(1.4)); c.drawCircle(20.3, -39.2, 1.5, fill('#1b0f1e')); c.drawPath(svg('M 8.2 -37.6 C 9.4 -39.4 11.6 -39.6 12.8 -38.4'), ink(1.3))
    c.restore()

def sparks(c, x, y, seed, n, up, top):
    """What the tail throws: a trail that widens as it climbs into the lights."""
    r = np.random.default_rng(seed)
    for i in range(n):
        u = r.random() ** .8; q = x + (up - x) * u ** 1.4 + r.normal(0, 3 + 13 * u) + 5 * math.sin(u * 9); w = y + (top - y) * u; a = (1 - u * .55) * r.uniform(.5, 1); z = r.pareto(2.6) * .7 + .55
        if z > 1.5 and i % 2: star4(c, q, w, min(5.5, z * 2.0), a)
        else: c.drawCircle(q, w, min(z, 1.6) * 1.9, fill('#5dffc0', a * .25, 1.2)); c.drawCircle(q, w, min(z, 1.6) * .75, fill('#eafff4', a))

def field(k):
    S = skia.Surface(int(N * k), int(N * k)); c = S.getCanvas(); c.clear(0); c.scale(k, k); c.translate(-X0, -Y0); return S, c

def night_sky(c):
    """The sky and its stars, without the lights."""
    hor = 372.; r = np.random.default_rng(4)
    c.drawRect(skia.Rect.MakeXYWH(X0, Y0, N, N), fill('#000000', 1, 0, lin((0, Y0), (0, hor), ((0, '#0a0f3a'), (.35, '#101f5c'), (.70, '#163c7c'), (.92, '#23608f'), (1, '#3f8ba4')))))
    for i in range(3): x, y, w = r.uniform(520, 780), r.uniform(150, 290), r.uniform(70, 120); c.save(); c.translate(x, y); c.rotate(-32); c.drawOval(skia.Rect.MakeLTRB(-w, -w * .22, w, w * .22), fill(('#3d4fc0', '#6a49c4', '#2f6fc8')[i], .22, 16)); c.restore()
    for i in range(150): x, y, z = r.uniform(X0, X0 + N), Y0 + (hor - Y0 - 20) * r.random() ** 1.25, r.pareto(2.6) * .32 + .28; c.drawCircle(x, y, min(z, 1.1), fill(('#ffffff', '#bfe4ff', '#ffe9c4')[i % 3], r.uniform(.45, 1)))

def lights(c, px, py, L=1., t=0.):
    """The northern lights and the sparks of the grains, as a still. In the window they are worked out live: NorthernLights in Source/Plugin/Sky.h, which has the folds from here."""
    voices, grain, ens = py, max(0, px - .5) * 2, max(0, .5 - px) * 2
    if ens > .15 or voices < .8: curtain(c, 23, 246 - 24 * voices, .55 * L * (.5 + .5 * ens), 105, 10 + 8 * voices, 190 - 130 * voices, t, voices, grain)
    if ens > .15: curtain(c, 41, 340, .50 * L * ens, 78, 8, 150, t, voices, grain)
    curtain(c, 7, 318 + 6 * voices, .95 * L, 172 - 20 * voices, 14 + 26 * voices, 230 - 175 * voices, t, voices, grain)
    if grain: sparks(c, 640, 330, 9, int(170 * grain), 660, 150); sparks(c, 700, 330, 10, int(170 * grain), 600, 170)

def land(c):
    """All that stands before the lights: the seven large stars, the hills, the village and the fox."""
    for x, y, z, a in ((540, 158, 7, 1), (604, 184, 4.6, .9), (688, 152, 8.5, 1), (766, 196, 5, .9), (716, 214, 3.8, .8), (512, 212, 4, .8), (660, 238, 3.4, .7)): star4(c, x, y, z, a)
    # the land, far to near
    x = np.linspace(X0, X0 + N, 90); u = (x - X0) / N
    for y0, a, cells, sd, col, rim in ((358, 13, 4, 3, '#2a63a4', '#7fd0dc'), (367, 8, 5, 5, '#1f4a86', '#5fb4cc')):
        y = y0 - a * (.5 + .5 * wave(u, sd, cells)); c.drawPath(poly(list(zip(x, y)) + [(X0 + N, 470), (X0, 470)]), fill(col)); c.drawPath(poly(list(zip(x, y)), False), ink(1.0, rim, .75))
    tr = np.random.default_rng(12)
    for i in range(17): q = X0 + 20 + i * 18.5 + tr.normal(0, 5); spruce(c, q, 378 + tr.uniform(-1, 3), tr.uniform(15, 27), tr, False)
    y = 381 - 6 * (.5 + .5 * wave(u, 8, 3)); snow = poly(list(zip(x, y)) + [(X0 + N, 470), (X0, 470)])
    c.drawPath(snow, fill('#000000', 1, 0, lin((0, 374), (0, 458), ((0, '#a4dcdc'), (.22, '#6fb0d2'), (1, '#3f74b0'))))); c.save(); c.clipPath(snow, True)
    for d, sd, y0, a in (('#4f8ec4', 21, 398, 9), ('#3a72b0', 22, 424, 10), ('#2c5c9a', 23, 446, 8)): q = y0 + a * wave(u, sd, 3); c.drawPath(poly(list(zip(x, q)) + [(X0 + N, 470), (X0, 470)]), fill(d, .75)); c.drawPath(poly(list(zip(x, q)), False), ink(1.1, '#c9f3f0', .55))
    c.drawOval(skia.Rect.MakeLTRB(540, 380, 780, 408), fill('#7dffd0', .22, 9)); c.restore()
    cottage(c, 681, 392, .92)
    for q, f, h in ((499, 420, 96), (531, 410, 66), (556, 402, 44), (778, 418, 92), (752, 407, 58)): spruce(c, q, f, h, tr, True)
    sparks(c, 590.5, 389, 3, 46, 560, 292); fox(c, 610, 431, 1.0)

def sky(px=.35, py=.25, level=1., t=0., k=4):
    S, c = field(k); night_sky(c); lights(c, px, py, level, t); land(c); return S.makeImageSnapshot()

HALF = [(0, 0), (40, 3), (75, 18), (98, 45), (104, 78), (100, 105), (92, 126), (94, 140), (80, 146), (66, 160), (57, 183), (55, 202), (58, 222), (66, 236), (79, 244), (76, 254), (79, 268), (83, 286), (81, 308), (71, 331), (50, 348), (20, 354), (0, 355)]
WOOD = {'amber': ('#f08a2c', '#c4501f', '#8f2f1a', '#ffe7a8'), 'cherry': ('#d9602a', '#a43a1e', '#6f2318', '#ffc690'), 'umber': ('#c0692f', '#8a3f1f', '#5c2617', '#f2c088')}
def violin(c, x, foot, s, tilt, wood='amber'):
    base, shade, deep, shine = WOOD[wood]
    c.save(); c.translate(x, foot); c.rotate(tilt); c.scale(s, -s); w = 1.15 / s; line = '#2a0f14'
    h = curve(HALF[:8], 30) + curve(HALF[7:15], 30) + curve(HALF[14:], 30); full = [(a, b) for a, b in h] + [(-a, b) for a, b in h[::-1]]; body = poly(full)
    back = skia.Path(body); back.offset(15, -7); c.drawPath(back, fill('#7a2415')); c.drawPath(back, ink(w * 1.25, line))                                                     # the ribs, seen a little from the side
    for i in range(14): j = 8 + i * 5; c.drawLine(full[j][0], full[j][1], full[j][0] + 15, full[j][1] - 7, ink(w * .3, line, .35))
    c.drawPath(body, fill(base)); c.save(); c.clipPath(body, True)
    sh = skia.Path(body); sh.offset(-30, 16); c.drawPath(skia.Op(body, sh, skia.PathOp.kDifference_PathOp), fill(shade)); sh.offset(17, -9); c.drawPath(skia.Op(body, sh, skia.PathOp.kDifference_PathOp), fill(deep))
    c.drawPath(poly(curve([(-62, 160), (-40, 184), (-44, 214), (-60, 236)], 20) + [(-90, 236), (-90, 160)]), fill(shade, .55))
    gl = curve([(-88, 62), (-91, 92), (-78, 116)], 20); c.drawPath(poly(gl, False), ink(9, shine)); c.drawPath(poly(curve([(-81, 38), (-84, 46)], 6), False), ink(9, shine))
    gl = curve([(-68, 280), (-67, 306), (-52, 330)], 20); c.drawPath(poly(gl, False), ink(8, shine)); c.restore()
    m = skia.Matrix(); m.setScale(.885, .925, 0, 178); pf = skia.Path(); body.transform(m, pf); c.drawPath(pf, ink(w * .45, '#7a2415', .9))
    for d in (1, -1):                                                                              # f-holes
        f = curve([((38 + a) * d, 166 + b) for a, b in ((-15, 25), (-9, 33), (-4, 26), (-2, 12), (1, -2), (5, -18), (9, -31), (15, -25))], 40)
        c.drawPath(poly(f, False), ink(5.2, line)); c.drawCircle(23.5 * d, 190, 5.2, fill(line)); c.drawCircle(52.5 * d, 141, 6, fill(line))
    neck = poly([(-13, 340), (13, 340), (10.5, 480), (-10.5, 480)]); c.drawPath(neck, fill(shade)); c.drawPath(neck, ink(w, line))
    head = poly(curve([(-12, 474), (-15, 500), (-11, 530), (-20, 547), (-15, 570), (2, 577), (17, 566), (18, 548), (10, 532), (14, 500), (12, 474)], 60)); c.drawPath(head, fill(base)); c.save(); c.clipPath(head, True); c.drawRect(skia.Rect.MakeLTRB(3, 470, 30, 580), fill(shade)); c.restore(); c.drawPath(head, ink(w, line))
    sp = [((-1 + math.cos(a) * (14 - 2.0 * a)), 553 + math.sin(a) * (14 - 2.0 * a)) for a in np.linspace(.2, 6.0, 40)]; c.drawPath(poly(sp, False), ink(w * .8, line))
    for i, z in enumerate((488, 501, 514, 527)):
        d = 1 if i % 2 else -1; c.drawLine(11 * d, z, 20 * d, z, ink(5, line)); o = skia.Rect.MakeLTRB(min(18 * d, 34 * d), z - 7.5, max(18 * d, 34 * d), z + 7.5); c.drawOval(o, fill('#3b2536')); c.drawOval(o, ink(w * .7, line)); c.drawCircle(24 * d - 2, z + 2.5, 2.2, fill('#a58bb0'))
    fb = poly([(-20, 205), (20, 205), (12.5, 480), (-12.5, 480)]); c.drawPath(fb, fill('#2b1c33')); c.drawPath(poly([(-20, 205), (-11, 205), (-7, 480), (-12.5, 480)]), fill('#6b5a86')); c.drawPath(fb, ink(w * .8, line))
    tp = poly(curve([(-9, 18), (-21, 90), (-20, 122), (0, 130), (20, 122), (21, 90), (9, 18)], 40)); c.drawPath(tp, fill('#2b1c33')); c.drawPath(poly(curve([(-13, 60), (-15, 100), (-13, 116)], 12), False), ink(5, '#6b5a86')); c.drawPath(tp, ink(w * .8, line))
    for i in range(4): a = -8.5 + 5.7 * i; c.drawPath(poly([(a * .9, 122), (a * 1.25, 166), (a * .8, 478)], False), ink(w * .36, '#fff3d6'))
    br = poly([(-27, 158), (27, 158), (22, 172), (0, 177), (-22, 172)]); c.drawPath(br, fill('#ffe2a4')); c.drawPath(br, ink(w * .7, line))
    c.drawPath(body, ink(w * 1.35, line))
    lit = skia.Path(body); lit.offset(5.5, -2); c.drawPath(skia.Op(body, lit, skia.PathOp.kDifference_PathOp), fill('#fff0b0'))                                                 # lamp on this side,
    lit = skia.Path(back); lit.offset(-4.5, -4); c.drawPath(skia.Op(skia.Op(back, lit, skia.PathOp.kDifference_PathOp), body, skia.PathOp.kDifference_PathOp), fill('#6dffc6'))      # the lights in the sky on the other
    c.restore()

def lamp(c, x, foot, s):
    c.save(); c.translate(x, foot); c.scale(s, s); line = '#2a1412'; f = (0, -78)
    c.drawCircle(*f, 74, fill('#ffb347', .30, 0, rad(f, 74, ((0, '#ffd98a', .62), (.30, '#ffb347', .34), (.31, '#ffa53a', .22), (.60, '#ff9a30', .12), (.61, '#ff9a30', .07), (1, '#ff9a30', 0)))))      # light in rings, as it is painted on a cel
    glass = svg('M -9 -56 C -10.5 -62 -14.5 -68 -14 -77 C -13.6 -85 -8.6 -91 -8 -101 L -7.6 -116 L 7.6 -116 L 8 -101 C 8.6 -91 13.6 -85 14 -77 C 14.5 -68 10.5 -62 9 -56 Z')
    c.drawPath(glass, fill('#fff2c8', .20)); fl = svg('M 0 -58 C -7.4 -61 -8 -69 -4.6 -75.5 C -2.4 -80 -1.6 -84 .8 -93 C 3.2 -85 7.6 -78 7.2 -69.5 C 7 -63 4 -59.6 0 -58 Z')
    c.drawPath(fl, fill('#ff8a1f', .9, 3)); c.drawPath(fl, fill('#ffb02e')); m = skia.Matrix(); m.setScale(.62, .66, .2, -60); q = skia.Path(); fl.transform(m, q); c.drawPath(q, fill('#ffe97a')); m.setScale(.32, .36, .2, -61); q = skia.Path(); fl.transform(m, q); c.drawPath(q, fill('#ffffff'))
    c.drawPath(svg('M -9.6 -70 C -10.6 -78 -6.6 -86 -5.2 -96'), ink(2.0, '#ffffff', .85)); c.drawLine(-5, -101, -4.8, -109, ink(1.8, '#ffffff', .85)); c.drawPath(svg('M 10.6 -72 C 10.8 -78 8.6 -83 7.2 -88'), ink(1.1, '#aaffe0', .9)); c.drawPath(glass, ink(1.2, line, .9))
    def part(d, base, shade, light, clip=(2, 40)):
        p = svg(d); c.drawPath(p, fill(base)); c.save(); c.clipPath(p, True); c.drawPath(svg(shade), fill('#a8501c')); c.drawPath(svg(light), fill('#fff3b8')); c.restore(); c.drawPath(p, ink(1.5, line))
    part('M -24 0 C -24 -6 -13 -8 -7 -12 L -5.5 -22 L 5.5 -22 L 7 -12 C 13 -8 24 -6 24 0 Z', '#f0a93a', 'M 3 0 C 9 -6 2 -12 1.6 -24 L 30 -24 L 30 2 Z', 'M -18 -2.2 C -16 -5.4 -10 -7 -7 -9 L -6 -7 C -9 -5 -13 -4 -14 -2.2 Z')
    part('M -8 -20 C -19 -24 -23 -31 -22 -38 C -21 -45 -15 -48 -11 -50 L 11 -50 C 15 -48 21 -45 22 -38 C 23 -31 19 -24 8 -20 Z', '#f5b243', 'M 5 -18 C 14 -26 14 -42 5 -52 L 30 -52 L 30 -18 Z', 'M -17.6 -39 C -17 -43 -14 -45.6 -11 -46.6 L -9.6 -43.6 C -12 -42 -13.6 -40 -13.6 -36 Z')
    part('M -11.5 -50 L -10 -57 L 10 -57 L 11.5 -50 Z', '#e0922e', 'M 3 -48 L 3 -60 L 20 -60 L 20 -48 Z', 'M -9 -51.4 L -8.2 -55.6 L -5.6 -55.6 L -6 -51.4 Z')
    c.drawCircle(17, -52, 3.2, fill('#f5b243')); c.drawCircle(17, -52, 3.2, ink(1.2, line)); c.drawLine(11, -52, 14, -52, ink(1.4, line)); c.drawPath(svg('M 21.2 -41 C 22.4 -36 20.6 -29 14.6 -24.6'), ink(1.3, '#6dffc6'))
    c.restore(); star4(c, x - 15 * s, foot - 41 * s, 5, .95)

def candle(c, x, foot, h, s=1.):
    c.save(); c.translate(x, foot); c.scale(s, s); line = '#2a1412'; f = (0, -h - 9)
    c.drawCircle(*f, 46, fill('#ffb347', 1, 0, rad(f, 46, ((0, '#ffd98a', .50), (.34, '#ffb347', .24), (.35, '#ffa53a', .13), (.7, '#ff9a30', .07), (.71, '#ff9a30', .04), (1, '#ff9a30', 0)))))
    p = svg(f'M -5 0 L -5 {-h} C -2 {-h + 2.5} 2 {-h + 2.5} 5 {-h} L 5 0 Z'); c.drawPath(p, fill('#ffe9c4')); c.save(); c.clipPath(p, True); c.drawRect(skia.Rect.MakeLTRB(1.4, -h - 5, 6, 0), fill('#d99a62')); c.drawPath(svg(f'M -5 {-h} L -5 {-h + 9} C -4 {-h + 12} -2.6 {-h + 11} -2.4 {-h + 6} Z'), fill('#ffffff')); c.restore(); c.drawPath(p, ink(1.2, line)); c.drawLine(0, -h + 1, 0, -h - 3, ink(1.2, line))
    fl = svg(f'M 0 {-h - 2} C -4.6 {-h - 4} -4.4 {-h - 9} -2 {-h - 12} C -1 {-h - 14} -.4 {-h - 16} .4 {-h - 20} C 1.8 {-h - 15} 4.4 {-h - 11} 4 {-h - 7} C 3.8 {-h - 4} 2 {-h - 2.6} 0 {-h - 2} Z'); c.drawPath(fl, fill('#ff8a1f', .9, 2)); c.drawPath(fl, fill('#ffb02e')); m = skia.Matrix(); m.setScale(.5, .5, .1, -h - 3.4); q = skia.Path(); fl.transform(m, q); c.drawPath(q, fill('#fff3b0')); c.restore()

def bow(c, x, top, length, seed=0):
    """A bow hanging by its frog from a nail."""
    line = '#2a0f14'; y1 = top + length; c.save(); c.translate(x, 0); d = 3.4
    c.drawLine(-4.2, top + 26, -5.0, y1 - 9, ink(2.6, line)); c.drawLine(-4.2, top + 26, -5.0, y1 - 9, ink(1.5, '#f3ecdc'))
    st = [(0, top + 2), (d * .45, top + length * .3), (d * .5, top + length * .6), (-1.2, y1 - 8)]; st = curve(st, 40); c.drawPath(poly(st, False), ink(5.0, line)); c.drawPath(poly(st, False), ink(3.0, ('#b9502a', '#8f3a22')[seed % 2])); c.drawPath(poly([(a - .6, b) for a, b in st], False), ink(.8, '#ffc08a'))
    tip = svg(f'M 1.2 {y1 - 14} L 1.6 {y1 - 2} L -7.4 {y1 - 5} L -6.6 {y1 - 9.5} L -2.6 {y1 - 14} Z'); c.drawPath(tip, fill('#b9502a')); c.drawPath(tip, ink(1.1, line)); c.drawLine(-7.4, y1 - 5, 1.6, y1 - 2, ink(1.6, '#ffe9c4'))
    fr = svg(f'M -1.5 {top + 8} L -8 {top + 10} L -8 {top + 26} C -6 {top + 28} -3 {top + 26} -1.5 {top + 25} Z'); c.drawPath(fr, fill('#2b1c33')); c.drawPath(fr, ink(1.1, line)); c.drawCircle(-4.6, top + 17, 1.7, fill('#ffe9c4')); c.drawRect(skia.Rect.MakeLTRB(-2, top - 1, 2.2, top + 5), fill('#cfd6e2')); c.drawRect(skia.Rect.MakeLTRB(-2, top - 1, 2.2, top + 5), ink(1, line))
    for i in range(9): c.drawLine(-1.6, top + 31 + i * 2.6, 2.0, top + 30 + i * 2.6, ink(1.1, '#dfe5ef'))
    c.drawCircle(0, top - 3, 2.6, fill('#d9a04a')); c.drawCircle(0, top - 3, 2.6, ink(1, line)); c.restore()

def gouge(c, x, y, length, tilt, wide=5.):
    """A carving tool lying on the bench: turned handle, brass ferrule, steel."""
    line = '#2a0f14'; c.save(); c.translate(x, y); c.rotate(tilt); h = length * .46
    p = svg(f'M 0 -3.4 C {h * .3} -7.6 {h * .7} -6 {h} -3.2 L {h} 3.2 C {h * .7} 6 {h * .3} 7.6 0 3.4 C -2.4 2 -2.4 -2 0 -3.4 Z'); c.drawPath(p, fill('#e29a4c')); c.save(); c.clipPath(p, True); c.drawRect(skia.Rect.MakeLTRB(-5, 1.6, h + 2, 9), fill('#a9592a')); c.restore(); c.drawLine(h * .15, -3.2, h * .7, -3, ink(1.3, '#ffe7a8')); c.drawPath(p, ink(1.2, line))
    b = svg(f'M {h + 5} -1.8 L {length - 9} {-wide * .5} L {length} {-wide * .5} C {length + 3} -1 {length + 3} 1 {length} {wide * .5} L {length - 9} {wide * .5} L {h + 5} 1.8 Z'); c.drawPath(b, fill('#b9c8dc')); c.drawLine(h + 6, .9, length - 2, wide * .3, ink(1.2, '#6d82a4')); c.drawPath(b, ink(1.1, line)); f = skia.Rect.MakeLTRB(h - .5, -3.6, h + 6, 3.6); c.drawRect(f, fill('#f0b545')); c.drawRect(f, ink(1.1, line)); c.restore()

def shaving(c, x, y, r0, a0):
    q = [(x + r0 * math.cos(a0 + t * .5) * (1 - .06 * t), y + r0 * math.sin(a0 + t * .5) * (1 - .06 * t)) for t in range(13)]; c.drawPath(poly(q, False), ink(2.6, '#5a2a14')); c.drawPath(poly(q, False), ink(1.4, '#f5c27a'))

def night(c, draw, a, col='#0a1a44'):
    """Draws something as it stands in the dark: a takes the light away."""
    c.saveLayer(None, None); draw(); p = skia.Paint(Color=C(col, a), BlendMode=skia.BlendMode.kSrcATop); c.drawPaint(p); c.restore()

def things(room, k=2):
    """What is drawn on the sheet of a room, in units of the design (1840 x 880)."""
    S = skia.Surface(1840 * k, 880 * k); c = S.getCanvas(); c.clear(0); c.scale(k, k)
    if room == 'fx':
        for x, h in ((1656, 24), (1680, 36), (1705, 17)): c.drawOval(skia.Rect.MakeLTRB(x - 8, 402, x + 11, 408), fill('#1a0c14', .5, 1.4)); candle(c, x, 405, h)
    if room == 'bowshots':
        for i, x in enumerate((693, 707)): c.drawLine(x + 3, 110, x + 4, 862, ink(4, '#000008', .45)); bow(c, x, 98 + 7 * i, 756 - 12 * i, i)
        c.drawOval(skia.Rect.MakeLTRB(1060, 864, 1112, 873), fill('#000008', .5, 2)); lamp(c, 1084, 869, .80)
        for x, y, l, t, w in ((366, 848, 92, 0, 6), (470, 848, 86, 0, 8), (568, 848, 90, 0, 4)): gouge(c, x, y, l, t, w)
        for x, y, q, a in ((463, 849, 4.6, 1), (562, 850, 3.8, 3), (665, 849, 4.4, 5)): shaving(c, x, y, q, a)
    if room == 'presets':
        def hang(x, foot, s, wood, dark):
            top = foot - 575 * s; c.drawLine(x, top + 4 * s, x, 497 if foot - 575 * s < 560 else 606, ink(1.4, '#c9b48a', 1 - dark)); night(c, lambda: violin(c, x, foot, s, 0, wood), dark); y0 = 497 if top < 560 else 606; c.drawCircle(x, y0, 2.6, fill('#d9a04a', 1 - .6 * dark)); c.drawCircle(x, y0, 2.6, ink(1, '#2a0f14'))
        for x, f, s, w in ((78, 742, .37, 'umber'), (190, 742, .37, 'cherry'), (268, 772, .245, 'cherry'), (341, 772, .245, 'umber'), (412, 772, .245, 'amber')): hang(x, f, s, w, .66)
        for x, f, s, w in ((133, 816, .53, 'umber'), (304, 812, .32, 'amber'), (378, 812, .32, 'cherry')): hang(x, f, s, w, .16)
        c.drawOval(skia.Rect.MakeLTRB(1396, 860, 1456, 870), fill('#000008', .5, 2)); lamp(c, 1425, 866, .92)
        for x, s, t, w in ((1668, .185, -5, 'cherry'), (1716, .20, 3, 'amber'), (1762, .185, 8, 'umber')): c.drawOval(skia.Rect.MakeLTRB(x - 20, 861, x + 26, 870), fill('#000008', .5, 2)); violin(c, x, 867, s, t, w)
    return S.makeImageSnapshot()

def front(k=4):
    S = skia.Surface(int(N * k), int(N * k)); c = S.getCanvas(); c.clear(0); c.scale(k, k); c.translate(-X0, -Y0)
    c.drawOval(skia.Rect.MakeLTRB(500, 445, 566, 455), fill('#1a0c14', .55, 1.6)); c.drawOval(skia.Rect.MakeLTRB(716, 445, 790, 455), fill('#1a0c14', .60, 1.8))
    lamp(c, 528, 450, 1.0); violin(c, 749, 451, .272, 7); return S.makeImageSnapshot()

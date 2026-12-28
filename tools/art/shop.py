"""Jousimies, the Synth room: the violin maker's bench under a window.  shop.py <foxfires|lamplight|bluehour> <out.png> <scale> <samples>
The opening of the window stays transparent: the sky is drawn behind it (sky.py here, live code in the plugin later)."""
import sys, os, math; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy, kit; from kit import *
from mathutils import noise, Vector
mood, out, scale, samples = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4])
bpy.ops.wm.read_factory_settings(use_empty=True); S = bpy.context.scene; r = kit.R; M = {}
P = {'foxfires': dict(sky=1.0, skyc='#5fe0b0', lamp=.62, cold='#7f9fd2', fill=1.45, exp=.30),
     'lamplight': dict(sky=.40, skyc='#6fc0c8', lamp=1.45, cold='#7c93bf', fill=.85, exp=.25),
     'bluehour': dict(sky=1.5, skyc='#8fb4e8', lamp=.8, cold='#a9c2e6', fill=1.9, exp=.15)}[mood]
A = (1, 1, 1)
M['log']   = material('log', '#2a180c', '#46290f', '#6a4120', (.5, .8), 0, (.22, 4, 4), 2.2, .35, '#b98a54', .35)
M['logv']  = material('logv', '#2a180c', '#46290f', '#6a4120', (.5, .8), 0, (4, 4, .22), 2.2, .35, '#b98a54', .35)
M['maple'] = material('maple', '#371a07', '#562c09', '#744310', (.40, .55), 0, (5.5, 1, .5), 1.6, .06, '#c98a48', .3)          # flamed, under varnish
M['beam']  = material('beam', '#1d0d05', '#2e1808', '#40250c', (.55, .7), 0, (5.5, 1, .5), 1.6, .06, '#b07a40', .3)         # the same, older and darker: lettering stands on it
M['varn']  = material('varn', '#4e1d0a', '#7c3210', '#a5551d', (.2, .34), 0, (3, 1, .5), 2.0, .05, '#d08a44', .4)
M['blue']  = material('blue', '#13263f', '#1a3350', '#234063', (.6, .8), 0, (4, 4, .22), 1.5, .16, '#7d6a58', .30, .75)       # old milk paint, worn to the wood at the edges
M['blueh'] = material('blueh', '#11233b', '#182f4c', '#203c5e', (.6, .8), 0, (.2, 4, 4), 1.5, .14, '#7d6a58', .34, .75)
M['wall']  = material('wall', '#0c1c33', '#0f2340', '#132a4a', (.75, .85), 0, (.2, 4, 4), 1.0, .05, None, 0, .6, seedy=False)
M['slate'] = material('slate', '#08101d', '#0a1423', '#0d192b', (.65, .85), 0, A, 1.2, .08, seedy=False)
M['ebony'] = material('ebony', '#120f10', '#1e1a1b', '#2b2626', (.46, .58), 0, (1, 5, 1), 2.2, .05, '#4a4448', .35, .6)
M['ebony'].node_tree.nodes['Principled BSDF'].inputs['Specular IOR Level'].default_value = .16                            # oiled, not polished
M['beam'].node_tree.nodes['Principled BSDF'].inputs['Specular IOR Level'].default_value = .2
M['bone']  = material('bone', '#a8977a', '#c9b897', '#e0d3b6', (.35, .5), 0, A, 3, .05, None, 0, .7)
M['silver']= material('silver', '#6b7078', '#9aa0a8', '#c2c7cd', (.25, .4), 1, A, 3, .08, None, 0, .7)
M['brass'] = material('brass2', '#6e4a1c', '#94672a', '#b98a42', (.25, .45), 1, A, 2.4, .1, '#ffe2a0', .4)
M['dark']  = material('dark', '#04070d', '#050910', '#070c15', (.9, 1), 0, A, 2, 0, seedy=False)
M['inlay'] = material('inlay', '#5d5340', '#75694f', '#8d8064', (.5, .6), 0, A, 3, .05, None, 0, .7)
M['hair']  = material('hair', '#b8b2a2', '#d5cfbf', '#ece7da', (.4, .6), 0, (.2, 8, 8), 5, .1, None, 0, .5)
M['steel'] = material('steel', '#4a4e54', '#777c84', '#a5abb3', (.2, .4), 1, A, 3, .1)
M['spruce']= material('spruce', '#7c4413', '#a4621f', '#c4822f', (.22, .36), 0, (6, 1, .15), 2.4, .04, None, 0, .7)

def beam():
    slab(-1.5, 20, -.71, .4, -.35, .5, M['beam'], .05, .02, .35)
    slab(-1.5, 20, -.745, -.695, -.30, .5, M['ebony'], .012, .006, .5)                                # a dark strip under it, like purfling
def boards(x0, x1, z0, z1, n):
    slab(x0 - .1, x1 + .1, z0, z1, .2, .3, M['dark'], 0, 0, 2); w = (x1 - x0) / n; x = x0
    for i in range(n):
        ww = w * r.uniform(.86, 1.14) if i < n - 1 else x1 - x
        slab(x + .007, x + ww - .007, z0 + r.uniform(-.02, .02), z1, r.uniform(-.012, .012), .15, M['blue'], .018, .009, .4); x += ww

X0, X1, TOP, BOT = 4.8, 8.0, -1.36, -4.56                                                             # the opening is the pad's field
def window():
    # the log wall round it, cut through: deep reveals
    for q in ((4.56, X0 - .1, -4.86, -.6), (X1 + .1, 8.42, -4.86, -.6)): slab(*q, .06, .5, M['logv'], .03, .02, .35)
    for z0, z1 in ((-1.02, -.6), ): slab(4.5, 8.44, z0, z1, .05, .5, M['log'], .03, .02, .35)
    slab(4.62, 8.18, TOP + .02, -.96, -.10, .3, M['beam'], .03, .012, .3)                             # lintel, where Voices stands
    slab(4.52, 8.28, -4.88, BOT - .0, -.34, .9, M['beam'], .03, .012, .3)                             # sill, where Strings stands
    slab(X0 - .20, X0, BOT, TOP + .1, -.06, .3, M['maple'], .02, .01, .3); slab(X1, X1 + .20, BOT, TOP + .1, -.06, .3, M['maple'], .02, .01, .3)
    slab(X0 - .3, X0 + .0, BOT - .1, TOP + .3, .3, 1.0, M['log'], .01, .01, .3); slab(X1 - .0, X1 + .3, BOT - .1, TOP + .3, .3, 1.0, M['log'], .01, .01, .3)
    slab(X0 - .3, X1 + .3, TOP + .0, TOP + .3, .3, 1.0, M['log'], .01, .01, .3)
    cx, cz = (X0 + X1) / 2, (TOP + BOT) / 2; y = .92
    k = (24 + y) / 24; cam = (9.2, -2.0)                                                              # what is further in must still lie on the grid's middle lines
    wx, wz = cam[0] + (cx - cam[0]) * k, cam[1] + (cz - cam[1]) * k
    slab(wx - .035, wx + .035, BOT - .2, TOP + .2, y - .04, y + .04, M['logv'], .012, .004, .3); slab(X0 - .2, X1 + .2, wz - .035, wz + .035, y - .05, y + .03, M['log'], .012, .004, .3)
    slab(X0 - .3, X0 + .02, BOT - .3, TOP + .3, y - .05, y + .05, M['logv'], .01, .004, .3); slab(X1 - .12, X1 + .3, BOT - .3, TOP + .3, y - .05, y + .05, M['logv'], .01, .004, .3)

HALF = [(0, 0), (40, 3), (75, 18), (98, 45), (104, 78), (100, 105), (92, 126), (94, 140), (80, 146), (66, 160), (57, 183), (55, 202), (58, 222), (66, 236), (79, 244), (76, 254), (79, 268), (83, 286), (81, 308), (71, 331), (50, 348), (20, 354), (0, 355)]
def violin(at, s, tilt=0., lean=0., turn=0.):
    """A finished violin; s = units per millimeter. Built upright round its middle line, then placed."""
    parts = []; n0 = len(S.collection.objects); before = set(S.collection.objects)
    import numpy as np
    from scipy.interpolate import splprep, splev
    def smooth(seg):
        p = np.array(seg, float); t, _ = splprep(p.T, s=0, k=min(3, len(p) - 1)); return list(zip(*splev(np.linspace(0, 1, 26), t)))
    h = smooth(HALF[:8]) + smooth(HALF[7:15]) + smooth(HALF[14:]); full = h + [(-a, b) for a, b in h[::-1]]
    def plate(y, up, mat, k=1.0):                                                                     # arched: rings going in and up
        v, f = [], []; m = len(full); rings = [(1, 0), (.97, .0), (.93, 1.2), (.8, 6), (.6, 11), (.35, 14), (.05, 15)]
        for q, z in rings:
            for a, b in full: v.append((a * q * k * s, (y - up * z) * s, (178 + (b - 178) * (1 - (1 - q) * .92)) * s))
        for i in range(len(rings) - 1):
            for j in range(m): a, b = i * m + j, i * m + (j + 1) % m; f.append((a, b, b + m, a + m))
        return mesh('plate', v, f, mat, True)
    plate(0, 1, M['spruce']); plate(34, -1, M['varn'])
    v, f = [], []; m = len(full)
    for y in (1, 33):
        for a, b in full: v.append((a * .965 * s, y * s, (178 + (b - 178) * .975) * s))
    for j in range(m): f.append((j, (j + 1) % m, (j + 1) % m + m, j + m))
    mesh('ribs', v, f, M['varn'], True)
    def box(x0, x1, z0, z1, y0, y1, mat, bev=.8): return slab(x0 * s, x1 * s, z0 * s, z1 * s, y0 * s, y1 * s, M[mat], bev * s, 0, 9)
    box(-12, 12, 205, 475, -26, -20, 'ebony', 2); box(-11, 11, 350, 478, -20, 4, 'varn', 3)            # fingerboard, neck
    box(-17, 17, 20, 128, -24, -17, 'ebony', 4); box(-22, 22, 163, 167, -32, -13, 'bone', 1)           # tailpiece, bridge
    box(-10, 10, 476, 540, -16, 4, 'varn', 3)
    sp = [(0, (-6 + math.cos(t) * (15 - 2.1 * t)) * s, (556 + math.sin(t) * (15 - 2.1 * t)) * s) for t in [i * .4 for i in range(16)]]
    for dx in (-9, 0, 9): tube([(dx * s, b, c) for _, b, c in sp], 4.6 * s, M['varn'], [1.2 - .045 * i for i in range(16)])
    for i, z in enumerate((492, 505, 518, 531)):
        sd = 1 if i % 2 else -1; tube([(-14 * sd * s, -6 * s, z * s), (0, -6 * s, z * s), (14 * sd * s, -6 * s, z * s), (22 * sd * s, -6 * s, z * s)], 3 * s, M['ebony']); o = turned([(.001, -3), (7, -3), (8, 0), (7, 3), (.001, 3)], M['ebony'], (26 * sd * s, -6 * s, z * s), 'y', 16, 0, s)
    for i in range(4): x = -8.2 + 5.5 * i; tube([(x * 1.0 * s, -28 * s, 125 * s), (x * 1.1 * s, -33 * s, 166 * s), (x * .8 * s, -29 * s, 330 * s), (x * .7 * s, -27 * s, 478 * s)], .75 * s, M['silver'])
    for sd in (1, -1):                                                                                # f-holes
        tube([((38 + a) * sd * s, -(12.5) * s, (166 + b) * s) for a, b in ((-13, 27), (-9, 34), (-4, 28), (-3, 14), (0, 0), (4, -14), (6, -26), (11, -33), (15, -25))], 1.9 * s, M['dark'], [1.6, 1.2, 1, 1.2, 1.4, 1.2, 1, 1.2, 1.7])
    e = bpy.data.objects.new('violin', None); S.collection.objects.link(e)
    for o in set(S.collection.objects) - before - {e}: o.parent = e
    e.location = at; e.rotation_euler = (lean, tilt, turn); return e

def oil_lamp(x, y, z, s=1.0):
    turned([(.001, 0), (.24, 0), (.25, .03), (.16, .07), (.07, .12), (.06, .2), (.13, .25), (.20, .33), (.21, .41), (.15, .49), (.09, .51), (.10, .56), (.08, .58), (.001, .58)], M['brass'], (x, y, z), 'z', 48, .01, s)
# (the flame and its halo are drawn by the window: flame.py)
    g = bpy.data.materials.new('chimney'); g.use_nodes = True; t = g.node_tree; N = t.nodes; b = N['Principled BSDF']; b.inputs['Base Color'].default_value = rgb('#ffe9c8'); b.inputs['Roughness'].default_value = .08
    lw = N.new('ShaderNodeLayerWeight'); lw.inputs[0].default_value = .25; mr = N.new('ShaderNodeMapRange'); mr.inputs['To Min'].default_value = .05; mr.inputs['To Max'].default_value = .5; t.links.new(lw.outputs['Facing'], mr.inputs[0]); t.links.new(mr.outputs[0], b.inputs['Alpha'])
    c = turned([(.085, .56), (.10, .62), (.13, .70), (.125, .80), (.085, .92), (.075, 1.12), (.08, 1.2)], g, (x, y, z), 'z', 40, 0, s); c.visible_shadow = False
    light('POINT', (x, y - .02, z + .74 * s), '#ffa044', 62 * P['lamp'], .06)

def bow():
    """A finished bow on two pegs over the large knobs."""
    x0, x1, z, y = 8.75, 17.85, -.835, -.36
    n = 12; tube([(x0 + (x1 - x0) * i / n, y, z + .028 - .045 * math.sin(math.pi * i / n)) for i in range(n + 1)], .021, M['varn'], [1.25 - .4 * i / n for i in range(n + 1)])
    slab(x0 + .22, x1 - .10, z - .052, z - .040, y - .03, y + .02, M['hair'], 0, .0, 1)
    slab(x0 + .10, x0 + .52, z - .055, z + .005, y - .05, y + .05, M['ebony'], .012, .003, .2); turned([(.001, -.012), (.014, -.01), (.014, 0)], M['bone'], (x0 + .31, y - .05, z - .025), 'y', 20)
    slab(x0 - .07, x0 + .02, z + .008, z + .05, y - .025, y + .025, M['silver'], .008, 0, .2); slab(x0 + .55, x0 + 1.0, z + .003, z + .052, y - .028, y + .028, M['silver'], .01, 0, .2)
    slab(x1 - .12, x1 - .03, z - .055, z + .035, y - .02, y + .02, M['varn'], .01, .002, .1)

def purfling(a, b, c, d, y):
    for k, mat in ((.0, 'ebony'), (.016, 'inlay'), (.028, 'ebony')):
        i = .018 + k * .8; w = .009
        for q in ((a + i, b - i, d - i - w, d - i), (a + i, b - i, c + i, c + i + w), (a + i, a + i + w, c + i, d - i), (b - i - w, b - i, c + i, d - i)): slab(*q, y - .004, y + .02, M[mat], 0, 0, 3)

def bench():
    slab(-1.5, 20, -4.93, -4.8, -.62, .4, M['maple'], .05, .02, .3)
    slab(-1.5, 20, -9.6, -4.9, .06, .3, M['log'], .02, .01, .5)
    def drawer(x0, x1, y0, y1):
        a, b, c, d = x0 / 100 - .13, x1 / 100 + .13, -y1 / 100, -y0 / 100; y = -.08 + r.uniform(-.02, .02)
        slab(a, b, c, d, y, .1, M['blueh'], .03, .008, .35); purfling(a, b, c, d, y - .012)
    for q in ((40, 680), (720, 1040), (1080, 1320), (1360, 1520), (1560, 1800)): drawer(*q, 498, 634)
    for q in ((40, 200), (240, 400), (440, 840), (880, 1120), (1160, 1520), (1560, 1800)): drawer(*q, 645, 874)
    slab(-1.5, 20, -9.6, -8.77, -.2, .2, M['maple'], .04, .02, .4)
    for i in range(26):                                                                               # shavings, where the plane left them
        x = r.choice((4.45, 8.33, 18.25, 4.62)) + r.gauss(0, .1); q = r.uniform(.03, .06); y = r.uniform(-.55, -.35); a0 = r.uniform(0, 6)
        tube([(x + q * math.cos(a0 + t * .55) * (1 - .04 * t), y + .008 * t, -4.80 + q + q * math.sin(a0 + t * .55) * (1 - .04 * t)) for t in range(12)], .006, M['spruce'], res=1)

def slate():
    x0, x1, z0, z1 = 8.42, 18.16, -4.8, -2.68
    slab(x0, x1, z0, z1, .02, .1, M['slate'], .01, .005, .4)
    for q in ((x0 - .1, x1 + .1, z1 - .02, z1 + .08), (x0 - .1, x0 + .03, z0, z1), (x1 - .03, x1 + .1, z0, z1)): slab(*q, -.12, .1, M['maple'], .025, .008, .3)

KN = [('L', x, 146) for x in range(900, 1741, 120)] + [('S', x, 564) for x in (760, 840, 920, 1000, 1120, 1200, 1280, 1400, 1480, 1600, 1680, 1760)] + [('S', x, 564) for x in (240, 320, 400)] + [('S', 72, 768), ('S', 272, 768)] + [('S', x, y) for y in (304, 408) for x in (80, 160, 240, 320, 400)]
def knob(kind, px, py):
    q = .40 if kind == 'L' else .215; c = 0 if kind == 'L' else r.randrange(3); y0 = -.1 if py > 490 or room != 'synth' else -.02 if kind == 'S' else .02
    prof = [[(1, 0), (1, -.30), (.97, -.38), (.90, -.42), (.5, -.43), (.0001, -.43)],
            [(1, 0), (.99, -.3), (.93, -.42), (.84, -.47), (.4, -.49), (.0001, -.49)],
            [(1, 0), (1.01, -.22), (.95, -.38), (.86, -.43), (.5, -.42), (.0001, -.41)]][c]
    at = (px / 100, y0, -py / 100); t = (r.uniform(-.02, .02), r.uniform(0, 6.28), r.uniform(-.02, .02))
    turned(prof, M['ebony'], at, scale=q, dent=.004 if kind == 'L' else .008, tilt=t, seg=96)
    turned([(1.13, .05), (1.13, -.06), (1.09, -.10), (1.0, -.10)], M['varn'], (at[0], y0 + .02, at[2]), scale=q, dent=.004, tilt=(0, r.uniform(0, 6), 0), seg=72)     # a collar of varnished maple
    if kind == 'L': turned([(.905, -.415), (.895, -.432), (.868, -.434), (.86, -.42)], M['bone'], at, scale=q, tilt=t, seg=96)     # one thin ring of bone

room = next((a for a in sys.argv if a in ('fx', 'bowshots', 'presets')), 'synth')

def panel(x0, x1, y0, y1, y=-.05, mat='blueh'):
    """A painted panel with purfling, given in design units: the ground of one section."""
    a, b, c, d = x0 / 100, x1 / 100, -y1 / 100, -y0 / 100; y += r.uniform(-.015, .015); slab(a, b, c, d, y, .12, M[mat], .03, .008, .35); purfling(a, b, c, d, y - .012)
def frame(x0, x1, y0, y1, w=.09, y=-.12, mat='maple'):
    a, b, c, d = x0 / 100, x1 / 100, -y1 / 100, -y0 / 100
    for q in ((a - w, b + w, d - .01, d + w), (a - w, b + w, c - w, c + .01), (a - w, a + .01, c, d), (b - .01, b + w, c, d)): slab(*q, y, .12, M[mat], .025, .008, .3)
def logs(x0, x1, rows, hole=None):
    """A wall of logs under old blue paint; rows are their edges, hole = (x0, x1, y0, y1) leaves an opening."""
    for y0, y1 in zip(rows, rows[1:]):
        for a, b in ([(x0, x1)] if not hole or y1 <= hole[2] or y0 >= hole[3] else [(x0, hole[0]), (hole[1], x1)]):
            slab(a / 100, b / 100, -y1 / 100 + .003, -y0 / 100 - .003, -.05 + r.uniform(-.012, .012), .2, M['blueh'], .06, .010, .4)
def post(x, y0, y1, w=.15, y=-.16): slab(x / 100 - w, x / 100 + w, -y1 / 100, -y0 / 100, y, .3, M['maple'], .04, .012, .35)
def bracket(x, y, side, s=.24):
    """A carved corbel between a post and the beam over it."""
    p = [(0, 0), (s, 0), (s, -.05)] + [(s - s * .80 * math.sin(t), -.05 - (s * 1.5) * (1 - math.cos(t))) for t in [k * math.pi / 16 for k in range(1, 9)]] + [(0, -.05 - s * 1.5)]
    v = [(x / 100 + side * a, q, -y / 100 + b) for q in (-.14, .1) for a, b in p]; m = len(p); f = [tuple(range(m)), tuple(range(2 * m - 1, m - 1, -1))] + [(k, (k + 1) % m, (k + 1) % m + m, k + m) for k in range(m)]
    o = mesh('bracket', v, f, M['maple']); bpy.context.view_layer.objects.active = o; bevel(o, .02)
def opening(x0, x1, y0, y1, panes=(3, 1), deep=.55):
    """A window whose sky stays transparent; lintel and sill come from a frame of their own."""
    a, b, c, d = x0 / 100, x1 / 100, -y1 / 100, -y0 / 100
    for q in ((a - .2, a, c - .1, d + .1), (b, b + .2, c - .1, d + .1)): slab(*q, .0, deep + .2, M['logv'], .02, .01, .3)
    slab(a - .2, b + .2, d, d + .14, .0, deep + .2, M['log'], .02, .01, .3); slab(a - .2, b + .2, c - .16, c, -.0, deep + .3, M['maple'], .02, .01, .3)
    for i in range(1, panes[0] + 1): x = a + (b - a) * i / (panes[0] + 1); slab(x - .022, x + .022, c - .1, d + .1, deep - .03, deep + .03, M['logv'], .01, .003, .3)
    for i in range(1, panes[1] + 1): z = c + (d - c) * i / (panes[1] + 1); slab(a - .1, b + .1, z - .022, z + .022, deep - .035, deep + .025, M['log'], .01, .003, .3)

def behind(x0, x1, y0, y1):
    """The dark behind the wall, all but the window."""
    a, b, c, d = x0 / 100 - .15, x1 / 100 + .15, -y1 / 100 - .1, -y0 / 100 + .1
    for q in ((-1.5, a, -9.6, -.7), (b, 20, -9.6, -.7), (a, b, -9.6, c), (a, b, d, -.7)): slab(*q, .85, .95, M['dark'], 0, 0, 2)
def church():
    hole = (1575, 1790, 318, 404); behind(*hole); rows = [132, 190, 252, 316, 370, 425]
    for x0, x1 in ((24, 368), (392, 648), (672, 928), (952, 1448)): logs(x0, x1, rows)
    logs(1472, 1816, rows, hole); opening(*hole)
    slab(-1.5, 20, -1.34, -.80, -.16, .3, M['beam'], .04, .02, .35)                                    # the tie beam, where the chain of effects is
    for x in (12, 380, 660, 940, 1460, 1828): post(x, 130, 428)
    for x in (380, 660, 940, 1460): bracket(x, 134, 1); bracket(x, 134, -1)
    slab(-1.5, 20, -4.36, -4.20, -.24, .3, M['maple'], .04, .02, .35)
    panel(26, 930, 442, 872); slab(.36, 9.24, -8.0, -4.72, -.09, .0, M['slate'], .01, .004, .4); logs(954, 1816, [440, 503, 581, 639, 694, 759, 823, 874]); post(942, 434, 900, .10); post(12, 434, 900); post(1828, 434, 900)
    slab(-1.5, 20, -9.6, -8.80, -.2, .2, M['maple'], .04, .02, .4)
KFX = [(x, 344) for x in (80, 160, 240, 320, 440, 520, 720, 1000, 1080, 1160, 1240, 1320, 1400, 1520)] + [(x, 232) for x in (440, 520, 600, 720, 800, 880, 1520, 1600, 1680, 1760)] + [(x, 508) for x in (1000, 1080, 1160)]

def bows():
    slab(-1.5, 20, -9.6, -.7, .4, .5, M['log'], .02, .01, .6)
    boards(.24, 6.74, -8.72, -.78, 7)
    slab(6.80, 7.02, -8.72, -.78, .16, .3, M['dark'], 0, .01, .5)
    slab(3.52, 6.72, -8.62, -8.54, -.32, .1, M['maple'], .02, .006, .3)                                # a shelf for the gouges
    for q in ((712, 1816, 80, 160), (712, 1816, 450, 566), (712, 1134, 577, 872), (1146, 1816, 577, 872)): panel(*q)
    slab(7.12, 18.16, -4.46, -1.63, .02, .2, M['wall'], .01, .005, .4)
    sheet = slab(7.20, 18.00, -4.36, -1.68, -.075, -.066, M['paper'], .0, .006, .25)
    for x, z in ((7.26, -1.74), (17.94, -1.74), (7.26, -4.30), (17.94, -4.30)): turned([(.001, -.035), (.03, -.03), (.036, -.01), (.03, 0)], M['brass'], (x, -.07, z), 'y', 20)
    slab(-1.5, 20, -9.6, -8.80, -.2, .2, M['maple'], .04, .02, .4)
KBOW = [(x, 744) for x in (760, 840, 920, 1000)]

def store():
    boards(.24, 4.56, -8.74, -.78, 5); slab(4.70, 13.30, -8.74, -.80, .0, .1, M['wall'], .01, .004, .5); frame(472, 1328, 86, 868)
    hole = (1385, 1785, 742, 860); behind(*hole); w = (18.2 - 13.46) / 5
    for i in range(5):                                                                                # the same boards, cut where the window is
        a = 13.46 + w * i; slab(a + .007, a + w - .007, -7.30, -.78, r.uniform(-.012, .012), .15, M['blue'], .018, .009, .4)
    for q in ((13.46, 13.80, -8.74, -7.30), (17.90, 18.2, -8.74, -7.30)): slab(*q, 0, .15, M['blue'], .018, .009, .4)
    opening(*hole, panes=(3, 0)); slab(13.60, 18.08, -7.40, -7.27, -.12, .2, M['beam'], .02, .01, .3); slab(13.60, 18.08, -8.76, -8.60, -.3, .8, M['maple'], .03, .012, .3)
    slab(-1.5, 20, -9.6, -8.80, -.2, .2, M['maple'], .04, .02, .4)

M['paper'] = material('paper', '#c9b58c', '#d1be96', '#d9c7a0', (.85, .95), 0, A, 1.4, .05, None, 0, .5, seedy=False)
LAMP = {'synth': (5.20, .40, BOT + .72), 'fx': (16.82, .1, -3.70), 'bowshots': (10.85, -.8, -8.05), 'presets': (14.25, .2, -7.95)}[room]
if room != 'synth':
    beam(); {'fx': church, 'bowshots': bows, 'presets': store}[room]()
    for x, y in {'fx': KFX, 'bowshots': KBOW, 'presets': []}[room]: knob('S', x, y)
    bare = True; light('POINT', LAMP, '#ffa044', {'fx': 26, 'bowshots': 40, 'presets': 40}[room] * P['lamp'], .06)
    x, y, z = LAMP; light('AREA', (x, -2.6, z + .2), '#ff9a48', 120 * P['lamp'], 1.2, (x, 0, z - .2))
    light('AREA', (3.4, -7.5, 1.2), P['cold'], 700 * P['fill'], 7, (9.2, 0, -4.4)); light('AREA', (16.5, -9, 3.0), P['cold'], 700 * P['fill'], 6, (12, 0, -4))
    light('AREA', (12.5, -6.5, 1.5), '#ffd2a0', 170, 6, (12, 0, -2.5), 1.5)
    if room != 'bowshots': light('AREA', ({'fx': 16.8, 'presets': 15.85}[room], 1.4, z + .5), P['skyc'], 60 * P['sky'], 2.4, (x, -4, z - 1.4), .8)
    else: light('AREA', (2.0, -5.5, -1.5), P['skyc'], 45 * P['sky'], 4, (5, 0, -4.5))
    light('AREA', (9, -7, -1.0), '#ffc68e', 170 * P['lamp'] + 80, 8, (9.2, 0, -7), 2)
else:
    beam(); boards(.22, 4.52, -4.85, -.70, 5); window(); slate(); bench(); bow()
    slab(8.36, 18.26, -2.64, -.62, .1, .2, M['wall'], .02, .006, .4)
    for k in KN[:-10]: knob(*k)
    before = set(bpy.data.objects)
    for k in KN[-10:]: knob(*k)                                                                       # those of the instrument panel are drawn by the window, each where a tab has one
    if 'plain' in sys.argv: [bpy.data.objects.remove(o) for o in set(bpy.data.objects) - before]
    bare = 'bare' in sys.argv                                                                              # the window with an empty sill: lamp and violin are drawn (pad.py)
    if bare: light('POINT', (5.20, .40, BOT + .72), '#ffa044', 62 * P['lamp'], .06)
    else: oil_lamp(5.20, .42, BOT + .0, .98); violin((7.50, .52, BOT + .01), .00262, tilt=.10, lean=-.10, turn=-.25)
    slab(-3, .2, -9, .5, .6, .7, M['dark'], 0, .02, .5); slab(18.2, 21, -9, -.6, .3, .4, M['log'], 0, .02, .5)
    # light: the sky through the window, the lamp, and a little of the cold room itself
    K = P['sky']
    light('AREA', (6.4, 1.6, -2.7), P['skyc'], 200 * K, 3.0, (6.4, -4, -4.4), 3.0)                         # falls in over the sill
    light('AREA', (3.4, -7.5, 1.2), P['cold'], 520 * P['fill'], 7, (9.2, 0, -4.4)); light('AREA', (16.5, -9, 3.0), P['cold'], 520 * P['fill'], 6, (12, 0, -4))
    light('AREA', (7.2, -4.2, -2.0), P['skyc'], 160 * K, 3, (11, 0, -2.0))                                 # and shines on what stands beside it
    light('AREA', (5.0, -3.0, -4.0), '#ff9a48', 170 * P['lamp'], 1.2, (5.0, 0, -5.0))
    light('AREA', (12.5, -6.5, 1.5), '#ffd2a0', 130 * P['lamp'] + 130, 6, (13, 0, -1.2), 1.5)     # the lamp's light, thrown back by the room, on the knobs
    light('AREA', (9, -7, -1.0), '#ffc68e', 170 * P['lamp'] + 80, 8, (9.2, 0, -7), 2)
w = bpy.data.worlds.new('w'); S.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = rgb(P['cold']); w.node_tree.nodes['Background'].inputs[1].default_value = .10 * P['fill']
D = 24; cam = bpy.data.cameras.new('c'); co = bpy.data.objects.new('c', cam); S.collection.objects.link(co); S.camera = co
CZ = -2.0; co.location = (9.2, -D, CZ); co.rotation_euler = (math.pi / 2, 0, 0); cam.lens = 36 * D / 18.4; cam.shift_y = (-4.4 - CZ) / 18.4; cam.clip_end = 300
S.render.engine = 'CYCLES'; S.cycles.samples = samples; S.cycles.use_denoising = True; S.cycles.max_bounces = 4; S.cycles.use_adaptive_sampling = True; S.cycles.sample_clamp_indirect = 4; S.cycles.device = 'CPU'
S.render.film_transparent = True; S.render.image_settings.color_mode = 'RGBA'
S.render.resolution_x = int(1840 * scale); S.render.resolution_y = int(880 * scale); S.view_settings.view_transform = 'AgX'; S.view_settings.look = 'AgX - Medium High Contrast'; S.view_settings.exposure = P['exp']
if bare and room == 'synth': S.render.use_border = True; S.render.border_min_x, S.render.border_max_x, S.render.border_min_y, S.render.border_max_y = 440 / 1840, 850 / 1840, 1 - 500 / 880, 1 - 80 / 880
if 'plain' in sys.argv: S.render.use_border = True; S.render.border_min_x, S.render.border_max_x, S.render.border_min_y, S.render.border_max_y = 16 / 1840, 470 / 1840, 1 - 500 / 880, 1 - 240 / 880
S.render.filepath = out; S.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True)

# Draws the Sagittarius sign in bone before the northern lights, as an icon and as the pictures of the two installers, for Windows and for the Mac:
#   python3 tools/make_brand.py            (needs numpy, scipy and skia-python; writes Resources/Brand/ and installer/pictures/)
# The sign has the shape it has in the header of the window: sagittarius() in Source/Plugin/JousimiesLookAndFeel.h. The sky, the land and the fox are
# those of the pad: tools/art/pad.py.
import struct, sys, zlib
from pathlib import Path
import numpy as np

repo = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(repo / "tools" / "art"))
import skia, pad
PANEL, PRINT, INK = (0x00, 0x34, 0x71), (0xff, 0xff, 0xff), (0x0b, 0x10, 0x2c)
BONE = ((0xff, 0xfb, 0xee), (0xf1, 0xe0, 0xbd), (0xd3, 0xb0, 0x7c))                   # above, in the middle and below
STROKE = 0.142                                                   # of the sign's width, as in the window

def stroke(a, b, width):
    """The four corners of a straight stroke with square ends."""
    a, b = np.array(a, float), np.array(b, float)
    side = (b - a)[::-1] * (1, -1) / np.linalg.norm(b - a) * width / 2
    return [a + side, b + side, b - side, a - side]

def sign(x, y, size, w=None, head=0.44):
    at = lambda u, v: (x + u * size, y + v * size)
    w = w or STROKE * size; half = w / size / 2
    return [stroke(at(0.08, 0.92), at(0.90, 0.10), w),                                                                     # shaft
            stroke(at(head, 0.08), at(0.92 + half, 0.08), w), stroke(at(0.92, 0.08 - half), at(0.92, 1 - head), w),       # head
            stroke(at(0.20, 0.48), at(0.52, 0.80), w)]                                                                    # the bar across

def coverage(shapes, width, height, fine=8):
    """How much of every pixel lies inside one of the convex shapes, 0 to 1."""
    out = np.zeros((height, width), np.float32)
    xs = (np.arange(width * fine, dtype=np.float32) + 0.5) / fine
    for top in range(0, height, 64):                                                                               # (in strips, to stay small)
        rows = min(64, height - top)
        ys = (np.arange(rows * fine, dtype=np.float32)[:, None] + 0.5) / fine + top
        inside = np.zeros((rows * fine, width * fine), bool)
        for shape in shapes:
            one = np.ones_like(inside)
            for (ax, ay), (bx, by) in zip(shape, shape[1:] + shape[:1]): one &= (bx - ax) * (ys - ay) - (by - ay) * (xs - ax) <= 1e-4
            other = np.ones_like(inside)
            for (ax, ay), (bx, by) in zip(shape, shape[1:] + shape[:1]): other &= (bx - ax) * (ys - ay) - (by - ay) * (xs - ax) >= -1e-4
            inside |= one | other
        out[top:top + rows] = inside.reshape(rows, fine, width, fine).mean(axis=(1, 3))
    return out

def rounded(x, y, size, radius, steps=24):
    corners = [(x + size - radius, y + radius, -90), (x + size - radius, y + size - radius, 0), (x + radius, y + size - radius, 90), (x + radius, y + radius, 180)]
    return [np.array((cx + radius * np.cos(np.radians(start + 90 * k / steps)), cy + radius * np.sin(np.radians(start + 90 * k / steps)))) for cx, cy, start in corners for k in range(steps + 1)]

def flat(width, height, colour, alpha=1.0):
    return np.dstack([np.full((height, width), c, np.float32) for c in colour] + [np.full((height, width), alpha, np.float32)])

def lay(picture, mask, colour):
    """The colour over the picture, where the mask is. Alpha is not premultiplied."""
    below = picture[..., 3]; alpha = mask + below * (1 - mask)
    for c in range(3): picture[..., c] = np.where(alpha > 0, (colour[c] * mask + picture[..., c] * below * (1 - mask)) / np.maximum(alpha, 1e-6), colour[c])
    picture[..., 3] = alpha
    return picture

def png(picture, dots=None):
    """dots: how many of its pixels make a centimetre, where that matters."""
    bytes8 = np.dstack([picture[..., :3], picture[..., 3] * 255]).round().astype(np.uint8)
    if (bytes8[..., 3] == 255).all(): bytes8 = bytes8[..., :3]
    height, width, channels = bytes8.shape
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    rows = np.hstack([np.zeros((height, 1), np.uint8), bytes8.reshape(height, -1)])
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6 if channels == 4 else 2, 0, 0, 0)) + (chunk(b"pHYs", struct.pack(">IIB", dots * 100, dots * 100, 1)) if dots else b"") + chunk(b"IDAT", zlib.compress(rows.tobytes(), 9)) + chunk(b"IEND", b"")

def night(x, y, w, width, height, land=False):
    """A piece of the pad's picture, from x, y of the design, w wide there."""
    k = width / w; S = skia.Surface(width, height); c = S.getCanvas(); c.scale(k, k); c.translate(-x, -y)
    pad.night_sky(c); pad.lights(c, 0.62, 0.72)
    if land: pad.land(c)
    return np.dstack([S.makeImageSnapshot().toarray(colorType=skia.kRGBA_8888_ColorType)[..., :3].astype(np.float32), np.ones((height, width), np.float32)])

def bone(picture, x, y, side, w=None, head=0.44, line=0.030, fine=8):
    """The sign in bone with an ink line around it, as everything on the pad has one."""
    height, width = picture.shape[:2]; at = np.clip((np.arange(height) - y) / side, 0, 1); w = w or STROKE * side
    if line:                                                                       # (every stroke wider and longer by the line, on all sides)
        def grown(q): along = (q[1] - q[0]) / np.linalg.norm(q[1] - q[0]) * line * side; across = (q[0] - q[3]) / np.linalg.norm(q[0] - q[3]) * line * side; return [q[0] - along + across, q[1] + along + across, q[2] + along - across, q[3] - along - across]
        lay(picture, coverage([grown(q) for q in sign(x, y, side, w, head)], width, height, fine), INK)
    return lay(picture, coverage(sign(x, y, side, w, head), width, height, fine), [np.interp(at, (0, 0.5, 1), [b[c] for b in BONE])[:, None].astype(np.float32) for c in range(3)])

def icon(size):
    """The sign before the northern lights. Small ones get a larger sign, with a head that fills whole pixels, and a plain sky."""
    if size <= 64:
        side, air = 0.8 * size, round(size / 8); w = max(2, round(STROKE * side)); at = np.linspace(0, 1, size)
        x, y = size - air - 0.92 * side - w / 2, air - 0.08 * side + w / 2
        plain = np.dstack([np.repeat(np.interp(at, (0, 0.45, 1), v)[:, None], size, 1).astype(np.float32) for v in ((10, 14, 16), (18, 44, 112), (74, 118, 104))] + [np.ones((size, size), np.float32)])
        return bone(plain, x, y, side, w, (round(x + 0.42 * side) - x) / side, 0)
    side = 0.62 * size
    return bone(night(*SKY, size, size), (size - side) / 2, (size - side) / 2, side, fine=4 if size > 512 else 8)

SKY = (556, 172, 168)                                             # the piece of the sky behind the icon: x, y and width on the pad

def ico(sizes):
    pictures = [png(icon(s)) for s in sizes]; at = 6 + 16 * len(sizes); entries = b""
    for s, data in zip(sizes, pictures): entries += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(data), at); at += len(data)
    return struct.pack("<HHH", 0, 1, len(sizes)) + entries + b"".join(pictures)

brand, pictures = repo / "Resources" / "Brand", repo / "installer" / "pictures"
brand.mkdir(parents=True, exist_ok=True); pictures.mkdir(parents=True, exist_ok=True)
(brand / "icon.png").write_bytes(png(icon(1024)))
(brand / "icon-small.png").write_bytes(png(icon(32)))
# On a Mac an icon is a tile with round corners and air around it.
mac = bone(night(*SKY, 1024, 1024), 236, 236, 552, fine=4)
mac[..., 3] = coverage([rounded(100, 100, 824, 185)], 1024, 1024, 4)
(brand / "icon-mac.png").write_bytes(png(mac))
(brand / "Jousimies.ico").write_bytes(ico([16, 20, 24, 32, 40, 48, 64, 128, 256]))
# The Windows installer: a tall picture for its first and last page, and the sign in the corner of the others. One for every size of the letters.
for name, width, height in (("100", 202, 386), ("125", 269, 515), ("150", 336, 643), ("175", 403, 772), ("200", 430, 824), ("250", 534, 1022)):
    side = 0.52 * width
    (pictures / f"side-{name}.png").write_bytes(png(bone(night(545, 146, 158, width, height, True), (width - side) / 2, 0.27 * height - side / 2, side)))
for name, size in (("100", 58), ("125", 77), ("150", 97), ("175", 116), ("200", 124), ("250", 159)):
    side = 0.62 * size
    (pictures / f"corner-{name}.png").write_bytes(png(lay(flat(size, size, PRINT, 0.0), coverage(sign((size - side) / 2, (size - side) / 2, side), size, size), PRINT)))
# The Mac installer: the sign in the lower left corner of its window, under the list of its pages. In navy, and in white for a dark window. (144 dots
# to the inch, or a Mac draws it twice as large.)
for name, colour in (("light", PANEL), ("dark", PRINT)):
    (pictures / f"mac-{name}.png").write_bytes(png(lay(flat(340, 260, colour, 0.0), coverage(sign(74, 28, 168), 340, 260), colour), 57))
print("\n".join(f"{p.relative_to(repo)}  {p.stat().st_size}" for d in (brand, pictures) for p in sorted(d.iterdir())))

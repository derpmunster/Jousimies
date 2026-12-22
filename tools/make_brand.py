# Draws the Sagittarius sign as an icon and as the pictures of the two installers, for Windows and for the Mac:
#   python3 tools/make_brand.py            (needs numpy; writes Resources/Brand/ and installer/pictures/)
# The sign has the shape and the colours it has in the window: drawSagittarius() and Colours in Source/Plugin/JousimiesLookAndFeel.h.
import struct, zlib
from pathlib import Path
import numpy as np

repo = Path(__file__).resolve().parents[1]
PANEL, WELL, PRINT = (0x00, 0x34, 0x71), (0x00, 0x24, 0x53), (0xff, 0xff, 0xff)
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

def icon(size):
    """The sign in white on a navy square. Small ones get a larger sign, with a head that fills whole pixels."""
    if size <= 48:
        side, air = 0.8 * size, round(size / 8); w = max(2, round(STROKE * side))
        x, y = size - air - 0.92 * side - w / 2, air - 0.08 * side + w / 2
        return lay(flat(size, size, PANEL), coverage(sign(x, y, side, w, (round(x + 0.42 * side) - x) / side), size, size), PRINT)
    side = 0.66 * size
    return lay(flat(size, size, PANEL), coverage(sign((size - side) / 2, (size - side) / 2, side), size, size, 4 if size > 512 else 8), PRINT)

def ico(sizes):
    pictures = [png(icon(s)) for s in sizes]; at = 6 + 16 * len(sizes); entries = b""
    for s, data in zip(sizes, pictures): entries += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(data), at); at += len(data)
    return struct.pack("<HHH", 0, 1, len(sizes)) + entries + b"".join(pictures)

brand, pictures = repo / "Resources" / "Brand", repo / "installer" / "pictures"
brand.mkdir(parents=True, exist_ok=True); pictures.mkdir(parents=True, exist_ok=True)
(brand / "icon.png").write_bytes(png(icon(1024)))
(brand / "icon-small.png").write_bytes(png(icon(32)))
# On a Mac an icon is a tile with round corners and air around it.
mac = lay(flat(1024, 1024, PANEL, 0.0), coverage([rounded(100, 100, 824, 185)], 1024, 1024, 4), PANEL)
(brand / "icon-mac.png").write_bytes(png(lay(mac, coverage(sign(240, 240, 544), 1024, 1024, 4), PRINT)))
(brand / "Jousimies.ico").write_bytes(ico([16, 20, 24, 32, 40, 48, 64, 128, 256]))
# The Windows installer: a tall picture for its first and last page, and the sign in the corner of the others. One for every size of the letters.
for name, width, height in (("100", 202, 386), ("125", 269, 515), ("150", 336, 643), ("175", 403, 772), ("200", 430, 824), ("250", 534, 1022)):
    side = 0.60 * width
    (pictures / f"side-{name}.png").write_bytes(png(lay(flat(width, height, WELL), coverage(sign((width - side) / 2, 0.40 * height - side / 2, side), width, height), PRINT)))
for name, size in (("100", 58), ("125", 77), ("150", 97), ("175", 116), ("200", 124), ("250", 159)):
    side = 0.62 * size
    (pictures / f"corner-{name}.png").write_bytes(png(lay(flat(size, size, PRINT, 0.0), coverage(sign((size - side) / 2, (size - side) / 2, side), size, size), PRINT)))
# The Mac installer: the sign in the lower left corner of its window, under the list of its pages. In navy, and in white for a dark window. (144 dots
# to the inch, or a Mac draws it twice as large.)
for name, colour in (("light", PANEL), ("dark", PRINT)):
    (pictures / f"mac-{name}.png").write_bytes(png(lay(flat(340, 260, colour, 0.0), coverage(sign(74, 28, 168), 340, 260), colour), 57))
print("\n".join(f"{p.relative_to(repo)}  {p.stat().st_size}" for d in (brand, pictures) for p in sorted(d.iterdir())))

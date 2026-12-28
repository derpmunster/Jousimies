"""Makes the pictures of the window's Scene out of the rendered rooms:

    pack.py <folder of the renders> <Resources/Art>

The renders come from shop.py at scale 2: synth.png, bare.png (the window with an empty sill), plain.png (the instrument panel without its ten knobs and Vowels
without its three),
fx.png, bowshots.png and presets.png. What is a picture is drawn over them here (pad.py). Written are

    synth.jpg fx.jpg bowshots.jpg presets.jpg    a room each, 3680 x 1760
    sky.jpg                                      the night sky of the pad without its lights, 656 x 656
    front.png                                    what stands before the lights, with the frame of the window: the same field, clear where the sky is
    knobs.png                                    the ten knobs of the instrument panel, 40 to 440 by 260 to 452, and under them the three of Vowels, 516 to 612,
                                                 each fading into the panel at its edge
and Source/Plugin/SkyFolds.h                     how the curtains of the northern lights are folded, for Sky.h"""
import sys, numpy as np, skia, pad; from pathlib import Path; from PIL import Image, ImageDraw, ImageFilter
src, out = Path(sys.argv[1]), Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
pil = lambda i: Image.fromarray(i.toarray(colorType=skia.kRGBA_8888_ColorType)); load = lambda n: Image.open(src / n).convert('RGBA')
def soft(box, size, blur):
    m = Image.new('L', size, 0); ImageDraw.Draw(m).rectangle([v * 2 for v in box], fill=255); return m.filter(ImageFilter.GaussianBlur(blur))
def layer(draw, k=8):
    S, c = pad.field(k); draw(c); return pil(S.makeImageSnapshot()).resize((656, 656), Image.LANCZOS)
def well(im, x, y, w, h): im.alpha_composite(Image.new('RGBA', (w * 2, h * 2), (6, 13, 24, 176)), (x * 2, y * 2))      # the ground of a graph that is drawn often (EnvelopeEditor.cpp, FxPage.cpp)
def shade(im):
    """The dark behind the words Ensemble and Granular, so that they read on the brightest lights."""
    y, x = np.mgrid[0:656, 0:656] / 2. + .25; a = 0
    for cx in (38, 289): a = np.maximum(a, np.interp(np.hypot(x - cx, (y - 151) / .42) / 58, [0, .5, .75, 1], [.67, .63, .28, 0]))
    m = np.zeros((656, 656, 4), np.uint8); m[..., :3] = 5, 12, 24; m[..., 3] = a * 255 + .5; im.alpha_composite(Image.fromarray(m))
def jpeg(im, name): im.convert('RGB').save(out / name, quality=91, subsampling=0, optimize=True, progressive=False)
F = (952, 264, 952 + 656, 264 + 656)                                     # the field of the pad on a sheet

room = load('synth.png'); room = Image.composite(load('bare.png'), room, soft((446, 86, 844, 494), room.size, 3))
knobs = Image.new('RGBA', (800, 576)); m = np.zeros((576, 800), np.float32)
for top, bottom, at, xs, ys in ((260, 452, 0, (80, 160, 240, 320, 400), (304, 408)), (516, 612, 192, (240, 320, 400), (564,))):
    knobs.paste(room.crop((80, top * 2, 880, bottom * 2)), (0, at * 2)); yy, xx = np.mgrid[0:(bottom - top) * 2, 0:800] / 2.
    for x in xs:
        for y in ys: dy = yy + top - y; d = np.hypot(xx + 40 - x, np.where(dy > 0, dy * .8, dy)); part = m[at * 2:at * 2 + len(yy)]; np.maximum(part, np.clip((33 - d) / 7, 0, 1), out=part)
knobs.putalpha(Image.fromarray((255 * m).astype(np.uint8))); knobs.save(out / 'knobs.png', optimize=True)
for box in ((36, 262, 446, 454), (206, 526, 434, 602)): room = Image.composite(load('plain.png'), room, soft(box, room.size, 3))
front = layer(pad.land); front.alpha_composite(room.crop(F)); front.alpha_composite(pil(pad.front(8)).resize((656, 656), Image.LANCZOS)); shade(front); front.save(out / 'front.png', optimize=True)
sky = layer(pad.night_sky); jpeg(sky, 'sky.jpg')
sheet = Image.new('RGBA', room.size, (8, 12, 22, 255)); sheet.alpha_composite(room); hole = sky.copy(); hole.alpha_composite(front); sheet.paste(hole, F[:2]); well(sheet, 968, 280, 472, 200); jpeg(sheet, 'synth.jpg')

for name in ('fx', 'bowshots', 'presets'):
    room = load(name + '.png').resize((3680, 1760), Image.LANCZOS); sheet = Image.new('RGBA', room.size, (8, 12, 22, 255))
    if name != 'bowshots':                                               # a piece of the same sky in the window of the room
        (x0, y0, x1, y1), (a, b, c, d) = {'fx': ((1560, 305, 1805, 415), (520, 262, 800, 387.7)), 'presets': ((1370, 730, 1800, 872), (480, 286, 802, 392.3))}[name]; k = 8
        s = pil(pad.sky({'fx': .5, 'presets': .3}[name], {'fx': .8, 'presets': .3}[name], k=k)).crop([int(v * k) for v in (a - 476, b - 132, c - 476, d - 132)]); sheet.paste(s.resize(((x1 - x0) * 2, (y1 - y0) * 2), Image.LANCZOS), (x0 * 2, y0 * 2))
    sheet.alpha_composite(room); sheet.alpha_composite(pil(pad.things(name)))
    if name == 'fx': well(sheet, 40, 476, 880, 320)
    jpeg(sheet, name + '.jpg')

folds = [[np.random.default_rng(seed + i).uniform(0, 6.28, cells + 3) for i, cells in ((1, 3), (2, 7), (3, 6))] for seed in (23, 41, 7)]
rows = ',\n'.join('    { { ' + ' }, { '.join(', '.join(f'{v:.3f}f' for v in w) for w in c) + ' } }' for c in folds)
(Path(__file__).resolve().parents[2] / 'Source/Plugin/SkyFolds.h').write_text(f"""// Written by tools/art/pack.py from the drawing the owner approved: never by hand.
#pragma once
namespace jousimies
{{
/** For each of the three curtains: the phases of its slow wave, of its quick one and of its height. */
inline constexpr float kSkyFolds[3][3][10] = {{
{rows} }};
}}
""")

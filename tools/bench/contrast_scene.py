#!/usr/bin/env python3
"""Measures the words of the Scene against the picture they stand on. Needs a window (tools/bench/build_window.py), an X server, numpy, scipy and pillow:

    python3 tools/bench/contrast_scene.py build/window <a folder for the pictures>

Every page is taken with and without its print told apart by the art it lies on (Resources/Art); every spot with letters counts. Words that
are switched off are the same letters with their strength taken back (kDimming). The two words on the pad are measured on the brightest
lights at nine places of the pad. The lowest half per cent is left out: it is the edge of a letter, not what is behind it."""
import re, subprocess, sys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import uniform_filter
repo = Path(__file__).resolve().parents[2]; tool, out = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(); out.mkdir(parents=True, exist_ok=True)
off = float(re.search(r"kDimming\[\] = \{ ([\d.]+)f", (repo / "Source/Plugin/JousimiesLookAndFeel.h").read_text())[1])
lin = lambda v: np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4); lum = lambda a: lin(a) @ np.array([.2126, .7152, .0722])
load = lambda p: np.asarray(Image.open(p).convert('RGB').resize((1840, 880), Image.LANCZOS)) / 255.
soft = np.array([0xc9, 0xd3, 0xe2]) / 255; ink = np.array([0xf6, 0xee, 0xdd]) / 255
pages = {'synth': 1210, 'fx': 1285, 'bowshots': 1375, 'presets': 1490}
cmd = ['look', 'Scene', 'preset', 'Full String Orchestra', 'wait', '300']
for n, x in pages.items(): cmd += ['click', x, '36', 'move', '1140', '874', 'wait', '900', 'shot', out / f'{n}.png', '1']
cmd += ['click', '1210', '36', 'on', '57', '1', 'on', '64', '1', 'on', '69', '1']
for x in (0, .5, 1):
    for y in (0, .4, 1): cmd += ['set', 'xyX', x, 'set', 'xyY', y, 'wait', '900', 'shot', out / f'pad{x}{y}.png', '1']
subprocess.run([str(tool)] + [str(c) for c in cmd], check=True, stdout=subprocess.DEVNULL)
bad = False
for n in pages:
    page, sheet = load(out / f'{n}.png'), load(repo / f'Resources/Art/{n}.jpg'); text = (lum(page) > .30) & (np.abs(page - sheet).max(2) > .25); text[:, 1816:] = False
    if n == 'synth': text[132:460, 476:804] = False                                          # (the pad has its own turn)
    if n == 'bowshots': text[163:446, 720:1800] = False                                      # (ink on paper, not print on wood)
    bg = uniform_filter(sheet, (3, 3, 1)); L = lum(bg)
    for what, share, least in (('soft', 1, 4.5), ('switched off', off, 4.5)):
        c = ((lum(bg * (1 - share) + soft * share) + .05) / (L + .05))[text]; low = np.percentile(c, .5); bad |= low < least
        print(f'{n:9} {what:13} lowest {low:.1f}  median {np.median(c):.1f}' + ('  TOO LOW' if low < least else ''))
for word, x0, x1 in (('Ensemble', 486, 546), ('Granular', 738, 792)):
    v = []
    for x in (0, .5, 1):
        for y in (0, .4, 1):
            a = load(out / f'pad{x}{y}.png')[274:294, x0:x1]; L = lum(a); rows = np.concatenate([L[:2], L[-3:]])       # just above and just under the letters
            v.append((lum(ink) + .05) / (np.percentile(rows, 97) + .05))
    bad |= min(v) < 4.5; print(f'pad       {word:13} lowest {min(v):.1f}  over nine places' + ('  TOO LOW' if min(v) < 4.5 else ''))
sys.exit(int(bad))

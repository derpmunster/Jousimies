#!/usr/bin/env python3
"""Checks the Dark and the Light look for contrast, from the colors in JousimiesLookAndFeel.h:

    python3 tools/bench/contrast.py

Words 7 to 1 with all they can stand on, words that are switched off 4.5 to 1, lines and marks that mean something 3 to 1.
(The Scene is a picture: tools/bench/contrast_scene.py measures it where the words stand.)"""
import re, sys
from pathlib import Path

code = (Path(__file__).resolve().parents[2] / "Source/Plugin/JousimiesLookAndFeel.h").read_text()
names = re.search(r"struct Palette\s*\{\s*juce::Colour (.*?);", re.sub(r"//.*", "", code), re.S)[1]
names = [n.strip() for n in names.split(",") if n.strip()]
rows = [[int(x, 16) & 0xffffff for x in re.findall(r"0x[0-9a-f]{8}", r)] for r in re.search(r"kPalettes\[\]\[\d+\] = \{(.*?)\} \};", code, re.S)[1].split("}")]
dims = [float(v) for v in re.search(r"kDimming\[\] = \{(.*?)\}", code)[1].replace("f", "").split(",")]

parts = lambda c: [c >> s & 255 for s in (16, 8, 0)]
def light(c):
    r, g, b = [p / 12.92 if p <= .04045 else ((p + .055) / 1.055) ** 2.4 for p in (v / 255 for v in c)]
    return .2126 * r + .7152 * g + .0722 * b
def contrast(a, b):
    a, b = sorted((light(a), light(b))); return (b + .05) / (a + .05)

ground = "panel well stripe"
RULES = [(7.0, "print", ground + " raised careful"), (7.0, "soft", ground), (4.5, "soft", "raised"), (7.0, "onIvory", "ivory"), (7.0, "pointer", "disc"), (4.5, "onIvory", "gold"),
         (3.0, "line bar gold red", "panel well"), (3.0, "gold", "stripe"), (3.0, "disc", "ivory")]
OFF = [(4.5, "print soft", ground), (4.5, "print", "raised")]                       # the same words with their strength taken back
bad = 0
for look, row, dim in list(zip(("Scene", "Dark", "Light"), rows, dims))[1:]:
    assert len(row) == len(names), (look, len(row), len(names)); c = dict(zip(names, map(parts, row)))
    for rules, share, what in ((RULES, 1, ""), (OFF, dim, " (off)")):
        for least, over, under in rules:
            for a in over.split():
                for b in under.split():
                    if look == "Light" and (a, b) == ("onIvory", "gold"): continue      # (a letter on a sounding key is white there)
                    k = contrast([share * x + (1 - share) * y for x, y in zip(c[a], c[b])], c[b])
                    if k < least: bad += 1; print(f"{look}: {a}{what} on {b} is {k:.1f}, and should be {least:g}")
print("contrast is as it should be" if not bad else f"{bad} too low"); sys.exit(bad > 0)

"""The mouths of the chants: writes Source/DSP/ChantShapes.h.

A throat is a pipe from the folds to the lips, wide here and narrow there. ChantMouth.h sings through such a pipe, cut
into pieces as long as sound travels in one sample at 48 or 44.1 kHz. This looks for the shape of that pipe, for each of the four kinds
of voices and each vowel: the one that is nearest to what a mouth looks like when it says that vowel, and whose first
five resonances are where recorded singers have them. It does so twice: for whoever sings in a choir (kChoirThroats in
VoicesChoir.h, and one vowel more) and for a trained voice that stands alone (SOLO and RING below).

    python3 tools/bench/chant_shapes.py          (from the root of the repository, about a minute and a half)
"""
import re, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SOUND = 35400.0                                      # cm/s, in warm damp air
KINDS = ("basses", "tenors", "altos", "sopranos")
LONG = (18.44, 17.70, 15.49, 14.75)                  # from the folds to the lips, in cm
RATES = (48000.0, 44100.0)
VOWELS = ("A", "E", "I", "O", "U", "AE", "OE", "Y", "OO")      # OO: the O with a tilde of Estonian, an O with spread lips
FOLDS, FOLDS_HIGH = 0.90, 0.075                      # what the shut folds give back, and how much sooner the high of it is gone (kFoldsGive, kFoldsHigh in ChantMouth.h)
CHEEKS = 0.94                                        # what is left of a wave that passes the soft cheeks (kCheeks in ChantMouth.h)
def soft_at(pieces): return (pieces - 4) | 1         # where those are (softAt in ChantMouth.h)
def lips(area):                                      # what the open lips give back, and how much sooner the high of it is gone (lipsBack in ChantMouth.h)
    x = area / (area + 2.0)
    return 0.95, 0.016 + x * (0.15 + 0.21 * x)

def measured():
    text = (ROOT / "Source/DSP/VoicesChoir.h").read_text()
    text = text[text.index("kChoirThroats[ChoirBus::kParts][kNumVowels] = {"):]
    rows = [[float(v) for v in re.findall(r"\d+(?=[,\s}])", r.split("//")[0])] for r in text.split("\n")[:80] if r.strip().startswith("{ {")][:40]
    table = {(k, v): rows[10 * k + j][:5] for k in range(4) for j, v in enumerate(VOWELS[:8])}
    for k in range(4):
        e, o = table[k, "E"], table[k, "O"]
        table[k, "OO"] = [1.10 * o[0], 1230.0 * (o[1] / 790.0) ** 0.6] + [0.5 * (a + b) for a, b in zip(e[2:], o[2:])]
    return table

# The same for somebody who has learnt to be heard over an orchestra: the larynx is low, the vowels are open, and the third, the
# fourth and the fifth resonance stand close together. That is the ring of a trained voice: lowest in a bass, highest in a soprano,
# who has less of it. The middle of nineteen recorded professionals (basses, tenors, altos, sopranos).
SOLO = {
    "A":  ((590,  980), (650, 1060), (690, 1130), (750, 1220)),
    "E":  ((440, 1560), (480, 1680), (520, 1830), (550, 1960)),
    "I":  ((300, 1720), (320, 1880), (330, 2250), (345, 2450)),
    "O":  ((445,  775), (485,  840), (500,  870), (525,  930)),
    "U":  ((350,  745), (375,  790), (360,  780), (375,  830)),
    "AE": ((560, 1420), (620, 1530), (690, 1640), (740, 1770)),
    "OE": ((420, 1330), (455, 1420), (470, 1500), (495, 1620)),
    "Y":  ((290, 1520), (310, 1640), (320, 1760), (335, 1900)),
    "OO": ((450, 1180), (490, 1240), (500, 1270), (530, 1340)),
}
RING = ((2130, 2420, 2760), (2560, 2860, 3230), (2850, 3400, 4050), (3100, 3700, 4400))
def trained(): return {(k, v): [*SOLO[v][k], *RING[k]] for k in range(4) for v in VOWELS}

# A first idea of every shape: where along the throat (0 folds .. 1 lips), and how wide (square centimetres)
FIRST = {
    "A":  [(0, .5), (.12, .5), (.18, 1.6), (.30, 1.0), (.45,  .9), (.55, 2.2), (.70, 5.0), (.85, 5.5), (1, 4.0)],
    "E":  [(0, .5), (.12, .5), (.18, 3.0), (.40, 4.0), (.55, 2.5), (.70, 1.3), (.85, 1.8), (1, 2.6)],
    "I":  [(0, .5), (.12, .5), (.18, 4.0), (.45, 5.5), (.58, 2.0), (.72, .45), (.85,  .5), (1, 2.0)],
    "O":  [(0, .5), (.12, .5), (.18, 2.0), (.32, 1.8), (.48,  .9), (.60, 1.8), (.75, 5.5), (.90, 5.0), (1,  .8)],
    "U":  [(0, .5), (.12, .5), (.18, 3.0), (.35, 4.5), (.55,  .7), (.68, 1.5), (.80, 5.0), (.92, 3.5), (1, .35)],
    "AE": [(0, .5), (.12, .5), (.18, 1.8), (.35, 1.8), (.55, 2.4), (.75, 3.0), (.88, 4.0), (1, 4.5)],
    "OE": [(0, .5), (.12, .5), (.18, 3.0), (.40, 4.0), (.55, 2.4), (.70, 1.5), (.85, 2.2), (1, 1.0)],
    "Y":  [(0, .5), (.12, .5), (.18, 4.0), (.45, 5.5), (.58, 2.0), (.72,  .5), (.85,  .8), (1,  .5)],
    "OO": [(0, .5), (.12, .5), (.18, 2.2), (.32, 2.4), (.50, 1.1), (.60, 1.6), (.75, 3.0), (.90, 3.0), (1, 2.6)],
}

def under_the_line(area):
    """The polynomial whose roots are the resonances, in steps of one piece (the ends lose the high from one pair of steps to the next)."""
    k, (give, high), n = (area[:-1] - area[1:]) / (area[:-1] + area[1:]), lips(area[-1]), len(area)
    right, left = np.array([1.0, 0.0, -high]), np.array([0.0, -give * (1 - high)])
    for i in range(n - 1, 0, -1):
        c, soft = k[i - 1], CHEEKS if i == soft_at(n) else 1.0
        m = max(len(right), len(left) + 1)
        r = np.zeros(m); r[:len(right)] += right / soft; r[1:1 + len(left)] += c * left; r /= 1 - c
        m = max(len(left) + 2, len(r) + 1)
        l = np.zeros(m); l[2:2 + len(left)] += soft * (1 + c) * left; l[1:1 + len(r)] += soft * c * r
        right, left = r, l
    whole = np.zeros(max(len(right), len(left)) + 2)
    whole[:len(right)] += right; whole[2:2 + len(right)] -= FOLDS_HIGH * right; whole[1:1 + len(left)] -= FOLDS * (1 - FOLDS_HIGH) * left
    return whole

def resonances(area, rate):
    r = np.roots(under_the_line(area)); r = r[r.imag > 1e-9]
    hz, wide = np.angle(r) * rate / (2 * np.pi), -np.log(np.abs(r)) * rate / np.pi
    order = np.argsort(hz); hz, wide = hz[order], wide[order]
    real = (wide < 900) & (hz > 120)
    return hz[real], wide[real]

def shape(job):
    """The nearest shape with these resonances (Gauss and Newton)."""
    kind, vowel, rate, wanted = job
    n = int(round(LONG[kind] * rate / SOUND))
    x0 = np.interp((np.arange(n) + .5) / n, [a for a, _ in FIRST[vowel]], np.log([b for _, b in FIRST[vowel]]))
    must, bend, x = np.array([120, 120, 80, 60, 50.0]), np.diff(np.eye(n), 2, axis=0), x0.copy()
    def off(x): return np.concatenate([must * np.log(resonances(np.exp(x), rate)[0][:5] / wanted), 1.2 * bend @ (x - x0), .55 * (x - x0)])
    r, careful = off(x), 1.0
    for _ in range(60):
        slope = np.array([(off(x + 1e-4 * e) - r) / 1e-4 for e in np.eye(n)]).T
        while careful < 1e8:
            step = np.clip(np.linalg.solve(slope.T @ slope + careful * np.eye(n), -slope.T @ r), -.5, .5)
            try: r2 = off(x + step)
            except ValueError: r2 = 9 * r
            if (r2 ** 2).sum() < (r ** 2).sum(): x, r, careful = x + step, r2, max(1e-6, .4 * careful); break
            careful *= 4
        if careful >= 1e8 or np.abs(step).max() < 1e-4: break
    return np.exp(x)

if __name__ == "__main__":
    tables = measured(), trained()
    jobs = [(k, v, rate, np.array(table[k, v], float)) for table in tables for rate in RATES for k in range(4) for v in VOWELS]
    with ProcessPoolExecutor() as pool: shapes = list(pool.map(shape, jobs))
    worst = 0.0
    for (k, v, rate, wanted), a in zip(jobs, shapes):
        hz, wide = resonances(a, rate); worst = max(worst, np.abs(hz[:3] / wanted[:3] - 1).max())
        if "-v" in sys.argv: print(f"{rate:.0f} {KINDS[k]:9s}{v:3s}", " ".join("%5.0f" % h for h in hz[:8]), "| wide", " ".join("%4.0f" % h for h in wide[:8]), "| %.2f to %.2f cm2" % (a.min(), a.max()))
    most = max(len(a) for a in shapes)
    out = ["""/*
  ==============================================================================
    Jousimies - ChantShapes.h

    How wide the throats of the chants are, from the folds to the lips, in square
    centimetres: for two sample rates, four kinds of voices and nine vowels.
    Written by tools/bench/chant_shapes.py, which looks for the shapes whose
    resonances are those of recorded singers. Do not edit it by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp::ChantShapes
{

""" + f"constexpr int   kRates = {len(RATES)}, kKinds = 4, kVowels = {len(VOWELS)}, kMost = {most};\n"
        + "constexpr float kRate[kRates] = { " + ", ".join("%.1ff" % r for r in RATES) + " };\n"
        + "constexpr float kLong[kKinds] = { " + ", ".join("%.2ff" % l for l in LONG) + " };        // from the folds to the lips (cm)\n"
        + "constexpr int   kPipes[kRates][kKinds] = { " + ", ".join("{ " + ", ".join(str(int(round(l * r / SOUND))) for l in LONG) + " }" for r in RATES) + " };\n\n"
        + "// (" + ", ".join(VOWELS) + ": OO is the O with a tilde of Estonian)"]
    i = 0
    for name, what in (("kArea", "whoever sings in a choir"), ("kSoloArea", "a trained voice that stands alone")):
        out += [f"/** The throat of {what}. */", f"inline constexpr float {name}[kRates][kKinds][kVowels][kMost] = {{"]
        for rate in RATES:
            out.append("  {")
            for k in range(4):
                out.append(f"    {{   // {KINDS[k]}, {rate / 1000:g} kHz")
                for v in VOWELS: out.append("        { " + ", ".join("%.2ff" % x for x in shapes[i]) + " },"); i += 1
                out.append("    },")
            out.append("  },")
        out += ["};", ""]
    out += ["/** Where the resonances of the trained ones are. */", "inline constexpr float kSoloHz[kKinds][kVowels][5] = {"]
    for k in range(4): out.append("    { " + ", ".join("{ " + ", ".join("%.1ff" % x for x in tables[1][k, v]) + " }" for v in VOWELS) + " },")
    out += ["};", "", "} // namespace jousimies::dsp::ChantShapes", ""]
    (ROOT / "Source/DSP/ChantShapes.h").write_text("\n".join(out))
    print(f"{len(shapes)} shapes, the first three resonances within {100 * worst:.2f} % of what was measured")

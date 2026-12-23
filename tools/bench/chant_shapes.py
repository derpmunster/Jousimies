"""The mouths of the chants: writes Source/DSP/ChantShapes.h.

A throat is a pipe from the folds to the lips, wide here and narrow there. ChantMouth.h sings through such a pipe, cut
into pieces as long as sound travels in one sample at 48 or 44.1 kHz. This has the shape of that pipe for each of the seven
kinds of voices and each vowel.

The shapes of A, E, I, O and U in FITTED were found by measuring: twenty professionals who sang these vowels as long notes
(softly, straight and loudly, on two notes each; the recordings are not part of this repository). The very pipe of
ChantMouth.h was bent, overtone by overtone, until it sounded as they do, for all singers of one kind at once. Between one
of them and the next lie 4 to 5 dB, and so far it is from each of them. What nobody sang is worked out from that: the contralto from
the mezzo-soprano, and the vowels AE, OE, Y and OO from their neighbours. So are three throats between each kind of voice and the
next, or a line would change its singer from one key to the next, and the same throats in the longer pieces of 44.1 kHz. For these
it looks for the pipe that is nearest to a given one and has its first five resonances in given places, and about as wide as given.

    python3 tools/bench/chant_shapes.py          (from the root of the repository, half a minute; -v prints all resonances)
"""
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
SOUND = 35400.0                                      # cm/s, in warm damp air
KINDS = ("bass", "baritone", "tenor", "countertenor", "contralto", "mezzo", "soprano")
PIECES = (25, 25, 24, 23, 22, 21, 20)                # how many pieces at 48 kHz, each 0.7375 cm long
STEPS = 4                                            # from one kind of voice to the next (kSteps in ChantShapes.h)
RATES = (48000.0, 44100.0)
VOWELS = ("A", "E", "I", "O", "U", "AE", "OE", "Y", "OO")      # OO: the O with a tilde of Estonian, an O with spread lips
FOLDS, FOLDS_HIGH = 0.90, 0.42                       # what the shut folds give back, and how much sooner the high of it is gone (kFoldsGive, kFoldsHigh in ChantMouth.h)
CHEEKS = 0.955                                       # what is left of a wave that passes the soft cheeks (kCheeks in ChantMouth.h)
def soft_at(pieces): return (pieces - 4) | 1         # where those are (softAt in ChantMouth.h)
def lips(area):                                      # what the open lips give back, and how much sooner the high of it is gone (lipsBack in ChantMouth.h)
    x = area / (area + 2.0)
    return 0.95, 0.016 + x * (0.15 + 0.21 * x)

# How wide each piece is, from the folds to the lips, in square centimetres
FITTED = {
    "bass": {
        "A": (0.91, 0.33, 0.93, 0.81, 1.14, 0.30, 0.30, 0.15, 0.22, 0.15, 0.41, 1.11, 1.80, 0.53, 1.24, 4.61, 10.73, 14.00, 3.20, 2.65, 11.93, 9.42, 14.00, 11.67, 4.44),
        "E": (0.18, 0.15, 0.17, 0.29, 2.11, 1.37, 6.81, 10.96, 3.54, 3.77, 4.02, 10.27, 7.50, 2.03, 1.01, 4.16, 7.44, 3.24, 2.06, 1.12, 2.81, 11.13, 14.00, 14.00, 2.60),
        "I": (0.68, 0.50, 1.09, 1.80, 6.95, 4.72, 4.44, 2.31, 3.10, 5.71, 4.64, 2.32, 0.39, 0.43, 1.28, 1.31, 0.89, 0.51, 0.38, 1.36, 2.37, 1.60, 4.30, 4.47, 1.92),
        "O": (0.17, 0.15, 0.16, 0.25, 1.81, 1.35, 3.72, 1.55, 1.22, 0.70, 1.83, 1.74, 1.70, 0.45, 0.62, 5.23, 14.00, 14.00, 10.87, 2.53, 3.74, 7.46, 10.06, 7.08, 0.58),
        "U": (0.22, 0.15, 0.50, 0.30, 3.12, 2.25, 6.38, 1.84, 1.89, 1.71, 4.12, 2.80, 2.15, 0.40, 0.95, 5.75, 14.00, 7.26, 2.38, 1.28, 3.01, 5.86, 4.22, 3.32, 0.28),
    },
    "baritone": {
        "A": (0.34, 0.24, 0.61, 0.60, 0.90, 1.33, 1.90, 1.89, 1.48, 1.20, 1.25, 1.60, 1.45, 0.59, 0.84, 1.25, 3.62, 13.27, 10.66, 5.35, 5.62, 14.00, 14.00, 6.26, 1.36),
        "E": (0.34, 0.25, 0.42, 0.46, 1.01, 1.30, 1.32, 0.91, 1.29, 3.77, 6.47, 4.10, 4.87, 3.57, 14.00, 14.00, 6.13, 2.14, 2.34, 4.77, 6.28, 2.57, 2.29, 3.46, 1.32),
        "I": (0.44, 0.27, 0.51, 0.62, 1.89, 2.28, 3.12, 2.74, 5.80, 14.00, 12.78, 7.03, 3.04, 1.99, 4.47, 4.80, 2.39, 0.94, 0.65, 1.41, 1.88, 0.60, 1.07, 1.93, 1.42),
        "O": (1.53, 0.89, 2.20, 1.39, 2.31, 1.78, 1.66, 1.07, 0.69, 0.57, 0.68, 0.87, 0.81, 0.48, 0.71, 1.53, 4.75, 9.41, 8.31, 3.47, 3.04, 8.68, 7.79, 4.51, 0.69),
        "U": (3.55, 1.87, 4.82, 2.70, 5.39, 2.86, 3.19, 1.58, 1.29, 1.31, 1.20, 1.21, 0.72, 0.67, 0.69, 1.46, 3.19, 3.00, 1.96, 1.77, 3.02, 8.11, 4.46, 2.48, 0.29),
    },
    "tenor": {
        "A": (0.54, 0.31, 0.50, 0.62, 0.72, 0.66, 0.56, 0.48, 0.53, 0.62, 0.89, 1.29, 1.53, 2.19, 2.82, 6.09, 13.47, 12.12, 8.58, 5.94, 8.98, 14.00, 4.92, 0.94),
        "E": (0.43, 0.25, 0.65, 0.62, 1.46, 1.22, 0.98, 1.52, 3.57, 6.42, 5.93, 3.35, 3.95, 7.46, 14.00, 8.73, 3.67, 3.44, 7.09, 9.47, 2.83, 1.96, 3.70, 1.32),
        "I": (3.80, 2.46, 5.21, 5.58, 12.18, 9.48, 8.04, 11.14, 14.00, 12.95, 6.43, 1.58, 1.54, 2.43, 3.29, 2.66, 1.11, 0.88, 2.91, 4.06, 2.23, 3.87, 7.33, 6.29),
        "O": (0.85, 0.41, 0.99, 0.66, 1.17, 0.69, 0.55, 0.48, 0.65, 0.71, 1.21, 0.89, 1.30, 1.39, 2.92, 8.71, 14.00, 14.00, 7.78, 5.84, 11.20, 12.18, 4.66, 0.51),
        "U": (0.57, 0.53, 1.58, 2.20, 3.61, 3.10, 2.87, 2.50, 2.91, 2.11, 1.95, 0.60, 0.65, 0.70, 1.54, 4.09, 4.23, 2.06, 1.57, 1.88, 4.16, 5.39, 1.40, 0.16),
    },
    "countertenor": {
        "A": (0.15, 0.23, 0.15, 0.51, 3.04, 1.85, 0.96, 0.95, 0.61, 1.05, 1.95, 1.12, 0.87, 1.08, 3.65, 14.00, 13.78, 11.45, 9.53, 5.67, 4.78, 1.90, 2.10),
        "E": (0.29, 0.16, 0.38, 0.66, 1.19, 0.58, 1.31, 5.24, 4.05, 3.25, 14.00, 13.83, 14.00, 4.46, 1.76, 1.49, 2.42, 3.59, 3.52, 2.74, 1.35, 3.72, 3.19),
        "I": (0.16, 0.15, 0.26, 0.23, 0.50, 0.90, 1.92, 2.65, 2.00, 4.40, 8.12, 12.79, 11.08, 5.52, 2.40, 3.07, 3.40, 2.54, 1.55, 1.31, 0.97, 0.99, 0.18),
        "O": (0.23, 0.36, 0.29, 0.29, 0.62, 0.90, 1.34, 1.14, 0.50, 0.81, 1.38, 0.65, 0.87, 0.84, 0.93, 3.88, 11.39, 14.00, 14.00, 11.93, 14.00, 4.13, 0.91),
    },
    "mezzo": {
        "A": (0.16, 0.15, 0.38, 0.41, 0.70, 1.05, 1.17, 0.99, 0.90, 1.50, 0.86, 0.49, 1.77, 5.57, 4.28, 4.78, 9.66, 14.00, 14.00, 5.65, 0.77),
        "E": (9.10, 4.83, 6.85, 8.93, 7.74, 3.09, 2.26, 5.08, 4.14, 1.75, 2.96, 4.63, 2.30, 1.40, 1.11, 1.61, 4.30, 12.24, 5.76, 13.10, 8.39),
        "I": (1.13, 0.90, 1.73, 5.56, 2.92, 3.63, 14.00, 13.22, 5.10, 1.40, 0.68, 0.80, 1.27, 0.73, 0.72, 1.06, 1.46, 2.15, 1.51, 2.69, 4.42),
        "O": (1.73, 1.53, 3.00, 3.48, 2.68, 1.32, 0.76, 1.18, 0.84, 2.50, 1.90, 2.78, 14.00, 14.00, 2.73, 1.41, 2.72, 2.62, 1.62, 0.85, 0.74),
        "U": (0.96, 1.31, 4.40, 9.35, 6.45, 3.17, 1.25, 1.23, 0.55, 0.48, 0.28, 0.21, 1.62, 4.99, 2.47, 1.15, 3.27, 8.73, 7.45, 4.57, 0.60),
    },
    "soprano": {
        "A": (0.15, 0.17, 0.28, 0.63, 0.83, 0.73, 1.00, 3.32, 1.15, 0.50, 0.42, 1.48, 5.58, 4.11, 5.41, 14.00, 12.05, 11.60, 7.15, 2.52),
        "E": (1.29, 1.21, 2.06, 1.68, 2.33, 1.79, 3.07, 4.02, 5.48, 4.21, 2.17, 1.81, 2.43, 2.96, 1.46, 0.68, 0.93, 1.21, 0.95, 0.46),
        "I": (3.78, 3.01, 2.98, 3.78, 2.79, 2.38, 3.14, 6.10, 0.76, 0.33, 0.28, 0.36, 0.31, 0.41, 0.58, 1.82, 9.69, 8.32, 14.00, 10.68),
        "O": (1.12, 2.26, 3.23, 8.17, 1.95, 1.31, 0.45, 2.36, 2.35, 1.56, 2.16, 3.26, 4.49, 4.81, 2.16, 0.98, 1.26, 1.65, 0.67, 0.53),
        "U": (1.45, 2.46, 4.26, 4.86, 3.61, 3.17, 2.90, 3.31, 3.23, 2.00, 0.98, 0.75, 0.92, 0.65, 0.33, 0.54, 2.18, 3.96, 1.83, 0.18),
    },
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
    return hz[real][:5], wide[real][:5]

def nearest(job):
    """The pipe that is nearest to this one and has these resonances, about as wide as that (Gauss and Newton). fifth: how much the last of them counts."""
    x0, wanted, width, rate, fifth = (*job, 1.0)[:5]
    n = len(x0)
    must, bend, x = np.array([120, 120, 80, 60, 40.0 * fifth]), np.diff(np.eye(n), 2, axis=0), x0.copy()
    def off(x):
        hz, wide = resonances(np.exp(x), rate)
        if len(hz) < 5: raise ValueError
        return np.concatenate([must * np.log(hz / wanted), 9 * np.array([1, 1, 1, 1, .5 * fifth]) * np.log(np.clip(wide, 20, 2000) / width), 1.2 * bend @ (x - x0), .55 * (x - x0)])
    r, careful = off(x), 1.0
    for _ in range(80):
        slope = np.array([(off(x + 1e-4 * e) - r) / 1e-4 for e in np.eye(n)]).T
        while careful < 1e8:
            step = np.clip(np.linalg.solve(slope.T @ slope + careful * np.eye(n), -slope.T @ r), -.5, .5)
            try: r2 = off(x + step)
            except ValueError: r2 = 9 * r
            if (r2 ** 2).sum() < (r ** 2).sum(): x, r, careful = x + step, r2, max(1e-6, .4 * careful); break
            careful *= 4
        if careful >= 1e8 or np.abs(step).max() < 1e-4: break
    return np.exp(x)

def in_pieces(area, n):
    """The same pipe in so many pieces (the logarithm of how wide it is)."""
    return np.interp((np.arange(n) + .5) / n, (np.arange(len(area)) + .5) / len(area), np.log(area))
def mixed(a, b, t): return np.exp((1 - t) * np.log(a) + t * np.log(b))

def neighbours(pool, base):
    """The four vowels that lie between two of the five others."""
    jobs = []
    for a, b, t, first, second, third in (("E", "A", .5, ("A", "A", 0, .97), .30, 1.0),       # AE: as open as an A, the tongue nearly as far in front as for an E
                                          ("E", "O", .3, ("E", "E", 0, .98), .20, .95),       # OE: an E with round lips
                                          ("I", "U", .3, ("I", "I", 0, 1.0), .25, .92),       # Y: an I with round lips
                                          ("O", "E", .5, ("O", "O", 0, 1.04), .55, 1.0)):     # OO: an O with spread lips
        (ha, wa), (hb, wb) = resonances(base[a], RATES[0]), resonances(base[b], RATES[0])
        hz = mixed(ha, hb, t)
        hz[0], hz[1], hz[2] = resonances(base[first[0]], RATES[0])[0][0] * first[3], ha[1] ** (1 - second) * hb[1] ** second, hz[2] * third
        jobs.append((np.log(mixed(base[a], base[b], t)), hz, np.sqrt(wa * wb), RATES[0]))
    return dict(zip(VOWELS[5:], pool.map(nearest, jobs)))

if __name__ == "__main__":
    with ProcessPoolExecutor() as pool:
        shapes = {kind: {v: np.array(a) for v, a in table.items()} for kind, table in FITTED.items()}
        # The countertenor is a tenor who sings with his head voice: his U is one that the recordings do not have (they were higher than its first resonance).
        # The contralto is a mezzo-soprano whose throat is a twentieth longer, and a little darker at that.
        hz, wide = resonances(shapes["tenor"]["U"], RATES[0])
        later = [("countertenor", "U", (in_pieces(shapes["tenor"]["U"], 23), hz * (1.06, .97, 1.03, 1.12, 1.06), wide, RATES[0]))]
        for v, a in shapes["mezzo"].items():
            hz, wide = resonances(a, RATES[0])
            later.append(("contralto", v, (in_pieces(a, 22), hz * (.96, .94, .95, .95, .95), wide, RATES[0])))
        shapes["contralto"] = {}
        for (kind, v, _), a in zip(later, pool.map(nearest, [j for _, _, j in later])): shapes[kind][v] = a
        for kind in KINDS: shapes[kind].update(neighbours(pool, shapes[kind]))
        # What lies between two kinds of voices: resonances between theirs, as wide as between theirs, in a throat whose shape is between theirs
        every, pieces, later = [KINDS[0]], [PIECES[0]], []
        for k, (low, high) in enumerate(zip(KINDS, KINDS[1:])):
            for i in range(1, STEPS):
                t, kind = i / STEPS, f"{low}, {i}/{STEPS} of the way to {high}"
                n = int(PIECES[k] + t * (PIECES[k + 1] - PIECES[k]) + .5)
                every.append(kind); pieces.append(n)
                for v in VOWELS:
                    (ha, wa), (hb, wb) = resonances(shapes[low][v], RATES[0]), resonances(shapes[high][v], RATES[0])
                    # (a fifth resonance that lies elsewhere altogether in the other one is another one)
                    same = float(abs(np.log(hb[4] / ha[4])) < .12)
                    later.append((kind, v, ((1 - t) * in_pieces(shapes[low][v], n) + t * in_pieces(shapes[high][v], n), mixed(ha, hb, t), mixed(wa, wb, t), RATES[0], same)))
            every.append(high); pieces.append(PIECES[k + 1])
        off = 0.0
        for (kind, v, job), a in zip(later, pool.map(nearest, [j for _, _, j in later], chunksize=4)):
            shapes.setdefault(kind, {})[v] = a
            is_at, wide = resonances(a, RATES[0])
            off = max(off, np.abs(is_at[:3] / job[1][:3] - 1).max())
            if "-v" in sys.argv and (np.abs(is_at[:3] / job[1][:3] - 1).max() > .03 or np.abs(np.log(wide[:3] / job[2][:3])).max() > .4):
                print("far off:", kind, v, " ".join("%.0f" % x for x in is_at), "for", " ".join("%.0f" % x for x in job[1]), "| wide", " ".join("%.0f" % x for x in wide), "for", " ".join("%.0f" % x for x in job[2]))
        # The same in longer pieces
        many = [int(round(n * RATES[1] / RATES[0])) for n in pieces]
        where = [(kind, v) for kind in every for v in VOWELS]
        slower = dict(zip(where, pool.map(nearest, [(in_pieces(shapes[k][v], many[every.index(k)]), *resonances(shapes[k][v], RATES[0]), RATES[1]) for k, v in where], chunksize=4)))
    worst = max(np.abs(resonances(slower[k, v], RATES[1])[0][:3] / resonances(shapes[k][v], RATES[0])[0][:3] - 1).max() for k, v in where)
    if "-v" in sys.argv:
        for k, v in where:
            h, w = resonances(shapes[k][v], RATES[0]); print(f"{k:13s}{v:3s}", " ".join("%5.0f" % x for x in h), "| wide", " ".join("%4.0f" % x for x in w), "| %.2f to %.2f cm2" % (shapes[k][v].min(), shapes[k][v].max()))
    out = ["""/*
  ==============================================================================
    Jousimies - ChantShapes.h

    How wide the throats of the chants are, from the folds to the lips, in square
    centimetres: for two sample rates, seven kinds of voices with three throats
    between each and the next, and nine vowels.
    Written by tools/bench/chant_shapes.py: the pipes that sound as recorded singers
    do. Do not edit it by hand.
  ==============================================================================
*/
#pragma once

namespace jousimies::dsp::ChantShapes
{

""" + f"constexpr int   kRates = {len(RATES)}, kKinds = {len(KINDS)}, kSteps = {STEPS}, kThroats = {len(every)}, kVowels = {len(VOWELS)}, kMost = {max(PIECES)};      // (kSteps: from one kind to the next)\n"
        + "constexpr float kRate[kRates] = { " + ", ".join("%.1ff" % r for r in RATES) + " };\n"
        + "constexpr float kLong[kThroats] = { " + ", ".join("%.2ff" % (n * SOUND / RATES[0]) for n in pieces) + " };        // from the folds to the lips (cm)\n"
        + "constexpr int   kPipes[kRates][kThroats] = { " + ", ".join("{ " + ", ".join(map(str, p)) + " }" for p in (pieces, many)) + " };\n\n"
        + "// (" + ", ".join(VOWELS) + ": OO is the O with a tilde of Estonian)",
        "inline constexpr float kArea[kRates][kThroats][kVowels][kMost] = {"]
    for i, rate in enumerate(RATES):
        out.append("  {")
        for kind in every:
            out.append(f"    {{   // {kind}, {rate / 1000:g} kHz")
            for v in VOWELS: out.append("        { " + ", ".join("%.2ff" % x for x in (slower[kind, v] if i else shapes[kind][v])) + " },")
            out.append("    },")
        out.append("  },")
    out += ["};", "", "/** Where their first five resonances are. */", "inline constexpr float kHz[kThroats][kVowels][5] = {"]
    for kind in every: out.append("    { " + ", ".join("{ " + ", ".join("%.1ff" % x for x in resonances(shapes[kind][v], RATES[0])[0]) + " }" for v in VOWELS) + " },")
    out += ["};", "", "} // namespace jousimies::dsp::ChantShapes", ""]
    (ROOT / "Source/DSP/ChantShapes.h").write_text("\n".join(out))
    print(f"{len(where)} throats at {len(RATES)} sample rates, the first three resonances within {100 * worst:.2f} % of each other; between two kinds they are within {100 * off:.2f} % of where they should be")

# Which presets sound alike? Every preset plays the same notes in the octave of its instrument or of its voices, and
# what comes out is written down as a row of figures: the balance of its bands from the start of a note to its tail,
# its loudness over time, how brightness, level and place move, how wide it is. The closest rows are listed.
#   python3 tools/bench/likeness.py [how many pairs, default 25]            held chords and a line, for all presets
#   python3 tools/bench/likeness.py --short [how many pairs]                stabs and a run, for short bows and plucks
#   python3 tools/bench/likeness.py --choirs [how many pairs] [--last N]    the choirs of the Voices engine that hold their notes;
#                                                                           --last N: only pairs with one of the last N of the bank
# (It hears bands, not pitch: two presets that differ by a trill or a scoop stand closer here than to an ear.)
from benchlib import *

short = "--short" in sys.argv; choirs = "--choirs" in sys.argv; SR = 48000
last = int(sys.argv[sys.argv.index("--last") + 1]) if "--last" in sys.argv else 0
pairs = int(next((a for i, a in enumerate(sys.argv[1:], 1) if a.isdigit() and sys.argv[i - 1] != "--last"), 25))
EDGES = 60 * 2 ** (np.arange(25) / 3.0)
def bands(x):
    """The share of every third of an octave, in dB."""
    f, power = spectrum(x[:, 0]); power = power + spectrum(x[:, 1])[1]
    share = np.array([power[(f >= a) & (f < b)].sum() for a, b in zip(EDGES[:-1], EDGES[1:])]); return 10 * np.log10(share / share.sum() + 1e-5)
level  = lambda x: db(rms(x) + 1e-7)
weight = lambda x: np.log2(centre(x.mean(1)))                       # brightness in octaves
width  = lambda x: level(x[:, 0] - x[:, 1]) - level(x.sum(1))

def home(value):
    """How many semitones up a choir wants to be played: where its voices are at home."""
    if value("voiceChant") > 0 and value("voiceType") > 0: return {1: -8, 2: -5, 3: 0, 4: 7, 5: 5, 6: 9, 7: 12}[int(value("voiceType"))]
    return {1: -5, 2: 12}.get(int(value("voiceGender")), 0)

def held(preset, up=None):
    """The row of figures of one preset on held chords and a line; up: how many semitones higher it is played."""
    name, value = preset; up = up if up is not None else home(value) if choirs else octave(value)
    x = play([(.1, 4.0, n + up, .7) for n in (48, 55, 60, 63)] + [(6 + .45 * i, .42, n + up, .55 + .08 * i) for i, n in enumerate((60, 62, 63, 67, 65))], 9.5, preset=name)
    part = lambda a, b: x[int(a * SR):int(b * SR)]
    over_time = np.array([level(x[i:i + 2400]) for i in range(0, len(x) - 2400, 2400)]); over_time = np.maximum(over_time - over_time.max(), -45)
    # how each part of the spectrum, the level and the place move under the held chord: beats, turns of the bow, gates, slow waves
    frames = part(.6, 4.0); frames = frames[:len(frames) // 1920 * 1920].reshape(-1, 1920, 2)
    power = (np.abs(np.fft.rfft(frames * np.hanning(1920)[None, :, None], axis=1)) ** 2).sum(2); f = np.fft.rfftfreq(1920, 1 / SR)
    moving = [np.std(10 * np.log10(power[:, (f >= a) & (f < 2 * a)].sum(1) + 1e-12)) for a in (100, 200, 400, 800, 1600, 3200, 6000)]
    each = 10 * np.log10((frames ** 2).mean((1, 2)) + 1e-12); sides = 10 * np.log10((frames ** 2).mean(1) + 1e-12)
    moving += [1.5 * np.std(each), 1.5 * np.std(np.convolve(each, np.ones(10) / 10, "valid")), 1.5 * np.std(sides[:, 0] - sides[:, 1])]
    bright = [weight(part(a, a + .1)) for a in np.arange(.6, 4.0, .1)]
    return np.concatenate([3 * np.array(moving), bands(part(.1, .4)) * .5, bands(part(1, 2)), bands(part(3, 4)), bands(part(4.4, 5.4)) * .4, bands(part(6, 8.2)) * .7,
                           over_time[:120:4] * .35, [30 * np.std(bright), width(x)]])

def struck(preset):
    name, value = preset; up = octave(value); stabs = [.05 + i for i in range(8)]
    x = play([(t, .8, n + up, .75) for t in stabs for n in (48, 55, 60, 63)] + [(8.05 + .25 * i, .2, n + up, .75) for i, n in enumerate((48, 55, 60, 63, 67, 72, 75, 72, 67, 63, 60, 55))], 13, preset=name)
    part = lambda a, b: x[int(a * SR):int(b * SR)]; mean = lambda a, b: np.mean([bands(part(t + a, t + b)) for t in stabs], 0)
    stroke = np.mean([[level(part(t + .015 * i, t + .015 * (i + 1))) for i in range(60)] for t in stabs], 0); stroke = np.maximum(stroke - stroke.max(), -45)
    one = [part(t, t + .2) for t in stabs]; loud = [level(s) for s in one]
    tail = np.maximum([level(part(11.1 + .2 * i, 11.3 + .2 * i)) - max(loud) for i in range(8)], -50)
    return np.concatenate([mean(0, .06), mean(.06, .2), mean(.2, .5) * .6, mean(.5, .75) * .4, bands(part(8, 11)) * .6, stroke * .35, tail * .5,
                           [12 * np.std([weight(s) for s in one]), 3 * np.std(loud), 2 * np.std([level(s[:, 0]) - level(s[:, 1]) for s in one]), 1.5 * width(x)]])

if __name__ == "__main__":
    if choirs:      # a choir, a soloist or a held vowel of the Voices engine; not a word, which ends by itself, and not the words by colour
        presets = [p for category in ("Choirs", "Chants") for p in presets_of(category)
                   if p[1]("choirEngine") == 1 and p[1]("voiceModel") == 1 and p[1]("voiceChant") in (0, 97, 98, 99, 100, 101) and p[1]("voiceWordsBy") == 0]
    else: presets = [p for p in acoustic_presets() if not short or int(p[1]("acArticulation")) in (1, 2, 3, 4, 5, 8)]
    rows = np.array(side_by_side(struck if short else held, presets)); far = np.sqrt(((rows[:, None] - rows[None]) ** 2).mean(2)); a, b = np.triu_indices(len(rows), 1)
    print(f"{len(presets)} presets; how far apart two of them are: {np.median(far[a, b]):.2f} in the middle, {far[a, b].min():.2f} the closest")
    if last:
        before = b < len(presets) - last
        print(f"two that are not among the last {last}: {np.median(far[a, b][before]):.2f} in the middle, {far[a, b][before].min():.2f} the closest; pairs with one of the last {last}:")
    order = [k for k in np.argsort(far[a, b]) if not last or b[k] >= len(presets) - last]
    for k in order[:pairs]: print(f"  {far[a[k], b[k]]:.2f}  {presets[a[k]][0]}  /  {presets[b[k]][0]}")

# The Acoustic Strings presets as they are played: those with Bowshots hold one key for eight bars, short bows and
# plucks play stabs and a run, all others two held chords and a slow line. For each: how loud (the loudest tenth of
# all 0.2 s windows, and the loudest of all), the highest peak, brightness early and late, the share under 120 Hz,
# how long the tail is, and the level of every bar.
#   python3 tools/bench/as_played.py [part of a name]
from benchlib import *

BPM = 126.0; BEAT = 60 / BPM; SR = 48000
def one(preset):
    name, value = preset; up = octave(value); short = int(value("acArticulation")) in (1, 2, 3, 4, 5, 8); phrase = value("bowOn") > 0; chord = (48, 55, 60, 63)
    if phrase: beats = 32; notes = [(0, 31.95, 48, .8)]
    elif short:
        beats = 16; notes = [(b, .4, n + up, .8) for b in (0, 1, 1.5, 2.5, 3, 4, 5, 5.5, 6.5, 7) for n in chord]
        notes += [(8 + .5 * i, .4, n + up, .9 if i % 4 == 0 else .6) for i, n in enumerate((48, 55, 60, 63, 67, 72, 67, 63, 60, 55, 60, 63, 67, 72, 75, 79))]
    else:
        beats = 24; notes = [(0, 7.8, n + up, .75) for n in chord] + [(8, 7.8, n + up, .75) for n in (44, 51, 60, 63)]
        notes += [(16 + i, .9, n + up, .75) for i, n in enumerate((60, 63, 67, 68, 67, 63, 62, 60))]
    end = beats * BEAT; x = play([(b * BEAT, l * BEAT, n, v) for b, l, n, v in notes], end + 6, preset=name, bow=phrase, bpm=BPM)
    loud = loudness(x); playing = loud[:int(end / .05)]; f, power = spectrum(x[:int(end * SR)].mean(1))
    bars = [np.percentile(playing[int(4 * b * BEAT / .05):int(4 * (b + 1) * BEAT / .05)], 80) for b in range(beats // 4)]
    early, late = (centre(x[int(a * SR):int(b * SR)].mean(1)) for a, b in ((.05, .6), (2.8, 3.6)))
    return (f"{name:26s} {'a phrase' if phrase else 'stabs' if short else 'chords':8s} loud {np.percentile(playing, 90):6.1f}, most {playing.max():6.1f}, peak {db(np.abs(x).max()):5.1f} dB   "
            f"{early:5.0f} Hz early, {late:5.0f} late   {100 * power[f < 120].sum() / power.sum():4.1f} % under 120 Hz   tail {max(0.0, np.nonzero(loud > -75)[0][-1] * .05 - end):4.1f} s   bars " + " ".join(f"{b:.0f}" for b in bars))
for line in side_by_side(one, acoustic_presets(" ".join(sys.argv[1:]))): print(line)

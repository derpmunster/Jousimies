#!/usr/bin/env python3
"""Checks how a test piece is played: does it sound like players, or like a file that is read out?

    python3 tools/bench/played.py <phrases program> <bank> "<part of a sound's name>" [folder]

The phrases program (tools/bench/phrases.cpp, built as its header says) plays the piece of that sound once as it is
and once for every colour alone, and this reads the notes it struck and the sound that came out. It says, part by part,

  - how many bow starts (a slurred note has none) are heard as a start when the part plays alone, and how many of those are still heard
    with all parts playing (a short note whose start is lost only in the full piece is covered by another part:
    that is the arrangement, not the sound; a long note may come in softly, as a bow does);
  - how late the heard starts are, and how far the parts are apart where the page has them together;
  - how loud every part is against the part that leads;
  - what in the notes themselves gives a machine away: every start on the grid, every note of a part at the same
    velocity, notes that follow each other without the room a bow needs to turn.

Then it lists the worst places with their time, so that the piece can be mended there. Only numpy is needed.
"""
import os, subprocess, sys, wave
import numpy as np


def load(path):
    w = wave.open(path); n = w.getnframes(); sw = w.getsampwidth(); ch = w.getnchannels(); sr = w.getframerate(); b = w.readframes(n)
    if sw == 2: x = np.frombuffer(b, '<i2').astype(float) / 32768
    elif sw == 3:
        a = np.frombuffer(b, 'u1').reshape(-1, 3)
        x = (a[:, 0].astype(np.int32) | (a[:, 1].astype(np.int32) << 8) | (a[:, 2].astype(np.int8).astype(np.int32) << 16)) / 8388608.0
    else: x = np.frombuffer(b, '<f4').astype(float)
    return x.reshape(-1, ch).mean(1), sr


def flux_of(x, sr):
    """How much new sound there is, every 4 ms (the rise of the spectrum, summed)."""
    hop = int(sr * 0.004); win = int(sr * 0.024); w = np.hanning(win); n = (len(x) - win) // hop
    S = np.array([np.abs(np.fft.rfft(x[i * hop:i * hop + win] * w)) for i in range(n)]); L = np.log(1 + 200 * S)
    f = np.maximum(L[1:] - L[:-1], 0).sum(1); f = np.convolve(f, np.ones(3) / 3, 'same')
    return f, (np.arange(1, n) * hop + win / 2) / sr


def starts(flux, t, written):
    """For every written start: (heard, milliseconds late, how clear). A start is heard when the new sound near it is
    two and a half times what there is between the starts."""
    away = np.ones(len(t), bool)
    for u in written: away &= ~((t > u - 0.03) & (t < u + 0.09))
    base = np.median(flux[away]) if away.sum() > 20 else np.median(flux)
    base = max(base, 1e-9); out = []
    for u in written:
        m = (t > u - 0.03) & (t < u + 0.09)
        if not m.any(): out.append((False, 0.0, 0.0)); continue
        k = np.argmax(flux[m]); out.append((flux[m][k] >= 2.5 * base, (t[m][k] - u) * 1000.0, flux[m][k] / base))
    return out


def play(program, bank, name, folder, colours=None):
    env = dict(os.environ, NOTES='1')
    if colours is not None: env['COLOURS'] = colours
    os.makedirs(folder, exist_ok=True)
    log = subprocess.run([program, bank, folder, '1', name], env=env, check=True, capture_output=True, text=True).stdout
    notes = [(float(a), float(b), int(c), float(d), int(e)) for _, a, b, c, d, e in (l.split()[:6] for l in log.splitlines() if l.startswith('note '))]
    wavs = [os.path.join(folder, f) for f in os.listdir(folder) if f.endswith('.wav')]
    return notes, max(wavs, key=os.path.getmtime)          # (the one that was just written)


def main():
    if len(sys.argv) < 4: print(__doc__); return 1
    program, bank, name = sys.argv[1:4]; folder = sys.argv[4] if len(sys.argv) > 4 else '/tmp/played'
    notes, mix = play(program, bank, name, os.path.join(folder, 'all'))
    if not notes: print('no sound of that name plays a piece'); return 1
    x, sr = load(mix); fluxAll, tAll = flux_of(x, sr)
    colours = sorted(set(n[4] for n in notes)); end = max(n[0] + n[1] for n in notes)
    lead = max(colours, key=lambda c: np.mean([n[2] for n in notes if n[4] == c]))
    print('%s: %d notes in %d parts, %.1f s' % (os.path.basename(mix)[:-4], len(notes), len(colours), end))
    heardAt = {}; level = {}; worst = []
    for c in colours:
        mine = sorted(n for n in notes if n[4] == c)
        # (a note that begins while the one before it in its part still sounds is slurred: no start is to be heard there)
        slurred = set(round(b[0], 3) for a, b in zip(mine, mine[1:]) if b[0] > a[0] + 1e-4 and b[0] < a[0] + a[1] - 1e-4)
        written = sorted(set(round(n[0], 3) for n in mine) - slurred)
        if len(colours) > 1:
            _, alone = play(program, bank, name, os.path.join(folder, 'part%d' % c), str(c)); y, _ = load(alone)
        else: y = x
        f, t = flux_of(y, sr); own = starts(f, t, written); inAll = starts(fluxAll, tAll, written)
        # (a long note may come in softly, as a bow does; a short note that has no start is not heard at all)
        short = set(round(n[0], 3) for n in mine if n[1] < 0.4); soft = 0
        body = y[int(0.2 * sr):int(min(end, len(y) / sr) * sr)]; level[c] = 10 * np.log10(np.mean(body ** 2) + 1e-12)
        heard = [u for u, s in zip(written, own) if s[0]]; lost = [u for u, s, a in zip(written, own, inAll) if s[0] and not a[0] and u in short]
        late = np.array([s[1] for s in own if s[0]] or [0.0])
        for u, s in zip(written, own):
            if s[0]: heardAt[(c, u)] = u + s[1] / 1000.0
            elif u in short: worst.append((u, 'part %d: a short note without a start, even alone' % (c + 1)))
            else: soft += 1
        for u in lost: worst.append((u, 'part %d: a short note whose start is covered by the others' % (c + 1)))
        # what the notes themselves give away
        vels = np.array([n[3] for n in mine])
        gaps = []
        byTime = sorted(mine)
        for a, b in zip(byTime, byTime[1:]):
            if b[0] > a[0] + 1e-4: gaps.append(b[0] - (a[0] + a[1]))
        gaps = np.array(gaps or [0.0]); touching = int(np.sum(np.abs(gaps) < 0.004))
        print('  part %d%s (keys %d..%d, %d bow starts and %d slurred notes): heard alone %d, long notes that come in softly %d, short notes covered in the piece %d; late %.0f ms in the middle (%.0f..%.0f); level %.1f dB'
              % (c + 1, ', leads' if c == lead else '', min(n[2] for n in mine), max(n[2] for n in mine), len(written), len(slurred), len(heard), soft, len(lost),
                 np.median(late), np.percentile(late, 10), np.percentile(late, 90), level[c]))
        print('          velocity %.2f..%.2f, %d different; notes that end exactly where the next begins: %d of %d'
              % (vels.min(), vels.max(), len(set(np.round(vels, 2))), touching, len(gaps)))
    # where the page has parts together: how far apart they are heard
    # (starts of different parts that are written within a twentieth of a second of each other are meant together)
    apart = []; meant = sorted((u, c, at) for (c, u), at in heardAt.items()); i = 0
    while i < len(meant):
        j = i
        while j + 1 < len(meant) and meant[j + 1][0] - meant[i][0] < 0.05: j += 1
        group = {}
        for u, c, at in meant[i:j + 1]: group.setdefault(c, at)
        if len(group) > 1:
            ats = list(group.values()); apart.append((max(ats) - min(ats)) * 1000.0)
            if apart[-1] > 45.0: worst.append((meant[i][0], 'parts %.0f ms apart' % apart[-1]))
        i = j + 1
    if apart: print('  where parts start together (%d places): %.0f ms apart in the middle, %.0f at the widest tenth' % (len(apart), np.median(apart), np.percentile(apart, 90)))
    if len(colours) > 1: print('  balance against the part that leads: ' + ', '.join('part %d %+.1f dB' % (c + 1, level[c] - level[lead]) for c in colours if c != lead))
    worst.sort()
    print('  %d places to look at%s' % (len(worst), ':' if worst else ''))
    for u, what in worst[:40]: print('    %6.2f s  %s' % (u, what))
    return 0


if __name__ == '__main__': sys.exit(main())

# How close one part of the plugin is to the player it is matched to, and how close that player is to themselves.
# A module: matching.py and self.py of this folder use it. Everything is measured on notes that both play, note against note.
#
#   tone     dB: the spectrum in 40 bands (100 Hz to 10 kHz) of every tenth of every note, its own level taken off, against the other's
#   colour   dB: the same for the average of the notes (what stays: the instrument, the room, the microphone)
#   within   dB: the same for what a note's tone does in the course of the note, its own average taken off
#   level    dB: the level's course through a note against the other's, the note's average taken off
#   vibrato  depth (cents, half the way from lowest to highest), rate (Hz), and the seconds until it is there
import os, sys, json, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hear import track
W = 2048; HOP = 240; RATE = 48000
EDGES = 100.0 * 100.0 ** (np.arange(41) / 40.0)
def spectra(x):
    """Bands of a 48 kHz signal every 5 ms, dB."""
    win = np.hanning(W); n = (len(x) - W) // HOP; fr = np.fft.rfftfreq(W, 1 / RATE); out = np.zeros((n, 40), np.float32)
    which = np.digitize(fr, EDGES) - 1; bins = [np.nonzero(which == b)[0] for b in range(40)]
    mid = np.sqrt(EDGES[1:] * EDGES[:-1])
    for a in range(0, n, 512):
        idx = np.arange(a, min(n, a + 512))[:, None] * HOP + np.arange(W)[None, :]
        S = np.abs(np.fft.rfft(x[idx] * win, axis=1)) ** 2
        for b in range(40):
            if len(bins[b]): out[a:a + len(idx), b] = S[:, bins[b]].sum(axis=1)
            else: out[a:a + len(idx), b] = S[:, int(round(mid[b] * W / RATE))]
    return 10 * np.log10(out + 1e-14)
def note_of(sp, on, ln, tenths=10):
    """The note's tone and level in tenths of its length: (tenths, 40), (tenths)."""
    c = 0.5 * W / RATE; i = lambda t: int(np.clip((t - c) * RATE / HOP, 0, len(sp) - 1))
    rows = []
    for k in range(tenths):
        a, b = i(on + ln * k / tenths), i(on + ln * (k + 1) / tenths); rows.append(10 * np.log10(np.mean(10 ** (sp[a:max(b, a + 1)] / 10), axis=0)))
    m = np.array(rows); lv = 10 * np.log10(np.sum(10 ** (m / 10), axis=1)); return m, lv
def vibrato(f0, cl, key, on, ln, hop=0.01):
    a, b = int((on - 0.032) / hop), int((on + ln - 0.032) / hop); p = np.where((f0[a:b] > 0) & (cl[a:b] > 0.5), 6900 + 1200 * np.log2(np.maximum(f0[a:b], 1) / 440), np.nan)
    for o in (0, 1200, -1200):
        q = p - 100 * key - o
        if np.mean(np.abs(q) < 80) > 0.7: p = np.where(np.abs(q) < 80, q, np.nan); break
    else: return None
    t = np.arange(len(p)); ok = ~np.isnan(p); 
    if ok.sum() < 30: return None
    p = np.interp(t, t[ok], p[ok]); slow = np.convolve(np.pad(p, 12, 'edge'), np.ones(25) / 25, 'valid'); q = (p - slow)[3:-3]
    n = len(q); S = np.abs(np.fft.rfft(q * np.hanning(n), 2048)); fr = np.fft.rfftfreq(2048, hop); r = (fr > 3.5) & (fr < 9)
    rate = float(fr[r][np.argmax(S[r])]); env = np.sqrt(np.convolve(q * q, np.ones(21) / 21, 'same') * 2); top = np.percentile(env, 80)
    begin = float(np.argmax(env > 0.6 * top) * hop); share = float((S[r & (np.abs(fr - rate) < 1.0)] ** 2).sum() / ((S[fr > 2] ** 2).sum() + 1e-9))
    return dict(depth=float(top), rate=rate, begins=begin, clean=share, centre=float(np.mean(p)), drift=float(np.std(slow)))
def hiss(sp):
    """The noise of a recording, band by band: what is left in its quietest moments."""
    k = np.ones(9) / 9; q = np.array([np.convolve(sp[:, b], k, 'valid') for b in range(sp.shape[1])]); return np.percentile(q, 1, axis=1) + 1.0
def compare(A, B, noise=None):
    """A, B: lists of (tone, level) of the same notes. The numbers of the head of this file. noise: the hiss of B, which A is given too
    (what a recording hides under it is not held against the plugin)."""
    if noise is not None:
        C = []
        for (m, l), (mb, lb) in zip(A, B):
            q = 10 * np.log10(10 ** ((m - l[:, None] + lb[:, None]) / 10) + 10 ** (noise / 10)); C.append((q, 10 * np.log10(np.sum(10 ** (q / 10), axis=1)), l))
        A = C; own = [(q, l) for q, n, l in C]; A = [(q, n) for q, n, l in C]
    else: own = A
    ta = np.array([m - l[:, None] for m, l in A]); tb = np.array([m - l[:, None] for m, l in B]); floor = -55.0
    ta = np.maximum(ta, floor); tb = np.maximum(tb, floor)
    d = ta - tb; colour = d.mean(axis=(0, 1)); wa = ta - ta.mean(axis=1, keepdims=True); wb = tb - tb.mean(axis=1, keepdims=True)
    la = np.array([l - l.mean() for m, l in own]); lb = np.array([l - l.mean() for m, l in B])
    return dict(tone=float(np.abs(d).mean()), rest=float(np.abs(d - colour).mean()), colour=float(np.abs(colour).mean()), within=float(np.abs(wa - wb).mean()),
                moveA=float(np.abs(wa).mean()), moveB=float(np.abs(wb).mean()), level=float(np.abs(la - lb).mean()), bands=colour)

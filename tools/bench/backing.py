# A backing track for the strings of a dance record, so that they are heard in a mix: python3 backing.py strings.wav out.wav [dB of the strings]
# Eight bars and a downbeat at 124 in A minor (Am, F, C, G, twice): drums, a bass in octaves, a muted guitar and an electric
# piano, all of it computed here, nothing sampled. It is for listening rounds only and is no part of the plugin.
import sys, wave, numpy as np
SR = 44100; BPM = 124; B = 60 / BPM; LEAD = 0.2; rg = np.random.default_rng(4)
def read(fn):
    w = wave.open(fn); n = w.getnframes(); sw = w.getsampwidth(); raw = w.readframes(n)
    x = np.frombuffer(raw, np.int16) / 32768 if sw == 2 else np.frombuffer(raw, np.float32); x = x.reshape(-1, w.getnchannels()).astype(float); r = w.getframerate()
    t = np.arange(int(len(x) * SR / r)) * r / SR; return np.stack([np.interp(t, np.arange(len(x)), x[:, c % x.shape[1]]) for c in (0, 1)], 1)
def band(x, lo, hi):
    F = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR); return np.fft.irfft(F * (f / (f + lo + 1e-9)) ** 2 / (1 + (f / hi) ** 4), len(x))
def saw(f, n, top):
    t = np.arange(n) / SR; return sum(np.sin(2 * np.pi * f * k * t) / k * np.exp(-f * k / top) for k in range(1, int(min(40, 9000 / f))))
hz = lambda k: 440 * 2 ** ((k - 69) / 12)
s = read(sys.argv[1]); N = len(s); mix = np.zeros((N, 2))
def put(at, x, g, pan=0.5):
    a = int((LEAD + at * B) * SR); n = min(len(x), N - a)
    if n > 0: mix[a:a + n, 0] += x[:n] * g * np.cos(pan * np.pi / 2) * 1.414; mix[a:a + n, 1] += x[:n] * g * np.sin(pan * np.pi / 2) * 1.414
T = lambda sec: np.arange(int(sec * SR)) / SR
t = T(.32); kick = np.sin(2 * np.pi * (48 * t + 95 / 32 * (1 - np.exp(-32 * t)))) * np.exp(-t * 9) + .25 * band(rg.standard_normal(len(t)), 1500, 6000) * np.exp(-t * 300)
t = T(.25); clap = band(rg.standard_normal(len(t)), 900, 5000) * (np.exp(-t * 22) * .7 + sum(np.exp(-np.maximum(t - d, 0) * 200) * (t >= d) for d in (0, .011, .022)))
def hat(d): t = T(d * 5); return band(rg.standard_normal(len(t)), 7000, 15000) * np.exp(-t / d)
CH = [(45, (57, 60, 64, 67)), (41, (57, 60, 65, 69)), (48, (55, 60, 64, 67)), (43, (55, 59, 62, 67))]
for bar in range(8):
    root, notes = CH[bar % 4]
    for q in range(4):
        put(4 * bar + q, kick, .62); put(4 * bar + q + .5, hat(.055), .16, .6)
        if q % 2: put(4 * bar + q, clap, .22, .45)
        for e in range(4): put(4 * bar + q + e / 4, hat(.012), .07 if e else .1, .38)
        for e in range(2):       # the bass: the root, and its octave on the off-beat
            n = int(B * (.42 if e else .36) * SR); x = saw(hz(root - 12 + 12 * e), n, 700); env = np.minimum(1, np.arange(n) / 150) * np.minimum(1, (n - np.arange(n)) / 500) * np.exp(-np.arange(n) / SR * 3); put(4 * bar + q + e / 2, x * env, .2)
    for at, g in ((.5, 1), (.75, .5), (1.25, .7), (1.75, .9), (2.5, 1), (2.75, .5), (3.25, .7), (3.75, .8)):      # the guitar, chopped
        t = T(.11); x = sum(saw(hz(k + 12), len(t), 2600) * np.exp(-t * 30) for k in notes[1:]); put(4 * bar + at, band(x, 500, 5000), .05 * g, .78)
    t = T(4 * B); e = np.minimum(1, t / .01) * np.exp(-t * 1.1) * np.minimum(1, (4 * B - t) / .05)      # the electric piano
    for i, k in enumerate(notes): put(4 * bar, np.sin(2 * np.pi * hz(k) * t + 1.1 * np.exp(-t * 4) * np.sin(2 * np.pi * hz(k) * t)) * e, .055, .3 + .1 * i)
put(32, kick, .62)
rms = lambda x: np.sqrt((x[int(SR * LEAD):int(SR * 15)] ** 2).mean()); g = 10 ** (float(sys.argv[3]) / 20 if len(sys.argv) > 3 else -8 / 20) * rms(mix) / rms(s)
o = np.tanh((mix + s * g) * 1.1); o *= .85 / abs(o).max(); w = wave.open(sys.argv[2], 'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((o * 32767).astype('<i2').tobytes()); w.close()
print('strings %.1f dB against the band' % (20 * np.log10(g * rms(s) / rms(mix))))

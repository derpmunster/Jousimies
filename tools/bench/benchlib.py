# What the measuring scripts in this folder share: play notes through the bench (bench.cpp), read what it wrote,
# measure it. Build the bench first, from the root of the repository:
#   g++ -std=c++20 -O2 -I. tools/bench/bench.cpp -o build/bench
# JOUSIMIES_BENCH names another one, for instance one built from an older commit.
import html, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np

REPO  = Path(__file__).resolve().parents[2]
BANK  = str(REPO / "Presets" / "Factory.jbank")
BENCH = os.environ.get("JOUSIMIES_BENCH", str(REPO / "build" / "bench"))
if not os.path.exists(BENCH): raise SystemExit(f"{BENCH} is not there: build it first (see the top of tools/bench/benchlib.py)")
BASE  = "Noble Strings"                      # any factory preset: DRY and ACOUSTIC set everything that matters
INSTRUMENTS = {0: "orchestra", 1: "violins", 2: "violas", 3: "cellos", 4: "basses"}
ARTICULATIONS = ["sustain", "staccato", "spiccato", "marcato", "pizzicato", "snap pizzicato", "tremolo", "harmonics", "col legno"]

# Everything after the string layer switched off, and nothing modulated.
DRY = dict(fxDlOn=0, fxChOn=0, fxPhOn=0, fxDistOn=0, fxRvOn=0, fxRvMix=0, fxEOn=0, fxCompOn=0, gateOn=0, granMix=0,
           choirOn=0, choirEngine=0, xyY=0, xyX=.3, saturation=0, outputGain=0, drift=0)
for i in range(1, 9): DRY.update({f"mod{i}Src": 0, f"mod{i}Dst": 0, f"mod{i}Amt": 0})

# The Acoustic engine with every control in the middle, a plain envelope and the filter out of the way.
ACOUSTIC = dict(DRY, stringEngine=1, acPlayers=4, acBow=.55, acPosition=.5, acVibrato=.5, acHuman=.5, acSize=0, acMute=0, acRosin=.5, acMachine=0,
                acArticulation=0, acFrill=0, acFrillAmount=.5, acInstrument=0, acQuality=1, acMovement=.5, acTexture=.5, acStrings=0, acViolin=0, acSolo=0, acLength=.5, acKnock=.5, acSection=0, acStage=0,
                cutoff=16000, filterEnvAmt=0, keyTrack=0, velSens=.4, spread=.3, vibratoRate=5, ampAttack=.08, ampDecay=.3, ampSustain=.9, ampRelease=.3,
                ampCurveA=0, ampCurveD=0, ampCurveR=0, atCutoff=0, atVibrato=0, timbreCutoff=0)

# The choir of the Voices engine, close and dry, everything in the middle. CHANTS: the names of its short chants, in order.
CHOIR = dict(DRY, choirEngine=1, choirOn=1, xyY=1, voiceModel=1, voiceQuality=2, voiceSingers=4, voiceSection=0, voiceStage=0, voiceNose=0, voiceBreath=.2, voiceHuman=.5, voiceSize=0, voiceEffort=.55, voiceMouth=.5,
             voiceVibVar=.5, voiceGender=0, voiceConsonant=0, voiceChant=0, choirAir=0, choirTone=16000, choirVibrato=0, vowelLfoDepth=0, vowelEnvSrc=0, stringEngine=0, cutoff=16000, filterEnvAmt=0, keyTrack=0, velSens=.4,
             spread=.6, vibratoRate=5, ampAttack=.005, ampDecay=.3, ampSustain=1, ampRelease=.12, ampCurveA=0, ampCurveD=0, ampCurveR=0, atCutoff=0, atVibrato=0, timbreCutoff=0)
CHANTS = [(m[1], m[2]) for m in re.finditer(r'\{ "(\w+)", "([\w-]+)", \d, "[\w ]+" \}', (REPO / "Source" / "DSP" / "Chants.h").read_text(encoding="utf-8"))]      # (name, sounds)

def play(notes, seconds, over=None, preset=BASE, sr=48000, moves=None, press=None, bow=False, bpm=120, bench=None, bank=None):
    """Plays (start, length, note, velocity) rows and returns the sound, one row per sample, left and right.
    over: controls set before it starts; moves: (seconds, id, value) while it plays; press: (seconds, pressure) points."""
    env = dict(os.environ, PHRASE=";".join(f"{t:.4f},{l:.4f},{n},{v}" for t, l, n, v in notes), SECS=f"{seconds:.3f}", SR=str(sr), BPM=str(bpm))
    if moves: env["SETAT"] = ";".join(f"{t:.4f},{i}={v}" for t, i, v in moves)
    if press: env["PRESS"] = ";".join(f"{t:.4f},{v:.4f}" for t, v in press)
    if bow:   env["BOW"] = "1"
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "out.wav")
        run = subprocess.run([bench or BENCH, bank or BANK, "phrase", preset, path] + [f"{i}={v}" for i, v in (over or {}).items()], env=env, capture_output=True, text=True)
        if run.stderr: print(f"{preset}: {run.stderr.strip()}", file=sys.stderr)
        if run.returncode: raise SystemExit(run.returncode)
        data = open(path, "rb").read()
    return np.frombuffer(data[data.index(b"data") + 8:], dtype="<f4").reshape(-1, 2).astype(np.float64)

def side_by_side(function, jobs):
    """function (job) for every job, as many at a time as there are processors, in order."""
    with ThreadPoolExecutor(os.cpu_count()) as pool: return list(pool.map(function, jobs))

def presets_of(category, part="", bank=None):
    """The presets of a category whose name contains `part`, in the order of the bank: (name, a function that reads one of its values)."""
    out = []
    for m in re.finditer(r'<JousimiesPreset name="([^"]*)" category="([^"]*)".*?</JousimiesPreset>', open(bank or BANK, encoding="utf-8").read(), re.S):
        name, text = html.unescape(m.group(1)), m.group(0)
        if html.unescape(m.group(2)) == category and part.lower() in name.lower():
            out.append((name, lambda i, fallback=0.0, text=text: float((re.search(rf'id="{i}" value="([^"]*)"', text) or [0, fallback])[1])))
    return out

def acoustic_presets(part="", bank=None):
    """The Acoustic Strings presets whose name contains `part`."""
    return presets_of("Acoustic Strings", part, bank)

def octave(value):
    """How many semitones up a preset wants to be played: violins alone an octave higher, basses alone an octave lower."""
    return {1: 12, 4: -12}.get(int(value("acInstrument")), 0)

def db(x):   return 20 * np.log10(np.maximum(1e-12, x))
def rms(x):  return float(np.sqrt(np.mean(np.square(x))))
def hz(note): return 440.0 * 2 ** ((note - 69) / 12)

def spectrum(x, sr=48000):
    """The power spectrum of one channel (Hann window): frequencies, power."""
    return np.fft.rfftfreq(len(x), 1 / sr), np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2

def as_heard(x, sr=48000):
    """The sound with the weighting of the ear for loudness (ITU-R BS.1770): a shelf over 1.5 kHz, less below 100 Hz."""
    f = np.fft.rfftfreq(len(x), 1 / sr); z = np.exp(-2j * np.pi * f / sr)
    if sr != 48000: raise ValueError("as_heard: 48 kHz only")
    h = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z * z) / (1 - 1.69065929318241 * z + .73248077421585 * z * z) * (1 - 2 * z + z * z) / (1 - 1.99004745483398 * z + .99007225036621 * z * z)
    return np.fft.irfft(np.fft.rfft(x, axis=0) * (h[:, None] if x.ndim > 1 else h), len(x), axis=0)

def centre(x, sr=48000):
    """Where the weight of the spectrum sits, in Hz."""
    f, power = spectrum(x, sr); return float((f * power).sum() / power.sum())

def loudness(x, sr=48000, window=.2, step=.05):
    """The level of every `window` seconds, in dB, one figure per `step`."""
    hop = int(step * sr); power = (x[:len(x) // hop * hop].reshape(-1, hop, 2) ** 2).mean((1, 2))
    return 10 * np.log10(np.convolve(power, np.ones(round(window / step)) / round(window / step), "valid") + 1e-15)

def noise_under_tone(x, f0, sr=48000, top=12000.0):
    """The noise between the overtones of f0 against the tone, in dB, for one steady player and one channel.
    It is read in the middle fifth of every gap, which is free of the tone and of its slow wander, and counted over
    the whole width of the gap. (Counting only what lies outside a mask around each overtone reads low notes up to
    10 dB too quiet: there the mask is most of the gap.)"""
    f, power = spectrum(x, sr); per_hz = len(x) / sr; noise = 0.0; k = 0
    while (k + 1) * f0 < top:
        reach = max(min(.1 * f0, .5 * f0 - (6.0 + .002 * (k + 1) * f0)), 1.5 / per_hz)
        noise += power[np.abs(f - (k + .5) * f0) <= reach].mean() * f0 * per_hz; k += 1
    tone = max(power[(f > 15.0) & (f < top)].sum() - noise, 1e-30)
    return 10 * np.log10(noise / tone + 1e-30)

# What eight held notes cost: the string machine, the Acoustic engine at its three qualities and its ways of playing,
# one after the other in the same run and several rounds of it (a busy computer moves every figure by a fifth, but it
# moves them together: look at the last column).
#   python3 tools/bench/cost.py [rounds, default 5] [id=value ...]
from benchlib import *

rounds = int(next((a for a in sys.argv[1:] if "=" not in a), 5)); over = dict(a.split("=") for a in sys.argv[1:] if "=" in a)
A = {**ACOUSTIC, **over}
CASES = [("the string machine", DRY), ("Acoustic, Normal (4 players)", A), ("Acoustic, Eco (3 players)", dict(A, acQuality=0)), ("Acoustic, High (6 players)", dict(A, acQuality=2, acPlayers=6)),
         ("with the string machine under it", dict(A, acMachine=.7)), ("tremolo", dict(A, acArticulation=6)), ("harmonics", dict(A, acArticulation=7)), ("trills", dict(A, acFrill=6))]
def cost(patch):
    out = subprocess.run([BENCH, BANK, "cpu", BASE, "-"] + [f"{i}={v}" for i, v in patch.items()], env=dict(os.environ, NOTES="8"), capture_output=True, text=True).stdout
    return float(out.split()[0])
found = np.array([[cost(patch) for _, patch in CASES] for _ in range(rounds)]); middle = np.median(found, 0)
for (name, _), m, least in zip(CASES, middle, found.min(0)): print(f"{name:34s} {m:6.2f} % of one core (least {least:5.2f})   {m / middle[0]:4.2f} x the string machine")

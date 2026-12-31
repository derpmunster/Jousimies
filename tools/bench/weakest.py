# Which presets of the string machine are the weakest? Every preset that neither the Acoustic engine nor the Voices
# engine plays is measured in three ways (one whose keys play a Bowshots phrase is left out: its notes are the phrase's):
#   thin     a held chord fills few thirds of an octave, stands narrow between the channels and stands still: each of
#            the three in spreads of its kind below the middle one of its kind, and their mean (a bass belongs in the
#            middle of the picture: its width is not counted)
#   uneven   how far the loudness of one held note moves along the keyboard, as the ear weights it: from the lowest C
#            of its range to the highest (basses C1 to C4, leads C3 to C6, the others C2 to C6), in dB over the middle
#            one of its kind
#   alike    how close its nearest neighbour stands, among all of them (the rows of figures of likeness.py)
# Its kind is the recipe of tools/make_presets.py that made it (a string machine, a quartet, a sub bass ...): a quartet
# is narrow and a sub bass fills two thirds of an octave, and neither is weak for it. The weakest are taken in turn:
# the most uneven, the thinnest, the one most like another, and so on. Of two that are alike only one is taken.
#   python3 tools/bench/weakest.py [how many, default 40] [--bank FILE] [--keep FILE] [--all] [--names FILE]
#     --bank FILE    another bank than the factory's
#     --keep FILE    what was measured is kept in FILE, preset by preset; one that has not changed is not played again
#     --all          a line for every preset, the weakest in any of the three ways first
#     --names FILE   only says how the presets named in FILE (a name a line) stand
# (About ten minutes for the 739 of the factory bank on four processors.)
import hashlib, pickle
import benchlib
from benchlib import *
from likeness import held
sys.path.insert(0, str(REPO / "tools")); import make_presets

args = sys.argv[1:]; option = lambda name: args[args.index(name) + 1] if name in args else None
bank = option("--bank") or BANK; keep = option("--keep"); names = option("--names")
many = int(next((a for i, a in enumerate(args) if a.isdigit() and (i == 0 or args[i - 1] not in ("--bank", "--keep", "--names"))), 40))
benchlib.BANK = bank
CATEGORIES = ("Strings", "Pads", "Brass", "Leads", "Keys & Plucks", "Basses", "Textures", "Rhythmic")
KEYS = {"Basses": (24, 36, 48, 60), "Leads": (48, 60, 72, 84)}; OTHER_KEYS = (36, 48, 60, 72, 84)
UP = {"Basses": -12}                                    # the chord of likeness.py, where a bass is at home
NARROW = ("Basses",)                                    # these stand in the middle of the picture, and are not thin for it

def one_key(job):
    """How loud one held note is at its loudest, as the ear weights it (dB)."""
    name, note = job; x = as_heard(play([(.05, 3.0, note, .7)], 3.4, preset=name)); return float(loudness(x, window=.4).max())

def measure(presets):
    """For every preset (name, category, text): its row of likeness.py and its loudness on every C of its range."""
    kept = pickle.load(open(keep, "rb")) if keep and os.path.exists(keep) else {}
    mark = lambda p: hashlib.sha1(p[2].encode()).hexdigest()
    new = [p for p in presets if kept.get(p[0], (None,))[0] != mark(p)]
    value = lambda text: (lambda i, fallback=0.0: float((re.search(rf'id="{i}" value="([^"]*)"', text) or [0, fallback])[1]))
    rows = side_by_side(lambda p: held((p[0], value(p[2])), UP.get(p[1], 0)), new)
    jobs = [(p[0], note) for p in new for note in KEYS.get(p[1], OTHER_KEYS)]; loud = dict(zip(jobs, side_by_side(one_key, jobs)))
    for p, row in zip(new, rows): kept[p[0]] = (mark(p), row, [loud[(p[0], note)] for note in KEYS.get(p[1], OTHER_KEYS)])
    if keep and new: pickle.dump(kept, open(keep, "wb"))
    return [kept[p[0]][1] for p in presets], [kept[p[0]][2] for p in presets], len(new)

def spreads(x, groups):
    """Every figure in spreads of its own group from the middle of that group (a spread: 1.48 times the middle distance from the middle)."""
    x = np.asarray(x, float); out = np.zeros(len(x))
    for g in set(groups):
        k = np.array([h == g for h in groups]); middle = np.median(x[k]); out[k] = (x[k] - middle) / (1.4826 * np.median(np.abs(x[k] - middle)) + 1e-9)
    return out

text = open(bank, encoding="utf-8").read()
presets = [(html.unescape(m.group(1)), html.unescape(m.group(2)), m.group(0)) for m in re.finditer(r'<JousimiesPreset name="([^"]*)" category="([^"]*)".*?</JousimiesPreset>', text, re.S)]
presets = [p for p in presets if p[1] in CATEGORIES and not any(f'id="{i}" value="1' in p[2] for i in ("stringEngine", "choirEngine", "bowOn"))]
rows, keys, played = measure(presets); rows = np.array(rows); category = [p[1] for p in presets]; n = len(presets)
recipes = {s.name: s.recipe for s in make_presets.build()}; kind = [recipes.get(p[0], p[1]) for p in presets]      # (one the script does not make: its category)

# thin: how many thirds of an octave carry the held chord (as many as would carry it if they shared it evenly), how wide, how much it moves
def carried(shares_db):
    share = 10 ** (shares_db / 10); share = share / share.sum(); return float(np.exp(-(share * np.log(share + 1e-12)).sum()))
fills = np.array([.5 * (carried(r[34:58]) + carried(r[58:82])) for r in rows]); wide = rows[:, 161]; moves = rows[:, :7].mean(1) / 3
narrow = np.array([c in NARROW for c in category])
thin = -np.where(narrow, (spreads(fills, kind) + spreads(moves, kind)) / 2, (spreads(fills, kind) + spreads(wide, kind) + spreads(moves, kind)) / 3)
# uneven: the loudest C against the quietest one, and how far that is over the middle one of its kind
apart = np.array([max(k) - min(k) for k in keys]); usual = {g: np.median([apart[i] for i in range(n) if kind[i] == g]) for g in set(kind)}
uneven = np.array([apart[i] - usual[kind[i]] for i in range(n)])
# alike: the nearest neighbour of each
far = np.sqrt(((rows[:, None] - rows[None]) ** 2).mean(2)); np.fill_diagonal(far, np.inf); twin = far.argmin(1); near = far.min(1)

def line(i):
    k = keys[i]; cs = KEYS.get(category[i], OTHER_KEYS)
    return (f"{presets[i][0]:28.28s} {kind[i]:13.13s} | uneven {uneven[i]:+5.1f} dB ({apart[i]:4.1f} dB from C{cs[0] // 12 - 1} up: " + " ".join(f"{v - max(k):.0f}" for v in k) + ")"
            f" | thin {thin[i]:4.1f} ({fills[i]:4.1f} thirds, width {wide[i]:5.1f} dB, moves {moves[i]:4.2f} dB) | alike {near[i]:4.2f} from {presets[twin[i]][0]}")

a, b = np.triu_indices(n, 1)
print(f"{n} presets, {played} of them played now. In the middle a held chord is carried by {np.median(fills):.1f} thirds of an octave, a note moves by {np.median(apart):.1f} dB along the keyboard,"
      f" and the nearest neighbour stands {np.median(near):.2f} away ({np.median(far[a, b]):.2f} between any two, {far[a, b].min():.2f} the closest pair)")
ways = {"uneven": list(np.argsort(-uneven)), "thin": list(np.argsort(-thin)), "alike": sorted(range(n), key=lambda i: (round(float(near[i]), 6), -max(thin[i], uneven[i])))}
place = {w: {int(i): k + 1 for k, i in enumerate(order)} for w, order in ways.items()}
places = lambda i: "  ".join(f"{w} {place[w][i]:3d}." for w in ways)
if names:
    index = {p[0]: i for i, p in enumerate(presets)}
    for name in (l.strip() for l in open(names, encoding="utf-8") if l.strip()): print(f"{places(index[name])}  {line(index[name])}" if name in index else f"      {name}: not among them")
elif "--all" in args:
    for i in sorted(range(n), key=lambda i: min(place[w][i] for w in ways)): print(f"{places(i)}  {line(i)}")
else:
    chosen, why, turn = [], {}, 0
    while len(chosen) < min(many, n):
        w = list(ways)[turn % 3]; turn += 1
        i = next(int(i) for i in ways[w] if int(i) not in chosen and not (w == "alike" and int(twin[i]) in chosen))      # (a twin that is made anew parts the two)
        chosen.append(i); why[i] = w
    print(f"the {len(chosen)} weakest, taken in turn: " + ", ".join(f"{sum(why[i] == w for i in chosen)} {w}" for w in ways)
          + "; by category: " + ", ".join(f"{c} {sum(category[i] == c for i in chosen)}" for c in CATEGORIES))
    for w in ways:
        for i in chosen:
            if why[i] == w: print(f"{w:6s} {place[w][i]:3d}.  {line(i)}")

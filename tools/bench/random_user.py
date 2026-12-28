# Uses the plugin's window as a restless user would while the host automates it: clicks, drags, typing, keys, notes, presets,
# sizes, all at random but the same for the same seed. It fails if the plugin crashes or hangs:
#   python3 tools/bench/random_user.py [--seed 1] [--actions 500] [--tool build/window] [--picture end.png]
# It finds far more with a plugin that checks itself: configure a second build with -fsanitize=address,undefined among its
# flags, then  python3 tools/bench/build_window.py build/window_checked <that build> -fsanitize=address,undefined
import argparse, os, random, re, subprocess, sys, tempfile, time
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
options = argparse.ArgumentParser()
options.add_argument("--seed", type=int, default=1)
options.add_argument("--actions", type=int, default=500)
options.add_argument("--tool", default=str(repo / "build" / "window"))
options.add_argument("--picture", help="where to put a picture of the window at the end")
options = options.parse_args()

rng = random.Random(options.seed)
bank = (repo / "Presets" / "Factory.jbank").read_text(encoding="utf-8")
presets = re.findall(r'<JousimiesPreset name="([^"]+)"', bank)
reach = {name: (0.0, 1.0) for name in ("stringEngine", "choirEngine", "choirOn", "fxDistOn", "fxPhOn", "fxChOn", "fxDlOn",
                                       "fxRvOn", "fxCompOn", "fxEOn", "fxE1On", "fxE2On", "fxE3On")}
for name, value in re.findall(r'<Param id="(\w+)" value="([-\d.]+)"', bank):       # as far as the presets turn each control
    low, high = reach.get(name, (float(value), float(value)))
    reach[name] = (min(low, float(value)), max(high, float(value)))
MOVES_THE_PAGE = ["fxE1On", "fxE2On", "fxE3On", "fxEOn", "stringEngine", "choirEngine", "vowelEnvSrc", "bowOn", "bowFlair", "acArticulation"]

TABS = [("1213", "36"), ("1286", "36"), ("1376", "36"), ("1490", "36")]
OPENS_FILES = [(1550, 120, 260, 44), (1550, 515, 135, 45), (1350, 645, 460, 85)]   # x, y, width, height: Bowshots, then Presets
KEYS = ["return", "escape", "tab", "cursor up", "cursor down", "cursor left", "cursor right", "page up", "page down",
        "home", "end", "backspace", "delete", "ctrl+A", "spacebar"]
TYPED = ["50", "-12", "abc", "0.5", "My sound", "99999", "-", "2.4k"]


def place():
    while True:
        x, y = rng.randint(2, 1836), rng.randint(2, 876)
        if not any(a <= x < a + w and b <= y < b + h for a, b, w, h in OPENS_FILES):
            return str(x), str(y)


def automation():
    name = rng.choice(sorted(reach) if rng.random() < 0.6 else MOVES_THE_PAGE)
    return ["set", name, str(round(rng.uniform(*reach[name]), rng.choice([0, 4])))]


held = []


def note_on():
    held.append(str(rng.randint(30, 90)))
    return ["on", held[-1], "0.7"]


def drag():
    meanwhile = [*automation(), "wait", "60"] if rng.random() < 0.5 else []
    return ["move", *place(), "press", "move", *place(), *meanwhile, "move", *place(), "release"]


ACTIONS = [(30, lambda: ["click", *place()]), (12, drag), (8, lambda: ["double", *place()]), (6, lambda: ["right", *place()]),
           (6, lambda: ["move", *place(), "wheel", rng.choice(["1", "-1", "3", "-3", "0.3"])]), (2, lambda: ["shift", rng.choice("01")]),
           (6, lambda: ["click", *rng.choice(TABS)]), (6, lambda: ["key", rng.choice(KEYS)]), (4, lambda: ["type", rng.choice(TYPED)]),
           (4, automation), (6, note_on), (5, lambda: ["off", held.pop(0)] if held else note_on()), (2, lambda: ["preset", rng.choice(presets)]),
           (2, lambda: ["size", rng.choice(["1104", "1400", "1656", "1840", "1990"])]), (2, lambda: ["move", *place(), "tip"]),
           (1, lambda: ["look", rng.choice(["Scene", "Dark", "Light"])]), (3, lambda: ["wait", str(rng.randint(20, 200))])]

commands = []
for action in rng.choices([do for _, do in ACTIONS], [often for often, _ in ACTIONS], k=options.actions):
    commands += action()
commands += ["shift", "0", "key", "escape", "key", "escape", "size", "1840", "wait", "300"]
if options.picture:
    commands += ["shot", options.picture, "0.5"]

started = time.time()
with tempfile.TemporaryDirectory() as home:                             # it saves, stars and deletes presets: not among your own
    env = {**os.environ, "HOME": home, "ASAN_OPTIONS": "detect_leaks=0", "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1"}
    env.pop("XDG_CONFIG_HOME", None)
    try:
        ran = subprocess.run([options.tool, *commands], env=env, capture_output=True, text=True, timeout=60 + options.actions)
    except subprocess.TimeoutExpired:
        sys.exit(f"seed {options.seed}: hangs")
if ran.returncode != 0:
    sys.exit(f"seed {options.seed}: exit code {ran.returncode}\n{ran.stderr[-6000:]}")
print(f"seed {options.seed}: {options.actions} actions, no error, {time.time() - started:.0f} s")

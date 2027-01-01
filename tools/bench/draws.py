#!/usr/bin/env python3
"""Finds expressions that draw more than one random number from the same generator. Which of the two is drawn first is
the compiler's own choice, so the plugin for Windows would sing or play another take than the one that was heard and
approved here (it did, in the voices of Cries.h: one line, up to 1.8 dB). Give every draw a statement of its own.

    python3 tools/bench/draws.py            # Source/DSP; says nothing where all is well, and ends with 1 where it is not

A sum of the same draw (three of them make a bell) and the two sides of a question mark are fine, and so are the
variables of one declaration, which are set one after the other."""
import glob, os, re, sys

WHO = {"theirs": "who", "bell": "dice", "some": "dice", "about": "dice"}                      # (helpers, and the generator they draw from)
CALL = re.compile(r"\b((?:[A-Za-z_]\w*(?:\[[^\]]*\])?(?:\.|->))*)(next(?:Unipolar|Bipolar|U32)|theirs|bell|some|about)\s*\(")

def bare(s):
    """Without comments and strings, line for line."""
    s = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m[0]), s, flags=re.S)
    s = re.sub(r"//[^\n]*", "", s)
    return re.sub(r'"(?:\\.|[^"\\\n])*"', '""', s)

def parts(st):
    """A statement cut at the commas of a declaration and at ? and : (outside of brackets)."""
    out, depth, at = [], 0, 0
    declares = re.match(r"\s*(?:const\s+)?(?:auto|float|double|int|bool)\s+\w+\s*=", st) is not None
    for i, c in enumerate(st):
        if c in "([": depth += 1
        elif c in ")]": depth -= 1
        elif depth == 0 and (c in "?:" and st[i - 1:i + 1] != "::" and st[i:i + 2] != "::" or declares and c == ","):
            out.append(st[at:i]); at = i + 1
    return out + [st[at:]]

bad = 0
for f in sorted(sys.argv[1:] or glob.glob(os.path.join(os.path.dirname(__file__), "..", "..", "Source", "DSP", "*.h"))):
    at, s = 0, bare(open(f, encoding="utf-8").read())
    for st in re.split(r"([;{}])", s):
        for e in parts(st):
            draws = [(m[1].rstrip(".->") or WHO.get(m[2], m[2]), m[2]) for m in CALL.finditer(e)]
            for g in {d[0] for d in draws}:
                mine = [d[1] for d in draws if d[0] == g]
                nested = re.search(r"\babout\s*\([^;]*\b(?:bell|some|about)\s*\(", e) is None and len(set(mine)) == 1 and mine[0].startswith("next")
                if len(mine) > 1 and not nested:
                    bad += 1
                    print("%s:%d: %d draws from %s in one expression: %s" % (os.path.basename(f), s.count("\n", 0, at + len(st) - len(st.lstrip())) + 1, len(mine), g, " ".join(e.split())[:200]))
        at += len(st)
sys.exit(1 if bad else 0)

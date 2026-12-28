# Builds window.cpp against the plugin's own code, with the flags of a finished Linux build (cmake -G Ninja):
#   python3 tools/bench/build_window.py [where to, default build/window] [the build folder, default build] [more flags]
# With FILM=1 before it, film.cpp in its place (tools/make_reel_video.py needs it).
import os, re, shlex, subprocess, sys
from pathlib import Path

repo = Path(__file__).resolve().parents[2]
out = Path(sys.argv[1] if len(sys.argv) > 1 else repo / "build" / "window").resolve()
build = Path(sys.argv[2] if len(sys.argv) > 2 else repo / "build").resolve()
rules = (build / "build.ninja").read_text()
def rule(start):
    at = rules.index(start); text = rules[at:rules.index("\n\n", at)]
    return lambda key: shlex.split(re.search(rf"^  {key} = (.*)$", text, re.M).group(1))
compiled = rule("build CMakeFiles/Jousimies.dir/Source/Plugin/PluginEditor.cpp.o:"); linked = rule("build Jousimies_artefacts/Release/Standalone/Jousimies:")
command = ["g++", "-std=gnu++20", "-O1", "-w"] + (sys.argv[3:] or ["-flto=auto"]) + compiled("DEFINES") + compiled("INCLUDES") + [str(repo / "tools" / "bench" / ("film.cpp" if os.environ.get("FILM") else "window.cpp")), "-o", str(out)] + linked("LINK_LIBRARIES")
sys.exit(subprocess.run(command, cwd=build).returncode)

#!/usr/bin/env python3
"""The demo reel as a video: the plugin's own window, filmed while it plays the reel, over the sound of the reel as it is.

    python3 tools/make_reel.py /tmp/render_reel OUTFOLDER                    (writes the script of the reel, Jousimies-demo-reel.txt)
    FILM=1 python3 tools/bench/build_window.py build/film                    (needs a finished Linux build)
    DISPLAY=:97 python3 tools/make_reel_video.py build/film OUTFOLDER/Jousimies-demo-reel.txt Reel/Jousimies-demo-reel.mp3 OUT.mp4 [PART ...]

With PART (counted from 0) only those parts are filmed anew; the others are taken from OUT-parts, where every part is kept.
Writes OUT.mp4 (1920 x 1080, 30 frames a second, H.264 and AAC, ready to be streamed) and OUT.jpg, the still for before it plays.
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

POSTER = 14.0                                                       # seconds
BENCH, PANEL = "0 84 1190", "20 84 700"                              # where the camera is: x, y, width (a third as high)

# Every part: its name (nothing: the preset's), what it says, and how it is filmed (see tools/bench/film.cpp)
SHOTS = [
    ("", "One cello, alone, with the theme", "cam 0 0 0 1840", "cam 1 0 0 1840", f"cam 4.5 {BENCH}"),
    ("", "A muted quartet: every bow and every string is worked out, nothing is recorded", f"cam 0 {BENCH}"),
    ("", "A voice that is alive: no two notes are sung alike", "first", f"cam 0 {BENCH}", "cam 1.5 0 300 1100", "cam 4 0 300 1100", "spot 4 8.2 574 580 122 52"),
    ("", "The color of a note chooses its word: four soloists sing four words at once", "cam 0 0 300 1000", "spot .4 8 32 494 410 136"),
    ("Violins over cellos", "Long bows that slur, short bows that bounce"),
    ("", "One held key, and Bowshots plays a whole arrangement in parts", "click 1376 36", "cam 0 0 0 1840", "cam 1 0 0 1840", "cam 3 680 84 1160"),
    ("", "It reads the notes: every stroke and every slide is its own choice", "first", f"cam 0 {BENCH}", "spot .4 4.5 36 268 408 212"),
    ("Strings for the dance floor", "Short bows, a high line that glides, and a synth bass under them"),
    ("", "The pad goes toward the grains, and the northern lights break into sparks", f"cam 0 {BENCH}", "spot .3 8.4 464 84 372 396"),
    ("Plucks and a breakdown", "An echo in time, and the mod wheel opens the strings behind it"),
    ("", "Every bow at once", f"cam 0 {BENCH}", "cam 4.4 0 0 1840"),
    ("All together", "Five of them at once, and a last chord in major", "end 22.8"),
]

tool, script, sound, out = sys.argv[1:5]
out = Path(out).resolve(); kept = out.with_name(out.stem + "-parts"); kept.mkdir(parents=True, exist_ok=True)
starts, names = [], []
for start, name in re.findall(r"^seg (\S+) .*\|(.*)$", Path(script).read_text(), re.M):
    if not starts or start != starts[-1]: starts.append(start); names.append(name)
assert len(starts) == len(SHOTS), f"{len(starts)} parts in the reel, {len(SHOTS)} are filmed"
shots = kept / "shots.txt"
shots.write_text("".join("\n".join(["part", f"name {name or names[i]}", f"says {says}", *how]) + "\n" for i, (name, says, *how) in enumerate(SHOTS)))

def film(i):
    to = kept / f"{i:02d}.mp4"
    if to.exists() and len(sys.argv) > 5 and str(i) not in sys.argv[5:]: return to
    frames = subprocess.Popen([tool, script, str(shots), str(i)], stdout=subprocess.PIPE)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "1920x1080", "-r", "30", "-i", "-", "-vf", "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p",
                    "-c:v", "libx264", "-preset", "medium", "-crf", "17", "-threads", "2", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", str(to)], stdin=frames.stdout, check=True)
    if frames.wait(): sys.exit(f"part {i} was not filmed")
    return to

with ThreadPoolExecutor(os.cpu_count()) as pool: parts = list(pool.map(film, range(len(SHOTS))))
listed = kept / "parts.txt"; listed.write_text("".join(f"file '{p}'\n" for p in parts))
subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "concat", "-safe", "0", "-i", str(listed), "-i", sound, "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-c:a", "aac", "-b:a", "256k",
                "-movflags", "+faststart", "-shortest", str(out)], check=True)
subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", str(POSTER), "-i", str(out), "-frames:v", "1", "-q:v", "2", str(out.with_suffix(".jpg"))], check=True)
print(out, subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration,size", "-of", "csv=p=0", str(out)], capture_output=True, text=True).stdout.strip())

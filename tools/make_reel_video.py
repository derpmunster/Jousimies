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

POSTER = 17.5                                                       # seconds
LEFT, WORDS, PANEL, KNOBS = "0 86 1190", "20 470 672", "20 84 672", "800 80 1020"        # where the camera is: x, y, width (a third as high)
def knob(column, row): return f"{40 + 80 * column} {270 + 105 * row} 80 {104 - 2 * row}"             # one of the ten of the instrument

# Every part: its name (nothing: the preset's), what it says, and how it is filmed (see tools/bench/film.cpp)
SHOTS = [
    ("", "One syllable for every key: the men alone, then the whole choir", "cam 0 -400 0 2640", "cam .5 -400 0 2640", "cam 2.2 0 126 1530", "spot 2.4 7.8 32 188 208 80"),
    ("", "The color of a note chooses its word: four voices sing four words at once", "cam 0 0 126 1530", "cam 2.8 0 126 1530", f"cam 4 {WORDS}", "spot 4 11.8 36 498 408 134"),
    ("", "Elvish, a language made for Jousimies, with rolled R and hard K", f"cam 0 {PANEL}", f"cam 3 {PANEL}", f"cam 4 {WORDS}", "spot 4 7.8 36 498 408 134"),
    ("", "A robot answers with the same words", f"cam 0 {PANEL}", "spot .1 2.2 164 186 72 26"),
    ("", "Singers and Section turn two voices into a whole choir", f"cam 0 {LEFT}", f"spot .3 7.6 {knob(0, 0)}", f"spot .3 7.6 {knob(2, 1)}"),
    ("", "Players with bows, on a stage; Bow goes from light to hard", f"cam 0 {LEFT}", f"spot .3 7.2 {knob(1, 0)}"),
    ("", "The finger moves from the fingerboard to the bridge", f"cam 0 {LEFT}", f"spot .3 7.2 {knob(2, 0)}"),
    ("", "Every bar another way: staccato, pizzicato, col legno, tremolo", "cam 0 20 84 846", "spot .3 7.6 36 134 112 50"),
    ("", "Machine brings the string machine in under the players", "click 256 228", f"cam 0 {LEFT}", f"spot .3 7.2 {knob(2, 1)}"),
    ("", "The string machine alone; the filter opens", f"cam 0 {KNOBS}", "spot .3 7.2 1090 88 100 160"),
    ("", "A held chord moves without a new key: every note glides by itself", "cam 0 0 0 1840", "cam 1 0 0 1840", f"cam 3 {LEFT}"),
    ("", "The XY pad goes from the ensemble to the grains", f"cam 0 {LEFT}", "spot .3 7.2 472 84 336 400"),
    ("", "One held key, and Bowshots plays the phrase; Swell rises", "click 1355 35", "cam 0 680 84 1200", "cam 3.4 680 84 1200", "cam 4.6 690 570 840", "spot 4.4 7.6 880 690 80 130"),
    ("All together", "Five of them at once, and the choir has the last word", "end 20.4"),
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

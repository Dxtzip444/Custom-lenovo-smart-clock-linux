#!/usr/bin/env python3
"""Render clock faces on the build host, for looking at them and for the gallery thumbnails.

    uv run --with pillow tools/preview_faces.py sheet OUT.png "face=pulse cond=rainy" "face=liquid" ...
    uv run --with pillow tools/preview_faces.py gif OUT.gif "face=swarm time=10:07:57 frames=80"
    uv run --with pillow tools/preview_faces.py thumbs [face ...]
    SONG=/path/song.wav uv run --with pillow tools/preview_faces.py versions [face ...]

PREVIEW is the command that runs the binary from `make -C userspace/clockface preview`. On a Mac with an
OrbStack build machine: PREVIEW="orb -m clockbuild -u root /root/build/preview-out/preview"
`versions` makes the pictures of the faces that come in two versions, while they hear SONG.
A face that hears music is shown playing with: sound=/path/song.wav from=12 lead=12400 media=playing
Options of a shot are listed in userspace/clockface/standalone/preview.c.
"""
import os
import shlex
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
THUMBS = ROOT / "standalone/overlay/usr/local/share/clock/thumbs"
PREVIEW = shlex.split(os.environ.get("PREVIEW", "preview"))
# What each gallery thumbnail should show, when the defaults do not flatter the face. * is music: SONG=/path/song.wav
THUMB_SHOTS = {
    "standby_bold": "accent=#ff453a cond=clear-night time=22:48:36",
    "standby_night": "time=22:48:36 cond=clear-night",
    "horizon": "time=19:38:20 cond=partlycloudy",
    "float": "cond=snowy temp=30",
    "numerals_duo": "cond=rainy",
    "watch_modular": "cond=clear-night time=22:08:36",
    "watch_analog": "cond=cloudy",
    "halo": "time=21:48:36 cond=clear-night",
    "shadow": "time=16:10:36 cond=sunny",
    "koi": "time=10:28:36 cond=rainy",
    "airmail": "time=10:38:44 cond=partlycloudy",
    "bloom": "time=08:26:35 cond=sunny",
    "signal": "time=21:48:36 cond=lightning-rainy",
    "kindling": "time=22:36:42 cond=snowy temp=28",
    "aurora": "time=22:08:36 cond=clear-night",
    "murmur": "time=19:58:20 cond=partlycloudy",
    "carrier": "cond=windy",
    "scope": "time=21:48:36 cond=clear-night",
    "preset": "cond=sunny *",
    "dynamo": "time=22:48:10 cond=clear-night *",
    "vapor": "time=22:48:10 cond=clear-night *",
    "needles": "cond=lightning-rainy *",
    "embers": "cond=sunny *",
    "superscope": "time=22:48:10 cond=clear-night *",
    "skin": "cond=rainy *",
    "chrome": "cond=sunny *",
    "dye": "cond=rainy *",
    "ripple": "cond=sunny *",
    "marble": "cond=sunny",
    "updraft": "cond=sunny *",
    "turing": "cond=windy",
    "drift": "cond=windy *",
    "poster": "cond=sunny *",
    "dither": "cond=partlycloudy",
    "intaglio": "cond=windy *",
    "relief": "cond=sunny *",
    "moire": "cond=sunny *",
    "pack": "cond=partlycloudy *",
    "stack": "cond=sunny *",
    "facet": "cond=sunny *",
    "corridor": "cond=sunny *",
    "orb": "time=17:20:10 cond=clear-night *",
    "lidar": "cond=sunny *",
    "envelope": "time=22:48:10 cond=clear-night *",
    "rule": "cond=snowy temp=28 *",
    "quad": "cond=sunny *",
    "truchet": "cond=rainy *",
    "film": "cond=sunny *",
    "reeded": "cond=windy *",
    "isobar": "cond=rainy *",
}


def render(shot):
    """Return the frames of one shot as images."""
    # Under the checkout, so that a virtual machine sharing the disk sees it too.
    base = ROOT / "build"
    base.mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="preview-", dir=base))
    try:
        res = subprocess.run([*PREVIEW, str(out), *shlex.split(shot)], capture_output=True, text=True)
        if res.returncode:
            raise SystemExit(f"{shot}: preview failed\n{res.stdout}{res.stderr}")
        print(res.stdout.strip(), res.stderr.strip())
        return [Image.open(p).convert("RGB") for p in sorted(out.glob("*.ppm"))]
    finally:
        shutil.rmtree(out)


def main():
    mode, args = sys.argv[1], sys.argv[2:]
    with ThreadPoolExecutor(6) as pool:
        if mode == "sheet":
            images = [f for frames in pool.map(render, args[1:]) for f in frames]
            cols = 1 if len(images) == 1 else 2 if len(images) <= 6 else 3
            w = 800 if cols < 3 else 533
            h = w * 3 // 5
            sheet = Image.new("RGB", (cols * (w + 8), (len(images) + cols - 1) // cols * (h + 8)), (70, 70, 70))
            for i, im in enumerate(images):
                sheet.paste(im.resize((w, h), Image.LANCZOS), (i % cols * (w + 8), i // cols * (h + 8)))
            sheet.save(args[0])
        elif mode == "gif":
            frames = [im.resize((480, 288), Image.LANCZOS) for im in render(args[1])]
            frames[0].save(args[0], save_all=True, append_images=frames[1:], duration=66, loop=0)
        elif mode == "thumbs":
            source = (ROOT / "standalone/overlay/usr/local/bin/clockd.py").read_text()
            names = args or sorted(eval(source.split("VALID_FACES = ")[1].split("}")[0] + "}"))
            song = os.environ.get("SONG", "")
            music = shlex.quote("sound=" + song) + " media=playing lead=9000 from=12" if song else ""
            shots = [f"face={n} " + THUMB_SHOTS.get(n, "").replace("*", music) for n in names]
            for name, frames in zip(names, pool.map(render, shots)):
                frames[0].resize((160, 96), Image.LANCZOS).save(THUMBS / f"{name}.png", optimize=True)
        elif mode == "versions":
            source = (ROOT / "standalone/overlay/usr/local/bin/clockd.py").read_text()
            names = args or sorted(eval(source.split("TWO_VERSIONS = ")[1].split("}")[0] + "}"))
            song = f"sound={shlex.quote(os.environ['SONG'])} from={os.environ.get('SONG_AT', '12')} lead=9000 "
            shots = [f"face={n} v={v} {song}" + THUMB_SHOTS.get(n, "") for n in names for v in (1, 2)]
            for i, frames in enumerate(pool.map(render, shots)):
                name = names[i // 2] + ("_v2" if i % 2 else "")
                if i % 2:
                    frames[0].resize((160, 96), Image.LANCZOS).save(THUMBS / f"{name}.png", optimize=True)
                large = frames[0].resize((368, 221), Image.LANCZOS).quantize(255, dither=Image.Dither.FLOYDSTEINBERG)
                large.save(THUMBS / f"{name}_large.png", optimize=True)
        else:
            raise SystemExit(__doc__)


if __name__ == "__main__":
    main()

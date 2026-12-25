"""Turns raw frames from preview.cpp into GIFs and one contact sheet."""
import sys
from pathlib import Path

from PIL import Image

CELL, FRAMES = 5, 50
out, w, h = Path(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
gw, gh = w // CELL, h // CELL
raws = sorted(out.glob("*.rgb"))
picks = (2, 13, 26, 41)
sheet = Image.new("RGB", (len(picks) * (w + 8), len(raws) * (h + 8)), "#888")
for row, raw in enumerate(raws):
    data, size = raw.read_bytes(), gw * gh * 3
    frames = [
        Image.frombytes("RGB", (gw, gh), data[i * size : (i + 1) * size]).resize((w, h), Image.NEAREST)
        for i in range(FRAMES)
    ]
    frames[0].save(raw.with_suffix(".gif"), save_all=True, append_images=frames[1:], duration=80, loop=0)
    for col, i in enumerate(picks):
        sheet.paste(frames[i], (col * (w + 8) + 4, row * (h + 8) + 4))
    raw.unlink()
sheet.save(out / "all-screens.png")

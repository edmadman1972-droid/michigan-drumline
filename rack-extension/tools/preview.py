#!/usr/bin/env python3
"""Composites the front panel with every widget drawn (frame 0, some 'on') -> preview_front.png"""
import os, re
from PIL import Image
import sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
if len(sys.argv) > 1:
    ROOT = os.path.join(ROOT, sys.argv[1])          # e.g. "player"
GUI = os.path.join(ROOT, "GUI2D")
src = open(os.path.join(GUI, "device_2D.lua")).read()
front = src.split("folded_front")[0].split("\nback = {")[0]
panel = Image.open(os.path.join(GUI, "Panel_Front.png")).convert("RGBA")
for m in re.finditer(r'(\w+) = \{ offset = \{ (\d+), (\d+) \}, \{ path = "(\w+)"(?:, frames = (\d+))? \} \}', front):
    name, x, y, path, frames = m.group(1), int(m.group(2)), int(m.group(3)), m.group(4), int(m.group(5) or 1)
    im = Image.open(os.path.join(GUI, path + ".png")).convert("RGBA")
    h = im.size[1] // frames
    f = 0
    if frames == 63: f = 40
    elif frames == 2 and (name.endswith("_on") or name.endswith("_smp") or name in ("RevOn", "FillHit", "CadenceOn", "CadenceLed")
                          or name.endswith("_r0")): f = 1
    elif frames == 3: f = 1
    fr = im.crop((0, f * h, im.size[0], (f + 1) * h))
    panel.alpha_composite(fr, (x, y))
out = os.path.join(ROOT, "preview_front.png")
panel.convert("RGB").save(out)
print(out)

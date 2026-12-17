#!/usr/bin/env python3
"""Compose a review-only transition from existing heavy-shadow atlas tiles."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
assets = root / 'docs/assets/overworld-fresh'
out = assets / 'transition-study'
out.mkdir(exist_ok=True)
atlases = {style: Image.open(assets / style / 'heavy/atlas.png').convert('RGBA')
           for style in ('rounded', 'noir')}
canvas = Image.new('RGBA', (192, 96), 'white')

def tile(style, gid, x, y):
    if not gid:
        return
    atlas = atlases[style]
    index = gid - 1
    piece = atlas.crop(((index % 16) * 16, (index // 16) * 16,
                        (index % 16 + 1) * 16, (index // 16 + 1) * 16))
    canvas.alpha_composite(piece, (x * 16, y * 16))

# Desert, paved waterfront, and sea. Existing edges expose the current seam.
for y in range(6):
    for x in range(12):
        style, gid = ('noir', 79) if x < 4 else ('rounded', 189 if x < 7 else 93 if x == 7 else 77)
        tile(style, gid, x, y)

# Desert rock (2x2) and cactus (1x2).
for y, row in enumerate(((176, 177), (178, 179))):
    for x, gid in enumerate(row):
        tile('noir', gid, x, y)
tile('noir', 170, 2, 2)
tile('noir', 171, 2, 3)
# City facade fragment (2x3) and pier (two rows, repeated sections).
for y, row in enumerate(((130, 131), (133, 134), (136, 137))):
    for dx, gid in enumerate(row):
        tile('rounded', gid, 4 + dx, y)
for y in (3, 4):
    for x in range(7, 12):
        tile('rounded', 159 if (x - 7) % 2 == 0 else 160, x, y)

canvas.convert('RGB').save(out / 'transition-terrain.png')
player = Image.open(root / 'images/Playerchibi_16x16.png').convert('RGBA').crop((0, 16, 16, 32))
canvas.alpha_composite(player, (96, 64))
canvas.convert('RGB').save(out / 'transition-world.png')
view = canvas.crop((32, 32, 160, 96)).convert('RGB')
view.save(out / 'transition-128x64.png')
view.resize((768, 384), Image.Resampling.NEAREST).save(out / 'transition-6x.png')

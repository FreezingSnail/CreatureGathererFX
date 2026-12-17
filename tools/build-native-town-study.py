#!/usr/bin/env python3
"""Draw a small native-pixel town study and its provisional movement mask."""
import json
from pathlib import Path
from PIL import Image, ImageDraw

root = Path(__file__).resolve().parents[1]
out = root / 'docs/assets/overworld-fresh/transition-study'
out.mkdir(exist_ok=True)
W, H, T = 32, 20, 16
world = Image.new('1', (W*T, H*T), 1)
draw = ImageDraw.Draw(world)
blocked = [[False] * W for _ in range(H)]

# Quiet ground with only a few intentionally placed tufts.
for tx, ty in [(2,3),(8,2),(15,3),(28,3),(3,9),(12,9),(25,8),(29,12),(2,16),(16,17),(28,18)]:
    x, y = tx*T+7, ty*T+8
    draw.line([(x-2,y),(x-1,y+2),(x,y),(x+1,y+2),(x+2,y)], fill=0)

# Broad paths with sparse irregular edges rather than repeating ground texture.
def path(x0,y0,x1,y1):
    draw.rectangle((x0,y0,x1,y1), fill=1)
    if x1-x0 > y1-y0:
        for y in (y0,y1):
            for x in range(x0,x1,12): draw.line((x,y,min(x+5,x1),y),fill=0)
    else:
        for x in (x0,x1):
            for y in range(y0,y1,12): draw.line((x,y,x,min(y+5,y1)),fill=0)
path(0, 9*T+3, W*T-1, 10*T+12)
path(15*T+3, 0, 16*T+12, H*T-1)

# All structures fit the 16px grid. Dark roof shadow gives character without
# depending on tiny hatching; the doorway spans one tile column.
def cottage(tx,ty,variant=0):
    x,y=tx*T,ty*T
    draw.rectangle((x+2,y+21,x+45,y+46),fill=1,outline=0,width=1)
    draw.polygon([(x,y+21),(x+8,y+7),(x+38,y+7),(x+47,y+21)],fill=0)
    draw.polygon([(x+4,y+18),(x+10,y+9),(x+36,y+9),(x+43,y+18)],fill=1)
    if variant:
        draw.line((x+11,y+12,x+35,y+12),fill=0)
        draw.line((x+8,y+16,x+39,y+16),fill=0)
    else:
        draw.line((x+11,y+12,x+17,y+12),fill=0)
        draw.line((x+24,y+15,x+32,y+15),fill=0)
    draw.rectangle((x+18,y+29,x+29,y+46),fill=0)
    for wx in (x+7,x+35):
        draw.rectangle((wx,y+28,wx+5,y+34),fill=0)
        draw.point((wx+2,y+30),fill=1)
    for yy in range(ty,ty+3):
        for xx in range(tx,tx+3): blocked[yy][xx]=True

def tree(tx,ty):
    x,y=tx*T,ty*T
    draw.rectangle((x+13,y+19,x+18,y+31),fill=0)
    draw.polygon([(x+13,y+25),(x+15,y+27),(x+14,y+30),(x+17,y+30),(x+16,y+25)],fill=1)
    draw.polygon([(x+2,y+12),(x+4,y+6),(x+9,y+5),(x+12,y+1),(x+20,y+2),(x+23,y+5),(x+28,y+6),(x+30,y+12),(x+28,y+20),(x+23,y+23),(x+8,y+23),(x+3,y+19)],fill=0)
    draw.polygon([(x+4,y+12),(x+6,y+7),(x+10,y+7),(x+13,y+3),(x+20,y+4),(x+22,y+7),(x+27,y+8),(x+28,y+13),(x+26,y+17),(x+23,y+18),(x+20,y+16),(x+17,y+18),(x+13,y+16),(x+9,y+18),(x+5,y+16)],fill=1)
    draw.line((x+10,y+10,x+12,y+11,x+14,y+10),fill=0)
    draw.line((x+20,y+8,x+22,y+9),fill=0)
    for yy in range(ty,ty+2):
        for xx in range(tx,tx+2): blocked[yy][xx]=True

for x,y,v in [(4,3,0),(10,3,1),(20,3,0),(25,3,1),(5,13,1),(20,13,0)]: cottage(x,y,v)
for x,y in [(1,1),(29,1),(1,7),(29,7),(1,13),(29,13),(12,16),(26,16)]: tree(x,y)

# A well gives the square a focal point.
x,y=18*T,8*T
draw.rectangle((x+2,y+6,x+13,y+14),fill=1,outline=0)
draw.line((x+2,y+9,x+13,y+9),fill=0)
draw.line((x+7,y+10,x+7,y+14),fill=0)
draw.line((x+3,y+5,x+5,y+2,x+10,y+2,x+13,y+5),fill=0,width=2)
blocked[8][18]=True

world.convert('RGB').save(out/'native-town-world.png')
# Capture reusable 16px pieces from the native composition for inspection.
sheet=Image.new('1',(16*8,16*4),1)
samples=[(4+i,3+j) for j in range(3) for i in range(3)] + [(1+i,1+j) for j in range(2) for i in range(2)] + [(18,8),(14,10),(8,8)]
for i,(tx,ty) in enumerate(samples):
    sheet.paste(world.crop((tx*T,ty*T,(tx+1)*T,(ty+1)*T)),((i%8)*T,(i//8)*T))
sheet.convert('RGB').save(out/'native-town-sample-tiles.png')
mask=''.join('1' if cell else '0' for row in blocked for cell in row)
(out/'native-town-collision.js').write_text('window.nativeTownCollision = '+json.dumps(mask)+';\n')

#!/usr/bin/env python3
"""Assemble a playable opening-area art study from the existing light atlas."""
import json
from collections import deque
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
out = root / 'docs/assets/overworld-fresh/opening-area'
out.mkdir(exist_ok=True)
atlas = Image.open(root / 'docs/assets/overworld-fresh/rounded/light/atlas.png').convert('RGBA')
W, H, S = 48, 24, 16
ground = [1] * (W * H)
objects = [0] * (W * H)
blocked = [False] * (W * H)
roads = set()

def route(x, y, width, height):
    for yy in range(y, y + height):
        for xx in range(x, x + width): roads.add((xx, yy))

# A town lane joins a longer route and opens into the gathering clearing.
route(3, 11, 41, 2)
route(7, 6, 2, 13)
route(9, 8, 2, 6)
route(19, 11, 2, 7)
route(26, 6, 2, 7)
route(36, 8, 2, 9)
route(40, 11, 2, 7)
for x, y in roads:
    mask = sum(bit for dx, dy, bit in [(0,-1,1),(1,0,2),(0,1,4),(-1,0,8)] if (x+dx,y+dy) in roads)
    ground[y*W+x] = 7 + mask

def prop(gids, x, y, solid=True):
    for dy, row in enumerate(gids):
        for dx, gid in enumerate(row):
            xx, yy = x+dx, y+dy
            assert 0 <= xx < W and 0 <= yy < H
            assert objects[yy*W+xx] == 0, (xx, yy)
            assert not solid or (xx, yy) not in roads, (xx, yy)
            objects[yy*W+xx] = gid
            blocked[yy*W+xx] = solid

cottage = [[58,59,60],[61,62,63]]
shop = [[64,65,66],[67,68,69],[70,71,72]]
tree = [[50,51],[52,53]]
pine = [[54],[55]]
for x,y in [(3,5),(10,4),(3,15),(11,16)]: prop(cottage,x,y)
prop(shop, 11, 8)
for x,y in [(1,2),(16,2),(1,20),(15,20),(19,3),(23,5),(28,2),(30,7),(20,19),(26,19),(31,19),
            (33,3),(37,3),(42,3),(45,5),(32,8),(45,10),(32,16),(34,20),(40,20),(45,19)]: prop(tree,x,y)
for x,y in [(21,7),(24,15),(29,14),(34,6),(43,7),(44,16)]: prop(pine,x,y)
# Flowers and crops identify the gathering clearing; these are visual markers,
# not interactions, and remain walkable.
for x,y in [(35,9),(38,9),(41,9),(43,12),(35,14),(38,15),(41,16),(37,18),(44,14),(33,14)]: prop([[48]],x,y,False)
for x,y in [(38,13),(39,13),(39,14),(42,14)]: prop([[49]],x,y,False)
for x,y in [(5,9),(14,14),(22,13),(29,10),(34,18),(42,18)]: prop([[56]],x,y)

def tile(gid):
    i=gid-1
    return atlas.crop(((i%16)*S,(i//16)*S,(i%16+1)*S,(i//16+1)*S))

world=Image.new('RGBA',(W*S,H*S),'white')
for i,gid in enumerate(ground):
    xy=((i%W)*S,(i//W)*S)
    world.alpha_composite(tile(gid),xy)
    if objects[i]: world.alpha_composite(tile(objects[i]),xy)
world.convert('RGB').save(out/'world.png')

start=(8,11)
queue=deque([start]); seen={start}
while queue:
    x,y=queue.popleft()
    for dx,dy in [(0,-1),(1,0),(0,1),(-1,0)]:
        xx,yy=x+dx,y+dy
        if 0<=xx<W and 0<=yy<H and not blocked[yy*W+xx] and (xx,yy) not in seen:
            seen.add((xx,yy)); queue.append((xx,yy))
assert all(p in seen for p in [(8,11),(24,11),(36,11),(40,13)]), 'Opening areas must connect'
collision=''.join('1' if cell else '0' for cell in blocked)
(out/'collision.js').write_text('window.openingAreaCollision = '+json.dumps(collision)+';\n')
map_data={'type':'map','version':'1.10','orientation':'orthogonal','renderorder':'right-down',
          'width':W,'height':H,'tilewidth':S,'tileheight':S,'infinite':False,
          'tilesets':[{'firstgid':1,'source':'../rounded/light/world.tsx'}],
          'layers':[{'id':i+1,'name':name,'type':'tilelayer','width':W,'height':H,'x':0,'y':0,
                     'opacity':1,'visible':True,'data':data} for i,(name,data) in enumerate([('ground',ground),('objects',objects)])],
          'nextlayerid':3,'nextobjectid':1}
(out/'world.tmj').write_text(json.dumps(map_data,indent=2)+'\n')
# GameMap has one tile layer, so bake each used ground/object combination
# into a dedicated opaque 16px tile. Index zero is reserved for empty tiles;
# the editor indexes its PNG directly by the stored tile number.
combinations = {}
pieces = [Image.new('RGBA',(S,S),'white')]
canonical = []
for i, gid in enumerate(ground):
    key = (gid, objects[i])
    if key not in combinations:
        image = Image.new('RGBA',(S,S),'white')
        image.alpha_composite(tile(gid))
        if objects[i]: image.alpha_composite(tile(objects[i]))
        combinations[key] = len(pieces)
        pieces.append(image)
    canonical.append(combinations[key])
assert len(pieces) <= 1024
columns = 16
sheet = Image.new('RGBA',(columns*S,((len(pieces)+columns-1)//columns)*S),'white')
for i, piece in enumerate(pieces): sheet.alpha_composite(piece,((i%columns)*S,(i//columns)*S))
sheet.convert('RGB').save(out/'map-tiles.png')
rows = lambda values: [values[y*W:(y+1)*W] for y in range(H)]
native_map = {'width':W,'height':H,'tiles':rows(canonical),'npcs':[],'scripts':[],
              'collision':rows([int(cell) for cell in blocked]),
              'collision_types':[{'id':1,'name':'Blocked (study)','color':'#FF000080'}],
              'encounters':rows([-1]*(W*H)),'encounter_zones':[]}
(out/'map.json').write_text(json.dumps(native_map,indent=2)+'\n')
print(f'Created {W}×{H} tile world; {len(seen)} tiles reachable from town.')

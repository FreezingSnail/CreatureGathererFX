#!/usr/bin/env python3
"""Build a mixed-style review world and provisional collision from study tiles."""
import json
import xml.etree.ElementTree as ET
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
assets = root / 'docs/assets/overworld-fresh'
rounded = assets / 'rounded/heavy'
noir = assets / 'noir/heavy'
out = assets / 'transition-study'
out.mkdir(exist_ok=True)
world = Image.open(rounded / 'world.png').convert('RGB')
desert = Image.open(noir / 'world.png').convert('RGB')
# The source map defines the desert and oasis as tiles x32..63, y20..39.
box = (32 * 16, 20 * 16, 64 * 16, 40 * 16)
world.paste(desert.crop(box), box[:2])
world.save(out / 'mixed-world.png')
clean_world = Image.open(assets / 'rounded/clean/world.png').convert('RGB')
clean_desert = Image.open(assets / 'noir/clean/world.png').convert('RGB')
clean_world.paste(clean_desert.crop(box), box[:2])
clean_world.save(out / 'mixed-world-clean.png')

layout = assets / 'rounded/light'
tiles = ET.parse(layout / 'world.tsx').getroot().findall('tile')
names = {int(t.attrib['id']) + 1: t.find('./properties/property').attrib['value'] for t in tiles}
data = json.loads((layout / 'world.tmj').read_text())
layers = {layer['name']: layer['data'] for layer in data['layers']}
blocked_ground = ('sea', 'water', 'marsh-water', 'wall')
walk_objects = ('pier-', 'stairs-', 'flowers-', 'crops-', 'reeds-', 'dry-shrub-')
mask = []
for ground, obj in zip(layers['ground'], layers['objects']):
    g, o = names.get(ground, ''), names.get(obj, '')
    walkable_object = o.startswith(walk_objects)
    blocked = (g in blocked_ground or g.startswith(('bank-', 'oasis-', 'lava-bank-'))) and not walkable_object
    blocked |= bool(o) and not walkable_object
    mask.append('1' if blocked else '0')
(out / 'collision.js').write_text('window.overworldCollision = ' + json.dumps(''.join(mask)) + ';\n')

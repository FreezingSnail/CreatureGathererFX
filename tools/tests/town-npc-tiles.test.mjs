import {decodePng} from '../creature-sprite-export.mjs';
import assert from 'node:assert/strict';
import {spawnSync} from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import test from 'node:test';
import {fileURLToPath} from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
const manifest = JSON.parse(fs.readFileSync(path.join(root, 'data/npc-terrain-composites.json'), 'utf8'));
const map = JSON.parse(fs.readFileSync(path.join(root, 'maps/world_map.json'), 'utf8'));
const tsx = fs.readFileSync(path.join(root, 'maps/tiles.tsx'), 'utf8');

test('NPC terrain composites cover the authored placements with no raw actor GIDs', () => {
  assert.equal(manifest.version, 1);
  assert(manifest.placements.length > 0);
  assert(manifest.pairs.length > 0 && manifest.pairs.length <= manifest.placements.length);
  const sources = new Set([54, 132, 149, 162, 225, 250, 269, 342, 78]);
  const seen = new Set();
  for (const p of manifest.placements) {
    assert(sources.has(p.sourceGid));
    assert.equal(map.tiles[p.y][p.x], p.compositeGid, `map cell ${p.x},${p.y}`);
    assert.notEqual(map.tiles[p.y + 1][p.x], p.sourceGid, `underfoot source at ${p.x},${p.y}`);
    seen.add(p.sourceGid);
  }
  for (const gid of sources) assert(!map.tiles.flat().includes(gid), `raw actor GID ${gid} remains`);
  for (const gid of new Set(manifest.pairs.map(p => p.compositeGid))) {
    const block = tsx.match(new RegExp(`<tile id="${gid - 1}">([\\s\\S]*?)</tile>`));
    assert(block, `composite GID ${gid} has no TSX properties`);
    assert.match(block[1], /name="walkable" type="bool" value="false"/);
    assert.match(block[1], /name="encounter" type="bool" value="false"/);
  }
  assert.equal(new Set(manifest.pairs.map(p => p.compositeGid)).size, manifest.pairs.length);
});

test('generated base, editor, and packed sheets match each other and source properties', () => {
  const result = spawnSync(process.execPath, ['tools/town-npc-tiles.mjs', '--check'], {
    cwd: root,
    encoding: 'utf8',
  });
  assert.equal(result.status, 0, result.stderr || result.stdout);
  assert.match(result.stdout, /PASS: \d+ NPC placements use \d+ terrain composites/);
});

test('every composite keeps the opaque pixels of its source character', () => {
  const read = name => decodePng(fs.readFileSync(path.join(root, 'images', name + '.png')));
  const town = read('town-npcs_16x16'), guide = read('npc_16x16'), packed = read('tiles_16x16');
  const frames = [54, 132, 149, 162, 225, 250, 269, 342];
  for (const {sourceGid, compositeGid} of manifest.pairs) {
    const source = sourceGid === 78 ? guide : town;
    const left = sourceGid === 78 ? 0 : 16 * frames.indexOf(sourceGid);
    assert(left >= 0 && left + 16 <= source.width && source.height === 16);
    const start = (compositeGid - 1) * 16;
    let black = 0, white = 0;
    for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
      const src = 4 * (y * source.width + left + x);
      if (!source.pixels[src + 3]) continue;
      const dst = 4 * ((Math.floor(start / packed.width) * 16 + y) * packed.width + start % packed.width + x);
      assert.equal(packed.pixels[dst], source.pixels[src], 'actor ' + sourceGid + ' at ' + [x,y]);
      if (source.pixels[src]) white++; else black++;
    }
    assert(black && white, 'both ink colors visible on ' + compositeGid);
  }
});

// Compose static NPC frames against each placement's authored ground tile.
// The map blitter treats every GID as an opaque 16x16 tile, so frame-only
// backgrounds cannot be transparent at runtime. The manifest preserves the
// source frame, selected underfoot tile, map coordinate and composite GID.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {decodePng, encodePng} from './creature-sprite-export.mjs';

const mapPath = 'maps/world_map.json';
const tsxPath = 'maps/tiles.tsx';
const manifestPath = 'data/npc-terrain-composites.json';
const sourceGids = [54, 132, 149, 162, 225, 250, 269, 342, 78];
const townGids = sourceGids.slice(0, 8);
const anchorRows = [
  '......####......',
  '.....#....#.....',
  '.....#....#.....',
  '.....#....#.....',
  '......####......',
  '.......##.......',
  '...##########...',
  '.......##.......',
  '.......##.......',
  '..##...##...##..',
  '...##..##..##...',
  '....##.##.##....',
  '.....######.....',
  '......####......',
  '.......##.......',
  '................',
];
const isCheck = process.argv.includes('--check');
const read = path => decodePng(fs.readFileSync(path));
const mapText = fs.readFileSync(mapPath, 'utf8');
const map = JSON.parse(mapText);
const tsxText = fs.readFileSync(tsxPath, 'utf8');
const actorTown = read('images/town-npcs_16x16.png');
const actorGuide = read('images/npc_16x16.png');
const baseSheet = read('images/tiles.png');
const editorSheet = read('images/tiles-editor.png');
const packedSheet = read('images/tiles_16x16.png');
const sourceActor = gid => {
  const frame = townGids.indexOf(gid);
  if (frame >= 0) return {sheet: actorTown, frame};
  if (gid === 78) return {sheet: actorGuide, frame: 0};
  throw Error(`unsupported source NPC GID ${gid}`);
};
const skipSpace = (text, at) => {
  while (at < text.length && /[\s,]/.test(text[at])) at++;
  return at;
};
function gridNumberOffsets(text) {
  const key = text.indexOf('"tiles"');
  if (key < 0) throw Error('world map has no tiles grid');
  let at = text.indexOf('[', key) + 1;
  const positions = [];
  for (let y = 0; y < map.height; y++) {
    at = skipSpace(text, at);
    if (text[at] !== '[') throw Error(`row ${y}: expected array`);
    at++;
    const row = [];
    for (let x = 0; x < map.width; x++) {
      at = skipSpace(text, at);
      const match = /^(\d+)/.exec(text.slice(at));
      if (!match) throw Error(`tile ${x},${y}: expected integer`);
      row.push({start: at, end: at + match[1].length, value: Number(match[1])});
      at += match[1].length;
    }
    at = skipSpace(text, at);
    if (text[at] !== ']') throw Error(`row ${y}: expected end`);
    at++;
    positions.push(row);
  }
  return positions;
}
function patchMapCells(text, replacements) {
  const offsets = gridNumberOffsets(text);
  const edits = replacements.map(p => {
    const cell = offsets[p.y]?.[p.x];
    if (!cell) throw Error(`missing tile position ${p.x},${p.y}`);
    if (cell.value !== p.sourceGid && cell.value !== p.compositeGid)
      throw Error(`unexpected GID ${cell.value} at ${p.x},${p.y}`);
    return {start: cell.start, end: cell.end, value: String(p.compositeGid)};
  }).sort((a, b) => b.start - a.start);
  for (const edit of edits) text = text.slice(0, edit.start) + edit.value + text.slice(edit.end);
  return text;
}
const tileBlocks = new Map([...tsxText.matchAll(/<tile id="(\d+)">([\s\S]*?)<\/tile>/g)]
  .map(m => [Number(m[1]) + 1, m[0]]));
function makeManifest() {
  const used = new Set(map.tiles.flat());
  const free = [];
  for (let gid = 1008; gid >= 1; gid--) {
    if (!used.has(gid) && !tileBlocks.has(gid)) free.push(gid);
  }
  const found = [];
  for (let y = 0; y < map.height; y++) for (let x = 0; x < map.width; x++) {
    const gid = map.tiles[y][x];
    if (!sourceGids.includes(gid)) continue;
    const backgroundGid = y + 1 < map.height ? map.tiles[y + 1][x] : 0;
    if (sourceGids.includes(backgroundGid))
      throw Error(`NPC underfoot tile is another NPC at ${x},${y}`);
    found.push({x, y, sourceGid: gid, backgroundGid});
  }
  const pairs = [...new Map(found.map(p => [`${p.sourceGid}:${p.backgroundGid}`, {
    sourceGid: p.sourceGid, backgroundGid: p.backgroundGid,
  }])).values()].sort((a, b) => a.sourceGid - b.sourceGid || a.backgroundGid - b.backgroundGid);
  if (free.length < pairs.length) throw Error(`need ${pairs.length} unused property-free GIDs; found ${free.length}`);
  pairs.forEach((pair, i) => pair.compositeGid = free[i]);
  const lookup = new Map(pairs.map(p => [`${p.sourceGid}:${p.backgroundGid}`, p.compositeGid]));
  return {
    version: 1,
    backgroundRule: 'same map x, one tile south; transparent source pixels in that background become white',
    pairs,
    placements: found.map(p => ({...p, compositeGid: lookup.get(`${p.sourceGid}:${p.backgroundGid}`)})),
  };
}
const hasManifest = fs.existsSync(manifestPath);
const manifest = hasManifest ? JSON.parse(fs.readFileSync(manifestPath, 'utf8')) : makeManifest();
assert.equal(manifest.version, 1);
const anchorPosition = {x: 30, y: 82, sourceGid: 120};
const tileHash = (sheet, index) => {
  const columns = sheet.width / 16;
  const x = index % columns * 16, y = Math.floor(index / columns) * 16;
  const bytes = Buffer.alloc(16 * 16 * 4);
  for (let py = 0; py < 16; py++) for (let px = 0; px < 16; px++) {
    const src = ((y + py) * sheet.width + x + px) * 4;
    bytes.set(sheet.pixels.subarray(src, src + 4), (py * 16 + px) * 4);
  }
  return createHash('sha256').update(bytes).digest('hex');
};
const anchorWasPresent = Boolean(manifest.anchor);
if (!anchorWasPresent) {
  assert.equal(map.tiles[anchorPosition.y][anchorPosition.x], anchorPosition.sourceGid,
    'scripted anchor source GID moved; rebase its coordinate intentionally');
  const occupied = new Set([...map.tiles.flat(), ...manifest.pairs.map(p => p.compositeGid)]);
  let compositeGid = 1008;
  while (compositeGid > 0 && (occupied.has(compositeGid) || tileBlocks.has(compositeGid))) compositeGid--;
  assert(compositeGid > 0, 'no free tile ID remains for the anchor');
  const preservedOccurrences = [];
  for (let y = 0; y < map.height; y++) for (let x = 0; x < map.width; x++)
    if (map.tiles[y][x] === anchorPosition.sourceGid && (x !== anchorPosition.x || y !== anchorPosition.y))
      preservedOccurrences.push({x, y});
  manifest.anchor = {
    ...anchorPosition,
    compositeGid,
    originalUses: preservedOccurrences.length + 1,
    preservedOccurrences,
    originalTileHashes: {
      base: tileHash(baseSheet, anchorPosition.sourceGid - 1),
      editor: tileHash(editorSheet, anchorPosition.sourceGid),
      packed: tileHash(packedSheet, anchorPosition.sourceGid - 1),
    },
  };
}
assert.equal(manifest.anchor.x, anchorPosition.x);
assert.equal(manifest.anchor.y, anchorPosition.y);
assert.equal(manifest.anchor.sourceGid, anchorPosition.sourceGid);
assert.equal(manifest.anchor.originalUses, manifest.anchor.preservedOccurrences.length + 1);
assert.equal(map.tiles[manifest.anchor.y][manifest.anchor.x],
  anchorWasPresent ? manifest.anchor.compositeGid : manifest.anchor.sourceGid,
  'anchor map cell must be either the source or its recorded composite');
for (const p of manifest.anchor.preservedOccurrences)
  assert.equal(map.tiles[p.y][p.x], manifest.anchor.sourceGid, `shared GID 120 prop moved at ${p.x},${p.y}`);
const anchorPlacement = {...manifest.anchor};
const posKeys = new Set();
for (const p of manifest.placements) {
  const key = `${p.x}:${p.y}`;
  assert(!posKeys.has(key), `duplicate NPC placement ${key}`); posKeys.add(key);
  assert(sourceGids.includes(p.sourceGid));
  assert(!sourceGids.includes(p.backgroundGid));
  assert(p.compositeGid >= 1 && p.compositeGid <= 1008);
}
if (hasManifest) for (const gid of sourceGids) {
  const missed = map.tiles.flat().filter(value => value === gid).length;
  assert.equal(missed, 0, `raw NPC GID ${gid} remains in map; regenerate its scoped placements`);
}
const makeTile = pair => {
  const actor = sourceActor(pair.sourceGid);
  const background = pair.backgroundGid ? baseSheet : null;
  const out = new Uint8Array(16 * 16 * 4);
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
    const ai = (y * actor.sheet.width + actor.frame * 16 + x) * 4;
    let r = 255;
    if (background) {
      const bi = (((pair.backgroundGid - 1) / (baseSheet.width / 16) | 0) * 16 + y) * baseSheet.width * 4
        + (((pair.backgroundGid - 1) % (baseSheet.width / 16)) * 16 + x) * 4;
      if (baseSheet.pixels[bi + 3] >= 128) r = baseSheet.pixels[bi] < 128 ? 0 : 255;
    }
    if (actor.sheet.pixels[ai + 3] >= 128) r = actor.sheet.pixels[ai] < 128 ? 0 : 255;
    const oi = (y * 16 + x) * 4;
    out.set([r, r, r, 255], oi);
  }
  return {width: 16, height: 16, pixels: out};
};
function putTile(sheet, frame, tile) {
  const columns = sheet.width / 16;
  if (!Number.isInteger(columns)) throw Error('sheet width is not a multiple of 16');
  const sx = frame % columns * 16, sy = Math.floor(frame / columns) * 16;
  if (sy + 16 > sheet.height) throw Error(`frame ${frame} is outside sheet`);
  for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
    const si = (y * 16 + x) * 4;
    const di = ((sy + y) * sheet.width + sx + x) * 4;
    sheet.pixels.set(tile.pixels.subarray(si, si + 4), di);
  }
}
const outputs = {
  'images/tiles.png': baseSheet,
  'images/tiles-editor.png': editorSheet,
  'images/tiles_16x16.png': packedSheet,
};
for (const pair of manifest.pairs) {
  const tile = makeTile(pair);
  putTile(baseSheet, pair.compositeGid - 1, tile);
  putTile(packedSheet, pair.compositeGid - 1, tile);
  putTile(editorSheet, pair.compositeGid, tile);
}
const anchorTile = {width: 16, height: 16, pixels: new Uint8Array(16 * 16 * 4)};
for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) {
  const shade = anchorRows[y][x] === '#' ? 0 : 255;
  anchorTile.pixels.set([shade, shade, shade, 255], (y * 16 + x) * 4);
}
putTile(baseSheet, manifest.anchor.compositeGid - 1, anchorTile);
putTile(packedSheet, manifest.anchor.compositeGid - 1, anchorTile);
putTile(editorSheet, manifest.anchor.compositeGid, anchorTile);
const expectedMapText = patchMapCells(mapText, [...manifest.placements, anchorPlacement]);
const expectedMap = JSON.parse(expectedMapText);
for (const p of manifest.placements)
  assert.equal(expectedMap.tiles[p.y][p.x], p.compositeGid);
const wantedTsx = expectedTsx(tsxText, manifest);
const wantedBlocks = new Map([...wantedTsx.matchAll(/<tile id="(\d+)">([\s\S]*?)<\/tile>/g)]
  .map(m => [Number(m[1]) + 1, m[0]]));
for (const pair of manifest.pairs) {
  const sourceProps = wantedBlocks.get(pair.sourceGid) || '';
  const destProps = wantedBlocks.get(pair.compositeGid) || '';
  const normalize = block => block.replace(/<tile id="\d+">/, '<tile id="N">');
  assert.equal(normalize(destProps), normalize(sourceProps),
    `tile properties changed for composite GID ${pair.compositeGid}`);
}
{
  const sourceProps = wantedBlocks.get(manifest.anchor.sourceGid) || '';
  const destProps = wantedBlocks.get(manifest.anchor.compositeGid) || '';
  const normalize = block => block.replace(/<tile id="\d+">/, '<tile id="N">');
  assert.equal(normalize(destProps), normalize(sourceProps), 'anchor tile properties changed');
}
if (isCheck) {
  assert.equal(fs.readFileSync(mapPath, 'utf8'), expectedMapText, 'world map composite GIDs differ');
  const currentTsx = fs.readFileSync(tsxPath, 'utf8');
  assert.equal(currentTsx, expectedTsx(currentTsx, manifest), 'composite tile properties differ');
  for (const [path, sheet] of Object.entries(outputs)) {
    const current = read(path);
    for (const pair of [...manifest.pairs, {compositeGid: manifest.anchor.compositeGid}]) {
      const index = path.endsWith('tiles-editor.png') ? pair.compositeGid : pair.compositeGid - 1;
      const columns = current.width / 16, x = index % columns * 16, y = Math.floor(index / columns) * 16;
      const expected = path.endsWith('tiles-editor.png') ? editorSheet : path.endsWith('tiles_16x16.png') ? packedSheet : baseSheet;
      const ecolumns = expected.width / 16, ex = index % ecolumns * 16, ey = Math.floor(index / ecolumns) * 16;
      for (let py = 0; py < 16; py++) for (let px = 0; px < 16; px++) {
        const ci = ((y + py) * current.width + x + px) * 4;
        const ei = ((ey + py) * expected.width + ex + px) * 4;
        assert.deepEqual([...current.pixels.subarray(ci, ci + 4)], [...expected.pixels.subarray(ei, ei + 4)],
          `${path} composite ${pair.compositeGid} pixel ${px},${py}`);
      }
    }
  }
  const actualAnchorUses = map.tiles.flat().filter(gid => gid === manifest.anchor.sourceGid).length;
  assert.equal(actualAnchorUses, manifest.anchor.originalUses - 1,
    'shared GID 120 occurrences changed beyond the scripted anchor');
  assert.equal(tileHash(read('images/tiles.png'), manifest.anchor.sourceGid - 1), manifest.anchor.originalTileHashes.base);
  assert.equal(tileHash(read('images/tiles-editor.png'), manifest.anchor.sourceGid), manifest.anchor.originalTileHashes.editor);
  assert.equal(tileHash(read('images/tiles_16x16.png'), manifest.anchor.sourceGid - 1), manifest.anchor.originalTileHashes.packed);
  console.log(`PASS: ${manifest.placements.length} NPC placements use ${manifest.pairs.length} terrain composites; base/editor/packed parity and properties match.`);
} else {
  fs.writeFileSync(mapPath, expectedMapText);
  fs.writeFileSync(tsxPath, expectedTsx(tsxText, manifest));
  fs.writeFileSync(manifestPath, JSON.stringify(manifest, null, 2) + '\n');
  for (const [path, sheet] of Object.entries(outputs)) fs.writeFileSync(path, encodePng(sheet));
  console.log(`Wrote ${manifest.pairs.length} terrain composites for ${manifest.placements.length} map NPC placements.`);
}

function expectedTsx(text, manifest) {
  const blocks = new Map([...text.matchAll(/<tile id="(\d+)">([\s\S]*?)<\/tile>/g)]
    .map(m => [Number(m[1]) + 1, m[0]]));
  const clones = [];
  const normalize = block => block.replace(/<tile id="\d+">/, '<tile id="N">');
  for (const pair of [...manifest.pairs, manifest.anchor]) {
    const source = blocks.get(pair.sourceGid);
    const target = blocks.get(pair.compositeGid);
    if (!source) throw Error(`source GID ${pair.sourceGid} has no authored tile properties`);
    if (target) {
      if (normalize(target) !== normalize(source))
        throw Error(`composite GID ${pair.compositeGid} has different properties`);
      continue;
    }
    clones.push(source.replace(`<tile id="${pair.sourceGid - 1}">`, `<tile id="${pair.compositeGid - 1}">`));
  }
  if (clones.length === 0) return text;
  return text.replace(/<\/tileset>/, `${clones.join('\n')}\n</tileset>`);
}

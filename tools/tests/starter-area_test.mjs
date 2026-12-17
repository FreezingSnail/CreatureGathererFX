// Starter-area art/content agreement. The generator owns the shipping sheet,
// the TSX property entries and the authored 16x12 map cells; this test keeps a
// one-sided edit from silently splitting them. Run `make gen` first.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { decodePng } from '../creature-sprite-export.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const readText = (rel) => fs.readFileSync(path.join(ROOT, rel), 'utf8');
const readJson = (rel) => JSON.parse(readText(rel));
const image = (rel) => decodePng(fs.readFileSync(path.join(ROOT, rel)));
const OUT = 'docs/assets/overworld-fresh/starter-area';
const manifest = readJson(`${OUT}/manifest.json`);
const map = readJson('maps/world_map.json');
const tsx = readText('maps/tiles.tsx');
const columns = manifest.columns;
const tile = 16;

function tsxProps(gid) {
  const match = tsx.match(new RegExp(`<tile id="${gid - 1}">([\\s\\S]*?)</tile>`));
  if (!match) return null;
  const props = {};
  for (const property of match[1].matchAll(/<property name="([^"]+)"[^>]*value="([^"]*)"/g)) {
    props[property[1]] = property[2];
  }
  return props;
}
function cellPixels(sheet, gid) {
  const index = gid - 1;
  const col = index % columns, row = Math.floor(index / columns);
  return { x: col * tile, y: row * tile };
}

const WILD_WORLD = [
  ...[4, 5, 6].flatMap((y) => [18, 19, 20].map((x) => `${x},${y}`)),
  '16,9', '17,9',
].sort();
const GUIDE = { x: 16, y: 4 };

test('manifest pins the authored area, six chunks, 94 walkable cells and 11 wild cells', () => {
  assert.equal(manifest.reviewOnly, false);
  assert.deepEqual(manifest.area, { x: 8, y: 0, width: 16, height: 12 });
  assert.equal(manifest.treatment, 'light');
  assert.equal(manifest.shippingDirection, 'rounded');
  assert.deepEqual(manifest.directions, ['rounded', 'noir', 'etched']);
  assert.equal(manifest.walkableCells, 94);
  assert.equal(manifest.wildCells, 11);
  assert.equal(manifest.safeCells, 83);
  assert.equal(manifest.safePlayerCells, 82);
  assert.deepEqual(manifest.boarding, { x: 20, y: 10, gid: 803 });
  assert.deepEqual(manifest.guide, GUIDE);
  assert.deepEqual(
    manifest.wildPositions.map(({ x, y }) => `${x},${y}`).sort(),
    WILD_WORLD.map((key) => key).sort(),
  );
  assert.deepEqual(manifest.zones, [1, 2, 33, 34, 65, 66]);
  assert.deepEqual(manifest.pinnedGids, { floor: 275, box: 545, plant: 551, westWall: 262, eastWall: 261, rest: 625 });
  const walkGrid = manifest.layout.walk.flat();
  const wildGrid = manifest.layout.wild.flat();
  assert.equal(walkGrid.reduce((a, b) => a + b, 0), 94);
  assert.equal(wildGrid.reduce((a, b) => a + b, 0), 11);
  for (let i = 0; i < wildGrid.length; i += 1) {
    if (wildGrid[i]) assert.equal(walkGrid[i], 1, `wild grid cell ${i} stays walkable`);
  }
  assert.deepEqual(
    manifest.wildPositions.map(({ x, y }) => [x - manifest.area.x, y - manifest.area.y]),
    manifest.layout.wild.flatMap((row, v) => row.flatMap((value, u) => (value ? [[u, v]] : []))),
  );
});

test('shipping map cells use the generated combos and preserve pinned fixtures', () => {
  const byGid = new Map(manifest.combos.map((combo) => [combo.gid, combo]));
  for (const combo of manifest.combos) {
    for (const [u, v] of combo.cells) {
      assert.equal(map.tiles[manifest.area.y + v][manifest.area.x + u], combo.gid,
        `combo ${combo.gid} at local (${u},${v})`);
    }
    assert.ok(combo.gid >= 1 && combo.gid < columns * (manifest.sheet[1] / tile),
      `combo ${combo.gid} is inside the sheet`);
    assert.equal(byGid.get(combo.gid), combo, 'one combo owns each GID');
  }
  assert.equal(map.tiles[8][13], 0, 'void fixture (13,8) stays GID 0');
  assert.equal(map.tiles[2][9], 545, 'lure box pin');
  assert.equal(map.tiles[2][14], 551, 'plant pin');
  assert.equal(map.tiles[7][12], 275, 'pinned floor');
  assert.equal(map.tiles[7][11], 262, 'west wall pin');
  assert.equal(map.tiles[7][13], 261, 'east wall pin');
  assert.equal(map.tiles[4][12], 275, 'spawn floor');
  assert.equal(map.tiles[10][20], 803, 'W2-A safe jetty boarding mark at (20,10)');
  const boardProps = tsxProps(803);
  assert.equal(boardProps.walkable, 'true', 'boarding GID 803 is walkable');
  assert.equal(boardProps.encounter, 'false', 'boarding GID 803 is safe non-encounter');
  // Unrelated authored fixtures outside the starter area are preserved.
  assert.equal(map.tiles[2][3], 8, 'west-room demo cell preserved');
  assert.equal(map.tiles[255][252], 530, 'sealed border fixture preserved');
});

test('TSX properties match every generated combo and separate encounters from walkability', () => {
  let wildComboCells = 0;
  for (const combo of manifest.combos) {
    const props = tsxProps(combo.gid);
    assert.ok(props, `GID ${combo.gid} has a TSX property entry`);
    assert.equal(props.walkable, combo.walkable ? 'true' : 'false', `GID ${combo.gid} walkable`);
    assert.equal(typeof combo.wild, 'boolean', `GID ${combo.gid} publishes wild role`);
    assert.equal(combo.encounter, combo.wild, `GID ${combo.gid} encounter mirrors wild`);
    if (combo.walkable && combo.wild) {
      assert.equal(props.encounter, 'true', `wild GID ${combo.gid} is encounter`);
      wildComboCells += combo.cells.length;
    } else {
      assert.equal(props.encounter, undefined, `safe/blocked GID ${combo.gid} is not encounter`);
    }
    if (!combo.walkable) assert.equal(combo.wild, false, `blocked GID ${combo.gid} is not wild`);
    if (combo.gid === manifest.pinnedGids.box) assert.equal(props.spare, 'true');
    if (combo.gid === manifest.pinnedGids.plant) assert.equal(props.plantable, 'true');
  }
  assert.equal(wildComboCells, 11, 'wild combos cover exactly the eleven wild cells');
  const wildGids = manifest.combos.filter((combo) => combo.wild).map((combo) => combo.gid).sort((a, b) => a - b);
  assert.deepEqual(wildGids, [622, 630], 'grove cap and tracked sand own the wild masks');
  for (const gid of [275, 611, 620, 621, 624, 625]) {
    const props = tsxProps(gid);
    assert.equal(props?.walkable, 'true', `safe GID ${gid} stays walkable`);
    assert.equal(props.encounter, undefined, `safe GID ${gid} stays non-encounter`);
  }
  assert.equal(manifest.boarding.gid, 803, 'shared library jetty owns the safe boarding mark');
});

test('wild cells use continuous cap/track motifs and safe cells never wear them', () => {
  const wildSet = new Set(WILD_WORLD);
  const wildGrove = '18,4 18,5 18,6 19,4 19,5 19,6 20,4 20,5 20,6'.split(' ').sort();
  const wildTracks = ['16,9', '17,9'];
  for (let y = manifest.area.y; y < manifest.area.y + manifest.area.height; y += 1) {
    for (let x = manifest.area.x; x < manifest.area.x + manifest.area.width; x += 1) {
      const key = `${x},${y}`;
      const gid = map.tiles[y][x];
      if (wildGrove.includes(key)) assert.equal(gid, 622, `grove cell ${key} uses the continuous cap motif`);
      else if (wildTracks.includes(key)) assert.equal(gid, 630, `track cell ${key} uses tracked sand`);
      else assert.ok(![622, 630].includes(gid), `safe cell ${key} never wears wild art (GID ${gid})`);
    }
  }
  for (const x of [18, 19, 20]) {
    for (const y of [4, 5, 6]) assert.ok(wildSet.has(`${x},${y}`));
  }
  for (const key of wildSet) {
    const [x, y] = key.split(',').map(Number);
    assert.ok([622, 630].includes(map.tiles[y][x]), `wild ${key} maps to a wild GID`);
  }
  const shipping = image('images/tiles.png');
  const sig = (sheet, gid) => {
    const { x, y } = cellPixels(sheet, gid);
    return Buffer.from(cellSignature(sheet, x, y));
  };
  assert.notDeepEqual(sig(shipping, 622), sig(shipping, 611), 'grove cap reads clearly denser than quiet ground');
  assert.notDeepEqual(sig(shipping, 630), sig(shipping, 625), 'tracked sand reads distinct from safe sand');
  for (const direction of manifest.directions) {
    const sheet = image(`${OUT}/${direction}/tiles.png`);
    assert.notDeepEqual(sig(sheet, 622), sig(sheet, 611), `${direction} wild grove distinct from safe ground`);
    assert.notDeepEqual(sig(sheet, 630), sig(sheet, 625), `${direction} wild tracks distinct from safe sand`);
  }
});

test('shipping sheet and the three candidate sheets carry the same GID cells', () => {
  const shipping = image('images/tiles.png');
  const packedSource = image('images/tiles_16x16.png');
  assert.deepEqual([shipping.width, shipping.height], [columns * tile, manifest.sheet[1]]);
  assert.deepEqual(packedSource.pixels, shipping.pixels, 'Tiled and packed source sheets agree');
  const rounded = image(`${OUT}/rounded/tiles.png`);
  assert.deepEqual(rounded.pixels, shipping.pixels, 'shipping sheet is the rounded candidate');
  for (const direction of manifest.directions) {
    const sheet = image(`${OUT}/${direction}/tiles.png`);
    assert.deepEqual([sheet.width, sheet.height], [shipping.width, shipping.height]);
    for (const combo of manifest.combos) {
      const { x, y } = cellPixels(sheet, combo.gid);
      for (let py = 0; py < tile; py += 1) {
        for (let px = 0; px < tile; px += 1) {
          const i = ((y + py) * sheet.width + x + px) * 4;
          const [r, g, b, a] = sheet.pixels.subarray(i, i + 4);
          assert.ok(a === 255 && r === g && g === b && (r === 0 || r === 255),
            `${direction} GID ${combo.gid} is binary opaque art`);
        }
      }
    }
  }
  const noir = image(`${OUT}/noir/tiles.png`);
  const etched = image(`${OUT}/etched/tiles.png`);
  assert.notDeepEqual(noir.pixels, shipping.pixels, 'noir is a distinct art option');
  assert.notDeepEqual(etched.pixels, shipping.pixels, 'etched is a distinct art option');
});

test('editor sheet indexes shipping GID art at the map GID, with a blank frame 0', () => {
  const shipping = image('images/tiles.png');
  const editor = image(manifest.editorSheet);
  assert.deepEqual([editor.width, editor.height], [shipping.width, shipping.height + tile]);
  assert.deepEqual(manifest.editorSheetSize, [editor.width, editor.height]);
  const project = readJson('cgfx-project.json');
  assert.equal(project.map_tileset_png, manifest.editorSheet);
  assert.equal(project.tileset_png, 'images/tiles.png');
  for (let gid = 1; gid <= columns * (manifest.sheet[1] / tile); gid += 1) {
    const sx = ((gid - 1) % columns) * tile;
    const sy = Math.floor((gid - 1) / columns) * tile;
    const ex = (gid % columns) * tile;
    const ey = Math.floor(gid / columns) * tile;
    for (let y = 0; y < tile; y += 1) {
      for (let x = 0; x < tile; x += 1) {
        const si = ((sy + y) * shipping.width + sx + x) * 4;
        const ei = ((ey + y) * editor.width + ex + x) * 4;
        assert.deepEqual(editor.pixels.subarray(ei, ei + 4), shipping.pixels.subarray(si, si + 4),
          `editor index ${gid} mirrors shipping GID ${gid}`);
      }
    }
  }
  for (let y = 0; y < tile; y += 1) {
    for (let x = 0; x < tile; x += 1) {
      const i = (y * editor.width + x) * 4;
      assert.deepEqual(editor.pixels.subarray(i, i + 4), new Uint8Array([255, 255, 255, 255]),
        'editor frame 0 is blank');
    }
  }
});

test('native previews exist for all three directions and are 128x64', () => {
  assert.deepEqual(manifest.views.map((view) => view.name), ['town', 'grove', 'route', 'collection']);
  assert.deepEqual(manifest.views.find((view) => view.name === 'grove'), { name: 'grove', x: 11, y: 5 },
    'grove preview centers the wild cap patch');
  assert.deepEqual(manifest.views.find((view) => view.name === 'route'), { name: 'route', x: 8, y: 8 },
    'route preview anchors the safe bypass so both wild track cells stay visible');
  for (const direction of manifest.directions) {
    for (const view of manifest.views) {
      const preview = image(`${OUT}/${direction}/views/${view.name}.png`);
      assert.deepEqual([preview.width, preview.height], [128, 64], `${direction}/${view.name}`);
    }
  }
});

// Six Habitats shipping art contract: the approved atlas is the shipping source,
// every GID the shipping map draws has one explicit mapping, and the sheet cell
// matches that source so art and mapping cannot drift apart silently.
const HABITAT_SHA256 = '13260319ae81310fc5065888350dee8d5a3ac6e89f0f7dda8de6d20ef2935137';
// The only allowed hand-drawn gap: the 1x2 border pod tree pair (the approved
// sheet has crown/husk cells but no ready 1x2 pair). Any other drawn:* source
// fails these tests.
const DRAWN_GAP_ALLOWLIST = new Set(['pod-crown', 'pod-trunk']);

test('shipping sheet uses the approved Six Habitats atlas', () => {
  assert.equal(manifest.artSource, 'docs/assets/habitat-tiles/atlas.png');
  assert.equal(manifest.artSha256, HABITAT_SHA256);
  const bytes = fs.readFileSync(path.join(ROOT, manifest.artSource));
  assert.equal(createHash('sha256').update(bytes).digest('hex'), HABITAT_SHA256, 'approved atlas SHA-256');
  const atlas = decodePng(bytes);
  assert.deepEqual([atlas.width, atlas.height], [256, 80], '80 cells of 16x16');
});

test('every shipping map GID is mapped to one atlas cell or allowlisted drawn gap', () => {
  const used = new Set();
  for (const row of map.tiles) for (const gid of row) if (gid) used.add(gid);
  const libraryEntries = new Map(manifest.habitatLibrary.entries.map((entry) => [entry.gid, entry]));
  const firstAreaUsed = new Set([...used].filter((gid) => !libraryEntries.has(gid)));
  const mapping = new Map(manifest.habitatMapping.map((entry) => [entry.gid, entry]));
  assert.equal(mapping.size, manifest.habitatMapping.length, 'one mapping row per GID');
  assert.deepEqual([...mapping.keys()].sort((a, b) => a - b), [...firstAreaUsed].sort((a, b) => a - b));
  // Shellstone Bay uses only shared library frames plus the pinned box/plant props.
  for (const gid of used) {
    if (libraryEntries.has(gid)) continue;
    assert.ok(mapping.has(gid) || [545, 551].includes(gid), `non-library map GID ${gid} is mapped`);
  }
  for (const gid of [803, 796, 797, 798, 799, 800, 801, 802, 794, 805, 806, 807, 840, 841, 842, 843, 848]) {
    assert.ok(libraryEntries.has(gid), `Bay GID ${gid} is a shared library frame`);
  }
  const drawnNames = new Set();
  for (const [gid, entry] of mapping) {
    assert.ok(entry.role && entry.role.length > 0, `GID ${gid} has a role`);
    if (entry.source.startsWith('atlas:')) {
      const id = Number(entry.source.slice(6));
      assert.ok(Number.isInteger(id) && id >= 0 && id < 80, `GID ${gid} atlas cell ${id}`);
      assert.ok(entry.name && entry.name.length > 0, `GID ${gid} carries its atlas name`);
    } else {
      assert.ok(entry.source.startsWith('drawn:'), `GID ${gid} source ${entry.source}`);
      const name = entry.source.slice(6);
      assert.equal(entry.name, name);
      assert.ok(DRAWN_GAP_ALLOWLIST.has(name), `GID ${gid} drawn source ${name} is not an allowlisted gap`);
      drawnNames.add(name);
    }
  }
  assert.deepEqual([...drawnNames].sort(), [...DRAWN_GAP_ALLOWLIST].sort(),
    'drawn gaps are exactly the allowlisted pod-tree pair');
  assert.deepEqual(manifest.drawnGaps, [
    { name: 'pod-crown', gids: [619] },
    { name: 'pod-trunk', gids: [623] },
  ]);
  for (const pinned of Object.values(manifest.pinnedGids)) {
    assert.ok(mapping.has(pinned), `pinned GID ${pinned} is mapped`);
  }
});

test('shipping sheet cells carry the mapped Six Habitats art', () => {
  const shipping = image('images/tiles.png');
  const atlas = decodePng(fs.readFileSync(path.join(ROOT, manifest.artSource)));
  for (let i = 0; i < shipping.pixels.length; i += 4) {
    const [r, g, b, a] = shipping.pixels.subarray(i, i + 4);
    assert.ok(a === 255 && r === g && g === b && (r === 0 || r === 255), `sheet pixel ${i / 4} is binary opaque`);
  }
  for (const entry of manifest.habitatMapping) {
    const { x, y } = cellPixels(shipping, entry.gid);
    let black = 0;
    for (let ty = 0; ty < tile; ty += 1) {
      for (let tx = 0; tx < tile; tx += 1) {
        const value = shipping.pixels[((y + ty) * shipping.width + x + tx) * 4];
        if (value === 0) black += 1;
        if (entry.source.startsWith('atlas:')) {
          const id = Number(entry.source.slice(6));
          const ax = (id % 16) * tile + tx, ay = Math.floor(id / 16) * tile + ty;
          assert.equal(value, atlas.pixels[(ay * atlas.width + ax) * 4],
            `GID ${entry.gid} matches atlas cell ${id} at (${tx},${ty})`);
        }
      }
    }
    if (entry.source.startsWith('drawn:')) {
      assert.ok(DRAWN_GAP_ALLOWLIST.has(entry.name), `drawn GID ${entry.gid} is an allowlisted gap`);
      assert.ok(black > 0 && black < tile * tile, `drawn GID ${entry.gid} is 1-bit ink, not blank or solid`);
    }
  }
});

// ---------------------------------------------------------------------------
// Movement cue audit (ygud.1). Collision encoding is verified independently in
// beta-area_test; these cases keep final pixels (tile + draw.h pocket overlay)
// honest about the compiled movement they represent, and keep the builder's
// preview metadata anchored on the live authored start.
// ---------------------------------------------------------------------------
function cellSignature(source, x0, y0) {
  let out = '';
  for (let y = 0; y < tile; y += 1) {
    for (let x = 0; x < tile; x += 1) {
      const i = ((y0 + y) * source.width + x0 + x) * 4;
      out += source.pixels[i] === 0 ? '#' : '.';
    }
  }
  return out;
}

test('blocked tiles never share final pixels with walkable tiles in the authored area', () => {
  const shipping = image('images/tiles.png');
  const pocket = image('images/pocketProps_16x16.png');
  const finalCell = (gid) => {
    if (gid === 551) return cellSignature(pocket, 0, 0); // empty plot stage 0
    if (gid === 545) return cellSignature(pocket, 4 * tile, 0); // lure box
    const { x, y } = cellPixels(shipping, gid);
    return cellSignature(shipping, x, y);
  };
  const used = new Set();
  for (let y = manifest.area.y; y < manifest.area.y + manifest.area.height; y += 1) {
    for (let x = manifest.area.x; x < manifest.area.x + manifest.area.width; x += 1) {
      if (map.tiles[y][x]) used.add(map.tiles[y][x]);
    }
  }
  const walkable = new Map();
  const blocked = new Map();
  for (const gid of used) {
    const sig = finalCell(gid);
    const bucket = tsxProps(gid)?.walkable === 'true' ? walkable : blocked;
    if (!bucket.has(sig)) bucket.set(sig, []);
    bucket.get(sig).push(gid);
  }
  const collisions = [];
  for (const [sig, blockedGids] of blocked) {
    if (!walkable.has(sig)) continue;
    collisions.push({ blocked: blockedGids.sort((a, b) => a - b), walkable: walkable.get(sig).sort((a, b) => a - b) });
  }
  assert.deepEqual(collisions, [],
    'blocked GIDs must not render identical to walkable GIDs (including prop overlays)');
});

test('shop base (18-20,2) and cave edges 627-629 read solid in approved Six Habitats art', () => {
  const shipping = image('images/tiles.png');
  const mapping = new Map(manifest.habitatMapping.map((entry) => [entry.gid, entry]));
  for (const gid of [616, 617, 618]) {
    assert.equal(tsxProps(gid)?.walkable, 'false', `shop base GID ${gid} stays blocked`);
    assert.equal(mapping.get(gid).source, 'atlas:1', `shop base GID ${gid} uses approved solid shade`);
    const { x, y } = cellPixels(shipping, gid);
    const sig = cellSignature(shipping, x, y);
    assert.ok((sig.match(/#/g) ?? []).length / (tile * tile) >= 0.75,
      `shop base GID ${gid} is clearly solid ink`);
  }
  const caveEdges = [[627, 'ledge'], [628, 'short-ledge'], [629, 'lip']];
  for (const [gid, name] of caveEdges) {
    assert.equal(tsxProps(gid)?.walkable, 'false', `cave edge GID ${gid} stays blocked`);
    assert.equal(mapping.get(gid).name, name, `cave edge GID ${gid} uses approved ${name} cell`);
  }
  const signatures = caveEdges.map(([gid]) => {
    const { x, y } = cellPixels(shipping, gid);
    return cellSignature(shipping, x, y);
  });
  assert.equal(new Set(signatures).size, 3, '627-629 are distinct solid cave edge pieces');
});

test('builder preview metadata uses the authored live start (12,4)', () => {
  assert.deepEqual(manifest.start, { x: 12, y: 4 }, 'manifest publishes the live world start');
  const localX = manifest.start.x - manifest.area.x;
  const localY = manifest.start.y - manifest.area.y;
  assert.deepEqual([localX, localY], [4, 4], 'start resolves inside the 16x12 area');
  assert.deepEqual(manifest.views.find((view) => view.name === 'town'), { name: 'town', x: 4, y: 4 },
    'town preview camera is anchored on the live start, not the old (11,5) preview');
});

test('compiled map keeps 94 authored walkable cells and blocks the review barriers from adjacent cells', () => {
  const file = path.join(ROOT, 'fxdata/generated/raw_map.bin');
  assert.ok(fs.existsSync(file), 'run make gen before the compiled movement audit');
  const raw = fs.readFileSync(file);
  assert.equal(raw.length, 256 * 256 * 2);
  const wordAt = (x, y) => raw.readUInt16LE((y * 256 + x) * 2);
  const tileAt = (x, y) => wordAt(x, y) & 0x3ff;
  const propAt = (x, y) => (wordAt(x, y) >> 10) & 0x3f;
  // WorldCollision::canEnter: occupied nonzero GID AND walkable property bit.
  // Encounter is the separate TSX bit 4; safe walkable cells omit it.
  const canEnter = (x, y) => tileAt(x, y) !== 0 && (propAt(x, y) & 1) !== 0;
  const encounterAt = (x, y) => canEnter(x, y) && (propAt(x, y) & (1 << 4)) !== 0;
  const area = manifest.area;
  const authored = new Set();
  for (let y = area.y; y < area.y + area.height; y += 1) {
    for (let x = area.x; x < area.x + area.width; x += 1) {
      if (canEnter(x, y)) authored.add(`${x},${y}`);
    }
  }
  assert.equal(authored.size, 94, '94 authored walkable cells');
  assert.equal(manifest.walkableCells, 94);
  const wildCells = [...authored].filter((key) => encounterAt(...key.split(',').map(Number)));
  assert.deepEqual(wildCells.sort(), WILD_WORLD, 'exactly eleven packed wild encounter cells');
  assert.equal(manifest.wildCells, 11);
  assert.equal(wildCells.length, 11);
  const reachable = new Set(['12,4']);
  const queue = [[12, 4]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx, ny = y + dy, key = `${nx},${ny}`;
      if (reachable.has(key) || !canEnter(nx, ny)) continue;
      reachable.add(key);
      queue.push([nx, ny]);
    }
  }
  assert.deepEqual([...reachable].sort(), [...authored].sort(),
    'start reaches every authored walkable cell and no fixture/void/west-room cell');
  // Safe steps use zero encounter RNG: the safe graph excludes wild ground
  // and the guide cell, and still reaches 81 player positions plus every
  // service, both doors, the boss approach and both wild-patch boundaries.
  const wildSet = new Set(WILD_WORLD);
  const safeAllowed = new Set([...authored].filter((key) => key !== `${GUIDE.x},${GUIDE.y}` && !wildSet.has(key)));
  assert.equal(safeAllowed.size, 82, '82 safe player positions excluding the guide');
  const safeReach = new Set(['12,4']);
  const safeQueue = [[12, 4]];
  while (safeQueue.length) {
    const [x, y] = safeQueue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx, ny = y + dy, key = `${nx},${ny}`;
      if (safeReach.has(key) || !safeAllowed.has(key)) continue;
      safeReach.add(key);
      safeQueue.push([nx, ny]);
    }
  }
  assert.deepEqual([...safeReach].sort(), [...safeAllowed].sort(),
    'safe positions stay connected without crossing wild ground or the guide');
  for (const [name, x, y] of [
    ['start', 12, 4], ['box approach', 10, 2], ['plant approach', 13, 2],
    ['rest', 10, 4], ['door out', 12, 7], ['gate/door in', 12, 9],
    ['boss approach', 20, 9], ['guide north', 16, 3], ['guide south', 16, 5],
    ['guide west', 15, 4], ['guide east', 17, 4], ['grove entry', 17, 4],
    ['track bypass', 16, 8], ['track bypass', 17, 8],
    ['boarding mark', 20, 10],
  ]) {
    assert.ok(safeReach.has(`${x},${y}`), `safe route reaches ${name} (${x},${y})`);
  }
  assert.equal(tileAt(20, 10), 803, 'boarding mark uses the shared jetty GID');
  assert.equal(canEnter(20, 10), true, 'boarding mark is walkable');
  assert.equal(encounterAt(20, 10), false, 'boarding mark is safe non-encounter');
  assert.equal(canEnter(21, 10), false, 'boarding east wall stays solid');
  assert.equal(canEnter(19, 10), false, 'boarding west wall stays solid');
  assert.equal(canEnter(20, 11), false, 'boarding south wall stays solid');
  for (const [name, x, y] of [['box', 9, 2], ['plant', 14, 2], ['rest', 10, 4], ['guide', 16, 4]]) {
    assert.equal(encounterAt(x, y), false, `${name} cell never rolls an encounter`);
  }
  for (const key of wildCells) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(encounterAt(x, y), `wild ${key} carries walkable + encounter`);
    if ([18, 19, 20].includes(x) && [4, 5, 6].includes(y)) {
      assert.equal(tileAt(x, y), 622, `grove ${key} uses GID 622`);
    } else {
      assert.equal(tileAt(x, y), 630, `track ${key} uses GID 630`);
    }
  }
  // Both wild patches have a safe reachable entrance and the grove/track
  // patches stay internally connected.
  for (const [x, y] of [[18, 4], [18, 5], [18, 6], [19, 4], [19, 5], [19, 6], [20, 4], [20, 5], [20, 6]]) {
    assert.ok(wildSet.has(`${x},${y}`), `grove cell (${x},${y}) is wild`);
  }
  assert.ok(safeReach.has('17,4') && safeReach.has('17,5') && safeReach.has('17,6'),
    'grove cap patch is entered from the safe west path');
  assert.ok(safeReach.has('16,8') && safeReach.has('17,8'),
    'route tracks are bypassed on safe row 8');
  // Plan bypass (12,9)->(14,9)->(14,8)->(20,8)->(20,9) stays safe.
  for (const [x, y] of [[12, 9], [14, 9], [14, 8], [20, 8], [20, 9]]) {
    assert.equal(encounterAt(x, y), false, `bypass (${x},${y}) is safe`);
    assert.ok(safeReach.has(`${x},${y}`), `bypass (${x},${y}) is safely reachable`);
  }
  // Sealed fixtures stay outside normal movement.
  assert.equal(tileAt(252, 255), 530);
  assert.equal(tileAt(253, 255), 527);
  assert.equal(tileAt(254, 255), 528);
  assert.equal(tileAt(255, 255), 529);
  assert.equal(propAt(254, 255) & 1, 1, 'fixture 528 walkable bit');
  assert.equal(propAt(255, 255) & 1, 1, 'fixture 529 walkable bit');
  for (const [x, y] of [[254, 255], [255, 255]]) assert.ok(!reachable.has(`${x},${y}`), 'sealed fixture unreachable');
  // West room stays dormant (blocked art, unreachable cells).
  for (const [x, y] of [[2, 2], [2, 3], [4, 4], [1, 6]]) assert.equal(canEnter(x, y), false, 'west room dormant');
  // Shop base (616-618): blocked, but every one has a walkable adjacent approach.
  const shopCells = [];
  for (let y = area.y; y < area.y + area.height; y += 1) {
    for (let x = area.x; x < area.x + area.width; x += 1) {
      if ([616, 617, 618].includes(tileAt(x, y))) shopCells.push([x, y, tileAt(x, y)]);
    }
  }
  assert.equal(shopCells.length, 3);
  for (const [x, y] of shopCells) {
    assert.equal(canEnter(x, y), false, 'shop base blocks entry');
    const approaches = [[1, 0], [-1, 0], [0, 1], [0, -1]]
      .map(([dx, dy]) => [x + dx, y + dy])
      .filter(([nx, ny]) => canEnter(nx, ny));
    assert.ok(approaches.length > 0, `shop base (${x},${y}) is approached from walkable neighbours`);
  }
  // Void (13,8) stays GID 0, blocked from both walkable sides.
  assert.equal(tileAt(13, 8), 0);
  assert.equal(canEnter(13, 8), false, 'void blocks movement even between floor cells');
  assert.equal(canEnter(12, 8), true);
  assert.equal(canEnter(14, 8), true);
  // Cave edges 627-629 stay blocked; 627 is directly beside route sand (20,8).
  assert.equal(tileAt(21, 8), 627);
  assert.equal(canEnter(20, 8), true);
  assert.equal(canEnter(21, 8), false);
  for (const [x, y] of [[22, 8], [23, 8]]) assert.equal(canEnter(x, y), false, 'solid cave border blocks');
  // Props, rest, doorway jambs, warp triggers, crossing and boss.
  assert.equal(tileAt(9, 2), 545);
  assert.equal(canEnter(9, 2), false);
  assert.equal(propAt(9, 2) & (1 << 5), 1 << 5, 'compiled box spare property');
  assert.equal(canEnter(9, 3), true, 'box approach walkable');
  assert.equal(tileAt(14, 2), 551);
  assert.equal(canEnter(14, 2), false);
  assert.equal(propAt(14, 2) & (1 << 2), 1 << 2, 'compiled plant plantable property');
  assert.equal(canEnter(13, 2), true, 'plant approach walkable');
  assert.equal(tileAt(10, 4), 625);
  assert.equal(canEnter(10, 4), true, 'rest cell walkable');
  assert.equal(encounterAt(10, 4), false, 'rest cell is safe');
  assert.equal(tileAt(11, 7), 262);
  assert.equal(tileAt(13, 7), 261);
  assert.equal(canEnter(11, 7), false);
  assert.equal(canEnter(13, 7), false);
  assert.equal(tileAt(12, 7), 275);
  assert.equal(tileAt(12, 9), 625);
  assert.equal(canEnter(12, 7), true, 'door/gate warp trigger cell 1 walkable');
  assert.equal(canEnter(12, 9), true, 'door/gate warp trigger cell 2 walkable');
  assert.equal(encounterAt(12, 7), false, 'door/gate warp trigger cell 1 is safe');
  assert.equal(encounterAt(12, 9), false, 'door/gate warp trigger cell 2 is safe');
  assert.equal(tileAt(21, 9), 631);
  assert.equal(canEnter(21, 9), false, 'boss landmark cell stays blocked interaction');
  assert.equal(canEnter(20, 9), true, 'boss approach walkable');
  assert.equal(encounterAt(20, 9), false, 'boss approach is safe');
  assert.equal(canEnter(21, 8), false);
  // Adjacent movement across all three internal chunk seams.
  const chunkOf = (x, y) => Math.floor(y / 4) * 32 + Math.floor(x / 8);
  const seamPairs = [[15, 6, 16, 6], [12, 3, 12, 4], [15, 7, 15, 8]];
  for (const [x, y, nx, ny] of seamPairs) {
    assert.notEqual(chunkOf(x, y), chunkOf(nx, ny), `seam pair (${x},${y})-(${nx},${ny})`);
    assert.ok(canEnter(x, y) && canEnter(nx, ny), 'both sides of the chunk seam are walkable');
  }
  // Guide override: cell (16,4) is authored walkable GID 624 but WorldEngine
  // keeps the guide cell closed; all four neighbours are safe walkable approaches.
  assert.equal(tileAt(16, 4), 624);
  assert.equal(canEnter(16, 4), true, 'guide cell carries walkable authored terrain');
  assert.equal(encounterAt(16, 4), false, 'guide cell is safe ground');
  const worldCpp = readText('src/engine/world/World.cpp');
  const worldHpp = readText('src/engine/world/World.hpp');
  assert.match(worldCpp, /if \(x == FIRST_BETA_NPC_X && y == FIRST_BETA_NPC_Y\) return false;/);
  assert.match(worldHpp, /FIRST_BETA_NPC_X = 16;/);
  assert.match(worldHpp, /FIRST_BETA_NPC_Y = 4;/);
  for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
    assert.equal(canEnter(16 + dx, 4 + dy), true, 'guide approach walkable');
    assert.equal(encounterAt(16 + dx, 4 + dy), false, 'guide approach is safe');
  }
});

// ---------------------------------------------------------------------------
// Shared Six Habitats library (W0-2): approved atlas cells 0..79 appended at
// GIDs 769..848 / frames 768..847, explicit movement+encounter roles in TSX,
// fixture preview with dry jetty + reachable tidal patch, and editor N vs
// firmware N-1 framing. Existing frames 0..767 and starter semantics stay put.
// ---------------------------------------------------------------------------
const library = manifest.habitatLibrary;
const libraryByGid = new Map(library.entries.map((entry) => [entry.gid, entry]));
const atlasNames = [...readText('docs/assets/habitat-tiles/world.tsx').matchAll(
  /<tile id="(\d+)"><properties><property name="name" value="([^"]+)"/g,
)].map((match) => ({ id: Number(match[1]), name: match[2] }));

test('habitat library appends atlas cells 0..79 to frames 768..847 and GIDs 769..848', () => {
  assert.deepEqual(manifest.sheet, [256, 848], 'shipping sheet grows to 53 rows / 848 frames');
  assert.equal(library.atlasCells, 80);
  assert.equal(library.firstGid, 769);
  assert.equal(library.lastGid, 848);
  assert.equal(library.firstFrame, 768);
  assert.equal(library.lastFrame, 847);
  assert.equal(library.entries.length, 80);
  assert.deepEqual(manifest.editorSheetSize, [256, 864], 'editor sheet has blank index 0 and space for GID 848');
  const shipping = image('images/tiles.png');
  const atlas = image('docs/assets/habitat-tiles/atlas.png');
  assert.deepEqual([shipping.width, shipping.height], [256, 848]);
  assert.deepEqual([atlas.width, atlas.height], [256, 80]);
  assert.equal(atlasNames.length, 80);
  const categoryCounts = { dry: 0, wild: 0, water: 0, shore: 0, solid: 0 };
  const sheets = [
    ['shipping', shipping],
    ['rounded', image(`${OUT}/rounded/tiles.png`)],
    ['noir', image(`${OUT}/noir/tiles.png`)],
    ['etched', image(`${OUT}/etched/tiles.png`)],
  ];
  for (const [index, entry] of library.entries.entries()) {
    assert.equal(entry.gid, 769 + index, 'library GID order');
    assert.equal(entry.gid, 769 + entry.cell);
    assert.ok(entry.gid > 768 && entry.gid <= 1023, 'GID stays in the 10-bit range');
    assert.equal(entry.cell, index, 'atlas cell id matches its appended slot');
    assert.equal(entry.name, atlasNames[index].name, 'manifest names the approved atlas cell');
    assert.equal(entry.key, `habitat.${entry.name}`);
    assert.ok(categoryCounts[entry.category] !== undefined, `known category for ${entry.gid}`);
    categoryCounts[entry.category] += 1;
    for (const flag of ['walkable', 'water', 'plantable', 'lure_box', 'encounter', 'spare']) {
      assert.equal(typeof entry[flag], 'boolean', `GID ${entry.gid} publishes ${flag}`);
    }
    assert.equal(entry.plantable, false);
    assert.equal(entry.lure_box, false);
    assert.equal(entry.spare, false);
    const ax = (entry.cell % columns) * tile, ay = Math.floor(entry.cell / columns) * tile;
    for (const [label, sheet] of sheets) {
      const { x, y } = cellPixels(sheet, entry.gid);
      for (let py = 0; py < tile; py += 1) {
        for (let px = 0; px < tile; px += 1) {
          const actual = sheet.pixels.subarray(
            ((y + py) * sheet.width + x + px) * 4,
            ((y + py) * sheet.width + x + px) * 4 + 4,
          );
          const expected = atlas.pixels.subarray(
            ((ay + py) * atlas.width + ax + px) * 4,
            ((ay + py) * atlas.width + ax + px) * 4 + 4,
          );
          assert.ok(actual[3] === 255 && actual[0] === actual[1] && actual[1] === actual[2] &&
            (actual[0] === 0 || actual[0] === 255), `${label} GID ${entry.gid} binary opaque crop`);
          assert.deepEqual(actual, expected,
            `${label} GID ${entry.gid} matches atlas cell ${entry.cell} at (${px},${py})`);
        }
      }
    }
  }
  assert.deepEqual(categoryCounts, { dry: 11, wild: 11, water: 8, shore: 3, solid: 47 });
});

test('TSX states explicit movement and encounter roles for all library frames', () => {
  const expectedNames = {
    walkable: 'walkable',
    water: 'water',
    plantable: 'plantable',
    lure_box: 'lureBox',
    encounter: 'encounter',
    spare: 'spare',
  };
  for (const entry of library.entries) {
    const props = tsxProps(entry.gid);
    assert.ok(props, `library GID ${entry.gid} has a TSX entry`);
    for (const [field, xmlName] of Object.entries(expectedNames)) {
      assert.equal(typeof props[xmlName], 'string', `GID ${entry.gid} states ${xmlName}`);
      assert.equal(props[xmlName], entry[field] ? 'true' : 'false',
        `GID ${entry.gid} ${xmlName} matches manifest role ${entry.category}`);
    }
    if (entry.category === 'dry') {
      assert.equal(props.walkable, 'true');
      assert.equal(props.water, 'false');
      assert.equal(props.encounter, 'false');
    } else if (entry.category === 'wild') {
      assert.equal(props.walkable, 'true');
      assert.equal(props.encounter, 'true');
      assert.equal(props.water, 'false');
    } else if (entry.category === 'water') {
      assert.equal(props.walkable, 'false');
      assert.equal(props.water, 'true');
      assert.equal(props.encounter, 'false');
    } else {
      assert.equal(props.walkable, 'false');
      assert.equal(props.water, 'false');
      assert.equal(props.encounter, 'false');
    }
  }
  // Existing first-area collisions and pinned interaction props remain untouched.
  assert.equal(tsxProps(275)?.walkable, 'true');
  assert.equal(tsxProps(275)?.encounter, undefined);
  assert.equal(tsxProps(622)?.walkable, 'true');
  assert.equal(tsxProps(622)?.encounter, 'true');
  assert.equal(tsxProps(630)?.walkable, 'true');
  assert.equal(tsxProps(630)?.encounter, 'true');
  assert.equal(tsxProps(545)?.spare, 'true');
  assert.equal(tsxProps(545)?.walkable, 'false');
  assert.equal(tsxProps(551)?.plantable, 'true');
  assert.equal(tsxProps(551)?.walkable, 'false');
  for (const gid of [261, 262, 616, 617, 618, 627, 628, 629]) {
    assert.equal(tsxProps(gid)?.walkable, 'false', `existing blocked GID ${gid}`);
  }
});

test('library distinguishes dry routes, wild patches, blocked water and solid shore with unique safe/wild art', () => {
  const expected = {
    jetty: 803, pool: 848, trail: 777, lane: 778, sand: 807, pavers: 825, street: 826,
    grit: 832, tracks: 806, crossing: 827, sea: 799, ripples: 794, surf: 802,
    bank: 796, 'reed-bank': 797, bend: 798,
  };
  for (const [name, gid] of Object.entries(expected)) {
    assert.equal(libraryByGid.get(gid)?.name, name, `${name} GID ${gid}`);
  }
  for (const name of ['jetty', 'trail', 'lane', 'sand', 'pavers', 'street', 'grit']) {
    const entry = library.entries.find((candidate) => candidate.name === name);
    assert.equal(entry.category, 'dry', `${name} is a dry safe route/floor`);
    assert.equal(entry.walkable, true);
    assert.equal(entry.encounter, false);
  }
  for (const name of ['tracks', 'pool', 'crossing', 'cap', 'moss', 'crown', 'wheat', 'fern', 'rush', 'flecks']) {
    const entry = library.entries.find((candidate) => candidate.name === name);
    assert.equal(entry.category, 'wild', `${name} is a wild patch`);
    assert.equal(entry.walkable, true);
    assert.equal(entry.encounter, true);
  }
  for (const name of ['ripples', 'lily', 'sea', 'surf', 'lake', 'spring']) {
    const entry = library.entries.find((candidate) => candidate.name === name);
    assert.equal(entry.category, 'water', `${name} is blocked water`);
    assert.equal(entry.walkable, false);
    assert.equal(entry.water, true);
  }
  for (const name of ['bank', 'reed-bank', 'bend']) {
    const entry = library.entries.find((candidate) => candidate.name === name);
    assert.equal(entry.category, 'shore', `${name} is solid shore`);
    assert.equal(entry.walkable, false);
    assert.equal(entry.water, false);
  }
  const shipping = image('images/tiles.png');
  const signature = (gid) => {
    const { x, y } = cellPixels(shipping, gid);
    return cellSignature(shipping, x, y);
  };
  const safeArt = new Set(library.entries
    .filter((entry) => entry.category === 'dry')
    .map((entry) => signature(entry.gid)));
  assert.equal(safeArt.size, 11, 'all 11 dry library cells use distinct approved art');
  for (const entry of library.entries.filter((candidate) => candidate.category === 'wild')) {
    assert.ok(!safeArt.has(signature(entry.gid)),
      `wild GID ${entry.gid} (${entry.name}) does not reuse dry/safe art`);
  }
  assert.notDeepEqual(signature(803), signature(848), 'dry jetty reads distinct from tidal patch');
});

test('128x64 habitat library fixture preview shows a dry jetty and reachable tidal patch using new GIDs', () => {
  const fixture = readJson(manifest.libraryFixture.map);
  assert.deepEqual(manifest.libraryFixture.size, [128, 64]);
  assert.deepEqual(fixture.size, [128, 64]);
  assert.equal(manifest.libraryFixture.columns, 8);
  assert.equal(manifest.libraryFixture.rows, 4);
  assert.deepEqual(fixture.tiles, manifest.libraryFixture.tiles);
  assert.equal(fixture.jettyGid, 803);
  assert.equal(fixture.tidalGid, 848);
  assert.equal(fixture.walkableCells, 12);
  assert.equal(fixture.wildCells, 1);
  assert.equal(fixture.safeCells, 11);
  assert.equal(fixture.tiles.length, 4);
  assert.ok(fixture.tiles.every((row) => row.length === 8));
  for (const row of fixture.tiles) {
    for (const gid of row) {
      assert.ok(gid >= 769 && gid <= 848, `fixture uses an appended library GID (${gid})`);
      assert.ok(libraryByGid.has(gid), 'fixture GID has library metadata');
    }
  }
  const roles = (x, y) => libraryByGid.get(fixture.tiles[y][x]);
  const start = fixture.start;
  assert.equal(roles(start.x, start.y).category, 'dry');
  const bfs = (allowWild) => {
    const seen = new Set([`${start.x},${start.y}`]);
    const queue = [[start.x, start.y]];
    while (queue.length) {
      const [x, y] = queue.shift();
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= 8 || ny >= 4) continue;
        const key = `${nx},${ny}`;
        if (seen.has(key)) continue;
        const entry = roles(nx, ny);
        if (!entry.walkable || (!allowWild && entry.encounter)) continue;
        seen.add(key);
        queue.push([nx, ny]);
      }
    }
    return seen;
  };
  const jetty = [];
  const tidal = [];
  let blockedWater = 0;
  let solidShore = 0;
  for (let y = 0; y < 4; y += 1) {
    for (let x = 0; x < 8; x += 1) {
      const entry = roles(x, y);
      if (fixture.tiles[y][x] === fixture.jettyGid) jetty.push([x, y]);
      if (fixture.tiles[y][x] === fixture.tidalGid) tidal.push([x, y]);
      if (entry.category === 'water') blockedWater += 1;
      if (entry.category === 'shore') solidShore += 1;
    }
  }
  assert.ok(jetty.length > 0 && tidal.length === 1);
  assert.equal(roles(...jetty[0]).category, 'dry');
  assert.equal(roles(...tidal[0]).category, 'wild');
  assert.ok(blockedWater > 0 && solidShore > 0, 'fixture shows blocked water and solid shore');
  const walkableReach = bfs(true);
  const safeReach = bfs(false);
  assert.ok(jetty.some(([x, y]) => walkableReach.has(`${x},${y}`)), 'dry jetty is reachable');
  assert.ok(tidal.some(([x, y]) => walkableReach.has(`${x},${y}`)), 'tidal patch is reachable');
  assert.ok(!tidal.some(([x, y]) => safeReach.has(`${x},${y}`)), 'tidal patch stays wild encounter ground');
  assert.ok(tidal.some(([x, y]) => [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) =>
    safeReach.has(`${x + dx},${y + dy}`))), 'safe route reaches a neighbour of the tidal patch');
  const shipping = image('images/tiles.png');
  const preview = image(manifest.libraryFixture.file);
  assert.deepEqual([preview.width, preview.height], [128, 64]);
  for (let ty = 0; ty < 4; ty += 1) {
    for (let tx = 0; tx < 8; tx += 1) {
      const { x, y } = cellPixels(shipping, fixture.tiles[ty][tx]);
      for (let py = 0; py < tile; py += 1) {
        for (let px = 0; px < tile; px += 1) {
          const si = ((y + py) * shipping.width + x + px) * 4;
          const pi = ((ty * tile + py) * preview.width + tx * tile + px) * 4;
          assert.deepEqual(preview.pixels.subarray(pi, pi + 4), shipping.pixels.subarray(si, si + 4),
            `fixture pixel (${tx},${ty}) matches GID ${fixture.tiles[ty][tx]} frame`);
        }
      }
    }
  }
});

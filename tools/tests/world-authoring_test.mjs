// Real-beta world-authoring metadata + runtime-profile/idle-raster source
// agreement. Source-only: no model, network, generated cart or firmware build.
import test from 'node:test';
import assert from 'node:assert/strict';
import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodePng } from '../creature-sprite-export.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const TOOLS = path.resolve(ROOT, '../CreatureGathererTools');
const readText = (rel) => fs.readFileSync(path.join(ROOT, rel), 'utf8');
const readJson = (rel) => JSON.parse(readText(rel));
const capture = (text, pattern, label) => {
  const match = text.match(pattern);
  assert.ok(match, `missing ${label}`);
  return match[1];
};
const captureNumber = (text, name, label, env = {}) => {
  const raw = capture(
    text,
    new RegExp(`\\b${name}\\s*(?::[^=;]+)?=\\s*([^;]+);`),
    label,
  )
    .replace(/\bas i32\b/g, '')
    .replace(/\b(\d+)[uUlL]\b/g, '$1')
    .replace(/\b[A-Z][A-Z0-9_]*\b/g, (identifier) => {
      assert.ok(identifier in env, `${label}: unknown constant ${identifier}`);
      return String(env[identifier]);
    })
    .trim();
  assert.match(raw, /^[0-9a-fA-FxX\s()+\-*/<>|&^~]+$/, `${label}: ${raw}`);
  const value = Function(`"use strict"; return (${raw});`)();
  assert.equal(typeof value, 'number', `${label} evaluates to a number`);
  return value;
};

// ---------------------------------------------------------------------------
// Small TOML subset reader (same authored subset as data/beta-area.toml).
// ---------------------------------------------------------------------------
function parseTomlSubset(text) {
  const root = {};
  let current = root;
  for (const raw of text.split(/\r?\n/)) {
    let line = '';
    let inString = false;
    for (const ch of raw) {
      if (ch === '"') inString = !inString;
      if (ch === '#' && !inString) break;
      line += ch;
    }
    line = line.trim();
    if (!line) continue;
    const arrayHeader = line.match(/^\[\[(.+)\]\]$/);
    if (arrayHeader) {
      const parts = arrayHeader[1].split('.');
      let node = root;
      for (const part of parts.slice(0, -1)) node = node[part] ??= {};
      const key = parts.at(-1);
      node[key] ??= [];
      current = {};
      node[key].push(current);
      continue;
    }
    const header = line.match(/^\[(.+)\]$/);
    if (header) {
      let node = root;
      for (const part of header[1].split('.')) node = node[part] ??= {};
      current = node;
      continue;
    }
    const eq = line.indexOf('=');
    assert.ok(eq > 0, `malformed TOML line ${JSON.stringify(raw)}`);
    const key = line.slice(0, eq).trim();
    const rawValue = line.slice(eq + 1).trim();
    let value;
    if (rawValue.startsWith('"')) value = rawValue.slice(1, -1);
    else if (rawValue === 'true' || rawValue === 'false') value = rawValue === 'true';
    else if (rawValue.startsWith('[')) {
      const inner = rawValue.slice(1, -1).trim();
      value = inner === '' ? [] : inner.split(',').map((entry) => Number(entry.trim()));
    } else value = Number(rawValue);
    current[key] = value;
  }
  return root;
}

// ---------------------------------------------------------------------------
// Engine source constants (the independent authority).
// ---------------------------------------------------------------------------
const tilePropsHpp = readText('src/engine/world/TileProps.hpp');
const chunkHpp = readText('src/engine/world/Chunk.hpp');
const encounterHpp = readText('src/engine/world/Encounter.hpp');
const worldHpp = readText('src/engine/world/World.hpp');
const worldCpp = readText('src/engine/world/World.cpp');
const drawH = readText('src/engine/draw.h');
const windowHpp = readText('src/engine/world/TilePropertyWindow.hpp');
const plantHpp = readText('src/plants/PlantGamestate.hpp');
const flagsHpp = readText('src/flags/flags.hpp');
const generatedScriptData = readText('tst/fxdatatest/generated/script_data.hpp');

const PROP = {
  walkable: captureNumber(tilePropsHpp, 'PROP_WALKABLE', 'PROP_WALKABLE'),
  water: captureNumber(tilePropsHpp, 'PROP_WATER', 'PROP_WATER'),
  plantable: captureNumber(tilePropsHpp, 'PROP_PLANTABLE', 'PROP_PLANTABLE'),
  lureBox: captureNumber(tilePropsHpp, 'PROP_LURE_BOX', 'PROP_LURE_BOX'),
  encounter: captureNumber(tilePropsHpp, 'PROP_ENCOUNTER', 'PROP_ENCOUNTER'),
  spare: captureNumber(tilePropsHpp, 'PROP_SPARE', 'PROP_SPARE'),
};
const CHUNK = {
  width: captureNumber(chunkHpp, 'CHUNK_WIDTH_TILES', 'CHUNK_WIDTH_TILES'),
  height: captureNumber(chunkHpp, 'CHUNK_HEIGHT_TILES', 'CHUNK_HEIGHT_TILES'),
  perRow: captureNumber(chunkHpp, 'CHUNKS_PER_ROW', 'CHUNKS_PER_ROW'),
  slotBytes: captureNumber(chunkHpp, 'SCRIPT_SLOT_BYTES', 'SCRIPT_SLOT_BYTES'),
  globalSlots: captureNumber(chunkHpp, 'GLOBAL_SCRIPT_SLOT_COUNT', 'GLOBAL_SCRIPT_SLOT_COUNT'),
  localSlots: captureNumber(chunkHpp, 'CHUNK_COUNT', 'CHUNK_COUNT'),
};
const encounterSlotCount = captureNumber(encounterHpp, 'SLOT_COUNT', 'Encounter::SLOT_COUNT');
const ENCOUNTER = {
  slotCount: encounterSlotCount,
  tableBytes: captureNumber(encounterHpp, 'TABLE_BYTES', 'Encounter::TABLE_BYTES', {
    SLOT_COUNT: encounterSlotCount,
  }),
  zoneBytes: captureNumber(encounterHpp, 'ZONE_BYTES', 'Encounter::ZONE_BYTES'),
  nibbleCount: captureNumber(encounterHpp, 'NIBBLE_COUNT', 'Encounter::NIBBLE_COUNT'),
};

const authoring = readJson('data/world-authoring.json');
const catalog = readJson('data/world-assets.json');
const project = readJson('cgfx-project.json');
const map = readJson('maps/world_map.json');
const tsx = readText('maps/tiles.tsx');
const blocks = readJson('blocks.json');
const contract = parseTomlSubset(readText('data/beta-area.toml'));
const bayContract = parseTomlSubset(readText('data/areas/shellstone-bay.toml'));
const huskfieldContract = parseTomlSubset(readText('data/areas/huskfield-village.toml'));
const dewcapContract = parseTomlSubset(readText('data/areas/dewcap-grove.toml'));
const marketContract = parseTomlSubset(readText('data/areas/market-city.toml'));
const crystalContract = parseTomlSubset(readText('data/areas/crystal-cavern.toml'));
const fossilContract = parseTomlSubset(readText('data/areas/fossil-grotto.toml'));
const area = contract.area;
// The encounter C arrays are parsed independently from their authored text.
const encounterSource = readText('fxdata/data/encounters.txt');
function parseCArray(source, name) {
  const match = source.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([\\s\\S]*?)\\};`));
  assert.ok(match, `missing ${name}`);
  return match[1]
    .replace(/\/\/[^\n]*/g, '')
    .split(',')
    .map((part) => part.trim())
    .filter((part) => part !== '')
    .map(Number);
}

const tsxHeader = tsx.match(/<tileset[^>]*tilecount="(\d+)"[^>]*columns="(\d+)"[^>]*>/);
assert.ok(tsxHeader, 'TSX tileset header');
const tilecount = Number(tsxHeader[1]);
const columns = Number(tsxHeader[2]);
const imageTag = tsx.match(/<image[^>]*source="([^"]+)"[^>]*width="(\d+)"[^>]*height="(\d+)"/);
assert.ok(imageTag, 'TSX image tag');
const tsxImage = { source: imageTag[1], width: Number(imageTag[2]), height: Number(imageTag[3]) };

const tsxTiles = new Map();
for (const match of tsx.matchAll(/<tile id="(\d+)">([\s\S]*?)<\/tile>/g)) {
  const localId = Number(match[1]);
  const props = {};
  for (const prop of match[2].matchAll(/<property name="([^"]+)" type="bool" value="(true|false)"/g)) {
    props[prop[1]] = prop[2] === 'true';
  }
  tsxTiles.set(localId, props);
}
assert.equal(map.tilesets[0].firstgid, 1, 'TSX firstgid maps GID N to local tile id N-1');
function gidMask(gid) {
  const props = tsxTiles.get(gid - 1);
  if (!props) return 0;
  let mask = 0;
  for (const [name, bit] of Object.entries(PROP)) {
    if (props[name]) mask |= bit;
  }
  return mask;
}
function maskNames(mask) {
  return Object.entries(PROP)
    .filter(([, bit]) => (mask & bit) !== 0)
    .map(([name]) => name);
}

test('authoring config and catalog reference only existing TSX frames and blocks', () => {
  assert.deepEqual(Object.keys(authoring).sort(), [
    'catalog', 'encounters_source', 'gate_scenarios', 'locked_landmarks',
    'mutable_region', 'profile', 'schema_version', 'script_profile',
  ]);
  assert.equal(authoring.schema_version, 1);
  assert.equal(authoring.profile, 'first-beta');
  assert.equal(authoring.catalog, 'world-assets.json');
  assert.equal(path.resolve(ROOT, 'data', authoring.encounters_source), path.join(ROOT, 'fxdata/data/encounters.txt'));
  assert.ok(fs.existsSync(path.join(ROOT, 'fxdata/data/encounters.txt')));
  assert.equal(authoring.script_profile, 'compact_warp');
  assert.equal(authoring.mutable_region, 'beta');
  assert.deepEqual(authoring.locked_landmarks, ['start', 'box', 'plant', 'rest', 'boss']);
  assert.deepEqual(authoring.gate_scenarios, []);
  assert.deepEqual(project.beta_area, 'data/beta-area.toml');

  assert.equal(catalog.schema_version, 1);
  const keys = new Set();
  for (const asset of catalog.assets) {
    assert.ok(asset.key.startsWith('beta.') || asset.key.startsWith('habitat.'), `asset key prefix ${asset.key}`);
    assert.ok(!keys.has(asset.key), `duplicate key ${asset.key}`);
    keys.add(asset.key);
    assert.ok(asset.label.trim().length > 0, `label ${asset.key}`);
    assert.ok(Array.isArray(asset.tags) && asset.tags.length > 0, `tags ${asset.key}`);
    assert.equal(new Set(asset.tags).size, asset.tags.length, `unique tags ${asset.key}`);
    if (asset.source.kind === 'tile') {
      const { gid } = asset.source;
      assert.ok(Number.isInteger(gid) && gid > 0 && gid <= 1023, `${asset.key} GID ${gid}`);
      assert.ok(gid <= tilecount, `${asset.key} GID ${gid} within TSX tilecount ${tilecount}`);
      assert.ok(tsxTiles.has(gid - 1), `${asset.key} GID ${gid} has an explicit TSX property entry`);
      assert.ok(fs.existsSync(path.join(ROOT, tsxImage.source.replace(/^\.\.\//, ''))), 'TSX image exists');
    } else if (asset.source.kind === 'block') {
      const block = blocks.blocks.find((entry) => entry.id === asset.source.id);
      assert.ok(block, `${asset.key} block ${asset.source.id} exists`);
      const cells = block.tiles.split(',').flatMap((token) => {
        const match = token.match(/^(\d+)(?:x(\d+))?$/);
        assert.ok(match, `block RLE token ${token}`);
        return Array(Number(match[2] ?? 1)).fill(Number(match[1]));
      });
      assert.equal(cells.length, block.w * block.h, 'block RLE decodes to full rectangle');
      for (const gid of cells) {
        if (gid === 0) continue;
        assert.ok(gid > 0 && gid <= tilecount, `block GID ${gid} within TSX frames`);
      }
    } else {
      assert.fail(`unknown catalog source ${JSON.stringify(asset.source)}`);
    }
  }
});

test('curated catalog covers beta categories with truthful TSX/block properties', () => {
  const byKey = new Map(catalog.assets.map((asset) => [asset.key, asset]));
  const required = [
    ['ground', 'walkable'],
    ['ground', 'walkable', 'encounter'],
    ['ground', 'walkable', 'encounter', 'wild'],
    ['boundary', 'scenery', 'blocking'],
    ['plot', 'prop', 'plantable'],
    ['deposit', 'prop', 'spare'],
    ['doorway'],
    ['interior', 'floor'],
    ['block', 'motif'],
  ];
  for (const tags of required) {
    assert.ok(
      catalog.assets.some((asset) => tags.every((tag) => asset.tags.includes(tag))),
      `catalog covers tags ${tags.join('+')}`,
    );
  }
  assert.equal(byKey.get('beta.ground.plaza_pavers').source.gid, 275);
  assert.equal(byKey.get('beta.plot.plant_plot').source.gid, 551);
  assert.equal(byKey.get('beta.deposit.lure_box').source.gid, 545);
  assert.equal(byKey.get('beta.ground.grove').source.gid, 611);
  assert.equal(byKey.get('beta.ground.sand_route').source.gid, 625);
  assert.equal(byKey.get('beta.ground.grove_cap').source.gid, 622);
  assert.equal(byKey.get('beta.ground.route_tracks').source.gid, 630);
  assert.equal(byKey.get('beta.door.husk_house').source.gid, 609);
  assert.equal(byKey.get('beta.door.sprout_shop').source.gid, 613);
  assert.equal(byKey.get('beta.floor.west_room').source.gid, 8);
  assert.equal(byKey.get('beta.motif.rock_wall').source.id, 1);
  assert.equal(byKey.get('beta.ground.grove_cap').tags.includes('wild'), true);
  assert.equal(byKey.get('beta.ground.route_tracks').tags.includes('wild'), true);
  for (const key of ['beta.ground.plaza_pavers', 'beta.ground.grove',
    'beta.ground.sand_route', 'beta.ground.village_trail',
    'beta.ground.trail_tuft', 'beta.ground.crop_sprouts']) {
    assert.equal(byKey.get(key).tags.includes('encounter'), false, `${key} is safe ground`);
    assert.equal(byKey.get(key).tags.includes('wild'), false, `${key} is not wild`);
  }

  for (const asset of catalog.assets) {
    if (asset.source.kind !== 'tile') continue;
    const mask = gidMask(asset.source.gid);
    if (asset.tags.includes('ground')) {
      assert.ok((mask & PROP.walkable) !== 0, `${asset.key} ground is walkable`);
      const taggedWild = asset.tags.includes('wild');
      assert.equal(asset.tags.includes('encounter'), taggedWild,
        `${asset.key} wild and encounter tags agree`);
      if (taggedWild) assert.ok((mask & PROP.encounter) !== 0, `${asset.key} wild ground is encounter`);
      else assert.equal(mask & PROP.encounter, 0, `${asset.key} safe ground is not encounter`);
    }
    if (asset.tags.includes('blocking')) {
      assert.equal(mask & PROP.walkable, 0, `${asset.key} blocking is not walkable`);
    }
    if (asset.tags.includes('plot')) {
      assert.ok((mask & PROP.plantable) !== 0, `${asset.key} plot is plantable`);
      assert.equal(mask & PROP.walkable, 0, `${asset.key} plot is not walkable`);
    }
    if (asset.tags.includes('deposit')) {
      assert.ok((mask & PROP.spare) !== 0, `${asset.key} deposit is spare`);
      assert.equal(mask & PROP.walkable, 0, `${asset.key} deposit is not walkable`);
    }
    if (asset.tags.includes('floor') && asset.key === 'beta.floor.west_room') {
      // Existing interior-floor art outside beta is intentionally non-walkable
      // in the TSX; tags must not override it.
      assert.equal(mask & PROP.walkable, 0, 'west-room floor art follows TSX non-walkable');
      assert.deepEqual(maskNames(mask), []);
    }
  }
});

test('habitat library catalog covers all 80 appended frames with explicit role properties', () => {
  const libraryAssets = catalog.assets.filter((asset) => asset.key.startsWith('habitat.'));
  assert.equal(libraryAssets.length, 80);
  assert.deepEqual(
    libraryAssets.map((asset) => asset.source.gid).sort((a, b) => a - b),
    Array.from({ length: 80 }, (_, index) => 769 + index),
    'one catalog entry per appended library GID 769..848',
  );
  for (const asset of libraryAssets) {
    assert.equal(asset.source.kind, 'tile');
    assert.ok(tsxTiles.has(asset.source.gid - 1), `${asset.key} has explicit TSX entry`);
    const props = tsxTiles.get(asset.source.gid - 1);
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      assert.equal(typeof props[name], 'boolean', `${asset.key} states ${name} explicitly`);
    }
    assert.equal(props.plantable, false, `${asset.key} is not a plot`);
    assert.equal(props.lureBox, false, `${asset.key} carries no lure-box behavior`);
    assert.equal(props.spare, false, `${asset.key} carries no spare prop`);
    if (asset.tags.includes('shore')) {
      assert.equal(props.walkable, false, `${asset.key} solid shore is blocked`);
      assert.equal(props.water, false, `${asset.key} solid shore is not open water`);
    }
  }
  const byKey = new Map(libraryAssets.map((asset) => [asset.key, asset]));
  assert.equal(byKey.get('habitat.jetty').source.gid, 803);
  assert.equal(byKey.get('habitat.pool').source.gid, 848);
  assert.ok(byKey.get('habitat.jetty').tags.includes('route'));
  assert.ok(byKey.get('habitat.jetty').tags.includes('dry'));
  assert.ok(byKey.get('habitat.pool').tags.includes('encounter'));
  assert.ok(byKey.get('habitat.pool').tags.includes('wild'));
  assert.ok(byKey.get('habitat.sea').tags.includes('water'));
  assert.ok(byKey.get('habitat.bank').tags.includes('shore'));
});

test('beta landmarks, movement, encounters and scripts agree with independent sources', () => {
  assert.deepEqual(
    [area.min_x, area.max_x, area.min_y, area.max_y],
    [8, 23, 0, 11],
  );
  assert.deepEqual(
    [area.start_x, area.start_y, area.npc_x, area.npc_y, area.rest_x, area.rest_y,
      area.box_x, area.box_y, area.plant_x, area.plant_y, area.boss_x, area.boss_y],
    [12, 4, 16, 4, 10, 4, 9, 2, 14, 2, 21, 9],
  );
  const gidAt = (x, y) => map.tiles[y][x];
  const maskAt = (x, y) => gidMask(gidAt(x, y));
  assert.equal(map.width, 256);
  assert.equal(map.height, 256);
  assert.equal(gidAt(area.start_x, area.start_y), 275);
  assert.equal(maskAt(area.start_x, area.start_y), PROP.walkable);
  assert.equal(gidAt(area.box_x, area.box_y), 545);
  assert.equal(maskAt(area.box_x, area.box_y), PROP.spare);
  assert.equal(gidAt(area.plant_x, area.plant_y), 551);
  assert.equal(maskAt(area.plant_x, area.plant_y), PROP.plantable);
  assert.equal(maskAt(area.rest_x, area.rest_y), PROP.walkable);
  assert.equal(maskAt(area.boss_x, area.boss_y), 0);
  assert.equal(gidAt(area.boss_x, area.boss_y), 631);
  assert.equal(gidAt(20, 10), 803, 'A1 boarding mark uses shared dry jetty GID 803');
  assert.equal(maskAt(20, 10), PROP.walkable, 'A1 boarding mark is walkable safe ground');

  // Static movement: all 94 walkable in-bounds cells (93 first-area cells plus
  // the safe jetty boarding mark at (20,10)) are reachable from start.
  // Eleven marked cells carry encounter; the guide cell is walkable safe
  // ground occupied by the guide. Chunk ids follow Chunk.hpp.
  const WILD_WORLD = new Set([
    ...[4, 5, 6].flatMap((y) => [18, 19, 20].map((x) => `${x},${y}`)),
    '16,9', '17,9',
  ]);
  const GUIDE = `${area.npc_x},${area.npc_y}`;
  const walkable = [];
  const wildCells = [];
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      if ((maskAt(x, y) & PROP.walkable) === 0) continue;
      const key = `${x},${y}`;
      walkable.push(key);
      if ((maskAt(x, y) & PROP.encounter) !== 0) wildCells.push(key);
      assert.equal((maskAt(x, y) & PROP.encounter) !== 0, WILD_WORLD.has(key),
        `walkable (${x},${y}) encounter role`);
    }
  }
  assert.equal(walkable.length, 94);
  assert.deepEqual(wildCells.sort(), [...WILD_WORLD].sort(), 'exactly eleven wild cells');
  assert.equal(wildCells.length, 11);
  assert.equal((maskAt(area.npc_x, area.npc_y) & PROP.encounter), 0, 'guide cell is safe');
  const seen = new Set([`${area.start_x},${area.start_y}`]);
  const queue = [[area.start_x, area.start_y]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx;
      const ny = y + dy;
      const key = `${nx},${ny}`;
      if (nx < area.min_x || nx > area.max_x || ny < area.min_y || ny > area.max_y) continue;
      if (seen.has(key) || (maskAt(nx, ny) & PROP.walkable) === 0) continue;
      seen.add(key);
      queue.push([nx, ny]);
    }
  }
  assert.equal(seen.size, walkable.length, 'all beta walkable cells reachable from start');
  // Safe player connectivity: exclude wild ground and the guide cell; 82
  // positions stay connected and reach services, both doors, boss approach,
  // both wild-patch entries and the post-boss boarding mark.
  const safeAllowed = new Set(walkable.filter((key) => key !== GUIDE && !WILD_WORLD.has(key)));
  const safeSeen = new Set([`${area.start_x},${area.start_y}`]);
  const safeQueue = [[area.start_x, area.start_y]];
  while (safeQueue.length) {
    const [x, y] = safeQueue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx;
      const ny = y + dy;
      const key = `${nx},${ny}`;
      if (!safeAllowed.has(key) || safeSeen.has(key)) continue;
      assert.ok(nx >= area.min_x && nx <= area.max_x && ny >= area.min_y && ny <= area.max_y,
        `safe cell ${key} stays inside the area`);
      safeSeen.add(key);
      safeQueue.push([nx, ny]);
    }
  }
  assert.equal(safeAllowed.size, 82, '82 safe player positions excluding the guide');
  assert.equal(safeSeen.size, 82, 'all safe positions connected from start');
  for (const [name, x, y] of [
    ['box approach', area.box_x + 1, area.box_y + 1],
    ['plant approach', area.plant_x - 1, area.plant_y + 1],
    ['rest', area.rest_x, area.rest_y],
    ['door out', 12, 7], ['gate', 12, 9],
    ['boss approach', area.boss_x - 1, area.boss_y],
    ['guide north', area.npc_x, area.npc_y - 1],
    ['guide south', area.npc_x, area.npc_y + 1],
    ['guide west', area.npc_x - 1, area.npc_y],
    ['guide east', area.npc_x + 1, area.npc_y],
    ['grove entry', 17, 4], ['track bypass', 16, 8], ['track bypass', 17, 8],
    ['boarding mark', 20, 10],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe route reaches ${name} (${x},${y})`);
  }
  const chunkOf = (x, y) =>
    Math.floor(y / CHUNK.height) * CHUNK.perRow + Math.floor(x / CHUNK.width);
  const reachableChunks = [...new Set(walkable.map((key) => chunkOf(...key.split(',').map(Number))))]
    .sort((a, b) => a - b);
  assert.deepEqual(reachableChunks, [1, 2, 33, 34, 65, 66]);
  assert.deepEqual(
    [...new Set(wildCells.map((key) => chunkOf(...key.split(',').map(Number))))].sort((a, b) => a - b),
    [34, 66],
    'wild ground sits in the grove and route-track chunks',
  );

  // Encounter ABI arrays match Encounter.hpp constants and beta contract.
  const zoneBytes = parseCArray(encounterSource, 'zoneDefs');
  const tableBytes = parseCArray(encounterSource, 'tables');
  assert.equal(ENCOUNTER.slotCount, 10);
  assert.equal(ENCOUNTER.zoneBytes, 10);
  assert.equal(ENCOUNTER.tableBytes, 12);
  assert.equal(ENCOUNTER.nibbleCount, 4);
  // Shared multi-area source holds 62 zone slots (6 beta + 9 Bay + 9
  // Huskfield + 9 Dewcap + 9 Market + 9 Crystal + 9 Fossil active + 2
  // sentinels) and 35 tables (5 beta + 5 Bay + 5 Huskfield + 5 Dewcap + 5
  // Market + 5 Crystal + 5 Fossil fixture).
  assert.equal(zoneBytes.length, 62 * ENCOUNTER.zoneBytes);
  assert.equal(tableBytes.length, 35 * ENCOUNTER.tableBytes);
  const zoneCount = zoneBytes.length / ENCOUNTER.zoneBytes;
  const tableCount = tableBytes.length / ENCOUNTER.tableBytes;
  const activeChunkIds = [];
  let sentinelSeen = false;
  for (let zone = 0; zone < zoneCount; zone += 1) {
    const base = zone * ENCOUNTER.zoneBytes;
    const chunk = zoneBytes[base] | (zoneBytes[base + 1] << 8);
    if (chunk === 0xffff) {
      sentinelSeen = true;
      for (let i = 2; i < ENCOUNTER.zoneBytes; i += 1) assert.equal(zoneBytes[base + i], 0);
      continue;
    }
    assert.equal(sentinelSeen, false, 'active zones precede sentinel tail');
    activeChunkIds.push(chunk);
  }
  const BAY_CHUNKS = [67, 68, 69, 99, 100, 101, 131, 132, 133];
  const HUSKFIELD_CHUNKS = [70, 71, 72, 102, 103, 104, 134, 135, 136];
  const DEWCAP_CHUNKS = [166, 167, 168, 198, 199, 200, 230, 231, 232];
  const MARKET_CHUNKS = [163, 164, 165, 195, 196, 197, 227, 228, 229];
  const CRYSTAL_CHUNKS = [259, 260, 261, 291, 292, 293, 323, 324, 325];
  const FOSSIL_CHUNKS = [262, 263, 264, 294, 295, 296, 326, 327, 328];
  assert.deepEqual(activeChunkIds,
    [...reachableChunks, ...BAY_CHUNKS, ...HUSKFIELD_CHUNKS, ...DEWCAP_CHUNKS, ...MARKET_CHUNKS,
      ...CRYSTAL_CHUNKS, ...FOSSIL_CHUNKS].sort((a, b) => a - b));
  const tableSpecies = [];
  for (let table = 0; table < tableCount; table += 1) {
    const base = table * ENCOUNTER.tableBytes;
    const species = tableBytes.slice(base, base + ENCOUNTER.slotCount);
    tableSpecies.push(species);
    const source = table < 5 ? contract.encounters
      : (table < 10 ? bayContract.encounters
        : (table < 15 ? huskfieldContract.encounters
          : (table < 20 ? dewcapContract.encounters
            : (table < 25 ? marketContract.encounters
              : (table < 30 ? crystalContract.encounters : fossilContract.encounters)))));
    assert.equal(tableBytes[base + ENCOUNTER.slotCount], source.level_min);
    assert.equal(tableBytes[base + ENCOUNTER.slotCount + 1], source.level_max);
  }
  assert.deepEqual(tableSpecies.slice(0, 5), contract.encounters.table.map((table) => table.species),
    'first five packed tables remain the beta contract tables');
  assert.deepEqual(tableSpecies.slice(5, 10), bayContract.encounters.table.map((table) => table.species),
    'next five packed tables are the Shellstone Bay shipping tables');
  assert.deepEqual(tableSpecies.slice(10, 15), huskfieldContract.encounters.table.map((table) => table.species),
    'next five packed tables are the shipping Huskfield tables');
  assert.deepEqual(tableSpecies.slice(15, 20), dewcapContract.encounters.table.map((table) => table.species),
    'packed tables 15..19 remain the shipping Dewcap tables');
  assert.deepEqual(tableSpecies.slice(20, 25), marketContract.encounters.table.map((table) => table.species),
    'packed tables 20..24 remain the shipping Market City tables');
  assert.deepEqual(tableSpecies.slice(25, 30), crystalContract.encounters.table.map((table) => table.species),
    'packed tables 25..29 are the shipping Crystal Cavern tables');
  assert.deepEqual(tableSpecies.slice(30), fossilContract.encounters.table.map((table) => table.species),
    'final five packed tables are the W7-A fixture Fossil Grotto tables');
  assert.deepEqual(
    [...new Set(tableSpecies.flat())].sort((a, b) => a - b),
    [...new Set([
      ...contract.encounters.allowed_species,
      ...bayContract.encounters.allowed_species,
      ...huskfieldContract.encounters.allowed_species,
      ...dewcapContract.encounters.allowed_species,
      ...marketContract.encounters.allowed_species,
      ...crystalContract.encounters.allowed_species,
      ...fossilContract.encounters.allowed_species,
    ])].sort((a, b) => a - b),
  );

  // Script handlers at landmarks and append-only flag allocation: base flags
  // sort lexically, then discovered area victory flags follow in fixed order
  // (Shellstone Bay appends flag_shellstone_complete, then Huskfield Village
  // appends flag_huskfield_complete, after the base flags).
  const allScripts = [
    ...map.npcs.map((npc) => ({ x: npc.x, y: npc.y, source: npc.script })),
    ...map.scripts.map((script) => ({ x: script.x, y: script.y, source: script.script })),
  ];
  assert.ok(map.npcs.some((npc) => npc.x === area.start_x && npc.y === area.start_y && npc.script === '@start'));
  const faceAt = (x, y) => allScripts.find((script) => script.x === x && script.y === y && script.source.startsWith('on face;'));
  assert.match(faceAt(area.npc_x, area.npc_y).source, /give_lure 1/);
  assert.match(faceAt(area.rest_x, area.rest_y).source, /heal;/);
  assert.match(faceAt(area.box_x, area.box_y).source, /picker starter/);
  assert.match(faceAt(area.plant_x, area.plant_y).source, /plant 0/);
  assert.match(faceAt(area.boss_x, area.boss_y).source, /train 24/);
  const flagNames = [...new Set(allScripts.flatMap((s) => s.source.match(/\bflag_[a-z_]+\b/g) ?? []))]
    .sort();
  const areaFlagNames = [bayContract.boss.victory_flag, huskfieldContract.boss.victory_flag,
    dewcapContract.boss.victory_flag, marketContract.boss.victory_flag,
    crystalContract.boss.victory_flag, fossilContract.boss.victory_flag];
  const arenaFlagNames = (marketContract.arena || []).map((row) => row.flag);
  const baseFlagNames = flagNames.filter((name) =>
    !areaFlagNames.includes(name) && !arenaFlagNames.includes(name));
  const expectedFlagOrder = [...baseFlagNames, ...areaFlagNames];
  const generatedFlags = [...flagsHpp.matchAll(/uint16_t (flag_[a-z0-9_]+) = (\d+);/g)]
    .map((match) => [match[1], Number(match[2])]);
  const expectedFlags = [
    ...expectedFlagOrder.map((name, index) => [name, index]),
    ...arenaFlagNames.map((name, index) => [name, 12 + index]),
  ];
  assert.deepEqual(generatedFlags, expectedFlags,
    'base/area flags emit at 0..10 and arena flags stay fixed at 12..14');
  assert.equal(generatedFlags.find(([name]) => name === 'flag_crystal_complete')[1], 9,
    'Crystal victory flag takes reserved base bit 9 without moving arena flags');
  assert.equal(generatedFlags.find(([name]) => name === 'flag_fossil_complete')[1], 10,
    'Fossil victory flag takes reserved base bit 10 without moving arena flags');
  assert.ok(!generatedFlags.some(([, id]) => id === 11),
    'reserved base bit 11 stays a hole');
  const flagArrayHeader = readText('src/flags/flag_bit_array.hpp');
  assert.match(flagArrayHeader, /FLAG_BIT_ARRAY\[2\]/,
    'flag bit array spans through arena bit 14');
  assert.equal(contract.boss.victory_flag, 'flag_beta_complete');
  assert.equal(bayContract.boss.victory_flag, 'flag_shellstone_complete');
  assert.equal(huskfieldContract.boss.victory_flag, 'flag_huskfield_complete');
  assert.equal(dewcapContract.boss.victory_flag, 'flag_dewcap_complete');
  assert.equal(generatedFlags[0][0], 'flag_beta_complete');
  assert.deepEqual(generatedFlags.find(([name]) => name === 'flag_shellstone_complete'),
    ['flag_shellstone_complete', 5],
    'Shellstone victory flag appends at id 5 without renumbering the base flags');
  assert.deepEqual(generatedFlags.find(([name]) => name === 'flag_huskfield_complete'),
    ['flag_huskfield_complete', 6],
    'Huskfield victory flag appends at id 6 without renumbering earlier flags');
  assert.deepEqual(generatedFlags.find(([name]) => name === 'flag_dewcap_complete'),
    ['flag_dewcap_complete', 7],
    'Dewcap victory flag appends at id 7 without renumbering earlier flags');
  assert.deepEqual(generatedFlags.find(([name]) => name === 'flag_market_complete'),
    ['flag_market_complete', 8],
    'Market victory flag appends at id 8 without renumbering earlier flags');
  assert.equal(crystalContract.boss.victory_flag, 'flag_crystal_complete');
  assert.equal(fossilContract.boss.victory_flag, 'flag_fossil_complete');
  assert.equal(CHUNK.slotBytes, 128);
  assert.equal(CHUNK.localSlots, 2048);
  assert.equal(CHUNK.globalSlots, 12);
  assert.equal(captureNumber(generatedScriptData, 'scriptSlotCount', 'EventFixture slot count'),
    CHUNK.localSlots + CHUNK.globalSlots);
  assert.equal(captureNumber(generatedScriptData, 'scriptSlotBytes', 'EventFixture slot bytes'), 128);
});

test('Huskfield Village terrain and A2 boundary use shared library GIDs with explicit roles', () => {
  const h = huskfieldContract;
  assert.equal(h.slug, 'huskfield-village');
  assert.deepEqual([h.area.min_x, h.area.max_x, h.area.min_y, h.area.max_y], [48, 71, 8, 19]);
  // A2 additive boundary: four dry sand cells connect (46,10) arrival and
  // (47,10) departure to the Bay route; every other x=47 cell stays solid.
  for (const x of [44, 45, 46, 47]) {
    assert.equal(map.tiles[10][x], 807, `A2 boundary (${x},10) uses dry sand GID 807`);
    assert.equal(gidMask(807) & PROP.walkable, PROP.walkable);
    assert.equal(gidMask(807) & PROP.encounter, 0);
  }
  for (let y = 8; y <= 19; y += 1) {
    if (y === 10) continue;
    assert.equal(gidMask(map.tiles[y][47]) & PROP.walkable, 0, `A2 east edge (47,${y}) stays solid`);
  }
  assert.equal(gidMask(776) & PROP.walkable, 0, 'A3 entry gatepost (48,10) is solid sign art');
  assert.equal(map.tiles[10][48], 776);
  assert.equal(gidMask(778) & PROP.walkable, PROP.walkable, 'A3 return lane (48,11) is walkable');
  assert.equal(gidMask(778) & PROP.encounter, 0, 'A3 return lane is safe');
  // Authored 24x12 Huskfield region uses only shared library GIDs 769..848
  // plus the pinned spare box/plant props; W4-A adds three safe boundary
  // cells (60,17) connector, (60,18) arrival and (60,19) departure.
  const used = new Set();
  let walkable = 0;
  let wild = 0;
  for (let y = 8; y <= 19; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      const gid = map.tiles[y][x];
      assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
        `Huskfield (${x},${y}) uses shared library GID or pinned prop, got ${gid}`);
      used.add(gid);
      const mask = gidMask(gid);
      if (mask & PROP.walkable) {
        walkable += 1;
        if (mask & PROP.encounter) wild += 1;
      }
      if (y === 19 && x !== 60) assert.equal(mask & PROP.walkable, 0,
        `south edge (${x},19) stays solid`);
    }
  }
  assert.equal(walkable, 85);
  assert.equal(wild, 6);
  for (const [x, y] of [[60, 17], [60, 18], [60, 19]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, PROP.walkable,
      `A3 boundary (${x},${y}) is walkable`);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0,
      `A3 boundary (${x},${y}) is safe`);
  }
  assert.equal(used.size, 18, 'Huskfield uses 16 library GIDs plus the two pinned props');
  assert.ok([...used].filter((gid) => gid >= 769 && gid <= 848).every((gid) => {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      if (typeof (tsxTiles.get(gid - 1) ?? {})[name] !== 'boolean') return false;
    }
    return true;
  }), 'every Huskfield library GID has explicit TSX role properties');
  // Landmark cells: rest/plot/box/door/boss and the single wheat patch.
  assert.equal(map.tiles[11][53], 771);
  assert.equal(gidMask(771) & PROP.walkable, PROP.walkable);
  assert.equal(map.tiles[12][53], 551);
  assert.equal(gidMask(551) & PROP.plantable, PROP.plantable);
  assert.equal(map.tiles[10][52], 545);
  assert.equal(gidMask(545) & PROP.spare, PROP.spare);
  assert.equal(map.tiles[9][51], 783, 'granary door landmark sits near entry');
  assert.equal(gidMask(783) & PROP.walkable, 0);
  assert.equal(map.tiles[10][64], 785, 'boss landmark is a solid husk pod');
  assert.equal(gidMask(785) & PROP.walkable, 0);
  for (let y = 14; y <= 15; y += 1) for (let x = 57; x <= 59; x += 1) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, PROP.encounter,
      `Huskfield wild patch (${x},${y}) is marked encounter`);
  }
});

test('Dewcap Grove terrain and A3/A4 boundary use shared library GIDs with explicit roles', () => {
  const d = dewcapContract;
  assert.equal(d.slug, 'dewcap-grove');
  assert.deepEqual([d.area.min_x, d.area.max_x, d.area.min_y, d.area.max_y], [48, 71, 20, 31]);
  // A3/A4 boundary: A3 (60,17/18/19) safe walkable; A4 (60,20) solid canopy;
  // A4 return (61,20) safe walkable beside solid A3 (61,19); no vertical pair.
  assert.equal(map.tiles[17][60], 777);
  assert.equal(map.tiles[18][60], 778);
  assert.equal(map.tiles[19][60], 778);
  for (const [x, y] of [[60, 17], [60, 18], [60, 19]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0);
  }
  assert.equal(map.tiles[20][60], 787);
  assert.equal(gidMask(map.tiles[20][60]) & PROP.walkable, 0, 'A4 (60,20) stays solid');
  assert.equal(gidMask(map.tiles[19][61]) & PROP.walkable, 0, 'A3 (61,19) stays solid');
  assert.equal(map.tiles[20][61], 778);
  assert.equal(gidMask(map.tiles[20][61]) & PROP.walkable, PROP.walkable);
  for (let x = 48; x <= 71; x += 1) {
    assert.equal((gidMask(map.tiles[19][x]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[20][x]) & PROP.walkable) !== 0, false,
    `no walkable A3/A4 vertical pair at x=${x}`);
  }
  // A4/A5 additive boundary: departure (48,26) is safe lane GID 778 and
  // arrival (49,26) plus trail (49,27..28), lane (49..52,29) connect to A4;
  // every other x=48 cell stays solid.
  for (const [x, y, gid] of [
    [48, 26, 778], [49, 26, 777], [49, 27, 777], [49, 28, 777],
    [49, 29, 778], [50, 29, 778], [51, 29, 778], [52, 29, 778],
  ]) {
    assert.equal(map.tiles[y][x], gid, `A4 boundary connector (${x},${y}) is GID ${gid}`);
    assert.equal(gidMask(gid) & PROP.walkable, PROP.walkable,
      `A4 boundary connector (${x},${y}) is walkable`);
    assert.equal(gidMask(gid) & PROP.encounter, 0, `A4 boundary connector (${x},${y}) is safe`);
  }
  // Authored 24x12 Dewcap region uses only shared library GIDs 769..848 plus
  // pinned props; pond water cells stay blocked and carry the water property.
  const used = new Set();
  let walkable = 0;
  let wild = 0;
  for (let y = 20; y <= 31; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      const gid = map.tiles[y][x];
      assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
        `Dewcap (${x},${y}) uses shared library GID or pinned prop, got ${gid}`);
      used.add(gid);
      const mask = gidMask(gid);
      if (mask & PROP.walkable) {
        walkable += 1;
        if (mask & PROP.encounter) wild += 1;
      }
      if (x === 48 && y !== 26) {
        assert.equal(mask & PROP.walkable, 0, `west edge (48,${y}) stays solid`);
      }
    }
  }
  assert.equal(walkable, 69, 'Dewcap has 69 walkable cells including eight A4/A5 boundary cells');
  assert.equal(wild, 8);
  assert.equal(used.size, 17, 'Dewcap uses 15 library GIDs plus the two pinned props');
  assert.ok([...used].filter((gid) => gid >= 769 && gid <= 848).every((gid) => {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      if (typeof (tsxTiles.get(gid - 1) ?? {})[name] !== 'boolean') return false;
    }
    return true;
  }), 'every Dewcap library GID has explicit TSX role properties');
  for (let y = 25; y <= 27; y += 1) {
    for (let x = 60; x <= 62; x += 1) {
      const gid = map.tiles[y][x];
      assert.equal(gidMask(gid) & PROP.walkable, 0, `pond water (${x},${y}) is blocked`);
      assert.equal(gidMask(gid) & PROP.water, PROP.water, `pond water (${x},${y}) has water property`);
      assert.ok([794, 795].includes(gid), `pond cell (${x},${y}) is ripples/lily`);
    }
  }
  // Landmark cells: rest/plot/box/boss, giant caps, moss and smaller caps.
  assert.equal(map.tiles[23][56], 771);
  assert.equal(gidMask(771) & PROP.walkable, PROP.walkable);
  assert.equal(map.tiles[24][56], 551);
  assert.equal(gidMask(551) & PROP.plantable, PROP.plantable);
  assert.equal(map.tiles[21][57], 545);
  assert.equal(gidMask(545) & PROP.spare, PROP.spare);
  assert.deepEqual(
    [map.tiles[26][51], map.tiles[26][52], map.tiles[27][51], map.tiles[27][52]],
    [789, 790, 791, 792], 'boss giant dewcap 2x2 landmark');
  assert.equal(map.tiles[26][53], 777, 'boss approach (53,26) is dry trail');
  assert.equal(gidMask(map.tiles[26][52]) & PROP.walkable, 0);
  assert.equal(gidMask(map.tiles[26][53]) & PROP.walkable, PROP.walkable);
  assert.deepEqual(
    [map.tiles[25][58], map.tiles[25][59], map.tiles[26][58], map.tiles[26][59]],
    [789, 790, 791, 792], 'pond giant dewcap landmark 2x2');
  for (let y = 27; y <= 28; y += 1) for (let x = 55; x <= 57; x += 1) {
    assert.equal(map.tiles[y][x], 786);
    assert.equal(gidMask(786) & PROP.encounter, PROP.encounter);
  }
  for (const [x, y] of [[65, 25], [65, 26]]) {
    assert.equal(map.tiles[y][x], 788);
    assert.equal(gidMask(788) & PROP.encounter, PROP.encounter);
  }
});

test('Market City terrain and A4/A5 boundary use shared library GIDs with explicit roles', () => {
  const m = marketContract;
  assert.equal(m.slug, 'market-city');
  assert.deepEqual([m.area.min_x, m.area.max_x, m.area.min_y, m.area.max_y], [24, 47, 20, 31]);
  assert.deepEqual(
    [m.area.start_x, m.area.start_y, m.area.rest_x, m.area.rest_y,
      m.area.box_x, m.area.box_y, m.area.plant_x, m.area.plant_y,
      m.area.boss_x, m.area.boss_y],
    [46, 26, 40, 26, 40, 24, 39, 24, 30, 26],
  );
  assert.equal(m.boss.victory_flag, 'flag_market_complete');
  assert.deepEqual(m.link, [
    { from: 'dewcap-grove', x: 48, y: 26, to: 'market-city',
      arrive_x: 46, arrive_y: 26, flag: 'flag_dewcap_complete' },
    { from: 'market-city', x: 47, y: 27, to: 'dewcap-grove',
      arrive_x: 49, arrive_y: 26 },
  ], 'W5-A declares only the gated A4->A5 link and ungated A5->A4 return');
  // A4/A5 boundary: A4 departure (48,26) safe; A5 arrival (46,26) and return
  // (47,27) safe; A5 (47,26) and A4 (48,27) solid; no walkable vertical pair.
  assert.equal(map.tiles[26][48], 778);
  assert.equal(gidMask(778) & PROP.walkable, PROP.walkable);
  assert.equal(gidMask(778) & PROP.encounter, 0);
  assert.equal(map.tiles[26][47], 770);
  assert.equal(gidMask(770) & PROP.walkable, 0, 'A5 (47,26) stays solid beside A4 departure');
  assert.equal(map.tiles[27][48], 787);
  assert.equal(gidMask(787) & PROP.walkable, 0, 'A4 (48,27) stays solid beside A5 return');
  assert.deepEqual([map.tiles[26][46], map.tiles[27][47]], [826, 826]);
  for (const [x, y] of [[46, 26], [47, 27]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, PROP.walkable);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0);
  }
  for (let y = 20; y <= 31; y += 1) {
    assert.equal((gidMask(map.tiles[y][48]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[y][47]) & PROP.walkable) !== 0, false,
    `no walkable A4/A5 vertical pair on row ${y}`);
  }
  // Authored 24x12 Market region uses only shared library GIDs 769..848 plus
  // pinned props; all library GIDs carry explicit TSX role properties.
  const used = new Set();
  const wildCells = [];
  let walkable = 0;
  let wild = 0;
  for (let y = 20; y <= 31; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      const gid = map.tiles[y][x];
      assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
        `Market (${x},${y}) uses shared library GID or pinned prop, got ${gid}`);
      used.add(gid);
      const mask = gidMask(gid);
      if (mask & PROP.walkable) {
        walkable += 1;
        if (mask & PROP.encounter) {
          wild += 1;
          wildCells.push(`${x},${y}`);
        }
      }
    }
  }
  assert.equal(walkable, 90, 'Market has 90 walkable cells including A5/A6 boundary');
  assert.equal(wild, 3, 'Market has one three-cell wild crossing patch');
  assert.deepEqual(wildCells.sort(), ['34,25', '35,25', '36,25']);
  assert.deepEqual([...used].sort((a, b) => a - b),
    [545, 551, 770, 771, 775, 776, 809, 810, 811, 812, 813, 814, 815, 816,
      817, 818, 819, 820, 821, 822, 823, 824, 825, 826, 827],
    'Market uses the 23 shared library GIDs plus the two pinned props');
  assert.ok([...used].filter((gid) => gid >= 769 && gid <= 848).every((gid) => {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      if (typeof (tsxTiles.get(gid - 1) ?? {})[name] !== 'boolean') return false;
    }
    return true;
  }), 'every Market library GID has explicit TSX role properties');
  // Landmarks: entry/return, rest, box/station, plant plot and boss face.
  assert.equal(map.tiles[26][40], 771);
  assert.equal(gidMask(771) & PROP.walkable, PROP.walkable);
  assert.equal(map.tiles[24][40], 545);
  assert.equal(gidMask(545) & PROP.spare, PROP.spare);
  assert.equal(map.tiles[24][39], 551);
  assert.equal(gidMask(551) & PROP.plantable, PROP.plantable);
  assert.equal(map.tiles[26][30], 815);
  assert.equal(gidMask(815) & PROP.walkable, 0, 'boss market-hall tile is solid');
  assert.equal(map.tiles[26][29], 826, 'boss approach (29,26) is dry street');
  assert.equal(gidMask(826) & PROP.walkable, PROP.walkable);
  assert.equal(gidMask(826) & PROP.encounter, 0);
  // SS-3 shop and AR-3 arena face targets/dry approaches: authored tiles stay
  // explicit with shop 0 and arena bouts scripted at their face targets.
  assert.equal(map.tiles[22][35], 813, 'shop face target is sprout-shop door GID 813');
  assert.equal(gidMask(813) & PROP.walkable, 0);
  assert.equal(map.tiles[23][35], 825, 'shop face approach is safe pavers');
  assert.equal(gidMask(825) & PROP.walkable, PROP.walkable);
  assert.equal(map.tiles[22][42], 817, 'arena face target is market-hall tile GID 817');
  assert.equal(gidMask(817) & PROP.walkable, 0);
  assert.equal(map.tiles[23][42], 825, 'arena face approach is safe pavers');
  assert.equal(gidMask(825) & PROP.walkable, PROP.walkable);
  // Additive A5/A6 boundary: (36,29) and (36,30) are pavers 825, departure
  // (36,31) is street 826; all other y29..y31 cells stay solid, A6 (36,32)
  // stays solid, and no column has a walkable A5/A6 pair.
  assert.deepEqual([map.tiles[29][36], map.tiles[30][36], map.tiles[31][36]],
    [825, 825, 826], 'A5/A6 boundary cells use paver/street GIDs');
  for (const [x, y] of [[36, 29], [36, 30], [36, 31]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, PROP.walkable,
      `A5/A6 cell (${x},${y}) is walkable`);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0,
      `A5/A6 cell (${x},${y}) is safe non-encounter`);
  }
  for (let x = 24; x <= 47; x += 1) {
    if (x !== 36) {
      for (let y = 29; y <= 31; y += 1) {
        assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, 0,
          `A5 south cell (${x},${y}) stays solid`);
      }
    }
    assert.equal((gidMask(map.tiles[31][x]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[32][x]) & PROP.walkable) !== 0, false,
      `no walkable A5/A6 vertical pair at x=${x}`);
  }
  assert.equal(gidMask(map.tiles[32][36]) & PROP.walkable, 0,
    'A6 (36,32) stays solid beside A5 departure');
  assert.equal(gidMask(map.tiles[31][37]) & PROP.walkable, 0,
    'A5 (37,31) stays solid beside A6 return');
});


test('Crystal Cavern terrain and A5/A6 boundary use shared library GIDs with explicit roles', () => {
  const c = crystalContract;
  assert.equal(c.slug, 'crystal-cavern');
  assert.deepEqual([c.area.min_x, c.area.max_x, c.area.min_y, c.area.max_y], [24, 47, 32, 43]);
  // A5/A6 boundary in the prior area: connector/arrival pavers and departure
  // street; A6 arrival/return are safe and A6 (36,32) stays solid.
  assert.equal(map.tiles[29][36], 825);
  assert.equal(map.tiles[30][36], 825);
  assert.equal(map.tiles[31][36], 826);
  for (const [x, y] of [[36, 29], [36, 30], [36, 31]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, PROP.walkable);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0);
  }
  assert.equal(map.tiles[32][36], 835);
  assert.equal(gidMask(map.tiles[32][36]) & PROP.walkable, 0, 'A6 (36,32) stays solid');
  assert.equal(map.tiles[33][36], 832);
  assert.equal(gidMask(map.tiles[33][36]) & PROP.walkable, PROP.walkable);
  assert.equal(map.tiles[32][37], 832);
  assert.equal(gidMask(map.tiles[32][37]) & PROP.walkable, PROP.walkable);
  for (let x = 24; x <= 47; x += 1) {
    assert.equal((gidMask(map.tiles[31][x]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[32][x]) & PROP.walkable) !== 0, false,
      `no walkable A5/A6 vertical pair at x=${x}`);
  }
  // Authored 24x12 Crystal region uses only shared library GIDs 769..848
  // plus pinned props; every library GID has explicit TSX role properties.
  const used = new Set();
  const wildCells = [];
  let walkable = 0;
  let wild = 0;
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      const gid = map.tiles[y][x];
      assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
        `Crystal (${x},${y}) uses shared library GID or pinned prop, got ${gid}`);
      used.add(gid);
      const mask = gidMask(gid);
      if (mask & PROP.walkable) {
        walkable += 1;
        if (mask & PROP.encounter) {
          wild += 1;
          wildCells.push(`${x},${y}`);
        }
      }
    }
  }
  assert.equal(walkable, 95, 'Crystal has 95 walkable cells including A6/A7 boundary');
  assert.equal(wild, 3, 'Crystal has one three-cell dry cave wild patch');
  assert.deepEqual(wildCells.sort(), ['36,41', '37,41', '38,41']);
  assert.deepEqual([...used].sort((a, b) => a - b),
    [545, 551, 830, 831, 832, 833, 834, 835, 836, 837, 838, 846, 847],
    'Crystal uses 11 shared library GIDs plus the two pinned props');
  assert.ok([...used].filter((gid) => gid >= 769 && gid <= 848).every((gid) => {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      if (typeof (tsxTiles.get(gid - 1) ?? {})[name] !== 'boolean') return false;
    }
    return true;
  }), 'every Crystal library GID has explicit TSX role properties');
  // Landmarks: entry/return, rest, box/station, plant, split geode boss,
  // entrance lanterns, white crystal facets, water pool and sealed A7 edge.
  assert.equal(map.tiles[33][36], 832);
  assert.equal(map.tiles[34][40], 832);
  assert.equal(map.tiles[33][40], 545);
  assert.equal(gidMask(545) & PROP.spare, PROP.spare);
  assert.equal(map.tiles[34][41], 551);
  assert.equal(gidMask(551) & PROP.plantable, PROP.plantable);
  assert.equal(map.tiles[38][30], 838);
  assert.equal(gidMask(838) & PROP.walkable, 0, 'boss split geode is solid');
  assert.equal(map.tiles[38][28], 838, 'second geode flanks boss approach');
  assert.equal(map.tiles[38][29], 832);
  assert.equal(gidMask(832) & PROP.walkable, PROP.walkable);
  assert.equal(gidMask(832) & PROP.encounter, 0);
  assert.deepEqual([map.tiles[33][35], map.tiles[33][38]], [836, 836], 'entrance lanterns');
  assert.deepEqual([map.tiles[32][28], map.tiles[32][29]], [830, 831], 'white crystal facets');
  assert.deepEqual(
    [map.tiles[40][32], map.tiles[40][33], map.tiles[41][32], map.tiles[41][33]],
    [846, 847, 846, 847], 'crystal pool water 2x2');
  for (const [x, y] of [[32, 40], [33, 40], [32, 41], [33, 41]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, 0);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.water, PROP.water);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0);
  }
  assert.equal(gidMask(map.tiles[41][37]) & PROP.encounter, PROP.encounter);
  assert.equal(map.tiles[41][37], 833);
  // A6/A7 additive boundary: A6 arrival (46,38) and departure (47,38) are
  // safe grit floor; every other x47 cell stays solid and no row has a
  // walkable A6/A7 boundary pair.
  assert.deepEqual([map.tiles[38][46], map.tiles[38][47]], [832, 832],
    'A6/A7 arrival and departure use safe grit GID 832');
  for (const x of [46, 47]) {
    assert.equal(gidMask(map.tiles[38][x]) & PROP.walkable, PROP.walkable);
    assert.equal(gidMask(map.tiles[38][x]) & PROP.encounter, 0);
  }
  for (let y = 32; y <= 43; y += 1) {
    if (y !== 38) {
      assert.equal(gidMask(map.tiles[y][47]) & PROP.walkable, 0,
        `A6 east edge (47,${y}) stays solid`);
    }
    assert.equal((gidMask(map.tiles[y][47]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[y][48]) & PROP.walkable) !== 0, false,
      `no walkable A6/A7 boundary pair on row ${y}`);
  }
  assert.equal(gidMask(map.tiles[39][47]) & PROP.walkable, 0,
    'A6 (47,39) stays solid beside A7 return');
  assert.equal(gidMask(map.tiles[38][48]) & PROP.walkable, 0,
    'A7 (48,38) stays solid beside A6 departure');
});

test('Fossil Grotto terrain and A6/A7 boundary use shared library GIDs with explicit roles', () => {
  const f = fossilContract;
  assert.equal(f.slug, 'fossil-grotto');
  assert.deepEqual([f.area.min_x, f.area.max_x, f.area.min_y, f.area.max_y], [48, 71, 32, 43]);
  // A6/A7 boundary: A6 arrival/departure and A7 arrival/return are walkable
  // safe grit; no walkable A6/A7 pair and no A8 exit opens.
  assert.equal(map.tiles[38][46], 832);
  assert.equal(map.tiles[38][47], 832);
  for (const [x, y] of [[46, 38], [47, 38], [48, 39], [49, 38]]) {
    assert.equal(gidMask(map.tiles[y][x]) & PROP.walkable, PROP.walkable,
      `A6/A7 boundary (${x},${y}) is walkable`);
    assert.equal(gidMask(map.tiles[y][x]) & PROP.encounter, 0,
      `A6/A7 boundary (${x},${y}) is safe non-encounter`);
  }
  assert.equal(map.tiles[38][48], 770);
  assert.equal(gidMask(map.tiles[38][48]) & PROP.walkable, 0, 'A7 (48,38) stays solid');
  for (let y = 32; y <= 43; y += 1) {
    assert.equal((gidMask(map.tiles[y][47]) & PROP.walkable) !== 0 &&
      (gidMask(map.tiles[y][48]) & PROP.walkable) !== 0, false,
      `no walkable A6/A7 vertical boundary pair at y=${y}`);
  }
  const used = new Set();
  const wildCells = [];
  let walkable = 0;
  let wild = 0;
  let water = 0;
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      const gid = map.tiles[y][x];
      assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
        `Fossil (${x},${y}) uses shared library GID or pinned prop, got ${gid}`);
      used.add(gid);
      const mask = gidMask(gid);
      if (mask & PROP.water) {
        water += 1;
        assert.equal(mask & PROP.walkable, 0, `lake water (${x},${y}) is blocked`);
        assert.equal(mask & PROP.encounter, 0, `lake water (${x},${y}) has no encounter`);
      }
      if (mask & PROP.walkable) {
        walkable += 1;
        if (mask & PROP.encounter) {
          wild += 1;
          wildCells.push(`${x},${y}`);
        }
      }
    }
  }
  assert.equal(walkable, 176, 'Fossil has 176 walkable cells');
  assert.equal(wild, 3, 'Fossil has one three-cell dry fossil-floor wild patch');
  assert.equal(water, 32, 'Fossil lake spans 32 blocked water tiles');
  assert.deepEqual(wildCells.sort(), ['67,40', '68,40', '69,40']);
  assert.deepEqual([...used].sort((a, b) => a - b),
    [545, 551, 770, 805, 828, 829, 832, 837, 839, 840, 841, 842, 843, 844, 845, 846, 847],
    'Fossil uses 15 shared library GIDs plus the two pinned props');
  assert.ok([...used].filter((gid) => gid >= 769 && gid <= 848).every((gid) => {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      if (typeof (tsxTiles.get(gid - 1) ?? {})[name] !== 'boolean') return false;
    }
    return true;
  }), 'every Fossil library GID has explicit TSX role properties');
  // Landmarks: entry/return, rest, box/station, plant, ammonite 2x2, lake
  // fishing face, boss and sealed A8 arch.
  assert.equal(map.tiles[38][49], 832);
  assert.equal(map.tiles[39][48], 832);
  assert.equal(map.tiles[39][53], 832);
  assert.equal(map.tiles[38][53], 545);
  assert.equal(gidMask(545) & PROP.spare, PROP.spare);
  assert.equal(map.tiles[39][54], 551);
  assert.equal(gidMask(551) & PROP.plantable, PROP.plantable);
  assert.deepEqual(
    [map.tiles[38][56], map.tiles[38][57], map.tiles[39][56], map.tiles[39][57]],
    [840, 841, 842, 843], 'four-tile ammonite landmark GIDs 840..843');
  assert.equal(map.tiles[37][62], 846, 'lake fishing target is GID 846');
  assert.equal(gidMask(846) & PROP.water, PROP.water);
  assert.equal(gidMask(846) & PROP.walkable, 0);
  assert.equal(map.tiles[38][62], 832, 'lake fishing approach is dry safe grit');
  assert.equal(map.tiles[39][56], 842, 'ammonite fossil target is GID 842');
  assert.equal(gidMask(842) & PROP.walkable, 0);
  assert.equal(map.tiles[40][56], 832, 'ammonite fossil approach is dry safe grit');
  assert.equal(map.tiles[38][64], 845, 'boss tile is solid fossil ribs GID 845');
  assert.equal(gidMask(845) & PROP.walkable, 0);
  assert.equal(map.tiles[38][63], 832, 'boss approach is dry safe grit');
  assert.equal(map.tiles[43][60], 845, 'sealed A8 exit arch is solid GID 845');
  assert.equal(gidMask(map.tiles[43][60]) & PROP.walkable, 0, 'A8 exit (60,43) stays sealed');
});

test('idle raster constants and source sheets agree with draw.h/World.cpp', () => {
  assert.equal(captureNumber(drawH, 'PLAYER_VIEW_TILE_X', 'PLAYER_VIEW_TILE_X'), 3);
  assert.equal(captureNumber(drawH, 'PLAYER_VIEW_TILE_Y', 'PLAYER_VIEW_TILE_Y'), 2);
  assert.match(drawH, /PLAYER_DRAW_X\s*=\s*PLAYER_VIEW_TILE_X\s*\*\s*16/);
  assert.match(drawH, /PLAYER_DRAW_Y\s*=\s*PLAYER_VIEW_TILE_Y\s*\*\s*16/);
  assert.match(drawH, /viewportStartX\s*=\s*playerX\s*-\s*PLAYER_VIEW_TILE_X/);
  assert.match(drawH, /viewportStartY\s*=\s*playerY\s*-\s*PLAYER_VIEW_TILE_Y/);
  assert.match(drawH, /uint8_t rows = 4;/);
  assert.equal(captureNumber(windowHpp, 'WINDOW_WIDTH', 'window width'), 9);
  assert.match(drawH, /uint24_t image = tiles;/);
  assert.match(drawH, /uint16_t frame = static_cast<uint16_t>\(tileId - 1\);/);
  assert.match(drawH, /if \(tileId == 551\) \{/);
  assert.match(drawH, /else if \(tileId == 545\) \{/);
  assert.match(drawH, /image = pocketProps \+ 4;/);
  assert.match(drawH, /SECOND_BETA_PLOT_X && mapY == SECOND_BETA_PLOT_Y/);
  assert.match(drawH, /SECOND_BETA_BOX_X && mapY == SECOND_BETA_BOX_Y/);
  assert.match(drawH, /frame = plants\.plantStages\.getStage\(plot\);/);
  assert.match(drawH, /frame = LureStation::boxFrameForSite\(site\);/);
  assert.match(drawH, /Blit::draw\(x, y, 16, 16, image, FRAME\(frame\), Blit::OVERWRITE\);/);
  assert.match(drawH, /Blit::draw\(PLAYER_DRAW_X, PLAYER_DRAW_Y, 16, 16, worldPlayerSprites \+ 4,\s*FRAME\(WorldEngine::playerFrame\(world\)\), Blit::PLUSMASK\)/);
  assert.match(drawH, /const bool npc = mapX == FIRST_BETA_NPC_X && mapY == FIRST_BETA_NPC_Y;/);
  assert.match(drawH, /if \(npc \|\| \(mapX == FIRST_BETA_BOSS_X && mapY == FIRST_BETA_BOSS_Y\)\) \{\s*Blit::draw\(x, y, 16, 16, npcSprites \+ 4, FRAME\(npc \? 0 : 1\),\s*Blit::PLUSMASK\);/);
  // One masked NPC draw serves both guide frame 0 and boss frame 1 over their terrain cell.
  assert.equal([...drawH.matchAll(/npcSprites \+ 4/g)].length, 1);
  const terrainDraw = drawH.indexOf('image, FRAME(frame), Blit::OVERWRITE');
  const npcDraw = drawH.indexOf('npcSprites + 4, FRAME(npc ? 0 : 1)');
  const playerDraw = drawH.indexOf('worldPlayerSprites + 4');
  assert.ok(terrainDraw >= 0 && terrainDraw < npcDraw && npcDraw < playerDraw,
    'terrain draws before masked NPC guide/boss and player');
  assert.match(plantHpp, /tileId == 551 \? plotStage\s*:\s*\(tileId == 545 \? LureStation::boxFrame\(\) : POCKET_PROPS_NONE\)/);
  assert.match(plantHpp, /namespace LureStation \{ uint8_t boxFrame\(\); uint8_t boxFrameForSite\(uint8_t site\); \}/);
  assert.equal(captureNumber(worldHpp, 'FIRST_BETA_NPC_X', 'FIRST_BETA_NPC_X'), area.npc_x);
  assert.equal(captureNumber(worldHpp, 'FIRST_BETA_NPC_Y', 'FIRST_BETA_NPC_Y'), area.npc_y);
  assert.equal(captureNumber(drawH, 'FIRST_BETA_BOSS_X', 'FIRST_BETA_BOSS_X'), area.boss_x);
  assert.equal(captureNumber(drawH, 'FIRST_BETA_BOSS_Y', 'FIRST_BETA_BOSS_Y'), area.boss_y);
  // Two-site mapping keeps the production map GIDs 545/551 and resolves the
  // Bay plot/site by the authored shellstone-bay cells.
  assert.equal(captureNumber(drawH, 'SECOND_BETA_BOX_X', 'SECOND_BETA_BOX_X'), bayContract.area.box_x);
  assert.equal(captureNumber(drawH, 'SECOND_BETA_BOX_Y', 'SECOND_BETA_BOX_Y'), bayContract.area.box_y);
  assert.equal(captureNumber(drawH, 'SECOND_BETA_PLOT_X', 'SECOND_BETA_PLOT_X'), bayContract.area.plant_x);
  assert.equal(captureNumber(drawH, 'SECOND_BETA_PLOT_Y', 'SECOND_BETA_PLOT_Y'), bayContract.area.plant_y);
  assert.equal(captureNumber(drawH, 'SECOND_BETA_PLOT_INDEX', 'SECOND_BETA_PLOT_INDEX'), bayContract.plant_source.plot_index);
  assert.equal(captureNumber(drawH, 'SECOND_BETA_SITE', 'SECOND_BETA_SITE'), bayContract.station[0].id);

  const directionBlock = capture(worldHpp, /enum class Direction[^{]*\{([\s\S]*?)\};/, 'Direction enum');
  const directions = directionBlock.match(/\b(UP|RIGHT|DOWN|LEFT)\b/g);
  assert.deepEqual(directions, ['UP', 'RIGHT', 'DOWN', 'LEFT']);
  const downIdleFrame = directions.indexOf('DOWN') * 3;
  assert.equal(downIdleFrame, 6);
  assert.match(worldCpp, /direction\(motion\)\) \* 3/);
  assert.match(worldCpp, /base \+ \(motion\.step != 0\) \+ \(motion\.step >= 8\)/);
  assert.match(worldCpp, /directionAndFlags = static_cast<uint8_t>\(Direction::DOWN\)/);

  const tilesPng = decodePng(fs.readFileSync(path.join(ROOT, 'images/tiles.png')));
  assert.deepEqual([tilesPng.width, tilesPng.height], [tsxImage.width, tsxImage.height]);
  assert.deepEqual([tilesPng.width, tilesPng.height], [256, 848]);
  assert.equal(tilecount, 848);
  assert.equal(columns, 16);
  assert.equal(tsxImage.source, '../images/tiles.png');
  const opaqueBinary = (image) => {
    for (let i = 0; i < image.pixels.length; i += 4) {
      const [r, g, b, a] = image.pixels.subarray(i, i + 4);
      if (a !== 255 || r !== g || g !== b || (r !== 0 && r !== 255)) return false;
    }
    return true;
  };
  const masked = (image) => {
    let transparent = 0;
    let opaque = 0;
    for (let i = 0; i < image.pixels.length; i += 4) {
      const [r, g, b, a] = image.pixels.subarray(i, i + 4);
      if (a < 128) { transparent += 1; continue; }
      opaque += 1;
      if (r !== g || g !== b || (r !== 0 && r !== 255)) return { transparent, opaque, binary: false };
    }
    return { transparent, opaque, binary: true };
  };
  assert.ok(opaqueBinary(tilesPng), 'tile sheet is unmasked binary (OVERWRITE)');
  const playerPng = decodePng(fs.readFileSync(path.join(ROOT, 'images/Playerchibi_16x16.png')));
  assert.deepEqual([playerPng.width, playerPng.height], [96, 32], '12-frame 16px player sheet');
  const playerMask = masked(playerPng);
  assert.ok(playerMask.binary && playerMask.transparent > 0 && playerMask.opaque > 0,
    'player sheet is binary masked (PLUSMASK)');
  let downIdleMasked = { transparent: 0, opaque: 0 };
  for (let y = 16; y < 32; y += 1) {
    for (let x = 0; x < 16; x += 1) {
      const i = (y * playerPng.width + x) * 4;
      if (playerPng.pixels[i + 3] < 128) downIdleMasked.transparent += 1;
      else downIdleMasked.opaque += 1;
    }
  }
  assert.ok(downIdleMasked.transparent > 0 && downIdleMasked.opaque > 0,
    'down-idle frame 6 carries transparent mask and opaque pixels');
  const npcPng = decodePng(fs.readFileSync(path.join(ROOT, 'images/npc_16x16.png')));
  assert.deepEqual([npcPng.width, npcPng.height], [32, 16], 'two 16px NPC frames');
  const npcFrame = (frame) => {
    const rgba = Buffer.alloc(16 * 16 * 4);
    for (let y = 0; y < 16; y += 1) {
      const start = (y * npcPng.width + frame * 16) * 4;
      rgba.set(npcPng.pixels.subarray(start, start + 16 * 4), y * 16 * 4);
    }
    return rgba;
  };
  const npcFrames = [npcFrame(0), npcFrame(1)];
  const npcCounts = [{ transparent: 0, opaque: 0 }, { transparent: 0, opaque: 0 }];
  for (let frame = 0; frame < 2; frame += 1) {
    for (let i = 0; i < npcFrames[frame].length; i += 4) {
      const [r, g, b, a] = npcFrames[frame].subarray(i, i + 4);
      assert.ok((a === 0 || a === 255) && r === g && g === b && (r === 0 || r === 255),
        `NPC frame ${frame} is binary masked with transparent pixels`);
      if (a < 128) npcCounts[frame].transparent += 1;
      else npcCounts[frame].opaque += 1;
    }
  }
  assert.deepEqual(npcCounts, [{ transparent: 105, opaque: 151 },
    { transparent: 92, opaque: 164 }], 'guide and boss masks are both opaque and transparent');
  assert.notDeepEqual(npcFrames[0], npcFrames[1], 'boss frame differs from the guide');
  assert.equal(crypto.createHash('sha256').update(npcFrames[0]).digest('hex'),
    '4bd0f3f8329be58f875a118a4837badf8e256a99f870cb9fb8884346532b16b3',
    'frame 0 preserves the original guide bytes');
  const pocketPng = decodePng(fs.readFileSync(path.join(ROOT, 'images/pocketProps_16x16.png')));
  assert.deepEqual([pocketPng.width, pocketPng.height], [160, 16], '10 blind pocket prop frames');
  assert.ok(opaqueBinary(pocketPng), 'pocket props sheet is unmasked binary');
});

test('Tool world profile and idle preview constants match engine sources', { skip: !fs.existsSync(path.join(TOOLS, 'crates/core/src/world/preview.rs')) }, () => {
  const preview = fs.readFileSync(path.join(TOOLS, 'crates/core/src/world/preview.rs'), 'utf8');
  const profile = fs.readFileSync(path.join(TOOLS, 'crates/core/src/world/profile.rs'), 'utf8');
  const model = fs.readFileSync(path.join(TOOLS, 'crates/core/src/model.rs'), 'utf8');
  assert.equal(captureNumber(preview, 'SCREEN_WIDTH', 'SCREEN_WIDTH'), 128);
  assert.equal(captureNumber(preview, 'SCREEN_HEIGHT', 'SCREEN_HEIGHT'), 64);
  assert.equal(captureNumber(preview, 'TILE_SIZE', 'TILE_SIZE'), 16);
  assert.equal(captureNumber(preview, 'VIEW_COLS', 'VIEW_COLS'), 8);
  assert.equal(captureNumber(preview, 'VIEW_ROWS', 'VIEW_ROWS'), 4);
  assert.equal(captureNumber(preview, 'WINDOW_COLS', 'WINDOW_COLS'), 9);
  assert.equal(captureNumber(preview, 'PLAYER_VIEW_TILE_X', 'PLAYER_VIEW_TILE_X'), 3);
  assert.equal(captureNumber(preview, 'PLAYER_VIEW_TILE_Y', 'PLAYER_VIEW_TILE_Y'), 2);
  assert.equal(captureNumber(preview, 'PLAYER_IDLE_FRAME_DOWN', 'PLAYER_IDLE_FRAME_DOWN'), 6);
  assert.equal(captureNumber(preview, 'FIRST_BETA_NPC_X', 'FIRST_BETA_NPC_X'), area.npc_x);
  assert.equal(captureNumber(preview, 'FIRST_BETA_NPC_Y', 'FIRST_BETA_NPC_Y'), area.npc_y);
  assert.equal(captureNumber(preview, 'FIRST_BETA_GUIDE_FRAME', 'FIRST_BETA_GUIDE_FRAME'), 0);
  assert.equal(captureNumber(preview, 'FIRST_BETA_BOSS_FRAME', 'FIRST_BETA_BOSS_FRAME'), 1);
  assert.match(preview, /boss frame 1 at beta-area\.toml boss_x\/boss_y/);
  assert.equal(captureNumber(preview, 'PLANT_GID', 'PLANT_GID'), 551);
  assert.equal(captureNumber(preview, 'BOX_GID', 'BOX_GID'), 545);
  assert.equal(captureNumber(preview, 'BOX_POCKET_FRAME', 'BOX_POCKET_FRAME'), 4);
  assert.match(preview, /PLAYER_DRAW_X: i32 = PLAYER_VIEW_TILE_X \* TILE_SIZE as i32/);
  assert.match(preview, /PLAYER_DRAW_Y: i32 = PLAYER_VIEW_TILE_Y \* TILE_SIZE as i32/);
  assert.equal(captureNumber(profile, 'ENCOUNTER_MAX_ZONE_SLOTS', 'ENCOUNTER_MAX_ZONE_SLOTS'), 2048);
  assert.equal(captureNumber(profile, 'ENCOUNTER_MAX_TABLES', 'ENCOUNTER_MAX_TABLES'), 256);
  assert.equal(captureNumber(profile, 'ENCOUNTER_SLOTS_PER_TABLE', 'ENCOUNTER_SLOTS_PER_TABLE'), ENCOUNTER.slotCount);
  assert.equal(captureNumber(profile, 'ENCOUNTER_ZONE_BYTES', 'ENCOUNTER_ZONE_BYTES'), ENCOUNTER.zoneBytes);
  assert.equal(captureNumber(profile, 'ENCOUNTER_TABLE_BYTES', 'ENCOUNTER_TABLE_BYTES', {
    ENCOUNTER_SLOTS_PER_TABLE: ENCOUNTER.slotCount,
  }), ENCOUNTER.tableBytes);
  assert.equal(captureNumber(profile, 'ENCOUNTER_SENTINEL_CHUNK', 'ENCOUNTER_SENTINEL_CHUNK'), 0xffff);
  assert.equal(captureNumber(profile, 'PROPERTY_WALKABLE', 'PROPERTY_WALKABLE'), PROP.walkable);
  assert.equal(captureNumber(profile, 'PROPERTY_WATER', 'PROPERTY_WATER'), PROP.water);
  assert.equal(captureNumber(profile, 'PROPERTY_PLANTABLE', 'PROPERTY_PLANTABLE'), PROP.plantable);
  assert.equal(captureNumber(profile, 'PROPERTY_LURE_BOX', 'PROPERTY_LURE_BOX'), PROP.lureBox);
  assert.equal(captureNumber(profile, 'PROPERTY_ENCOUNTER', 'PROPERTY_ENCOUNTER'), PROP.encounter);
  assert.equal(captureNumber(profile, 'PROPERTY_SPARE', 'PROPERTY_SPARE'), PROP.spare);
  assert.equal(captureNumber(model, 'CHUNK_W', 'CHUNK_W'), CHUNK.width);
  assert.equal(captureNumber(model, 'CHUNK_H', 'CHUNK_H'), CHUNK.height);
});

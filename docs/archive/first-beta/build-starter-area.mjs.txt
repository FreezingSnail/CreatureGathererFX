#!/usr/bin/env node
// Build the first-beta starter town/route/collection area. The shipping sheet is
// the owner-approved Six Habitats art (2026-12-14); the light-shadow fresh
// atlases still supply the noir and etched comparison sheets. Pinned first-beta
// GIDs (275/545/551/261/262/625) stay stable so the device and host fixtures
// keep meaning. Review-only unless the generated manifest is copied over the
// shipping cells; the shipping write is the final step of this script.
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { decodePng, encodePng } from './creature-sprite-export.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const ASSET = path.join(ROOT, 'docs/assets/overworld-fresh');
const OUT = path.join(ASSET, 'starter-area');
const DIRECTIONS = ['rounded', 'noir', 'etched'];
const SHIPPING_DIRECTION = 'rounded';
const TREATMENT = 'light';
const TILE = 16;
const AREA = { x: 8, y: 0, width: 16, height: 12 };
const COLUMNS = 16;
const LEGACY_SHEET_ROWS = 48;
const LIBRARY_ROWS = 5;
const LIBRARY_FIRST_GID = COLUMNS * LEGACY_SHEET_ROWS + 1; // GID 769 -> frame 768
const LIBRARY_CELL_COUNT = COLUMNS * LIBRARY_ROWS; // 80 approved Six Habitats cells
const LIBRARY_LAST_GID = LIBRARY_FIRST_GID + LIBRARY_CELL_COUNT - 1; // GID 848
const SHEET_ROWS = LEGACY_SHEET_ROWS + LIBRARY_ROWS; // 53 rows / 848 frames
const SHEET_CELLS = COLUMNS * SHEET_ROWS;
const PINNED = { floor: 275, box: 545, plant: 551, westWall: 262, eastWall: 261, rest: 625 };
const VOID_CELL = { x: 5, y: 8 }; // local; device fixture requires GID 0 at world (13,8)
const start = { x: 4, y: 4 }; // local; world (12,4), live authored start

// Owner-approved Six Habitats environment art. The atlas is a 16x5 cell,
// 1-bit grayscale sheet; the TSX names are checked so the mapping below cannot
// silently drift from the approved sheet.
const HABITAT = path.join(ROOT, 'docs/assets/habitat-tiles');
const HABITAT_ATLAS = path.join(HABITAT, 'atlas.png');
const HABITAT_TSX = path.join(HABITAT, 'world.tsx');
const HABITAT_SHA256 = '13260319ae81310fc5065888350dee8d5a3ac6e89f0f7dda8de6d20ef2935137';
const HABITAT_ROWS = 5;

// ---------------------------------------------------------------------------
// Authored layout. Rows run v0..v11; columns u0..u15; world x = 8 + u.
// walk: 1 walkable. wild: 1 walkable encounter ground. Safe steps perform
// zero encounter work; the eleven wild cells are the grove x18-20/y4-6 and
// the bypassable route tracks (16,9)/(17,9). The guide cell (16,4 -> local
// 8,4) is walkable ground occupied by the guide and stays out of the safe
// player-position set.
// ---------------------------------------------------------------------------
const walkRows = [
  '0000000000000000',
  '0000111111000110',
  '0011110111000110',
  '0111111111111110',
  '0111111111111110',
  '0111111111111110',
  '0111111111111110',
  '0000101100000000',
  '0000101111111000',
  '0000111111111000',
  '0000000000001000',
  '0000000000000000',
];
const walk = walkRows.map((row) => [...row].map((c) => c === '1'));
const wildRows = [
  '0000000000000000',
  '0000000000000000',
  '0000000000000000',
  '0000000000000000',
  '0000000000111000',
  '0000000000111000',
  '0000000000111000',
  '0000000000000000',
  '0000000000000000',
  '0000000011000000',
  '0000000000000000',
  '0000000000000000',
];
const wild = wildRows.map((row) => [...row].map((c) => c === '1'));
const GUIDE_CELL = { x: 8, y: 4 }; // local; world (16,4)
// Post-boss boarding mark (W2-A): local (12,10) world (20,10) uses the shared
// dry-walkable jetty GID 803; walkable safe, no encounter, single extra town cell.
const BOARDING_CELL = { x: 12, y: 10 };
const BOARDING_GID = 803;

// Ground: 0 grass, 1 dirt, 3 paving. These are catalog tile ids from the
// fresh atlas (not shipping GIDs); the flattener owns the GID mapping.
const ground = Array.from({ length: AREA.height }, () => Array(AREA.width).fill(0));
function groundRect(x, y, w, h, id) {
  for (let yy = y; yy < y + h; yy += 1) for (let xx = x; xx < x + w; xx += 1) ground[yy][xx] = id;
}
groundRect(1, 3, 5, 3, 1);   // town earth plaza
groundRect(2, 4, 3, 2, 3);   // small paved rest/start pad
groundRect(1, 6, 5, 1, 1);   // town south lane
groundRect(4, 6, 1, 4, 3);   // paved door corridor to the route
groundRect(6, 6, 2, 4, 191); // clearing connector
 groundRect(6, 8, 7, 1, 191); // route upper lane
 groundRect(4, 9, 9, 1, 191); // first route east to the boss
groundRect(1, 2, 2, 1, 3);   // box apron
groundRect(5, 2, 1, 1, 3);   // plant approach
groundRect(6, 2, 1, 1, 1);   // plant plot
ground[4][2] = 191;          // rest clearing (world 10,4): gravel combo, pinned GID 625

const object = Array.from({ length: AREA.height }, () => Array(AREA.width).fill(null));
function putObject(x, y, rows) {
  for (let yy = 0; yy < rows.length; yy += 1) {
    for (let xx = 0; xx < rows[yy].length; xx += 1) {
      const id = rows[yy][xx];
      if (id === null) continue;
      const u = x + xx, v = y + yy;
      if (u < 0 || v < 0 || u >= AREA.width || v >= AREA.height) throw Error(`object out of bounds (${u},${v})`);
      if (object[v][u] !== null) throw Error(`object overlap at (${u},${v})`);
      object[v][u] = id;
    }
  }
}
const cottage = [[57, 58, 59], [60, 61, 62]];
const shop = [[63, 64, 65], [66, 67, 68], [69, 70, 71]];
const tree = [[49, 50], [51, 52]];
const pine = [[53], [54]];
const lamp = [[72], [73]];

putObject(1, 0, cottage);           // town cottage on the north edge
putObject(10, 0, shop);             // collection-area shop landmark
for (const [x, y] of [[0, 7], [2, 7], [14, 7],
                      [0, 10], [3, 10], [6, 10], [9, 10], [12, 10]]) putObject(x, y, tree);
for (const u of [8, 9, 10, 11, 12]) putObject(u, 7, [[55]]);
putObject(0, 1, lamp);
putObject(15, 1, lamp);
for (const [x, y] of [[0, 3], [15, 3], [0, 5], [15, 5]]) putObject(x, y, pine);
for (const u of [0, 4, 5, 6, 7, 8, 9, 13, 14, 15]) putObject(u, 0, [[55]]);
for (const u of [0, 1, 2, 3, 14, 15]) putObject(u, 9, [[55]]);
putObject(1, 2, [[56]]);            // lure box (pinned GID 545)
putObject(6, 2, [[48]]);            // plant plot (pinned GID 551)
putObject(5, 7, [[56]]);            // east door jamb boulder (pinned GID 261)
putObject(13, 9, [[74]]);           // boss landmark crystal

// Walkable decoration: safe-path tufts and the guide-area crop patches only.
// Wild motifs are assigned exclusively to wild cells below; no scattered cap
// or track art stays on safe ground.
for (const [u, v] of [[2, 3], [5, 5], [3, 6]]) putObject(u, v, [[47]]);
for (const [u, v] of [[7, 4], [8, 4], [7, 5], [8, 5]]) {
  if (object[v][u] === null) object[v][u] = 48;
}
// Wild cells: one continuous motif per patch. Object 47 is the atlas overlay
// the combo flattener maps to the pinned wild GIDs: grove cap (622) over the
// grass grove and tracked sand (630) over the route. Keep guide/station/plot
// overlays clear of wild ground.
for (let v = 0; v < AREA.height; v += 1) {
  for (let u = 0; u < AREA.width; u += 1) {
    if (!wild[v][u]) continue;
    if (object[v][u] !== null) throw Error(`wild cell (${u},${v}) overlaps an object`);
    object[v][u] = 47;
  }
}
for (const [u, v] of [[start.x, start.y], [4, 6], [4, 7], [4, 8]]) {
  if (wild[v][u]) throw Error(`pinned safe floor (${u},${v}) cannot be wild`);
}

// Pinned floor cells must share the plain paving combo; clear decoration there.
for (const [u, v] of [[start.x, start.y], [4, 6], [4, 7], [4, 8]]) {
  object[v][u] = null;
  ground[v][u] = 3;
}
if (object[2][1] !== 56) throw Error('box cell must carry the boulder art');
if (object[2][6] !== 48) throw Error('plant cell must carry the crops art');

// ---------------------------------------------------------------------------
// Validation over the authored layout.
// ---------------------------------------------------------------------------
if (walk.length !== AREA.height) throw Error('walk rows do not cover the area');
if (wild.length !== AREA.height) throw Error('wild rows do not cover the area');
walk.forEach((row, v) => { if (row.length !== AREA.width) throw Error(`walk row ${v} has ${row.length} cells`); });
wild.forEach((row, v) => { if (row.length !== AREA.width) throw Error(`wild row ${v} has ${row.length} cells`); });
const walkable = new Set();
const wildCells = new Set();
for (let v = 0; v < AREA.height; v += 1) {
  for (let u = 0; u < AREA.width; u += 1) {
    if (wild[v][u] && !walk[v][u]) throw Error(`wild cell (${u},${v}) must be walkable`);
    if (wild[v][u]) wildCells.add(`${u},${v}`);
    if (walk[v][u]) walkable.add(`${u},${v}`);
  }
}
const EXPECTED_WILD = [
  ...[4, 5, 6].flatMap((v) => [10, 11, 12].map((u) => `${u},${v}`)),
  '8,9', '9,9',
].sort();
if (wildCells.size !== 11 ||
    [...wildCells].sort().join(' ') !== EXPECTED_WILD.join(' ')) {
  throw Error(`wild cells drifted: ${[...wildCells].sort().join(' ')}`);
}
const guideKey = `${GUIDE_CELL.x},${GUIDE_CELL.y}`;
if (!walkable.has(guideKey) || wildCells.has(guideKey)) {
  throw Error('guide cell must stay walkable safe ground');
}
const voidKey = `${VOID_CELL.x},${VOID_CELL.y}`;
if (walk[VOID_CELL.y][VOID_CELL.x]) throw Error('void fixture cell cannot be walkable');
const bfs = (allowed) => {
  const queue = [[start.x, start.y]];
  const seen = new Set([`${start.x},${start.y}`]);
  while (queue.length) {
    const [u, v] = queue.shift();
    for (const [du, dv] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nu = u + du, nv = v + dv, key = `${nu},${nv}`;
      if (seen.has(key) || !allowed.has(key)) continue;
      seen.add(key);
      queue.push([nu, nv]);
    }
  }
  return seen;
};
const seen = bfs(walkable);
if (seen.size !== walkable.size) throw Error(`walkable graph splits: ${seen.size}/${walkable.size}`);
const safePlayerCells = new Set([...walkable].filter((key) => key !== guideKey && !wildCells.has(key)));
const safeSeen = bfs(safePlayerCells);
if (safeSeen.size !== 82) throw Error(`safe player graph splits: ${safeSeen.size}/${safePlayerCells.size}`);
if (walkable.size !== 94) throw Error(`expected 94 walkable cells including the boarding mark, found ${walkable.size}`);
if (!walk[BOARDING_CELL.y][BOARDING_CELL.x] || wild[BOARDING_CELL.y][BOARDING_CELL.x]) {
  throw Error('boarding mark must be walkable safe ground');
}
if (object[BOARDING_CELL.y][BOARDING_CELL.x] !== null && !walk[BOARDING_CELL.y][BOARDING_CELL.x]) {
  throw Error('boarding mark cannot retain a blocking object');
}
// Safe access to every service, both doors, the boss approach and each wild
// patch boundary before boarding.
const safeTargets = {
  start: [start.x, start.y],
  boxApproach: [2, 2],
  plantApproach: [5, 2],
  rest: [2, 4],
  door: [4, 7],
  gate: [4, 9],
  bossApproach: [12, 9],
  guideNorth: [8, 3],
  guideSouth: [8, 5],
  guideWest: [7, 4],
  guideEast: [9, 4],
  groveEntry: [9, 4],
  trackBypass: [8, 8],
  boarding: [BOARDING_CELL.x, BOARDING_CELL.y],
};
for (const [name, [u, v]] of Object.entries(safeTargets)) {
  if (!safeSeen.has(`${u},${v}`)) throw Error(`safe route misses ${name} (${u},${v})`);
}
const wildQueue = [...wildCells];
const wildSeen = new Set();
let wildPatches = 0;
let safeWildEntries = 0;
for (const startWild of wildQueue) {
  if (wildSeen.has(startWild)) continue;
  wildPatches += 1;
  const component = [];
  const queue = [startWild];
  wildSeen.add(startWild);
  while (queue.length) {
    const [u, v] = queue.shift().split(',').map(Number);
    component.push([u, v]);
    for (const [du, dv] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${u + du},${v + dv}`;
      if (wildCells.has(key) && !wildSeen.has(key)) {
        wildSeen.add(key);
        queue.push(key);
      }
    }
  }
  const entries = new Set();
  for (const [u, v] of component) {
    for (const [du, dv] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${u + du},${v + dv}`;
      if (safeSeen.has(key)) entries.add(key);
    }
  }
  if (entries.size === 0) throw Error(`wild patch at ${startWild} has no safe approach`);
  safeWildEntries += entries.size;
}
if (wildPatches !== 2 || safeWildEntries === 0) {
  throw Error(`expected two accessible wild patches, found ${wildPatches}`);
}
for (const key of walkable) {
  const [u, v] = key.split(',').map(Number);
  if (u < 0 || v < 0 || u >= AREA.width || v >= AREA.height) throw Error(`walk escapes bounds at ${key}`);
}
const pinned = {
  start: [4, 4], box: [1, 2], plant: [6, 2], rest: [2, 4],
  floorNorth: [4, 6], floor: [4, 7], floorSouth: [4, 8],
  westWall: [3, 7], eastWall: [5, 7], empty: [5, 8], boss: [13, 9],
};
const nonWalkablePins = new Set(['box', 'plant', 'westWall', 'eastWall', 'empty', 'boss']);
for (const [name, [u, v]] of Object.entries(pinned)) {
  if (nonWalkablePins.has(name)) {
    if (walk[v][u]) throw Error(`pinned ${name} (${u},${v}) must be non-walkable`);
  } else if (!walk[v][u]) {
    throw Error(`pinned ${name} (${u},${v}) must be walkable`);
  }
}
for (const [name, [u, v]] of [['box approach', [2, 2]], ['plant approach', [5, 2]]]) {
  if (!walk[v][u]) throw Error(`${name} (${u},${v}) must be walkable`);
}
for (const [u, v] of [[start.x - 1, start.y], [start.x + 1, start.y], [start.x, start.y - 1], [start.x, start.y + 1]]) {
  if (!walk[v][u]) throw Error(`start neighbour (${u},${v}) must be walkable`);
}

// ---------------------------------------------------------------------------
// Load the three light atlases.
// ---------------------------------------------------------------------------
const atlases = new Map();
for (const direction of DIRECTIONS) {
  const file = path.join(ASSET, direction, TREATMENT, 'atlas.png');
  const image = decodePng(fs.readFileSync(file));
  if (image.width % TILE || image.height % TILE) throw Error(`${file} is not a 16px atlas`);
  atlases.set(direction, image);
}

function atlasTile(image, id) {
  const col = id % COLUMNS, row = Math.floor(id / COLUMNS);
  const x0 = col * TILE, y0 = row * TILE;
  if (x0 + TILE > image.width || y0 + TILE > image.height) throw Error(`catalog id ${id} outside atlas`);
  const out = { width: TILE, height: TILE, pixels: new Uint8Array(TILE * TILE * 4) };
  for (let y = 0; y < TILE; y += 1) {
    for (let x = 0; x < TILE; x += 1) {
      const si = ((y0 + y) * image.width + x0 + x) * 4;
      out.pixels.set(image.pixels.subarray(si, si + 4), (y * TILE + x) * 4);
    }
  }
  return out;
}
function whiteTile() {
  const out = { width: TILE, height: TILE, pixels: new Uint8Array(TILE * TILE * 4) };
  for (let i = 0; i < out.pixels.length; i += 4) {
    out.pixels[i] = out.pixels[i + 1] = out.pixels[i + 2] = 255;
    out.pixels[i + 3] = 255;
  }
  return out;
}
function composite(base, top) {
  const out = { width: TILE, height: TILE, pixels: base.pixels.slice() };
  for (let i = 0; i < out.pixels.length; i += 4) {
    if (top.pixels[i + 3] < 128) continue;
    out.pixels.set(top.pixels.subarray(i, i + 4), i);
  }
  return out;
}
function binary(image) {
  const out = { width: image.width, height: image.height, pixels: new Uint8Array(image.pixels.length) };
  for (let i = 0; i < image.pixels.length; i += 4) {
    const opaque = image.pixels[i + 3] >= 128;
    const luma = 77 * image.pixels[i] + 150 * image.pixels[i + 1] + 29 * image.pixels[i + 2];
    const value = opaque && luma < 32768 ? 0 : 255;
    out.pixels[i] = out.pixels[i + 1] = out.pixels[i + 2] = value;
    out.pixels[i + 3] = 255;
  }
  return out;
}
function composeCell(direction, groundId, objectId) {
  const atlas = atlases.get(direction);
  let image = whiteTile();
  image = composite(image, atlasTile(atlas, groundId));
  if (objectId !== null) image = composite(image, atlasTile(atlas, objectId));
  return binary(image);
}

// ---------------------------------------------------------------------------
// Six Habitats shipping art. Every GID the shipping map draws is mapped here to
// exactly one 16x16 source: an approved atlas cell or a drawn tile that keeps
// the same 1-bit, 16x16, black-and-white grammar. Surface cells stay white with
// black ink; cave cells stay black with white detail.
// ---------------------------------------------------------------------------
const habitatBytes = fs.readFileSync(HABITAT_ATLAS);
const habitatSha = createHash('sha256').update(habitatBytes).digest('hex');
if (habitatSha !== HABITAT_SHA256) {
  throw Error(`Six Habitats atlas SHA-256 changed: ${habitatSha}`);
}
const habitatAtlas = decodePng(habitatBytes);
if (habitatAtlas.width !== COLUMNS * TILE || habitatAtlas.height !== HABITAT_ROWS * TILE) {
  throw Error(`Six Habitats atlas must stay ${COLUMNS * TILE}x${HABITAT_ROWS * TILE}`);
}
const habitatNames = [...fs.readFileSync(HABITAT_TSX, 'utf8').matchAll(
  /<tile id="(\d+)"><properties><property name="name" value="([^"]+)"/g,
)].map((match) => ({ id: Number(match[1]), name: match[2] }));
if (habitatNames.length !== COLUMNS * HABITAT_ROWS) {
  throw Error(`Six Habitats TSX must name all ${COLUMNS * HABITAT_ROWS} cells`);
}
const habitatName = (id) => {
  const entry = habitatNames[id];
  if (!entry || entry.id !== id) throw Error(`Six Habitats tile ${id} is not named`);
  return entry.name;
};

function habitatTile(id) {
  const col = id % COLUMNS, row = Math.floor(id / COLUMNS);
  if (row >= HABITAT_ROWS) throw Error(`Six Habitats tile ${id} is outside the atlas`);
  const out = { width: TILE, height: TILE, pixels: new Uint8Array(TILE * TILE * 4) };
  for (let y = 0; y < TILE; y += 1) {
    for (let x = 0; x < TILE; x += 1) {
      const value = habitatAtlas.pixels[((row * TILE + y) * habitatAtlas.width + col * TILE + x) * 4];
      if (value !== 0 && value !== 255) throw Error(`Six Habitats tile ${id} is not binary`);
      const i = (y * TILE + x) * 4;
      out.pixels[i] = out.pixels[i + 1] = out.pixels[i + 2] = value;
      out.pixels[i + 3] = 255;
    }
  }
  return out;
}

// Drawn tiles fill the single form the approved sheet does not carry: the 1x2
// pod tree for the border columns (crown/trunk pair). Every other GID maps to
// an approved atlas cell. `#` is black ink, `.` is white, 16 rows of 16 columns.
const DRAWN_GAPS = new Set(['pod-crown', 'pod-trunk']);
const DRAWN = {
  'pod-crown': [
    '.....######.....',
    '...##......##...',
    '..#...#..#...#..',
    '.#..#........#.#',
    '.#........#....#',
    '#....#.........#',
    '#.........#....#',
    '#..#...........#',
    '.#.....#......#.',
    '.#.........#..#.',
    '..#.........#..#',
    '..#..#.....#...#',
    '...##......##...',
    '.....######.....',
    '.......##.......',
    '.......##.......',
  ],
  'pod-trunk': [
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '.......##.......',
    '......####......',
    '......####......',
    '......####......',
    '.....######.....',
    '....#..##..#....',
    '...#...##...#...',
    '..###..##..###..',
  ],
};

function drawnTile(name) {
  if (!DRAWN_GAPS.has(name)) throw Error(`drawn tile ${name} is not on the approved gap allowlist`);
  const rows = DRAWN[name];
  if (!rows || rows.length !== TILE) throw Error(`drawn tile ${name} needs ${TILE} rows`);
  const out = { width: TILE, height: TILE, pixels: new Uint8Array(TILE * TILE * 4) };
  rows.forEach((row, y) => {
    if (row.length !== TILE) throw Error(`drawn tile ${name} row ${y} has ${row.length} cells`);
    for (let x = 0; x < TILE; x += 1) {
      const value = row[x] === '#' ? 0 : 255;
      const i = (y * TILE + x) * 4;
      out.pixels[i] = out.pixels[i + 1] = out.pixels[i + 2] = value;
      out.pixels[i + 3] = 255;
    }
  });
  return out;
}

// Shipping GID -> approved source. The role text is carried into the manifest so
// the map, TSX properties and art can be reviewed together. GID N is drawn from
// sheet frame N-1; these cells live in the existing 48-row sheet.
const SHIPPING_ART = {
  // Dormant west room (outside the first-beta bounds); kept habitat-styled so
  // the shipping sheet has no leftover second-style cells.
  1: { atlas: 1, role: 'west room solid wall' },
  7: { atlas: 2, role: 'west room tuft / wall ends' },
  8: { atlas: 0, role: 'west room floor' },
  15: { atlas: 60, role: 'west room bottom lip' },
  23: { atlas: 3, role: 'west room seed detail' },
  24: { atlas: 24, role: 'west room fern detail' },
  30: { atlas: 63, role: 'west room east wall' },
  32: { atlas: 63, role: 'west room west wall' },
  38: { atlas: 69, role: 'west room geode' },
  47: { atlas: 59, role: 'west room ledge' },
  63: { atlas: 68, role: 'west room short ledge' },
  // Sealed south-border device fixtures.
  527: { atlas: 30, role: 'fixture water' },
  528: { atlas: 25, role: 'fixture walkable water' },
  529: { atlas: 33, role: 'fixture walkable encounter' },
  530: { atlas: 27, role: 'fixture bank' },
  // Pinned first-beta GIDs.
  261: { atlas: 69, role: 'gate east jamb geode' },
  262: { atlas: 61, role: 'crystal outcrop top-right' },
  275: { atlas: 56, role: 'plaza pavers (safe walkable floor pin)' },
  545: { atlas: 56, role: 'lure box cell; pocket box sprite draws over it' },
  551: { atlas: 3, role: 'plant cell; pocket plot sprite draws over it' },
  // Huskfield Village: town block.
  600: { atlas: 18, role: 'canopy hedge border' },
  601: { atlas: 10, role: 'husk-house roof left' },
  602: { atlas: 11, role: 'husk-house gable' },
  603: { atlas: 12, role: 'husk-house roof right' },
  604: { atlas: 40, role: 'sprout-shop upper left' },
  605: { atlas: 41, role: 'sprout-shop awning' },
  606: { atlas: 42, role: 'sprout-shop upper right' },
  607: { atlas: 54, role: 'lamp top' },
  608: { atlas: 13, role: 'husk-house wall left' },
  609: { atlas: 14, role: 'husk-house door' },
  610: { atlas: 15, role: 'husk-house wall right' },
  611: { atlas: 0, role: 'quiet grove ground (safe walkable)' },
  612: { atlas: 43, role: 'sprout-shop lower left' },
  613: { atlas: 44, role: 'sprout-shop door' },
  614: { atlas: 45, role: 'sprout-shop lower right' },
  615: { atlas: 55, role: 'lamp base' },
  616: { atlas: 1, role: 'sprout-shop solid base' },
  617: { atlas: 1, role: 'sprout-shop solid base' },
  618: { atlas: 1, role: 'sprout-shop solid base' },
  619: { drawn: 'pod-crown', role: 'border pod tree crown' },
  620: { atlas: 8, role: 'village trail (safe walkable)' },
  621: { atlas: 2, role: 'trail tuft (safe detail)' },
  622: { atlas: 19, role: 'wild grove cap ground (encounter)' },
  623: { drawn: 'pod-trunk', role: 'border pod tree trunk' },
  624: { atlas: 3, role: 'crop patch sprouts (safe detail)' },
  625: { atlas: 38, role: 'sand route and rest clearing (safe walkable)' },
  626: { atlas: 75, role: 'crystal outcrop spire' },
  627: { atlas: 59, role: 'solid cave edge wall' },
  628: { atlas: 68, role: 'solid cave edge base-left' },
  629: { atlas: 60, role: 'solid cave edge base-right' },
  630: { atlas: 37, role: 'wild tracked sand (encounter)' },
  631: { atlas: 35, role: 'collection spiral landmark' },
};

function shippingTile(gid) {
  const entry = SHIPPING_ART[gid];
  if (!entry) throw Error(`shipping GID ${gid} has no Six Habitats source`);
  return entry.atlas !== undefined ? habitatTile(entry.atlas) : drawnTile(entry.drawn);
}

// Wild motifs belong exclusively to the wild GIDs below; safe walkable
// ground and blocking scenery keep their existing approved atlas sources.
if (!SHIPPING_ART[622].atlas && SHIPPING_ART[622].atlas !== 0) throw Error('missing GID 622 art');
if (SHIPPING_ART[622].atlas !== 19 || SHIPPING_ART[630].atlas !== 37) {
  throw Error('wild GIDs must keep the approved cap (19) and tracks (37) art');
}
if (SHIPPING_ART[611].atlas !== 0 || SHIPPING_ART[625].atlas !== 38) {
  throw Error('safe ground GIDs must keep the approved chalk (0) and sand (38) art');
}

function shippingSource(entry) {
  if (entry.atlas !== undefined) {
    return { source: `atlas:${entry.atlas}`, name: habitatName(entry.atlas) };
  }
  return { source: `drawn:${entry.drawn}`, name: entry.drawn };
}

// ---------------------------------------------------------------------------
// Shared Six Habitats library (GIDs 769..848 -> frames 768..847, atlas cells
// 0..79). The first-beta map keeps its existing GIDs 1..768; every approved
// atlas cell is also appended once with explicit movement/encounter roles so
// later areas share one sheet and one TSX. Blocked water carries `water`, wild
// ground carries `encounter`, dry routes are walkable safe ground, and solid
// shore/structures are blocked.
// ---------------------------------------------------------------------------
const LIBRARY_CATEGORY_FLAGS = {
  dry: { walkable: true, water: false, plantable: false, lure_box: false, encounter: false, spare: false },
  wild: { walkable: true, water: false, plantable: false, lure_box: false, encounter: true, spare: false },
  water: { walkable: false, water: true, plantable: false, lure_box: false, encounter: false, spare: false },
  shore: { walkable: false, water: false, plantable: false, lure_box: false, encounter: false, spare: false },
  solid: { walkable: false, water: false, plantable: false, lure_box: false, encounter: false, spare: false },
};
const LIBRARY_CATEGORY_TAGS = {
  dry: ['ground', 'walkable', 'dry'],
  wild: ['ground', 'walkable', 'encounter', 'wild', 'patch'],
  water: ['blocked', 'water', 'terrain', 'blocking'],
  shore: ['blocked', 'shore', 'terrain', 'blocking'],
  solid: ['blocked', 'solid', 'blocking'],
};
const HABITAT_LIBRARY_ROLES = [
  ['dry', 'quiet dry chalk ground', ['quiet']],
  ['solid', 'solid shade fill', ['structure']],
  ['dry', 'dry tuft decoration', ['decoration']],
  ['dry', 'dry seed decoration', ['decoration']],
  ['wild', 'wild crown brush patch', ['brush']],
  ['wild', 'wild tall wheat patch', ['grass']],
  ['solid', 'fence scenery', ['scenery', 'fence']],
  ['solid', 'sign scenery', ['scenery', 'sign']],
  ['dry', 'dry trail route', ['route']],
  ['dry', 'dry lane route', ['route']],
  ['solid', 'husk-house roof left', ['structure', 'building']],
  ['solid', 'husk-house gable', ['structure', 'building']],
  ['solid', 'husk-house roof right', ['structure', 'building']],
  ['solid', 'husk-house wall left', ['structure', 'building']],
  ['solid', 'husk-house door', ['structure', 'building', 'doorway']],
  ['solid', 'husk-house wall right', ['structure', 'building']],
  ['solid', 'husk pod scenery', ['scenery']],
  ['wild', 'wild moss patch', ['moss']],
  ['solid', 'canopy hedge border', ['scenery', 'border']],
  ['wild', 'wild grove cap patch', ['cap']],
  ['solid', 'giant dewcap cap top-left', ['structure', 'landmark']],
  ['solid', 'giant dewcap cap top-right', ['structure', 'landmark']],
  ['solid', 'giant dewcap cap bottom-left', ['structure', 'landmark']],
  ['solid', 'giant dewcap cap bottom-right', ['structure', 'landmark']],
  ['wild', 'wild fern patch', ['fern']],
  ['water', 'blocked water ripples', []],
  ['water', 'blocked water lily', ['lily']],
  ['shore', 'solid shore bank', []],
  ['shore', 'solid shore reed-bank', ['reeds']],
  ['shore', 'solid shore bend', []],
  ['water', 'blocked sea water', ['sea']],
  ['water', 'blocked sea sail left', ['sea', 'sail']],
  ['water', 'blocked sea sail right', ['sea', 'sail']],
  ['water', 'blocked surf water', ['sea', 'surf']],
  ['dry', 'dry walkable jetty route', ['route', 'landmark', 'jetty']],
  ['solid', 'collection spiral landmark', ['landmark', 'scenery']],
  ['dry', 'dry shell ground detail', ['decoration', 'shell']],
  ['wild', 'wild tracked sand route patch', ['route', 'tracks']],
  ['dry', 'dry sand route', ['route', 'sand']],
  ['wild', 'wild rush patch', ['rush']],
  ['solid', 'sprout-shop upper left', ['structure', 'building']],
  ['solid', 'sprout-shop awning', ['structure', 'building']],
  ['solid', 'sprout-shop upper right', ['structure', 'building']],
  ['solid', 'sprout-shop lower left', ['structure', 'building']],
  ['solid', 'sprout-shop door', ['structure', 'building', 'doorway']],
  ['solid', 'sprout-shop lower right', ['structure', 'building']],
  ['solid', 'flats top-left', ['structure', 'building']],
  ['solid', 'flats top-right', ['structure', 'building']],
  ['solid', 'flats bottom-left', ['structure', 'building']],
  ['solid', 'flats bottom-right', ['structure', 'building']],
  ['solid', 'glass tower top-left', ['structure', 'building']],
  ['solid', 'glass tower top-right', ['structure', 'building']],
  ['solid', 'glass tower bottom-left', ['structure', 'building']],
  ['solid', 'glass tower bottom-right', ['structure', 'building']],
  ['solid', 'lamp top', ['scenery', 'lamp']],
  ['solid', 'lamp base', ['scenery', 'lamp']],
  ['dry', 'dry paved route', ['route', 'paved']],
  ['dry', 'dry street route', ['route', 'paved']],
  ['wild', 'wild marked crossing paving patch', ['paved', 'crossing']],
  ['solid', 'solid cave edge ledge', ['cave', 'edge']],
  ['solid', 'solid cave edge lip', ['cave', 'edge']],
  ['solid', 'quartz outcrop scenery', ['scenery', 'outcrop']],
  ['solid', 'spar outcrop scenery', ['scenery', 'outcrop']],
  ['dry', 'dry cave grit floor', ['cave', 'floor']],
  ['wild', 'wild cave flecks floor patch', ['cave', 'floor']],
  ['solid', 'timber shaft left', ['structure', 'landmark']],
  ['solid', 'timber shaft right', ['structure', 'landmark']],
  ['solid', 'lantern scenery', ['scenery', 'lantern']],
  ['solid', 'solid cave short-ledge', ['cave', 'edge']],
  ['solid', 'geode outcrop scenery', ['scenery', 'outcrop']],
  ['wild', 'wild fossil bone-bed patch', ['fossil', 'patch']],
  ['solid', 'ammonite landmark top-left', ['landmark', 'fossil']],
  ['solid', 'ammonite landmark top-right', ['landmark', 'fossil']],
  ['solid', 'ammonite landmark bottom-left', ['landmark', 'fossil']],
  ['solid', 'ammonite landmark bottom-right', ['landmark', 'fossil']],
  ['solid', 'spire outcrop scenery', ['scenery', 'outcrop']],
  ['solid', 'ribs fossil arch wall', ['scenery', 'fossil']],
  ['water', 'blocked lake water', ['lake']],
  ['water', 'blocked spring water', ['spring']],
  ['wild', 'wild shallow tidal pool patch', ['pool', 'tidal']],
];
if (HABITAT_LIBRARY_ROLES.length !== LIBRARY_CELL_COUNT) {
  throw Error(`Six Habitats library must define all ${LIBRARY_CELL_COUNT} approved atlas cells`);
}
const habitatLibrary = HABITAT_LIBRARY_ROLES.map(([category, role, extra], id) => {
  if (!LIBRARY_CATEGORY_FLAGS[category]) throw Error(`unknown library role category ${category}`);
  const flags = LIBRARY_CATEGORY_FLAGS[category];
  const name = habitatName(id);
  const tags = [...new Set([...LIBRARY_CATEGORY_TAGS[category], ...extra])];
  return {
    gid: LIBRARY_FIRST_GID + id,
    cell: id,
    name,
    key: `habitat.${name}`,
    role,
    category,
    tags,
    ...flags,
  };
});
if (new Set(habitatLibrary.map((entry) => entry.key)).size !== habitatLibrary.length) {
  throw Error('Six Habitats library keys must be unique');
}
if (new Set(habitatLibrary.map((entry) => entry.gid)).size !== habitatLibrary.length ||
    habitatLibrary[0].gid !== LIBRARY_FIRST_GID ||
    habitatLibrary.at(-1).gid !== LIBRARY_LAST_GID) {
  throw Error('Six Habitats library GID range drifted');
}

function libraryTile(id) {
  if (!Number.isInteger(id) || id < 0 || id >= LIBRARY_CELL_COUNT) {
    throw Error(`Six Habitats library cell ${id} is outside the approved atlas`);
  }
  return habitatTile(id);
}

// TSX property names follow the native Tools schema (note `lureBox`). Every
// library GID states all six booleans explicitly; special interaction props
// stay false because only the pinned first-area props carry those behaviors.
const TSX_PROPERTY_NAMES = [
  ['walkable', 'walkable'],
  ['water', 'water'],
  ['plantable', 'plantable'],
  ['lure_box', 'lureBox'],
  ['encounter', 'encounter'],
  ['spare', 'spare'],
];
function libraryTsx(entry) {
  const props = TSX_PROPERTY_NAMES.map(([field, xmlName]) =>
    `<property name="${xmlName}" type="bool" value="${entry[field] ? 'true' : 'false'}"/>`).join('');
  return `<tile id="${entry.gid - 1}"><properties>${props}</properties></tile>`;
}

// ---------------------------------------------------------------------------
// Flatten every authored ground/object combination to one GID.
// Reserved pins are assigned by meaning; all other combos take fresh IDs.
// ---------------------------------------------------------------------------
const cells = [];
const combos = new Map();
for (let v = 0; v < AREA.height; v += 1) {
  for (let u = 0; u < AREA.width; u += 1) {
    if (u === VOID_CELL.x && v === VOID_CELL.y) {
      cells.push({ u, v, gid: 0, ground: null, object: null, walkable: false, wild: false });
      continue;
    }
    if (u === BOARDING_CELL.x && v === BOARDING_CELL.y) {
      // The boarding mark replaces the old solid border cell with the shared
      // dry jetty library GID; no authored ground/object combo leaks into it.
      cells.push({ u, v, gid: BOARDING_GID, ground: null, object: null, walkable: true, wild: false });
      continue;
    }
    const combo = { ground: ground[v][u], object: object[v][u], walkable: walk[v][u], wild: wild[v][u] };
    const key = `${combo.ground}:${combo.object ?? -1}:${combo.walkable ? 1 : 0}:${combo.wild ? 1 : 0}`;
    if (!combos.has(key)) combos.set(key, { ...combo, cells: [] });
    combos.get(key).cells.push([u, v]);
    cells.push({ u, v, key, gid: null, ...combo });
  }
}
const comboKey = (v, u) =>
  `${ground[v][u]}:${object[v][u] ?? -1}:${walk[v][u] ? 1 : 0}:${wild[v][u] ? 1 : 0}`;
// Wild grove/tracks reuse the existing grove-cap (622) and route-tracks (630)
// GIDs so their art meanings stay stable while their TSX mask becomes
// encounter-only on wild ground. Safe cells keep their existing GIDs.
const WILD_GROVE_CELL = { x: 10, y: 4 };
const WILD_TRACK_CELL = { x: 8, y: 9 };
const reservedByKey = new Map([
  [comboKey(pinned.start[1], pinned.start[0]), PINNED.floor],
  [comboKey(pinned.rest[1], pinned.rest[0]), PINNED.rest],
  [comboKey(2, 1), PINNED.box],
  [comboKey(2, 6), PINNED.plant],
  [comboKey(7, 3), PINNED.westWall],
  [comboKey(7, 5), PINNED.eastWall],
  [comboKey(WILD_GROVE_CELL.y, WILD_GROVE_CELL.x), 622],
  [comboKey(WILD_TRACK_CELL.y, WILD_TRACK_CELL.x), 630],
]);
const usedGidsDupCheck = new Set();
for (const [key, gid] of reservedByKey) {
  if (!combos.has(key)) throw Error(`reserved combo ${key} is not authored`);
  if (usedGidsDupCheck.has(gid)) throw Error(`reserved GID ${gid} assigned twice`);
  usedGidsDupCheck.add(gid);
  combos.get(key).gid = gid;
}
const usedGids = new Set(reservedByKey.values());
let nextGid = 600;
for (const [key, combo] of combos) {
  if (combo.gid !== undefined) continue;
  while (usedGids.has(nextGid)) nextGid += 1;
  if (nextGid >= LIBRARY_FIRST_GID) {
    throw Error(`no first-area sheet cells left before library GID ${LIBRARY_FIRST_GID} at combo ${key}`);
  }
  combo.gid = nextGid;
  usedGids.add(nextGid);
  nextGid += 1;
}
for (const cell of cells) {
  if (cell.gid === 0 || cell.gid === BOARDING_GID) continue;
  cell.gid = combos.get(cell.key).gid;
}
const byGid = new Map([...combos.values()].map((combo) => [combo.gid, combo]));
const groveCombo = byGid.get(622);
const trackCombo = byGid.get(630);
if (!groveCombo?.wild || groveCombo.ground !== 0 || groveCombo.object !== 47 ||
    groveCombo.walkable !== true || groveCombo.cells.length !== 9) {
  throw Error('GID 622 must stay the nine-cell wild grove cap combo');
}
if (!trackCombo?.wild || trackCombo.ground !== 191 || trackCombo.object !== 47 ||
    trackCombo.walkable !== true || trackCombo.cells.length !== 2) {
  throw Error('GID 630 must stay the two-cell wild tracked sand combo');
}
for (const [gid, combo] of byGid) {
  if (combo.wild && ![622, 630].includes(gid)) throw Error(`unexpected wild combo GID ${gid}`);
  if (combo.wild && !combo.walkable) throw Error(`wild combo GID ${gid} is not walkable`);
}

// ---------------------------------------------------------------------------
// Shipping sheet mutations: copy the base sheet, then install the approved
// Six Habitats cells for every GID the shipping map draws. Comparison sheets
// keep the light-shadow fresh composition for the authored area.
// ---------------------------------------------------------------------------
const mapPath = path.join(ROOT, 'maps/world_map.json');
const world = JSON.parse(fs.readFileSync(mapPath, 'utf8'));
const decodedBaseSheet = decodePng(fs.readFileSync(path.join(ROOT, 'images/tiles.png')));
const legacyHeight = LEGACY_SHEET_ROWS * TILE;
const librarySheetHeight = SHEET_ROWS * TILE;
if (decodedBaseSheet.width !== COLUMNS * TILE ||
    ![legacyHeight, librarySheetHeight].includes(decodedBaseSheet.height)) {
  throw Error(`images/tiles.png must be ${COLUMNS * TILE}x${legacyHeight} (legacy) or ${COLUMNS * TILE}x${librarySheetHeight} (library)`);
}
const baseSheet = decodedBaseSheet.height === librarySheetHeight
  ? decodedBaseSheet
  : (() => {
      const expanded = {
        width: decodedBaseSheet.width,
        height: librarySheetHeight,
        pixels: new Uint8Array(decodedBaseSheet.width * librarySheetHeight * 4).fill(255),
      };
      expanded.pixels.set(decodedBaseSheet.pixels, 0);
      return expanded;
    })();
const isLibraryGid = (gid) => gid >= LIBRARY_FIRST_GID && gid <= LIBRARY_LAST_GID;
const mapGids = new Set();
for (const row of world.tiles) {
  for (const gid of row) if (gid && !isLibraryGid(gid)) mapGids.add(gid);
}
for (const gid of mapGids) {
  if (!SHIPPING_ART[gid]) throw Error(`shipping map GID ${gid} has no Six Habitats mapping`);
}
for (const gid of Object.keys(SHIPPING_ART).map(Number)) {
  if (!mapGids.has(gid)) throw Error(`Six Habitats mapping GID ${gid} is unused by the shipping map`);
}

function blitTile(sheet, gid, cell) {
  const index = gid - 1;
  const cx = (index % COLUMNS) * TILE, cy = Math.floor(index / COLUMNS) * TILE;
  for (let y = 0; y < TILE; y += 1) {
    for (let x = 0; x < TILE; x += 1) {
      const si = (y * TILE + x) * 4;
      const di = ((cy + y) * sheet.width + cx + x) * 4;
      sheet.pixels.set(cell.pixels.subarray(si, si + 4), di);
    }
  }
}

const shippingSheet = (() => {
  const sheet = { width: baseSheet.width, height: baseSheet.height, pixels: baseSheet.pixels.slice() };
  for (const gid of mapGids) blitTile(sheet, gid, shippingTile(gid));
  // Always install the approved atlas library so starter regeneration retains
  // GIDs 769..848 even when the existing sheet was a legacy 48-row source.
  for (const entry of habitatLibrary) blitTile(sheet, entry.gid, libraryTile(entry.cell));
  return sheet;
})();

const sheetCache = new Map();
function candidateSheet(direction) {
  if (sheetCache.has(direction)) return sheetCache.get(direction);
  const sheet = { width: shippingSheet.width, height: shippingSheet.height, pixels: shippingSheet.pixels.slice() };
  for (const [gid, combo] of byGid) blitTile(sheet, gid, composeCell(direction, combo.ground, combo.object));
  // Every other cell copies the shipping base, including the shared library.
  sheetCache.set(direction, sheet);
  return sheet;
}

// ---------------------------------------------------------------------------
// TSX: keep every unrelated property entry, replace the authored set.
// ---------------------------------------------------------------------------
const authoredProps = new Map();
for (const [gid, combo] of byGid) {
  const props = [];
  props.push(`<property name="walkable" type="bool" value="${combo.walkable ? 'true' : 'false'}"/>`);
  if (combo.walkable && combo.wild) props.push('<property name="encounter" type="bool" value="true"/>');
  if (combo.wild && !combo.walkable) throw Error(`wild combo GID ${gid} must be walkable`);
  if (gid === PINNED.box) props.push('<property name="spare" type="bool" value="true"/>');
  if (gid === PINNED.plant) props.push('<property name="plantable" type="bool" value="true"/>');
  authoredProps.set(gid, `<tile id="${gid - 1}"><properties>${props.join('')}</properties></tile>`);
}
if (!authoredProps.get(PINNED.floor)?.includes('walkable" type="bool" value="true"')) {
  throw Error('pinned floor must be walkable');
}
if (!authoredProps.get(PINNED.box)?.includes('spare')) throw Error('pinned box lost spare');
if (!authoredProps.get(PINNED.plant)?.includes('plantable')) throw Error('pinned plant lost plantable');

let tsx = fs.readFileSync(path.join(ROOT, 'maps/tiles.tsx'), 'utf8');
tsx = tsx.replace(/(<tileset[^>]*\btilecount=")\d+("[^>]*>)/, `$1${SHEET_CELLS}$2`);
tsx = tsx.replace(
  /(<image source="\.\.\/images\/tiles\.png" width=")\d+(" height=")\d+("\/>)/,
  `$1${COLUMNS * TILE}$2${SHEET_ROWS * TILE}$3`,
);
for (const gid of [...authoredProps.keys(), ...habitatLibrary.map((entry) => entry.gid)]) {
  tsx = tsx.replace(new RegExp(`\\s*<tile id="${gid - 1}">[\\s\\S]*?<\\/tile>`, 'g'), '');
}
const authoredXml = [...authoredProps.entries()]
  .sort((a, b) => a[0] - b[0])
  .map(([, xml]) => ` ${xml}`)
  .join('\n');
const libraryXml = habitatLibrary
  .map((entry) => ` ${libraryTsx(entry)}`)
  .join('\n');
tsx = tsx.replace(/(\s*<\/tileset>\s*)$/, `\n${authoredXml}\n${libraryXml}\n</tileset>\n`);
if (!tsx.includes(`tilecount="${SHEET_CELLS}"`) ||
    !tsx.includes(`height="${SHEET_ROWS * TILE}"`)) {
  throw Error('maps/tiles.tsx did not accept the extended tilecount/height');
}
fs.writeFileSync(path.join(ROOT, 'maps/tiles.tsx'), tsx);

// ---------------------------------------------------------------------------
// World map: replace only the 16x12 authored area; preserve every other cell,
// NPC, script and metadata field.
// ---------------------------------------------------------------------------
for (const cell of cells) {
  world.tiles[AREA.y + cell.v][AREA.x + cell.u] = cell.gid;
}
fs.writeFileSync(mapPath, `${JSON.stringify(world, null, 2)}\n`);

// ---------------------------------------------------------------------------
// Review exports: one sheet per direction plus native crops. Views blit the
// generated sheet so the previews show the cells the firmware actually draws.
// ---------------------------------------------------------------------------
fs.mkdirSync(OUT, { recursive: true });
const player = decodePng(fs.readFileSync(path.join(ROOT, 'images/Playerchibi_16x16.png')));
const downFrame = { width: 16, height: 16, pixels: new Uint8Array(16 * 16 * 4) };
for (let y = 0; y < 16; y += 1) {
  const si = ((16 + y) * player.width) * 4;
  downFrame.pixels.set(player.pixels.subarray(si, si + 16 * 4), y * 16 * 4);
}

function worldImage(sheet) {
  const image = { width: AREA.width * TILE, height: AREA.height * TILE, pixels: new Uint8Array(AREA.width * TILE * AREA.height * TILE * 4).fill(255) };
  for (const cell of cells) {
    if (!cell.gid) continue;
    const index = cell.gid - 1;
    const sx0 = (index % COLUMNS) * TILE, sy0 = Math.floor(index / COLUMNS) * TILE;
    for (let y = 0; y < TILE; y += 1) {
      for (let x = 0; x < TILE; x += 1) {
        const si = ((sy0 + y) * sheet.width + sx0 + x) * 4;
        const di = ((cell.v * TILE + y) * image.width + cell.u * TILE + x) * 4;
        image.pixels.set(sheet.pixels.subarray(si, si + 4), di);
      }
    }
  }
  return image;
}
function cropView(world, playerX, playerY) {
  const cameraX = playerX * TILE - 56;
  const cameraY = playerY * TILE - 24;
  const out = { width: 128, height: 64, pixels: new Uint8Array(128 * 64 * 4).fill(255) };
  for (let y = 0; y < 64; y += 1) {
    for (let x = 0; x < 128; x += 1) {
      const sx = x + cameraX, sy = y + cameraY;
      if (sx < 0 || sy < 0 || sx >= world.width || sy >= world.height) continue;
      const si = (sy * world.width + sx) * 4;
      const di = (y * 128 + x) * 4;
      out.pixels.set(world.pixels.subarray(si, si + 4), di);
    }
  }
  for (let y = 0; y < 16; y += 1) {
    for (let x = 0; x < 16; x += 1) {
      const si = (y * 16 + x) * 4;
      if (downFrame.pixels[si + 3] < 128) continue;
      const di = ((24 + y) * 128 + 56 + x) * 4;
      const black = 77 * downFrame.pixels[si] + 150 * downFrame.pixels[si + 1] + 29 * downFrame.pixels[si + 2] < 32768;
      out.pixels[di] = out.pixels[di + 1] = out.pixels[di + 2] = black ? 0 : 255;
      out.pixels[di + 3] = 255;
    }
  }
  return out;
}
// Native 128x64 fixture for the shared library: dry sand/trail routes reach a
// walkable dry jetty (GID 803, atlas cell 34) over blocked water, and a safe
// neighbour reaches the marked tidal pool patch (GID 848, atlas cell 79).
const LIBRARY_FIXTURE = {
  columns: 8,
  rows: 4,
  tiles: [
    [777, 777, 796, 799, 799, 799, 799, 802], // trail, solid shore, blocked sea/surf
    [777, 807, 803, 803, 803, 803, 803, 799], // sand landing + dry jetty over water
    [777, 807, 848, 799, 799, 799, 799, 797], // reachable wild tidal pool patch
    [796, 796, 797, 796, 796, 796, 796, 797], // solid shore border
  ],
  start: { x: 0, y: 0 },
  jettyGid: 803,
  tidalGid: 848,
};
const fixtureLibrary = new Map(habitatLibrary.map((entry) => [entry.gid, entry]));
const fixtureRole = (x, y) => {
  const gid = LIBRARY_FIXTURE.tiles[y]?.[x];
  const entry = fixtureLibrary.get(gid);
  if (!entry) throw Error(`library fixture cell (${x},${y}) GID ${gid} is not a library GID`);
  return entry;
};
function fixtureBfs(allowWild) {
  const seen = new Set([`${LIBRARY_FIXTURE.start.x},${LIBRARY_FIXTURE.start.y}`]);
  const queue = [[LIBRARY_FIXTURE.start.x, LIBRARY_FIXTURE.start.y]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx, ny = y + dy;
      if (nx < 0 || ny < 0 || nx >= LIBRARY_FIXTURE.columns || ny >= LIBRARY_FIXTURE.rows) continue;
      const key = `${nx},${ny}`;
      if (seen.has(key)) continue;
      const entry = fixtureRole(nx, ny);
      if (!entry.walkable || (!allowWild && entry.encounter)) continue;
      seen.add(key);
      queue.push([nx, ny]);
    }
  }
  return seen;
}
const fixtureStartRole = fixtureRole(LIBRARY_FIXTURE.start.x, LIBRARY_FIXTURE.start.y);
if (!fixtureStartRole.walkable || fixtureStartRole.encounter) {
  throw Error('library fixture start must be safe dry ground');
}
let fixtureWalkable = 0;
let fixtureWild = 0;
let fixtureSafe = 0;
let fixtureTidalKey = null;
for (let y = 0; y < LIBRARY_FIXTURE.rows; y += 1) {
  for (let x = 0; x < LIBRARY_FIXTURE.columns; x += 1) {
    const entry = fixtureRole(x, y);
    if (LIBRARY_FIXTURE.tiles[y][x] === LIBRARY_FIXTURE.tidalGid) {
      fixtureTidalKey = `${x},${y}`;
      if (!entry.walkable || !entry.encounter) {
        throw Error('library fixture tidal patch must be wild walkable ground');
      }
    }
    if (!entry.walkable) continue;
    fixtureWalkable += 1;
    if (entry.encounter) fixtureWild += 1;
    else fixtureSafe += 1;
  }
}
const fixtureWalkableReach = fixtureBfs(true);
const fixtureSafeReach = fixtureBfs(false);
const fixtureJettyReach = [...fixtureWalkableReach].some((key) => {
  const [x, y] = key.split(',').map(Number);
  return LIBRARY_FIXTURE.tiles[y][x] === LIBRARY_FIXTURE.jettyGid;
});
const fixtureTidalApproach = fixtureTidalKey !== null && [...fixtureSafeReach].some((key) => {
  const [x, y] = key.split(',').map(Number);
  return [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) => `${x + dx},${y + dy}` === fixtureTidalKey);
});
if (!fixtureJettyReach || fixtureTidalKey === null ||
    !fixtureWalkableReach.has(fixtureTidalKey) ||
    fixtureSafeReach.has(fixtureTidalKey) || !fixtureTidalApproach) {
  throw Error('library fixture must reach dry jetty and tidal patch safely');
}
function libraryFixtureImage(sheet) {
  const width = LIBRARY_FIXTURE.columns * TILE;
  const height = LIBRARY_FIXTURE.rows * TILE;
  const out = { width, height, pixels: new Uint8Array(width * height * 4).fill(255) };
  for (let ty = 0; ty < LIBRARY_FIXTURE.rows; ty += 1) {
    for (let tx = 0; tx < LIBRARY_FIXTURE.columns; tx += 1) {
      const gid = LIBRARY_FIXTURE.tiles[ty][tx];
      if (!gid) continue;
      const index = gid - 1;
      const sx0 = (index % COLUMNS) * TILE, sy0 = Math.floor(index / COLUMNS) * TILE;
      for (let y = 0; y < TILE; y += 1) {
        for (let x = 0; x < TILE; x += 1) {
          const si = ((sy0 + y) * sheet.width + sx0 + x) * 4;
          const di = ((ty * TILE + y) * width + tx * TILE + x) * 4;
          out.pixels.set(sheet.pixels.subarray(si, si + 4), di);
        }
      }
    }
  }
  return out;
}
const libraryFixtureManifest = {
  name: 'habitat-library-fixture',
  description: '128x64 native fixture using shared library GIDs: dry sand/trail routes reach a walkable dry jetty over blocked water and a safely approached wild tidal pool patch.',
  file: 'docs/assets/overworld-fresh/starter-area/habitat-fixture.png',
  map: 'docs/assets/overworld-fresh/starter-area/habitat-fixture.json',
  size: [LIBRARY_FIXTURE.columns * TILE, LIBRARY_FIXTURE.rows * TILE],
  columns: LIBRARY_FIXTURE.columns,
  rows: LIBRARY_FIXTURE.rows,
  tiles: LIBRARY_FIXTURE.tiles,
  start: LIBRARY_FIXTURE.start,
  jettyGid: LIBRARY_FIXTURE.jettyGid,
  tidalGid: LIBRARY_FIXTURE.tidalGid,
  walkableCells: fixtureWalkable,
  wildCells: fixtureWild,
  safeCells: fixtureSafe,
};

const wildPositions = [...wildCells]
  .map((key) => key.split(',').map(Number))
  .map(([u, v]) => ({ x: AREA.x + u, y: AREA.y + v }))
  .sort((a, b) => a.y - b.y || a.x - b.x);
const views = [
  { name: 'town', x: start.x, y: start.y },
  { name: 'grove', x: 11, y: 5 },
  // Route preview stands on safe bypass row 8 so both wild track cells
  // (16,9)/(17,9) and the safe row above are visible without the player
  // covering the tracked-sand motif.
  { name: 'route', x: 8, y: 8 },
  { name: 'collection', x: 11, y: 4 },
];
const manifest = {
  reviewOnly: false,
  description: 'First-beta starter town, first route and collection area on the owner-approved Six Habitats art: 94 walkable cells (93 first-area plus the safe jetty boarding mark at (20,10)) with 11 marked wild encounter cells (grove cap x18-20/y4-6, tracked sand (16,9)/(17,9)) and 82 connected safe player positions. Noir and etched sheets keep the light-shadow fresh composition for comparison.',
  artSource: 'docs/assets/habitat-tiles/atlas.png',
  artSha256: HABITAT_SHA256,
  area: { x: AREA.x, y: AREA.y, width: AREA.width, height: AREA.height },
  treatment: TREATMENT,
  shippingDirection: SHIPPING_DIRECTION,
  directions: DIRECTIONS,
  columns: COLUMNS,
  sheet: [COLUMNS * TILE, SHEET_ROWS * TILE],
  pinnedGids: PINNED,
  walkableCells: walkable.size,
  wildCells: wildCells.size,
  safeCells: walkable.size - wildCells.size,
  safePlayerCells: safeSeen.size,
  boarding: { x: AREA.x + BOARDING_CELL.x, y: AREA.y + BOARDING_CELL.y, gid: BOARDING_GID },
  wildPositions,
  guide: { x: AREA.x + GUIDE_CELL.x, y: AREA.y + GUIDE_CELL.y },
  start: { x: AREA.x + start.x, y: AREA.y + start.y },
  zones: [1, 2, 33, 34, 65, 66],
  layout: {
    walk: walkRows.map((row) => [...row].map((c) => (c === '1' ? 1 : 0))),
    wild: wildRows.map((row) => [...row].map((c) => (c === '1' ? 1 : 0))),
    ground,
    objects: object,
  },
  combos: [...byGid.entries()].sort((a, b) => a[0] - b[0]).map(([gid, combo]) => ({
    gid, ground: combo.ground, object: combo.object, walkable: combo.walkable,
    wild: combo.wild, encounter: combo.wild, cells: combo.cells,
  })),
  habitatMapping: [...mapGids].sort((a, b) => a - b).map((gid) => ({
    gid, role: SHIPPING_ART[gid].role, ...shippingSource(SHIPPING_ART[gid]),
  })),
  habitatLibrary: {
    firstGid: LIBRARY_FIRST_GID,
    lastGid: LIBRARY_LAST_GID,
    firstFrame: LIBRARY_FIRST_GID - 1,
    lastFrame: LIBRARY_LAST_GID - 1,
    atlasCells: LIBRARY_CELL_COUNT,
    entries: habitatLibrary,
  },
  libraryFixture: libraryFixtureManifest,
  // The only allowed hand-drawn gap: the 1x2 pod tree pair for the border
  // columns (atlas has crown/husk cells but no ready 1x2 pair). Every other
  // shipping GID maps to an approved Six Habitats atlas cell.
  drawnGaps: [...DRAWN_GAPS].sort().map((name) => ({
    name,
    gids: [...mapGids].filter((gid) => SHIPPING_ART[gid].drawn === name).sort((a, b) => a - b),
  })),
  views,
};
for (const direction of DIRECTIONS) {
  const dirOut = path.join(OUT, direction);
  fs.mkdirSync(dirOut, { recursive: true });
  const sheet = direction === SHIPPING_DIRECTION ? shippingSheet : candidateSheet(direction);
  fs.writeFileSync(path.join(dirOut, 'tiles.png'), encodePng(sheet));
  const image = worldImage(sheet);
  fs.writeFileSync(path.join(dirOut, 'world.png'), encodePng(image));
  const viewDir = path.join(dirOut, 'views');
  fs.mkdirSync(viewDir, { recursive: true });
  for (const view of views) {
    fs.writeFileSync(path.join(viewDir, `${view.name}.png`), encodePng(cropView(image, view.x, view.y)));
  }
}
const shipping = shippingSheet;
fs.writeFileSync(path.join(ROOT, 'images/tiles.png'), encodePng(shipping));
fs.writeFileSync(path.join(ROOT, 'images/tiles_16x16.png'), encodePng(shipping));
fs.writeFileSync(path.join(OUT, 'habitat-fixture.png'), encodePng(libraryFixtureImage(shipping)));
fs.writeFileSync(path.join(OUT, 'habitat-fixture.json'), `${JSON.stringify({
  description: libraryFixtureManifest.description,
  tile: TILE,
  columns: LIBRARY_FIXTURE.columns,
  rows: LIBRARY_FIXTURE.rows,
  size: libraryFixtureManifest.size,
  tiles: LIBRARY_FIXTURE.tiles,
  start: LIBRARY_FIXTURE.start,
  jettyGid: LIBRARY_FIXTURE.jettyGid,
  tidalGid: LIBRARY_FIXTURE.tidalGid,
  walkableCells: fixtureWalkable,
  wildCells: fixtureWild,
  safeCells: fixtureSafe,
}, null, 2)}\n`);

// Editor-only sheet: the desktop canvas and palette index tiles by map GID,
// while firmware draws GID N as frame N-1. Put one blank frame at index 0 so
// editor index N shows the GID N art and painting index N writes GID N. The FX
// sheet stays unchanged and canonical.
const editorRows = Math.ceil((SHEET_CELLS + 1) / COLUMNS);
const editor = {
  width: COLUMNS * TILE,
  height: editorRows * TILE,
  pixels: new Uint8Array(COLUMNS * TILE * editorRows * TILE * 4).fill(255),
};
for (let frame = 0; frame < SHEET_CELLS; frame += 1) {
  for (let y = 0; y < TILE; y += 1) {
    for (let x = 0; x < TILE; x += 1) {
      const si = ((Math.floor(frame / COLUMNS) * TILE + y) * shipping.width +
        (frame % COLUMNS) * TILE + x) * 4;
      const di = ((Math.floor((frame + 1) / COLUMNS) * TILE + y) * editor.width +
        ((frame + 1) % COLUMNS) * TILE + x) * 4;
      editor.pixels.set(shipping.pixels.subarray(si, si + 4), di);
    }
  }
}
fs.writeFileSync(path.join(ROOT, 'images/tiles-editor.png'), encodePng(editor));
const projectPath = path.join(ROOT, 'cgfx-project.json');
const project = JSON.parse(fs.readFileSync(projectPath, 'utf8'));
project.map_tileset_png = 'images/tiles-editor.png';
fs.writeFileSync(projectPath, `${JSON.stringify(project, null, 2)}\n`);
manifest.editorSheet = 'images/tiles-editor.png';
manifest.editorSheetSize = [COLUMNS * TILE, editorRows * TILE];
manifest.editorIndexing = 'editor index N displays and writes shipping GID N art; frame 0 is blank';
fs.writeFileSync(path.join(OUT, 'manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`);
console.log(`PASS: ${walkable.size} walkable cells (${wildCells.size} wild, ${safeSeen.size} connected safe player positions), boarding GID ${BOARDING_GID} at (${AREA.x + BOARDING_CELL.x},${AREA.y + BOARDING_CELL.y}), ${byGid.size} combos, ${mapGids.size} mapped GIDs; habitat library GIDs ${LIBRARY_FIRST_GID}-${LIBRARY_LAST_GID} (${habitatLibrary.length} atlas cells); fixture ${fixtureWalkable} walkable/${fixtureWild} wild; shipping rounded = Six Habitats; sheets ${DIRECTIONS.join('/')} + editor`);

// Native authoring validation for the first-beta content contract
// (CreatureGathererFX-jp8.11.2). Proves the contract is complete, uses valid
// ids/limits, that the authored area is connected and returnable over the
// GENERATED collision, and that the roster/tables/evolution/labels agree with
// the canonical authored data. Run `make gen` first so fxdata/generated/
// raw_map.bin reflects the current maps/world_map.json.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const readText = (rel) => fs.readFileSync(path.join(ROOT, rel), 'utf8');
const readJson = (rel) => JSON.parse(readText(rel));

// ---------------------------------------------------------------------------
// Minimal, documented TOML reader for the contract's authored subset:
// `# comments`, bare keys, `[table]` / `[[array.of.tables]]` headers, and
// string / integer / boolean / array-of-int / array-of-string values. Enough
// for data/beta-area.toml and data/battle-presets.toml, and small on purpose:
// the shipped data must stay inside this subset.
// ---------------------------------------------------------------------------
function stripTomlComment(line) {
  let out = '';
  let inString = false;
  for (const ch of line) {
    if (ch === '"') inString = !inString;
    if (ch === '#' && !inString) break;
    out += ch;
  }
  return out;
}

function splitTopLevel(text) {
  const parts = [];
  let depth = 0;
  let inString = false;
  let current = '';
  for (const ch of text) {
    if (ch === '"') inString = !inString;
    if (ch === '[' || ch === '{') depth += 1;
    if (ch === ']' || ch === '}') depth -= 1;
    if (ch === ',' && depth === 0 && !inString) {
      parts.push(current);
      current = '';
      continue;
    }
    current += ch;
  }
  if (current.trim() !== '') parts.push(current);
  return parts;
}

function parseTomlScalar(raw) {
  const value = raw.trim();
  if (value.startsWith('"') && value.endsWith('"')) return value.slice(1, -1);
  if (value === 'true') return true;
  if (value === 'false') return false;
  if (value.startsWith('[') && value.endsWith(']')) {
    const inner = value.slice(1, -1).trim();
    return inner === '' ? [] : splitTopLevel(inner).map(parseTomlScalar);
  }
  if (/^-?\d+$/.test(value)) return Number(value);
  throw new Error(`beta-area contract: unsupported TOML value ${raw}`);
}

function descendInto(node, segment) {
  const target = Array.isArray(node) ? node[node.length - 1] : node;
  if (target[segment] === undefined) target[segment] = {};
  return target[segment];
}

function parseToml(text) {
  const root = {};
  let current = root;
  for (const rawLine of text.split(/\r?\n/)) {
    const line = stripTomlComment(rawLine).trim();
    if (line === '') continue;
    let header = line.match(/^\[\[(.+)\]\]$/);
    if (header) {
      const segments = header[1].split('.').map((s) => s.trim());
      let node = root;
      for (let i = 0; i < segments.length - 1; i += 1) node = descendInto(node, segments[i]);
      if (Array.isArray(node)) node = node[node.length - 1];
      const key = segments[segments.length - 1];
      if (!Array.isArray(node[key])) node[key] = [];
      current = {};
      node[key].push(current);
      continue;
    }
    header = line.match(/^\[(.+)\]$/);
    if (header) {
      const segments = header[1].split('.').map((s) => s.trim());
      let node = root;
      for (const segment of segments) node = descendInto(node, segment);
      current = node;
      continue;
    }
    const eq = line.indexOf('=');
    assert.ok(eq > 0, `beta-area contract: malformed TOML line ${JSON.stringify(rawLine)}`);
    current[line.slice(0, eq).trim()] = parseTomlScalar(line.slice(eq + 1));
  }
  return root;
}

// ---------------------------------------------------------------------------
// Canonical authored data.
// ---------------------------------------------------------------------------
const contract = parseToml(readText('data/beta-area.toml'));
const bayContract = parseToml(readText('data/areas/shellstone-bay.toml'));
const huskfieldContract = parseToml(readText('data/areas/huskfield-village.toml'));
const dewcapContract = parseToml(readText('data/areas/dewcap-grove.toml'));
const marketCityContract = parseToml(readText('data/areas/market-city.toml'));
const crystalContract = parseToml(readText('data/areas/crystal-cavern.toml'));
const fossilContract = parseToml(readText('data/areas/fossil-grotto.toml'));
const area = contract.area;
const encounters = contract.encounters;
const starter = contract.starter;
const boss = contract.boss;
const labels = contract.labels.creature;
const edges = contract.evolution.edge;

const creatures = readJson('data/json/creatures.json');
const strings = readText('data/text/strings.txt');
const worldMap = readJson('maps/world_map.json');

const creaturesById = new Map(creatures.map((c) => [c.id, c]));
// Authored attack types are the five folded duel types (wind folds to water,
// lightning to fire and elder to spirit at generation time).
const DUEL_TYPES = new Set(['spirit', 'water', 'earth', 'fire', 'plant']);

function battlePresets() {
  return parseToml(readText('data/battle-presets.toml')).preset;
}

// Generated collision: property words are tileId in the low 10 bits and six
// property bits above bit 10; walkable is property bit 0 (TileProps.hpp).
const GID_MASK = 0x03ff;
const PROP_SHIFT = 10;
const PROP_WALKABLE = 1;
function tileIdOf(word) {
  return word & GID_MASK;
}
function isWalkableWord(word) {
  return tileIdOf(word) !== 0 && (((word >> PROP_SHIFT) & 0x3f) & PROP_WALKABLE) !== 0;
}

function loadGeneratedCollision() {
  const file = path.join(ROOT, 'fxdata/generated/raw_map.bin');
  if (!fs.existsSync(file)) {
    throw new Error('stale/missing generated collision: run `make gen` before `node --test tools/tests/beta-area_test.mjs`');
  }
  const buffer = fs.readFileSync(file);
  assert.equal(buffer.length, 256 * 256 * 2, 'raw_map.bin must be 256x256 property words');
  const word = (x, y) => buffer.readUInt16LE((y * 256 + x) * 2);
  // Staleness gate: every authored cell in the bounded area must already be
  // regenerated, otherwise fail with a clear instruction instead of a mystery.
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      const gid = worldMap.tiles[y][x];
      const generated = tileIdOf(word(x, y));
      assert.equal(
        generated,
        gid,
        `stale generated collision at (${x},${y}): raw_map has ${generated}, world_map.json has ${gid}; run \`make gen\``,
      );
    }
  }
  return word;
}

function bfsReachable(word, startX, startY) {
  const visited = new Set();
  const key = (x, y) => `${x},${y}`;
  if (!isWalkableWord(word(startX, startY))) return visited;
  const queue = [[startX, startY]];
  visited.add(key(startX, startY));
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const nx = x + dx;
      const ny = y + dy;
      if (nx < 0 || ny < 0 || nx >= 256 || ny >= 256) continue;
      if (visited.has(key(nx, ny))) continue;
      if (!isWalkableWord(word(nx, ny))) continue;
      visited.add(key(nx, ny));
      queue.push([nx, ny]);
    }
  }
  return visited;
}

function reachablePoint(visited, word, x, y) {
  if (isWalkableWord(word(x, y))) return visited.has(`${x},${y}`);
  return [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) =>
    visited.has(`${x + dx},${y + dy}`));
}

// ---------------------------------------------------------------------------
// Contract completeness.
// ---------------------------------------------------------------------------
test('contract pins every beta area/roster/table/reward/evolution/label field', () => {
  assert.equal(contract.contract, 'first-beta');
  assert.equal(contract.scope, 'beta-area');
  for (const key of ['min_x', 'max_x', 'min_y', 'max_y', 'start_x', 'start_y',
    'npc_x', 'npc_y', 'rest_x', 'rest_y', 'box_x', 'box_y', 'plant_x', 'plant_y',
    'boss_x', 'boss_y']) {
    assert.ok(Number.isInteger(area[key]), `area.${key} must be pinned`);
  }
  assert.deepEqual([area.min_x, area.max_x, area.min_y, area.max_y], [8, 23, 0, 11]);
  assert.deepEqual([area.start_x, area.start_y], [12, 4]);
  assert.deepEqual([area.npc_x, area.npc_y], [16, 4]);
  assert.deepEqual([area.box_x, area.box_y], [9, 2]);
  assert.deepEqual([area.plant_x, area.plant_y], [14, 2]);
  assert.deepEqual([area.rest_x, area.rest_y], [10, 4]);
  assert.deepEqual([area.boss_x, area.boss_y], [21, 9]);
  assert.equal(boss.victory_flag, 'flag_beta_complete');
  // P03 empty boot: no starting party members; the starter triple is an
  // offer only, at the shared offer level.
  assert.equal(contract.party.member, undefined, 'empty boot authors no party members');
  assert.equal(contract.party.bag_empty, true, 'initial bag must be empty');
  assert.equal(contract.party.empty_boot, true, 'new games boot with no party records');
  assert.deepEqual(starter.species, [0, 3, 6], 'starter offer species');
  assert.equal(starter.level, 3, 'shared offer level is 3');
  assert.equal(starter.full_hp, true, 'offers are stored at full HP');
  assert.ok(Number.isInteger(contract.plant_source.item_id));
  assert.equal(contract.renewable, undefined, 'renewable capture math is replaced by draw chances');
  assert.equal(contract.draw.chance.length, encounters.allowed_species.length,
    'one draw chance row per allowed species');
  assert.equal(encounters.table_count, 5);
  assert.equal(encounters.slots_per_table, 10);
  assert.equal(contract.encounters.table.length, 5, 'exactly five encounter tables');
  assert.equal(boss.species, 31);
  assert.equal(edges.length, 6, 'six authored evolution edges (two per starter chain)');
  assert.ok(labels.length >= 4, 'starter and boss labels must be pinned');
});

// ---------------------------------------------------------------------------
// Valid ids and limits.
// ---------------------------------------------------------------------------
test('contract ids, levels and slots stay within canonical limits', () => {
  const allowedSpecies = new Set(encounters.allowed_species);
  assert.equal(new Set(starter.species).size, 3, 'starter offer species are distinct');
  for (const species of starter.species) {
    assert.ok(creaturesById.has(species), `starter species ${species} exists`);
    assert.ok(allowedSpecies.has(species), `starter species ${species} is in-area`);
    const moves = creaturesById.get(species).moves;
    assert.ok(moves.length >= 1 && moves.length <= 5,
      'each starter species knows 1..5 distinct attack types');
    assert.equal(new Set(moves).size, moves.length, 'starter attack types are distinct');
    for (const type of moves) {
      assert.ok(DUEL_TYPES.has(type), `starter type ${type} is a duel type`);
    }
  }
  assert.deepEqual(starter.species, [0, 3, 6]);
  assert.equal(starter.level, 3, 'shared offer level is 3');

  const plant = contract.plant_source;
  assert.equal(plant.item_id, plant.lure_type * 3 + plant.lure_tier, 'plant item id is type*3+tier');
  assert.ok(plant.lure_tier >= 0 && plant.lure_tier <= 2, 'plant tier 0..2');
  assert.ok(plant.lure_type >= 0 && plant.lure_type <= 3, 'plant type is a supported 0..3');
  assert.ok(plant.item_id < 24, 'plant item id within the 8x3 lure id space');
  assert.ok(plant.count >= 1 && plant.count <= 99, 'plant count within the item cap');

  assert.equal(encounters.table.length, 5);
  for (const table of encounters.table) {
    assert.ok([-1, 0, 1, 2, 3].includes(table.lure_type), `table ${table.name} lure_type in -1..3`);
    assert.equal(table.species.length, 10, `table ${table.name} has exactly ten slots`);
    for (const species of table.species) {
      assert.ok(allowedSpecies.has(species), `table ${table.name} species ${species} is allowed`);
      assert.ok(creaturesById.has(species), `table ${table.name} species ${species} exists`);
    }
  }
  assert.ok(Number.isInteger(boss.level) && boss.level >= 1 && boss.level <= 31);
  assert.equal(boss.trainer, true);
  assert.equal(boss.gather_allowed, false);
  assert.equal(boss.escape_allowed, false);
  assert.equal(boss.repeat_reward, false);
  assert.equal(typeof boss.victory_flag, 'string');
  assert.ok(boss.victory_flag.length > 0);

  for (const edge of edges) {
    assert.ok(creaturesById.has(edge.from_id), `evolution from ${edge.from_id} exists`);
    assert.ok(creaturesById.has(edge.to_id), `evolution to ${edge.to_id} exists`);
    assert.notEqual(edge.from_id, edge.to_id, 'evolution edge is not a self-loop');
  }
});

// ---------------------------------------------------------------------------
// Reachability over generated collision.
// ---------------------------------------------------------------------------
test('authored area is connected start->plant->box->rest->boss and back', () => {
  const word = loadGeneratedCollision();
  assert.ok(isWalkableWord(word(area.start_x, area.start_y)), 'start must be walkable');

  const fromStart = bfsReachable(word, area.start_x, area.start_y);
  const checks = [
    ['plant', area.plant_x, area.plant_y],
    ['box', area.box_x, area.box_y],
    ['rest', area.rest_x, area.rest_y],
    ['boss', area.boss_x, area.boss_y],
  ];
  for (const [name, x, y] of checks) {
    assert.ok(reachablePoint(fromStart, word, x, y), `${name} (${x},${y}) must be reachable from start`);
  }

  // Explicit return route: BFS from the boss approach must reach start and the
  // other landmarks. The generated collision is undirected, so the return trip
  // exists iff both traversals cover the area.
  const bossApproach = [[1, 0], [-1, 0], [0, 1], [0, -1]]
    .map(([dx, dy]) => [area.boss_x + dx, area.boss_y + dy])
    .find(([x, y]) => isWalkableWord(word(x, y)));
  assert.ok(bossApproach, 'boss interaction must have a walkable approach tile');
  const fromBoss = bfsReachable(word, bossApproach[0], bossApproach[1]);
  assert.ok(fromBoss.has(`${area.start_x},${area.start_y}`), 'start must be reachable back from the boss');
  for (const [name, x, y] of checks) {
    assert.ok(reachablePoint(fromBoss, word, x, y), `${name} must be reachable on the return route`);
  }
});

test('lure-zone map pins are preserved byte-for-byte', () => {
  assert.equal(worldMap.tiles[2][9], 545, 'box pin tiles[2][9]');
  assert.equal(worldMap.tiles[2][14], 551, 'plant pin tiles[2][14]');
  assert.equal(worldMap.tiles[7][12], 275, 'interior floor pin tiles[7][12]');
});

// ---------------------------------------------------------------------------
// Shipping fresh-game start literal (CreatureGathererFX-o845).
// ---------------------------------------------------------------------------
// setup() publishes a fresh ordinary game's start from a hand-written
// playerLocation literal (not a generated symbol), so nothing but this test ties
// it to the authored contract. Anchored on the fresh-game block so the
// guard-only CGFX_WILD_DEMO / CGFX_LURE_WEDGE literals cannot satisfy it.
test('shipping fresh-game setup literal matches the authored start', () => {
  const ino = readText('CreatureGathererFX.ino');
  const anchor = ino.indexOf('First-beta authored start');
  assert.ok(anchor >= 0, 'shipping setup keeps the authored-start literal marker');
  const literal = ino.slice(anchor).match(
    /gameState\.playerLocation\s*=\s*static_cast<uint16_t>\((\d+)\)\s*\|\s*\(\s*static_cast<uint16_t>\((\d+)\)\s*<<\s*8\s*\)/);
  assert.ok(literal, 'fresh-game setup publishes a playerLocation start literal');
  assert.equal(Number(literal[1]), area.start_x,
    'shipping fresh-game literal x must equal the authored start_x');
  assert.equal(Number(literal[2]), area.start_y,
    'shipping fresh-game literal y must equal the authored start_y');
});

// ---------------------------------------------------------------------------
// Packet .9 opening: first-frame framing, live start/rest bodies, wiring.
// ---------------------------------------------------------------------------
// Camera (draw.h idle frame): window top-left = spawn-(3,2), 8x4 tiles.
// Spawn (12,4) therefore shows x9..16/y2..5 on the first idle frame.
test('fresh spawn framing shows guide, rest, plot and box', () => {
  const x0 = area.start_x - 3;
  const y0 = area.start_y - 2;
  assert.deepEqual([x0, y0], [9, 2], 'idle window top-left at the new spawn');
  const inside = (x, y) => x >= x0 && x < x0 + 8 && y >= y0 && y < y0 + 4;
  for (const [name, x, y] of [
    ['guide', area.npc_x, area.npc_y],
    ['rest', area.rest_x, area.rest_y],
    ['box', area.box_x, area.box_y],
    ['plant', area.plant_x, area.plant_y],
  ]) {
    assert.ok(inside(x, y), `${name} (${x},${y}) is in the first idle frame`);
  }
  assert.equal(worldMap.tiles[area.rest_y][area.rest_x], 625,
    'rest cell carries the G625 gravel clearing');
  assert.equal(worldMap.tiles[area.start_y][area.start_x], 275,
    'spawn floor is the patio tile');
});

test('start global and rest face script are the live packet .9 bodies', () => {
  const start = worldMap.scripts.find((s) => s.script.startsWith('on start;'));
  assert.ok(start, 'the map authors an on start global handler');
  assert.equal(start.script, 'on start; say {Talk to guide|east  press A};',
    'the start body points at the guide east of the empty start');
  const rest = worldMap.scripts.find(
    (s) => s.x === area.rest_x && s.y === area.rest_y);
  assert.ok(rest, 'the map authors a handler at the rest cell');
  assert.equal(rest.script, 'on face; heal; say {Party rested};',
    'rest is the authored face script, not a native coordinate branch');

  // Wiring pin: fireStart is called exactly once, in the ordinary fresh
  // branch right after party seeding — never on load/defeat/battle return
  // (those paths contain no second call site).
  const ino = readText('CreatureGathererFX.ino');
  assert.equal((ino.match(/WorldEngine::fireStart\(\)/g) || []).length, 1,
    'shipping setup fires start from exactly one call site');
  const seedAt = ino.indexOf('SaveController::seedEmptyParty()');
  const fireAt = ino.indexOf('WorldEngine::fireStart()');
  assert.ok(seedAt >= 0 && fireAt > seedAt && fireAt - seedAt < 400,
    'fireStart follows the empty fresh seeding in the same block');
  const world = readText('src/engine/world/World.cpp');
  assert.equal((world.match(/void WorldEngine::fireStart\(\)/g) || []).length, 1,
    'World.cpp defines fireStart once and never re-fires the greeting');
  assert.ok(!world.includes('REST_TILE'),
    'the native rest coordinate branch is gone');
});

test('boss face and trainer_win are the live packet .16 script bodies', () => {
  const bossFace = worldMap.scripts.find(
    (s) => s.x === area.boss_x && s.y === area.boss_y);
  assert.ok(bossFace, 'the map authors a handler at the boss cell');
  assert.equal(bossFace.script,
    'on face; if flag_beta_complete say {You won the area|B then SAVE}; if flag_beta_complete stop; if !flag_gift say {See the guide|to the east}; if !flag_gift stop; if !flag_started say {Choose at the box|first}; if !flag_started stop; train 24;',
    'boss face: reminder-only once complete, gated gift->starter, otherwise train row 24');
  const trainerWin = worldMap.scripts.find(
    (s) => typeof s.script === 'string' && s.script.startsWith('on trainer_win;'));
  assert.ok(trainerWin, 'the map authors an on trainer_win global handler');
  assert.equal(trainerWin.script,
    'on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE}; if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared}; if trainer 26 set flag_huskfield_complete; if trainer 26 say {Village cleared}; if trainer 27 set flag_dewcap_complete; if trainer 27 say {Grove cleared}; if trainer 28 set flag_market_complete; if trainer 28 say {Market cleared}; if trainer 29 set flag_crystal_complete; if trainer 29 say {Cavern cleared}; if trainer 30 set flag_fossil_complete; if trainer 30 say {Grotto cleared};',
    'trainer_win: trainer 24 ending preserved; trainer 25/26/27/28/29/30 set Bay/Huskfield/Dewcap/Market/Crystal/Fossil completion and clear pages, no loot ops');
  assert.ok(trainerWin.script.startsWith('on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE};'),
    'trainer_win trainer 24 prefix is byte-identical to the A1 outcome');
  assert.ok(trainerWin.script.includes('if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared};'),
    'trainer_win trainer 25 branch follows the trainer 24 guards');
  assert.ok(trainerWin.script.includes('if trainer 26 set flag_huskfield_complete; if trainer 26 say {Village cleared};'),
    'trainer_win trainer 26 branch follows the trainer 24/25 branches');
  assert.ok(trainerWin.script.includes('if trainer 27 set flag_dewcap_complete; if trainer 27 say {Grove cleared};'),
    'trainer_win trainer 27 branch follows the trainer 24/25/26 branches');
  assert.ok(trainerWin.script.includes('if trainer 28 set flag_market_complete; if trainer 28 say {Market cleared};'),
    'trainer_win trainer 28 branch follows the trainer 24/25/26/27 branches');
  assert.ok(trainerWin.script.includes('if trainer 29 set flag_crystal_complete; if trainer 29 say {Cavern cleared};'),
    'trainer_win trainer 29 branch follows the trainer 24..28 branches');
  assert.ok(trainerWin.script.endsWith('if trainer 30 set flag_fossil_complete; if trainer 30 say {Grotto cleared};'),
    'trainer_win trainer 30 branch appends after the trainer 24..29 branches');
  assert.ok(!/\b(material|heals|xp)\b/.test(trainerWin.script),
    'trainer_win grants no ordinary wild loot');
  // The train row and both guards name the same authored trainer; the
  // contract pins that row to species 31 at level 8 (asserted above).
  const trainRow = /train (\d+);/.exec(bossFace.script)[1];
  assert.equal(trainRow, '24', 'boss face trains the authored row 24');
  assert.ok(trainerWin.script.includes(`if trainer ${trainRow} set flag_beta_complete`),
    'trainer_win sets the Beta victory flag only for the boss row');
  // No native boss path remains: the tile/literal/flag writes moved to
  // the scripts, and BattleFlow only queues the global by copied facts.
  const world = readText('src/engine/world/World.cpp');
  assert.ok(!world.includes('BOSS_TILE') && !world.includes('BOSS_TRAINER_ID'),
    'the native boss tile intercept is gone from World.cpp');
  const flow = readText('src/engine/battle/BattleFlow.cpp');
  assert.ok(!flow.includes('BOSS_TRAINER_ID') && !flow.includes('setFlag(flag_beta_complete)'),
    'BattleFlow no longer sets completion natively');
  assert.ok(flow.includes('GLOBAL_TRAINER_WIN'),
    'BattleFlow queues the trainer_win global for a trainer Win');
});

// ---------------------------------------------------------------------------
// Shipping fresh-game party wiring (CreatureGathererFX-jp8.11.24).
// ---------------------------------------------------------------------------
// The ordinary !restored branch must seed an empty party/store (P11 boot
// switch) and leave the starter to the box transaction; the legacy preset and
// the start stay inside the fresh-game guard so a valid restore keeps its party.
test('shipping fresh-game boot seeds empty only when fresh', () => {
  const ino = readText('CreatureGathererFX.ino');
  const marker = 'Ordinary new game';
  const at = ino.indexOf(marker);
  assert.ok(at >= 0, 'shipping setup keeps the ordinary new-game marker');
  const seedAt = ino.indexOf('SaveController::seedEmptyParty()', at);
  assert.ok(seedAt > at, 'ordinary new game seeds the empty party/store');
  const block = ino.slice(at, seedAt);
  assert.ok(block.includes('item::setBattleInventory(&player.inventory)'),
    'ordinary boot keeps the one bag wired for battle use');
  assert.ok(!block.includes('battle::applyPlayerPreset(player, BattlePresets::beta)'),
    'ordinary boot no longer installs the three beta members');
  assert.ok(!block.includes('player.basic()'),
    'ordinary boot does not use the legacy species-only default load');
  const guard = ino.lastIndexOf('if (!restored)', at);
  assert.ok(guard >= 0 && at - guard < 200,
    'empty start stays inside the !restored branch');
});

// ---------------------------------------------------------------------------
// Opponent draw chances (P03; renewable capture math removed).
// ---------------------------------------------------------------------------
test('draw chances pin one valid percent per allowed species and no renewable math', () => {
  assert.equal(contract.renewable, undefined, 'no renewable capture math remains in the contract');
  const rows = contract.draw.chance;
  assert.deepEqual(rows.map((r) => r.species), encounters.allowed_species,
    'draw rows cover exactly the allowed species in authored order');
  assert.equal(new Set(rows.map((r) => r.species)).size, rows.length, 'no duplicate draw rows');
  for (const row of rows) {
    assert.ok(Number.isInteger(row.percent) && row.percent >= 1 && row.percent <= 100,
      `species ${row.species} draw percent ${row.percent} is within 1..100`);
  }
  assert.deepEqual(rows.filter((r) => r.percent === 75).map((r) => r.species), [0, 3, 6, 9],
    'frozen 75% rows (P00)');
  assert.deepEqual(rows.filter((r) => r.percent === 50).map((r) => r.species), [10, 12, 13, 14],
    'frozen 50% rows (P00)');
});

// ---------------------------------------------------------------------------
// Growth pacing arithmetic (CreatureGathererFX-jp8.11.26).
// ---------------------------------------------------------------------------
// The brief docs/first-beta-pacing-brief.md pins these controls. Assertions read
// the shipping sources so a future rebalance (curve, gain constant or encounter
// level range) fails loudly instead of the numbers silently drifting.
test('exp curve, ordinary-wild gain constant and win bounds to the level-8 edge', () => {
  // LEVEL_EXP[n] = n^3 from the shipping level curve. A04 removed the linked
  // PROGMEM table; LevelCurve.hpp now computes the cumulative threshold with
  // bounded 16-bit cubic arithmetic, so the contract is the level^3 identity
  // this test already pins. Keep reading the shipping header so a curve change
  // still fails loudly.
  const levelCurve = readText('src/creature/LevelCurve.hpp');
  assert.ok(/uint16_t levelExpThreshold\(uint8_t level\)/.test(levelCurve),
    'LevelCurve.hpp defines the cumulative threshold function');
  assert.ok(/squared\s*\*\s*level/.test(levelCurve),
    'the threshold is the cubic level*squared product');
  const LEVEL_EXP = Array.from({ length: 32 }, (_, n) => n * n * n);
  assert.equal(LEVEL_EXP.length, 32, 'the level curve carries 32 cumulative thresholds');
  assert.equal(LEVEL_EXP[3], 27, 'level-3 threshold is 27');
  assert.equal(LEVEL_EXP[8], 512, 'level-8 threshold is 512');

  // First-stage evolution is the level-8 edge in the contract.
  const firstStageLevel = Math.min(...edges.map((e) => e.level));
  assert.equal(firstStageLevel, 8, 'the first evolution edge is level 8');
  const startLevel = starter.level;
  assert.equal(startLevel, 3, 'shared offer level is 3 (contract)');
  const expToEdge = LEVEL_EXP[firstStageLevel] - LEVEL_EXP[startLevel];
  assert.equal(expToEdge, 485, 'exp from level 3 to the level-8 edge is 512-27');

  // Ordinary-wild exp gain is 8 * foeLevel, read from the shipping source.
  // Packet .12: the helper consumes the copied foe-level fact instead of
  // the resident battle state (the grants run from the wild_win script).
  const battleFlow = readText('src/engine/battle/BattleFlow.cpp');
  const gainMatch = battleFlow.match(
    /const uint16_t gain = static_cast<uint16_t>\(foeLevel\) \* (\d+)u;/);
  assert.ok(gainMatch,
    'BattleFlow.cpp still computes the ordinary-wild gain as foeLevel * constant');
  const gainPerLevel = Number(gainMatch[1]);
  assert.equal(gainPerLevel, 8, 'ordinary-wild exp gain constant is 8 * foeLevel');

  const levelMin = encounters.level_min;
  const levelMax = encounters.level_max;
  assert.deepEqual([levelMin, levelMax], [2, 5], 'authored encounter levels are 2..5');
  const minGain = gainPerLevel * levelMin;
  const maxGain = gainPerLevel * levelMax;
  assert.deepEqual([minGain, maxGain], [16, 40], 'win gains span 16..40 exp');
  assert.equal(Math.ceil(expToEdge / maxGain), 13, 'fastest path to the level-8 edge is 13 wins');
  assert.equal(Math.ceil(expToEdge / minGain), 31, 'slowest path to the level-8 edge is 31 wins');
});

test('boss level 8 and the level-8 edges are the authored contract values', () => {
  assert.equal(boss.level, 8, 'boss level 8 comes from the contract');
  const level8Edges = edges.filter((e) => e.level === boss.level);
  assert.equal(level8Edges.length, 3, 'three first-stage edges share the boss level');
  for (const edge of level8Edges) {
    assert.equal(creaturesById.get(edge.from_id).evelevel, boss.level,
      `creature ${edge.from_id} authored evelevel equals the boss level`);
  }
});

// ---------------------------------------------------------------------------
// Evolution edges versus canonical creatures.
// ---------------------------------------------------------------------------
test('evolution edges match canonical evelevel and the named pairs', () => {
  const pairs = edges.map((e) => [e.from_id, e.to_id]);
  assert.deepEqual(pairs, [[0, 1], [1, 2], [3, 4], [4, 5], [6, 7], [7, 8]]);
  for (const edge of edges) {
    assert.equal(creaturesById.get(edge.from_id).evelevel, edge.level,
      `creature ${edge.from_id} authored evelevel must equal the edge level`);
  }
  // Source/target symbol agreement (jp8.11.11): the canonical species target in
  // creatures.json must name the same target as the beta-area contract, and no
  // other species may author an evolution target at this revision.
  const authored = creatures.filter((c) => c.evolves_to !== undefined);
  assert.deepEqual(authored.map((c) => [c.id, c.evolves_to]),
    pairs, 'creatures.json evolves_to targets must match the contract edges');
  for (const edge of edges) {
    assert.equal(creaturesById.get(edge.from_id).evolves_to, edge.to_id,
      `creature ${edge.from_id} canonical evolves_to must match edge target`);
  }
});

// ---------------------------------------------------------------------------
// First-area reward mapping (CreatureGathererFX-jp8.11.3).
// ---------------------------------------------------------------------------
// The generator derives the packed Rewards mapping from the contract. Prove the
// generated descriptor agrees with the authored source and that src/fxdata.h
// publishes the same symbols, so the shipped cart and header cannot drift.
test('generated reward mapping agrees with the authored contract and header', () => {
  const descriptor = readText('fxdata/generated/rewards.txt');
  const header = readText('src/fxdata.h');
  const array = (name) => {
    const match = descriptor.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `rewards.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };

  // Primary type index matches the canonical 8-type order.
  const TYPE_INDEX = { spirit: 0, water: 1, wind: 2, earth: 3, fire: 4, lightning: 5, plant: 6, elder: 7 };
  const allowed = new Set(encounters.allowed_species);
  // Market City adds species 11 and 24 to the shared field
  // rosters; earlier areas keep their original allowed sets.
  const fieldSpecies = new Set([
    ...encounters.allowed_species,
    ...bayContract.encounters.allowed_species,
    ...huskfieldContract.encounters.allowed_species,
    ...dewcapContract.encounters.allowed_species,
    ...marketCityContract.encounters.allowed_species,
    ...crystalContract.encounters.allowed_species,
  ]);
  const materialItem = array('materialItem');
  const materialCount = array('materialCount');
  assert.equal(materialItem.length, creatures.length, 'materialItem is species-indexed');
  assert.equal(materialCount.length, creatures.length, 'materialCount is species-indexed');

  for (let species = 0; species < creatures.length; species += 1) {
    const creature = creaturesById.get(species);
    assert.ok(creature, `roster species ${species} exists`);
    if (fieldSpecies.has(species)) {
      const lureType = TYPE_INDEX[creature.type1] & 3;
      assert.equal(materialItem[species], lureType * 3 + 2,
        `species ${species} material is the tier-2 lure of its folded type group`);
      assert.equal(materialItem[species] % 3, 2, `species ${species} material tier is 2`);
      assert.ok(materialItem[species] / 3 < 4, `species ${species} material type is 0..3`);
      assert.equal(materialCount[species], 1, `species ${species} material count is exact`);
    } else {
      assert.equal(materialItem[species], 255, `species ${species} material sentinel`);
      assert.equal(materialCount[species], 0, `species ${species} material count sentinel`);
    }
  }

  // P03 golden draw pairs (P00 frozen rows 0..14): interleaved
  // (item, percent), absent 255/0. Species 10 folds fire 4&3=0 -> item 2;
  // species 11 folds lightning 5&3=1 -> item 5; species 12 folds plant
  // 6&3=2 -> item 8. Market City adds species 11 and 24 draws.
  const drawPair = array('drawPair');
  assert.equal(drawPair.length, creatures.length * 2, 'drawPair is two bytes per species');
  const chanceBySpecies = new Map([
    ...contract.draw.chance.map((r) => [r.species, r.percent]),
    ...marketCityContract.draw.chance.map((r) => [r.species, r.percent]),
    ...crystalContract.draw.chance.map((r) => [r.species, r.percent]),
  ]);
  const goldenRows = new Map([
    [0, [8, 75]], [1, [255, 0]], [2, [255, 0]], [3, [11, 75]], [4, [255, 0]],
    [5, [255, 0]], [6, [5, 75]], [7, [255, 0]], [8, [255, 0]], [9, [2, 75]],
    [10, [2, 50]], [11, [5, 50]], [12, [8, 50]], [13, [8, 50]], [14, [11, 50]],
  ]);
  for (let species = 0; species < creatures.length; species += 1) {
    const pair = drawPair.slice(species * 2, species * 2 + 2);
    if (goldenRows.has(species)) {
      assert.deepEqual(pair, goldenRows.get(species), `species ${species} golden draw pair (P00)`);
    } else if (!chanceBySpecies.has(species)) {
      assert.deepEqual(pair, [255, 0], `species ${species} absent draw pair`);
    }
    if (chanceBySpecies.has(species)) {
      assert.equal(pair[1], chanceBySpecies.get(species), `species ${species} percent matches contract`);
      assert.equal(pair[0], materialItem[species], `species ${species} draw item is its material item`);
    }
  }
  assert.deepEqual(drawPair.slice(24 * 2, 24 * 2 + 2), [5, 50],
    'Market species 24 draws zap material at 50%');
  assert.deepEqual(drawPair.slice(15 * 2, 15 * 2 + 2), [11, 50],
    'Crystal species 15 draws earth material at 50%');
  // Golden offer triples (P00): starter, then lure groups 0..3 = first three
  // distinct species per authored table, at the shared starter level.
  assert.deepEqual(array('offerSpecies'),
    [0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9], 'golden offer triples (P00)');
  assert.deepEqual(array('offerLevel'), [starter.level], 'one shared offer level');

  const plant = contract.plant_source;
  assert.deepEqual(array('plantItem'), [plant.item_id], 'plant item matches plant_source');
  assert.deepEqual(array('plantCount'), [plant.count], 'plant count matches plant_source');
  assert.equal(plant.item_id % 3, 1, 'plant reward is a tier-1 lure');

  const consumableRows = readText('data/consumables.csv')
    .split(/\r?\n/)
    .filter((line) => line.trim() !== '' && !line.startsWith('#'));
  const kindById = new Map();
  for (const row of consumableRows.slice(1)) {
    const [id, kind] = row.split(',').map((v) => v.trim());
    kindById.set(Number(id), kind);
  }
  const heals = (contract.reward && contract.reward.heal) || [];
  assert.deepEqual(array('healItem'), heals.map((h) => h.item_id), 'heal items match the contract');
  assert.deepEqual(array('healCount'), heals.map((h) => h.count), 'heal counts match the contract');
  for (const heal of heals) {
    assert.ok(heal.item_id >= 0 && heal.item_id < 8, 'heal id is a consumable');
    assert.equal(kindById.get(heal.item_id), 'Heal', `heal ${heal.item_id} is a Heal definition`);
    assert.ok(heal.count >= 1 && heal.count <= 99, 'heal count within the item cap');
  }

  for (const symbol of ['materialItem', 'materialCount', 'plantItem', 'plantCount', 'healItem', 'healCount', 'drawPair', 'offerSpecies', 'offerLevel']) {
    assert.ok(header.includes(`namespace Rewards`), 'header publishes the Rewards namespace');
    assert.ok(new RegExp(`constexpr uint24_t ${symbol} = `).test(header),
      `header publishes Rewards::${symbol}`);
  }
});

// ---------------------------------------------------------------------------
// Label widths versus strings.txt.
// ---------------------------------------------------------------------------
test('battle label widths match authored creature labels', () => {
  const creatureLabels = {};
  for (const match of strings.matchAll(/creature(\d+)\s*=\s*"([^"]*)"/g)) {
    creatureLabels[Number(match[1])] = match[2];
  }
  assert.ok(Number.isInteger(contract.labels.glyph_width) && contract.labels.glyph_width > 0);
  for (const label of labels) {
    assert.equal(creatureLabels[label.species], label.text,
      `label text for species ${label.species} matches strings.txt`);
    assert.equal(label.width, contract.labels.glyph_width * label.text.length,
      `label width for species ${label.species} is glyph_width * length`);
  }
});

// ---------------------------------------------------------------------------
// Encounter table constraints.
// ---------------------------------------------------------------------------
test('encounter tables use only first-area species across all four type groups', () => {
  const allowed = new Set(encounters.allowed_species);
  const groupTables = new Map();
  for (const table of encounters.table) {
    for (const species of table.species) {
      assert.ok(allowed.has(species), `table ${table.name} excludes out-of-area species ${species}`);
      assert.ok(species !== 21 && species !== 22, 'placeholder item species are excluded');
      assert.ok(species < 32, 'later/expansion species are excluded');
    }
    assert.ok(encounters.level_min >= 2 && encounters.level_max <= 5, 'table levels are 2..5');
    if (table.lure_type >= 0) groupTables.set(table.lure_type, table);
  }
  const typeNames = ['spirit', 'water', 'wind', 'earth'];
  for (let type = 0; type <= 3; type += 1) {
    const table = groupTables.get(type);
    assert.ok(table, `type group ${type} has a table`);
    assert.ok(table.species.some((id) => creaturesById.get(id).type1 === typeNames[type]),
      `type group ${type} table contains a ${typeNames[type]} species`);
  }
  const base = encounters.table.find((t) => t.lure_type < 0);
  assert.ok(base, 'a base mixed table exists');
  assert.ok(new Set(base.species).size >= 4, 'base table is a mixed roster');
});

// ---------------------------------------------------------------------------
// Cross-file agreement.
// ---------------------------------------------------------------------------
test('battle-presets beta roster agrees with the contract starter offer', () => {
  const beta = battlePresets().find((p) => p.name === 'beta');
  assert.ok(beta, 'data/battle-presets.toml pins a "beta" preset');
  assert.equal(beta.player.length, 3);
  for (let i = 0; i < 3; i += 1) {
    const preset = beta.player[i];
    const species = starter.species[i];
    assert.equal(preset.level, starter.level, `beta preset member ${i} level`);
    assert.equal(creaturesById.get(species).name, preset.species,
      `beta preset member ${i} species name`);
    assert.deepEqual(preset.moves, creaturesById.get(species).moves,
      `beta preset member ${i} attack types match the species authored moves`);
  }
});

test('starter attack types are the species authored type list', () => {
  for (const species of starter.species) {
    const authored = creaturesById.get(species).moves;
    assert.ok(authored.length >= 1, `species ${species} knows at least one type`);
    for (const type of authored) {
      assert.ok(DUEL_TYPES.has(type), `species ${species} authored type ${type} is a duel type`);
    }
  }
});

// ---------------------------------------------------------------------------
// Authored first-beta map content (CreatureGathererFX-jp8.11.25).
// ---------------------------------------------------------------------------
// The packed encounter/zone bytes and the authored warp pair are the content
// that makes the ordinary loop playable. These tests read the packed
// fxdata/data/encounters.txt ABI text and the generated collision, never
// literal generated indices, so a one-sided edit of the contract, the zone
// ABI or the map fails the standard gate.
const ENCOUNTER_ZONE_BYTES = 10;
const ENCOUNTER_TABLE_BYTES = 12;
const ENCOUNTER_SLOT_COUNT = 10;
const ENCOUNTER_ZONE_COUNT = 62; // 6 beta + 9 Bay + 9 Huskfield + 9 Dewcap + 9 Market + 9 Crystal + 9 Fossil active zones + 2 sentinels
const ENCOUNTER_TABLE_COUNT = 35; // 5 beta + 5 Bay + 5 Huskfield + 5 Dewcap + 5 Market + 5 Crystal + 5 Fossil shipping tables
const ENCOUNTER_NIBBLE_COUNT = 4;
const ENCOUNTER_SENTINEL = 0xffff;
// Encounter tiles are exactly the tiles whose tileset tile declares the
// `encounter` property; the packed property word carries it above bit 10.
const PROP_ENCOUNTER_BIT = 1 << 4;

function parseEncounterSource() {
  const source = readText('fxdata/data/encounters.txt');
  const array = (name) => {
    const match = source.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `encounters.txt declares ${name}`);
    return match[1].split(',').map((v) => v.trim())
      .filter((v) => v !== '').map(Number);
  };
  return { zones: array('zoneDefs'), tables: array('tables') };
}

// The authored stand-warp door pair in event syntax: `on stand; warp @to;`
// on a script object whose own cell is the `from` marker. Numeric warps
// (the flag-gated dormant demo) and every non-warp handler return null here;
// the door-pair assertions below own the reciprocal marker pair only.
function warpPair(scriptText, scriptObj) {
  const match = scriptText.match(/^on stand;\s+warp\s+@(\w+);$/);
  return match ? { from: scriptObj, to: match[1] } : null;
}

function inArea(x, y) {
  return x >= area.min_x && x <= area.max_x && y >= area.min_y && y <= area.max_y;
}

test('packed encounter tables equal the beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil table groups', () => {
  const { tables } = parseEncounterSource();
  assert.equal(tables.length, ENCOUNTER_TABLE_COUNT * ENCOUNTER_TABLE_BYTES,
    'encounters.txt packs the beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil table sets');
  const groups = [
    { contract: contract.encounters, offset: 0, levels: [contract.encounters.level_min, contract.encounters.level_max] },
    { contract: bayContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 5,
      levels: [bayContract.encounters.level_min, bayContract.encounters.level_max] },
    { contract: huskfieldContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 10,
      levels: [huskfieldContract.encounters.level_min, huskfieldContract.encounters.level_max] },
    { contract: dewcapContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 15,
      levels: [dewcapContract.encounters.level_min, dewcapContract.encounters.level_max] },
    { contract: marketCityContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 20,
      levels: [marketCityContract.encounters.level_min, marketCityContract.encounters.level_max] },
    { contract: crystalContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 25,
      levels: [crystalContract.encounters.level_min, crystalContract.encounters.level_max] },
    { contract: fossilContract.encounters, offset: ENCOUNTER_TABLE_BYTES * 30,
      levels: [fossilContract.encounters.level_min, fossilContract.encounters.level_max] },
  ];
  for (const group of groups) {
    const expectedTables = [-1, 0, 1, 2, 3]
      .map((lureType) => group.contract.table.find((t) => t.lure_type === lureType));
    assert.equal(expectedTables.filter(Boolean).length, 5,
      'each contract authors the base table plus lure groups 0..3');
    for (let index = 0; index < 5; index += 1) {
      const table = expectedTables[index];
      const base = group.offset + index * ENCOUNTER_TABLE_BYTES;
      assert.deepEqual(tables.slice(base, base + ENCOUNTER_SLOT_COUNT), table.species,
        `packed table ${base} (${table.name}) species match the contract`);
      assert.equal(tables[base + ENCOUNTER_SLOT_COUNT], group.levels[0],
        `packed table ${table.name} floor is the authored level_min`);
      assert.equal(tables[base + ENCOUNTER_SLOT_COUNT + 1], group.levels[1],
        `packed table ${table.name} ceil is the authored level_max`);
    }
  }
});

test('authored zone defs cover every beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil chunk and map each lure type to its themed table', () => {
  const { zones } = parseEncounterSource();
  assert.equal(zones.length, ENCOUNTER_ZONE_COUNT * ENCOUNTER_ZONE_BYTES,
    'encounters.txt packs 60 active zones plus the sentinel tail');

  // Encounter tiles come from the tileset property, so the zone coverage is
  // derived from the authored tiles, not from the map's (unpacked) grids.
  const encounterGids = new Set();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    if (/name="encounter" type="bool" value="true"/.test(match[2])) {
      encounterGids.add(Number(match[1]) + 1);
    }
  }
  assert.ok(encounterGids.size > 0, 'the tileset authors an encounter property');

  const word = loadGeneratedCollision();
  const routeChunks = new Set();
  const wildChunks = new Set();
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      if (encounterGids.has(worldMap.tiles[y][x])) {
        assert.notEqual((word(x, y) >> PROP_SHIFT) & PROP_ENCOUNTER_BIT, 0,
          `packed encounter property at (${x},${y})`);
        assert.notEqual(tileIdOf(word(x, y)), 0, `packed encounter tile at (${x},${y})`);
        wildChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
      }
      if (isWalkableWord(word(x, y))) {
        routeChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
      }
    }
  }
  assert.deepEqual([...wildChunks].sort((a, b) => a - b), [34, 66],
    'first-beta wild encounter tiles sit in the grove and route-track chunks');
  let encounterCells = 0;
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      if (encounterGids.has(worldMap.tiles[y][x])) encounterCells += 1;
    }
  }
  assert.equal(encounterCells, 11, 'the authored first area carries exactly eleven wild cells');

  const activeZones = [];
  let sentinelSeen = false;
  for (let index = 0; index < ENCOUNTER_ZONE_COUNT; index += 1) {
    const base = index * ENCOUNTER_ZONE_BYTES;
    const chunk = zones[base] | (zones[base + 1] << 8);
    if (chunk === ENCOUNTER_SENTINEL) {
      sentinelSeen = true;
      assert.deepEqual(zones.slice(base + 2, base + ENCOUNTER_ZONE_BYTES),
        new Array(ENCOUNTER_ZONE_BYTES - 2).fill(0), 'sentinel zone tail is zeroed');
      continue;
    }
    assert.equal(sentinelSeen, false, 'active zones precede the sentinel tail');
    activeZones.push({
      chunk,
      tableBase: zones[base + 2],
      tableCount: zones[base + 3],
      typeMask: zones[base + 4],
      nibbles: zones.slice(base + 5, base + 5 + ENCOUNTER_NIBBLE_COUNT),
      levelOffset: zones[base + 9],
    });
  }

  const covered = new Set(activeZones.map((zone) => zone.chunk));
  const bayChunks = [67, 68, 69, 99, 100, 101, 131, 132, 133];
  const huskfieldChunks = [70, 71, 72, 102, 103, 104, 134, 135, 136];
  const dewcapChunks = [166, 167, 168, 198, 199, 200, 230, 231, 232];
  const marketChunks = [163, 164, 165, 195, 196, 197, 227, 228, 229];
  const crystalChunks = [259, 260, 261, 291, 292, 293, 323, 324, 325];
  const fossilChunks = [262, 263, 264, 294, 295, 296, 326, 327, 328];
  const expectedZones = [...routeChunks, ...bayChunks, ...huskfieldChunks, ...dewcapChunks, ...marketChunks, ...crystalChunks, ...fossilChunks]
    .sort((a, b) => a - b);
  assert.deepEqual([...covered].sort((a, b) => a - b), expectedZones,
    'the authored zones are exactly the six beta, nine Bay, nine Huskfield, nine Dewcap, nine Market, nine Crystal and nine Fossil reachable chunks');
  for (const chunk of routeChunks) {
    assert.ok(covered.has(chunk),
      `route chunk ${chunk} holds encounter tiles and must have an authored zone`);
  }
  for (const chunk of bayChunks) {
    assert.ok(covered.has(chunk), `Bay chunk ${chunk} carries an authored zone`);
  }
  for (const chunk of huskfieldChunks) {
    assert.ok(covered.has(chunk), `Huskfield chunk ${chunk} carries an authored zone`);
  }
  for (const chunk of dewcapChunks) {
    assert.ok(covered.has(chunk), `Dewcap chunk ${chunk} carries an authored zone`);
  }
  for (const chunk of marketChunks) {
    assert.ok(covered.has(chunk), `Market chunk ${chunk} carries an authored zone`);
  }
  for (const chunk of crystalChunks) {
    assert.ok(covered.has(chunk), `Crystal chunk ${chunk} carries an authored zone`);
  }
  for (const chunk of fossilChunks) {
    assert.ok(covered.has(chunk), `Fossil chunk ${chunk} carries an authored zone`);
  }

  const groupMap = (source) => new Map([-1, 0, 1, 2, 3].map((lureType) => [lureType,
    source.table.find((t) => t.lure_type === lureType)]));
  const betaGroup = groupMap(contract.encounters);
  const bayGroup = groupMap(bayContract.encounters);
  const huskfieldGroup = groupMap(huskfieldContract.encounters);
  const dewcapGroup = groupMap(dewcapContract.encounters);
  const marketGroup = groupMap(marketCityContract.encounters);
  const crystalGroup = groupMap(crystalContract.encounters);
  const fossilGroup = groupMap(fossilContract.encounters);
  const betaStartAverage = starter.level;
  for (const zone of activeZones) {
    const isBay = bayChunks.includes(zone.chunk);
    const isHuskfield = huskfieldChunks.includes(zone.chunk);
    const isDewcap = dewcapChunks.includes(zone.chunk);
    const isMarket = marketChunks.includes(zone.chunk);
    const isCrystal = crystalChunks.includes(zone.chunk);
    const isFossil = fossilChunks.includes(zone.chunk);
    const expectedBase = isFossil ? 30 : (isCrystal ? 25 : (isMarket ? 20 : (isDewcap ? 15 : (isHuskfield ? 10 : (isBay ? 5 : 0)))));
    const groups = isFossil ? fossilGroup : (isCrystal ? crystalGroup : (isMarket ? marketGroup : (isDewcap ? dewcapGroup
      : (isHuskfield ? huskfieldGroup : (isBay ? bayGroup : betaGroup)))));
    const levels = isFossil ? fossilContract.encounters : (isCrystal ? crystalContract.encounters
      : (isMarket ? marketCityContract.encounters
        : (isDewcap ? dewcapContract.encounters
          : (isHuskfield ? huskfieldContract.encounters
            : (isBay ? bayContract.encounters : contract.encounters)))));
    assert.equal(zone.tableBase, expectedBase,
      `zone ${zone.chunk} base is the first packed table of its area`);
    assert.equal(zone.tableCount, 5,
      `zone ${zone.chunk} spans all five authored tables`);
    assert.equal(zone.typeMask & ~((1 << ENCOUNTER_NIBBLE_COUNT) - 1), 0,
      `zone ${zone.chunk} type mask names only supported lure types`);
    for (let lureType = 0; lureType < ENCOUNTER_NIBBLE_COUNT; lureType += 1) {
      assert.equal(zone.nibbles[lureType], lureType + 1,
        `zone ${zone.chunk} lure type ${lureType} selects its themed table offset`);
      const themed = groups.get(lureType);
      assert.ok(themed, `the contract authors lure group ${lureType}`);
      assert.equal(zone.tableBase + zone.nibbles[lureType], expectedBase +
        [-1, 0, 1, 2, 3].indexOf(themed.lure_type),
        `zone ${zone.chunk} lure type ${lureType} maps to the ${themed.name} table bytes`);
    }
    assert.equal(zone.levelOffset, 0, `zone ${zone.chunk} level offset is zero`);
    if (isFossil) {
      assert.deepEqual([levels.level_min, levels.level_max], [14, 16],
        'Fossil zone level band is 14..16');
    } else if (isCrystal) {
      assert.deepEqual([levels.level_min, levels.level_max], [12, 14],
        'Crystal zone level band is 12..14');
    } else if (isMarket) {
      assert.deepEqual([levels.level_min, levels.level_max], [10, 12],
        'Market zone level band is 10..12');
    } else if (isDewcap) {
      assert.deepEqual([levels.level_min, levels.level_max], [8, 10],
        'Dewcap fixture zone level band is 8..10');
    } else if (isHuskfield) {
      assert.deepEqual([levels.level_min, levels.level_max], [6, 8],
        'Huskfield fixture zone level band is 6..8');
    } else if (isBay) {
      assert.deepEqual([levels.level_min, levels.level_max], [4, 6],
        'shipping Bay zone level band is 4..6');
    } else {
      const level = betaStartAverage + zone.levelOffset;
      assert.ok(level >= levels.level_min && level <= levels.level_max,
        `zone ${zone.chunk} level offset keeps the fresh party inside the authored 2..5 band`);
    }
  }
});

test('only the in-bounds beta door pair warps, and the authored area stays closed', () => {
  const word = loadGeneratedCollision();
  const markers = worldMap.npcs.filter((npc) => npc.script.startsWith('@'));
  const locations = new Map(markers.map((npc) => [npc.script, npc]));
  for (const [scriptName, npc] of locations) {
    assert.match(scriptName, /^@/, 'every authored map marker is a @location');
    assert.ok(inArea(npc.x, npc.y), `location ${scriptName} stays inside the authored area`);
  }
  const guide = worldMap.npcs.find((npc) => npc.x === area.npc_x && npc.y === area.npc_y);
  assert.ok(guide, 'the authored guide NPC is present');
  assert.ok(inArea(guide.x, guide.y), 'the guide NPC stays inside the authored area');
  assert.equal(guide.script,
    'on face; if flag_started say {Safe paths stay|off wild ground|Cap and track wild|B then A GATHER|Lure box 6 tiles|Return: 12 steps}; if flag_started stop; if flag_gift say {Pick a starter|at the box north}; if flag_gift stop; give_lure 1; if !ok say {Bag is full|Free a slot first}; if !ok stop; set flag_gift; say {Take this lure|for the box north}; say {Pick one of three|to begin};',
    'the guide NPC grants the first lure once, gates the gift flag and points to safe paths and wild ground');
  assert.ok(!guide.script.startsWith('@'), 'the guide is executable content, not a location marker');

  const warps = [];
  for (const script of worldMap.scripts) {
    const pair = warpPair(script.script, script);
    if (!pair) continue;
    const from = markers.find((npc) => npc.x === pair.from.x && npc.y === pair.from.y);
    const to = locations.get(`@${pair.to}`);
    assert.ok(from && to, `warp ${script.script} names authored locations`);
    warps.push({ script, from, to });
  }
  assert.equal(warps.length, 2, 'the area authors exactly one reciprocal door pair');
  const [door, gate] = warps;
  assert.deepEqual([door.from.x, door.from.y], [gate.to.x, gate.to.y],
    'the door pair is reciprocal (door source is the gate destination)');
  assert.deepEqual([door.to.x, door.to.y], [gate.from.x, gate.from.y],
    'the door pair is reciprocal (gate source is the door destination)');

  const reach = bfsReachable(word, area.start_x, area.start_y);
  const bossApproach = { x: area.boss_x - 1, y: area.boss_y };
  for (const warp of warps) {
    for (const end of [warp.from, warp.to]) {
      assert.ok(inArea(end.x, end.y),
        `warp endpoint (${end.x},${end.y}) stays inside the authored area`);
      assert.ok(isWalkableWord(word(end.x, end.y)),
        `warp endpoint (${end.x},${end.y}) is walkable`);
      assert.ok(reach.has(`${end.x},${end.y}`),
        `warp endpoint (${end.x},${end.y}) is on the reachable route`);
      assert.equal(end.x === bossApproach.x && end.y === bossApproach.y, false,
        'the boss approach tile carries no warp endpoint');
    }
  }
  for (const script of worldMap.scripts) {
    const pair = warpPair(script.script, script);
    if (!pair) continue;
    const to = locations.get(`@${pair.to}`);
    assert.ok(to && inArea(to.x, to.y), `warp ${script.script} never leaves the authored area`);
  }

  // The legacy out-of-area demo warps are gone; the only remaining extra script
  // is the flag-gated dormant demo, which is inert because nothing sets flag_door.
  for (const script of worldMap.scripts) {
    assert.ok(!/@test_house|@test_teleport/.test(script.script),
      'the pre-beta test warp fixtures are removed');
  }
  const flagScripts = worldMap.scripts.filter((script) => /flag_door/.test(script.script));
  assert.ok(flagScripts.length >= 1, 'the generated flag_door demo script is preserved');
  const allHandlers = [...worldMap.npcs, ...worldMap.scripts]
    .map((obj) => obj.script).filter((text) => typeof text === 'string');
  assert.ok(!allHandlers.some((text) => /\bset\s+flag_door\b/.test(text)),
    'no map handler sets flag_door, so the gated dormant warp cannot fire');
  const flagsHeader = readText('src/flags/flags.hpp');
  assert.match(flagsHeader, /uint16_t flag_beta_complete = 0;/,
    'generated flag_beta_complete is index 0 in lexical order');
  assert.match(flagsHeader, /uint16_t flag_door = 1;/,
    'generated flag_door is index 1 in lexical order');
  assert.match(flagsHeader, /uint16_t flag_gift = 2;/,
    'generated flag_gift is index 2 in lexical order');
  assert.match(flagsHeader, /uint16_t flag_lesson = 3;/,
    'generated flag_lesson is index 3 in lexical order');
  assert.match(flagsHeader, /uint16_t flag_started = 4;/,
    'generated flag_started is index 4 in lexical order');

  // The authored area is sealed by walking: the start's whole reachable set
  // lies inside the authored bounds.
  assert.ok(reach.size > 0, 'the start reaches authored walkable cells');
  let areaWalkable = 0;
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      if (isWalkableWord(word(x, y))) areaWalkable += 1;
    }
  }
  for (const key of reach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(inArea(x, y), `reachable cell (${x},${y}) must stay inside the authored area`);
  }
  assert.equal(reach.size, areaWalkable,
    'every walkable cell of the authored area is reachable and none outside is');
});

test('every reachable chunk stays zoned and only the eleven beta wild cells roll encounters', () => {
  const word = loadGeneratedCollision();
  const reach = bfsReachable(word, area.start_x, area.start_y);
  const reachChunks = new Set();
  for (const key of reach) {
    const [x, y] = key.split(',').map(Number);
    reachChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
  }
  const { zones } = parseEncounterSource();
  const covered = new Set();
  for (let index = 0; index < ENCOUNTER_ZONE_COUNT; index += 1) {
    const base = index * ENCOUNTER_ZONE_BYTES;
    const chunk = zones[base] | (zones[base + 1] << 8);
    if (chunk !== ENCOUNTER_SENTINEL) covered.add(chunk);
  }
  for (const chunk of reachChunks) {
    assert.ok(covered.has(chunk),
      `reachable chunk ${chunk} must have an authored zone so a deposited lure survives`);
  }
  assert.deepEqual([...covered].sort((a, b) => a - b),
    [1, 2, 33, 34, 65, 66, 67, 68, 69, 70, 71, 72, 99, 100, 101, 102, 103, 104,
      131, 132, 133, 134, 135, 136, 163, 164, 165, 166, 167, 168,
      195, 196, 197, 198, 199, 200, 227, 228, 229, 230, 231, 232,
      259, 260, 261, 291, 292, 293, 323, 324, 325,
      262, 263, 264, 294, 295, 296, 326, 327, 328].sort((a, b) => a - b),
    'beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil reachable chunks keep their authored zones');
  const wildReach = [...reach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return ((word(x, y) >> PROP_SHIFT) & PROP_ENCOUNTER_BIT) !== 0;
  }).sort();
  const expectedWild = [
    ...[4, 5, 6].flatMap((y) => [18, 19, 20].map((x) => `${x},${y}`)),
    '16,9', '17,9',
  ].sort();
  assert.deepEqual(wildReach, expectedWild,
    'only the eleven wild cells carry encounter; safe routes stay zero-RNG');
  for (const key of reach) {
    if (expectedWild.includes(key)) continue;
    const [x, y] = key.split(',').map(Number);
    assert.equal((word(x, y) >> PROP_SHIFT) & PROP_ENCOUNTER_BIT, 0,
      `safe reachable cell ${key} has no encounter bit`);
  }
});

test('the unpacked map encounter grids stay inert sentinels', () => {
  assert.equal(worldMap.encounter_zones.length, 0,
    'the unpacked encounter_zones list stays empty');
  for (let y = area.min_y; y <= area.max_y; y += 1) {
    for (let x = area.min_x; x <= area.max_x; x += 1) {
      assert.equal(worldMap.encounters[y][x], -1,
        `unpacked encounters[${y}][${x}] stays the -1 sentinel`);
    }
  }
});

// ---------------------------------------------------------------------------
// W2-A · Shellstone Bay terrain, landmarks and two-way boarding
// (CreatureGathererFX-jp8.12.4.5).
// ---------------------------------------------------------------------------
test('Shellstone Bay contract, terrain, landmarks, links and sealed east edge', () => {
  const bay = bayContract;
  assert.equal(bay.contract, 'area');
  assert.equal(bay.slug, 'shellstone-bay');
  assert.equal(bay.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [bay.area.min_x, bay.area.max_x, bay.area.min_y, bay.area.max_y],
    [24, 47, 8, 19],
  );
  assert.deepEqual(
    [bay.area.start_x, bay.area.start_y, bay.area.rest_x, bay.area.rest_y,
      bay.area.box_x, bay.area.box_y, bay.area.plant_x, bay.area.plant_y,
      bay.area.boss_x, bay.area.boss_y],
    [24, 10, 28, 11, 27, 10, 28, 12, 44, 16],
  );
  assert.deepEqual(
    [bay.plant_source.plot_index, bay.plant_source.lure_type, bay.plant_source.lure_tier,
      bay.plant_source.item_id, bay.plant_source.count],
    [1, 1, 1, 4, 1],
  );
  assert.equal(bay.boss.victory_flag, 'flag_shellstone_complete');
  // FF-4 field sources: contiguous global ids 0..1, levels 4..6, exact design
  // rows, shipping-cap species and no placeholder 21/22.
  assert.deepEqual(bay.field_source, [
    {
      id: 0, kind: 'fish', level_min: 4, level_max: 6,
      tier0: [6, 6, 3, 6, 17, 6, 17, 3, 6, 14],
      tier1: [6, 6, 17, 17, 24, 18, 6, 17, 24, 18],
      tier2: [7, 18, 24, 6, 17, 18, 7, 24, 18, 17],
    },
    {
      id: 1, kind: 'fossil', level_min: 4, level_max: 6,
      tier0: [3, 14, 15, 3, 14, 15, 9, 3, 14, 15],
    },
  ]);
  for (const source of bay.field_source) {
    const tiers = source.kind === 'fish' ? ['tier0', 'tier1', 'tier2'] : ['tier0'];
    assert.deepEqual(Object.keys(source).filter((key) => /^tier\d$/.test(key)).sort(), tiers,
      `field source ${source.id} rows match its kind`);
    for (const tier of tiers) {
      assert.equal(source[tier].length, 10, `field source ${source.id} ${tier} has ten slots`);
      for (const species of source[tier]) {
        assert.ok(Number.isInteger(species) && species >= 0 && species <= 31,
          `field source ${source.id} species ${species} is within the shipping cap`);
        assert.ok(species !== 21 && species !== 22,
          `field source ${source.id} avoids placeholder species ${species}`);
        assert.ok(creaturesById.has(species),
          `field source ${source.id} species ${species} exists in the canonical roster`);
      }
    }
  }
  const links = bay.link;
  assert.equal(links.length, 2, 'exactly the two-way boarding links are declared');
  assert.deepEqual(links[0], {
    from: 'beta', x: 20, y: 10, to: 'shellstone-bay', arrive_x: 24, arrive_y: 10,
    flag: 'flag_beta_complete',
  }, 'post-boss departure is gated by flag_beta_complete');
  assert.deepEqual(links[1], {
    from: 'shellstone-bay', x: 24, y: 11, to: 'beta', arrive_x: 20, arrive_y: 9,
  }, 'return is ungated');
  // Station site 1 shares the box face tile (27,10); plot 1 is (28,12).
  assert.equal(bay.station.length, 1);
  assert.deepEqual([bay.station[0].id, bay.station[0].x, bay.station[0].y], [1, 27, 10]);

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => {
    if (!isWalkableWord(word(x, y))) return false;
    return ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  };
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;
  // A1: the single extra walkable cell is the safe boarding mark (20,10).
  assert.equal(tileAt(20, 10), 803, 'A1 boarding mark is shared dry jetty GID 803');
  assert.equal(safeWalkable(20, 10), true, 'boarding mark is safe walkable');
  for (const [x, y] of [[19, 10], [21, 10], [20, 11]]) {
    assert.equal(isWalkableWord(word(x, y)), false, `boarding boundary (${x},${y}) stays solid`);
  }
  const betaReach = bfsReachable(word, area.start_x, area.start_y);
  assert.equal(betaReach.size, 94, 'A1 keeps 94 walkable cells including the board');
  assert.ok(betaReach.has('20,10'), 'board is reachable on foot');
  for (const key of betaReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x <= 23, `ordinary beta walking stays inside A1: (${x},${y})`);
  }
  // Boundary walking is rejected everywhere along x=23|x=24; and no Bay
  // walkable cell touches x=23 of A1.
  for (let y = 8; y <= 19; y += 1) {
    assert.equal(isWalkableWord(word(23, y)) && isWalkableWord(word(24, y)), false,
      `no walkable A1/Bay boundary pair on row ${y}`);
  }
  for (let y = 0; y <= 11; y += 1) {
    for (let x = 0; x <= 23; x += 1) {
      if (isWalkableWord(word(x, y))) {
        assert.ok(x < 23 || y < 8 || [8, 9, 10, 11].every((yy) =>
          !isWalkableWord(word(24, yy))),
        'A1 walking cannot cross the area boundary');
      }
    }
  }

  // Bay terrain and landmarks.
  assert.equal(tileAt(24, 10), 803, 'dry landing (24,10) is safe jetty');
  assert.equal(tileAt(24, 11), 803, 'ungated return tile (24,11) is safe jetty');
  assert.equal(safeWalkable(24, 10), true, 'arrival (24,10) is safe walkable');
  assert.equal(safeWalkable(24, 11), true, 'return (24,11) is safe walkable');
  assert.equal(tileAt(28, 11), 805, 'rest (28,11) carries dry shell ground');
  assert.equal(safeWalkable(28, 11), true, 'rest cell is safe walkable');
  assert.equal(tileAt(27, 10), 545, 'box/station prop (27,10) is the spare box GID');
  assert.equal((word(27, 10) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries compiled spare bit');
  assert.equal(isWalkableWord(word(27, 10)), false, 'box prop is non-walkable');
  assert.equal(tileAt(28, 12), 551, 'plot 1 (28,12) is the plantable plot GID');
  assert.equal((word(28, 12) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries compiled plantable bit');
  assert.equal(isWalkableWord(word(28, 12)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(44, 16), 840, 'boss (44,16) is the ammonite landmark top-left');
  assert.equal(isWalkableWord(word(44, 16)), false, 'boss tile is non-walkable');
  assert.equal(safeWalkable(43, 16), true, 'boss approach (43,16) is safe walkable');
  // Reserved FF-4 targets: fishing water target (25,9) above jetty (25,10);
  // fossil ammonite target (34,17) above path access (34,18).
  assert.equal(tileAt(25, 9), 799, 'reserved fishing target is blocked sea water');
  assert.equal((word(25, 9) >> PROP_SHIFT) & (1 << 1), 1 << 1, 'fishing target keeps water property');
  assert.equal(safeWalkable(25, 10), true, 'fishing target has walkable dry jetty access');
  assert.equal(tileAt(34, 17), 842, 'reserved fossil target is ammonite bottom-left');
  assert.equal(isWalkableWord(word(34, 17)), false, 'fossil landmark is non-walkable');
  assert.equal(safeWalkable(34, 18), true, 'fossil target has walkable dry path access');

  // W3-A additive A2 boundary: (47,10) is the gated A2->A3 departure trigger
  // and (46,10) is the ungated A3->A2 arrival. A four-cell dry sand extension
  // along row 10 from (44,10) connects both to the existing Bay route without
  // changing any prior walkable, wild or landmark cell.
  for (const x of [44, 45, 46, 47]) {
    assert.equal(tileAt(x, 10), 807, `A2 boundary (${x},10) is dry sand GID 807`);
    assert.equal(safeWalkable(x, 10), true, `A2 boundary (${x},10) is safe walkable`);
  }

  // Bay walking graph: 92 walkable cells (6 wild: 88 original plus four
  // additive A2 boundary cells), all reachable from the quiet landing,
  // spanning all nine chunks; safe route reaches landmarks.
  const bayReach = bfsReachable(word, 24, 10);
  assert.ok(bayReach.has('24,10') && bayReach.has('24,11'));
  assert.ok(bayReach.has('25,10'), 'fishing target access (25,10) reaches from the landing');
  assert.ok(bayReach.has('34,18'), 'fossil target access (34,18) reaches from the landing');
  let bayWalkable = 0;
  let bayWild = 0;
  const bayChunks = new Set();
  const bayTiles = new Set();
  for (let y = 8; y <= 19; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      if (!isWalkableWord(word(x, y))) continue;
      bayWalkable += 1;
      bayTiles.add(tileAt(x, y));
      if (wildWalkable(x, y)) bayWild += 1;
      bayChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(bayWalkable, 92, 'Bay has 92 walkable cells including the four A2 boundary cells');
  assert.equal(bayWild, 6, 'Bay has six marked wild cells (tracks pair + tidal pool)');
  assert.equal(bayReach.size, bayWalkable, 'all Bay walkable cells connect to the landing');
  assert.deepEqual([...bayChunks].sort((a, b) => a - b),
    [67, 68, 69, 99, 100, 101, 131, 132, 133], 'Bay reaches all nine chunks');
  for (const key of bayReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 24 && x <= 47 && y >= 8 && y <= 19,
      `Bay walking stays inside its bounds: (${x},${y})`);
  }
  // A2/A3 boundary: only the named row-10 departure/arrival cells on x=47
  // are walkable; (47,11) and every other x=47 cell stay solid, and no
  // walkable x47|x48 pair exists so ordinary walking cannot cross areas.
  for (let y = 8; y <= 19; y += 1) {
    if (y !== 10) {
      assert.equal(isWalkableWord(word(47, y)), false, `east edge (47,${y}) stays solid`);
    }
    assert.equal(isWalkableWord(word(47, y)) && isWalkableWord(word(48, y)), false,
      `no walkable A2/A3 boundary pair on row ${y}`);
  }
  assert.equal(isWalkableWord(word(47, 10)), true, 'A2 departure (47,10) is walkable');
  assert.equal(isWalkableWord(word(47, 11)), false, 'A2 (47,11) stays solid beside A3 return');
  assert.equal(isWalkableWord(word(48, 10)), false, 'A3 (48,10) stays solid beside A2 departure');
  assert.equal(mapInBounds(24, 10) && mapInBounds(49, 10) && !mapInBounds(72, 10), true);
  const declaredWarps = new Set([
    '20,10->24,10', '24,11->20,9', // A1<->A2 two-way boarding
    '47,10->49,10', '48,11->46,10', // A2<->A3 W3-A gated entry / ungated return
    '60,19->60,21', '61,20->60,18', // A3<->A4 W4-A gated entry / ungated return
    '48,26->46,26', '47,27->49,26', // A4<->A5 W5-A gated entry / ungated return
    '36,31->36,33', '37,32->36,30', // A5<->A6 W6-A gated entry / ungated return
    '47,38->49,38', '48,39->46,38', // A6<->A7 W7-A gated entry / ungated return
  ]);
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      const targetKnown = (x >= 8 && x <= 23 && y <= 11) ||
        (x >= 24 && x <= 47 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 32 && y <= 43) ||
        (x >= 48 && x <= 71 && y >= 32 && y <= 43);
      if (!targetKnown) {
        assert.ok(script.x < 8 && script.y < 8,
          `only dormant pre-area west-room demo warps leave known areas (${x},${y})`);
        continue;
      }
      assert.ok(declaredWarps.has(`${script.x},${script.y}->${x},${y}`),
        `warp (${script.x},${script.y})->(${x},${y}) is a declared link`);
    }
  }

  // Local face/stand scripts and quiet arrivals.
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(20, 10), 'on stand; if flag_beta_complete warp 24 10;',
    'A1 board fresh-A departure is guarded by flag_beta_complete');
  assert.equal(oneAt(24, 11), 'on stand; warp 20 9;', 'A2 return is ungated');
  assert.equal(oneAt(47, 10), 'on stand; if flag_shellstone_complete warp 49 10;',
    'A2 departure to Huskfield is guarded by flag_shellstone_complete');
  assert.equal(oneAt(28, 11), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(27, 10),
    'on face; if station 1 busy say {Another box|holds your lure}; if station 1 busy stop; station 1;');
  assert.equal(oneAt(28, 12),
    'on face; if stage 1 0 plant 1; if stage 1 1 say {Growing}; if stage 1 1 stop; if stage 1 2 say {Growing}; if stage 1 2 stop; harvest 1; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(44, 16),
    'on face; if flag_shellstone_complete say {Bay cleared}; if flag_shellstone_complete stop; train 25;',
    'boss face is repeat-safe: cleared line and stop after flag_shellstone_complete, otherwise train row 25');
  for (const [x, y] of [[20, 9], [24, 10], [46, 10]]) {
    assert.equal(scriptsAt(x, y).length, 0, `arrival (${x},${y}) has no trigger/auto-warp`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `arrival (${x},${y}) has no NPC script`);
  }
  // FF-4: explicit field face scripts at the two reserved targets only.
  assert.equal(oneAt(25, 9), 'on face; field 0;',
    'fishing target (25,9) faces the jetty fish source');
  assert.equal(oneAt(34, 17), 'on face; field 1;',
    'fossil target (34,17) faces the tide fossil source');
  const fieldObjects = [...worldMap.scripts, ...worldMap.npcs]
    .filter((obj) => typeof obj.script === 'string' && /\bfield\s+\d+/.test(obj.script));
  const bayFieldObjects = fieldObjects.filter((obj) =>
    obj.x >= bay.area.min_x && obj.x <= bay.area.max_x &&
    obj.y >= bay.area.min_y && obj.y <= bay.area.max_y);
  assert.deepEqual(
    bayFieldObjects.map((obj) => [obj.x, obj.y, obj.script]).sort((a, b) => a[1] - b[1] || a[0] - b[0]),
    [[25, 9, 'on face; field 0;'], [34, 17, 'on face; field 1;']],
    'only the two reserved Bay face targets carry field scripts');

  // Trainer 25 is the shipping BiggestSquid level 10 row, appended after the
  // unchanged 0..24 beta rows (trainer 24 remains ardu at level 8).
  const opponents = fs.readFileSync(path.join(ROOT, 'data/opponents.csv'), 'utf8').trim().split(/\r?\n/);
  assert.equal(opponents.length - 1, 31, 'opponents.csv has rows 0..30');
  assert.match(opponents[25], /^ardu,ardu,ardu,8,0,0,/,
    'row 24 stays the Beta boss ardu at level 8');
  assert.match(opponents[26], /^biggestsquid,none,none,10,0,0,/,
    'row 25 is the single BiggestSquid at level 10');
  assert.match(opponents[27], /^scattercrab,none,none,12,0,0,/,
    'row 26 is the single shipping ScatterCrab at level 12');
  assert.match(opponents[28], /^dragon,none,none,14,0,0,/,
    'row 27 is the single dragon at level 14');
  assert.match(opponents[29], /^zap,none,none,16,0,0,/,
    'row 28 is the final single zap at level 16');
  assert.match(opponents[30], /^skull,none,none,18,0,0,/,
    'row 29 is the shipping Crystal skull at level 18');
  assert.match(opponents[31], /^shattercrab,none,none,20,0,0,/,
    'row 30 is the shipping Fossil shattercrab at level 20');
});

test('Shellstone Bay ships the water-weighted roster, distinct offers, water plot and trainer 25 progression', () => {
  const bay = bayContract;
  const allowed = new Set(bay.encounters.allowed_species);
  assert.deepEqual(bay.encounters.allowed_species, [0, 3, 6, 9, 14],
    'Bay ships the stable species 0,3,6,9,14');
  assert.deepEqual([bay.encounters.level_min, bay.encounters.level_max], [4, 6],
    'Bay encounters span levels 4..6');
  assert.equal(bay.encounters.table_count, 5);
  assert.equal(bay.encounters.slots_per_table, 10);
  assert.deepEqual(bay.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]],
    'Bay authors base plus lure groups 0..3 in order');
  for (const table of bay.encounters.table) {
    assert.equal(table.species.length, 10, `Bay table ${table.name} has ten slots`);
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Bay table ${table.name} species ${species} is allowed`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Bay tables');
    }
  }
  // Water-weighted base: squid (6) and SkitterCrab (3) lead the shore mix and
  // all five stable species remain represented.
  const base = bay.encounters.table.find((t) => t.lure_type < 0);
  const counts = new Map();
  for (const species of base.species) counts.set(species, (counts.get(species) ?? 0) + 1);
  assert.ok((counts.get(6) ?? 0) >= 3, 'base favors squid (6)');
  assert.ok((counts.get(3) ?? 0) >= 2, 'base favors SkitterCrab (3)');
  assert.ok(((counts.get(6) ?? 0) + (counts.get(3) ?? 0)) >= 5, 'base is water/shore weighted');
  for (const species of allowed) assert.ok(counts.has(species), `base includes species ${species}`);
  // Themed tables contain a species from their lure group: spirit bell (9),
  // water squid (6), wind SquibbleSnail (0), earth SkitterCrab/rock (3/14).
  const themed = new Map(bay.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  assert.ok(themed.get(0).species.includes(9), 'spirit table includes bell');
  assert.ok(themed.get(1).species.includes(6), 'water table includes squid');
  assert.ok(themed.get(2).species.includes(0), 'wind table includes SquibbleSnail');
  assert.ok(themed.get(3).species.includes(3) && themed.get(3).species.includes(14),
    'earth table includes SkitterCrab and rock');

  // Local table offer triples = first three distinct species per group table;
  // all four are distinct ordered triples and distinct sets.
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const bayTableOffers = [0, 1, 2, 3].map((type) => tripleOf(themed.get(type)));
  assert.ok(bayTableOffers.every((triple) => new Set(triple).size === 3),
    'each Bay table offer has three distinct species');
  assert.equal(new Set(bayTableOffers.map((t) => t.join(','))).size, 4,
    'four Bay table offer triples are distinct ordered triples');
  assert.equal(new Set(bayTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Bay table offer triples are distinct species sets');

  // Site 1 shore station keeps its W2-A identity/thresholds and ships the four
  // table-derived triples, including the water lure offer 6,3,14.
  assert.equal(bay.station.length, 1);
  const site = bay.station[0];
  assert.deepEqual(
    [site.id, site.x, site.y, site.habitat, site.tracks, site.ready, site.frame_base, site.reveal],
    [1, 27, 10, 'shore', 6, 12, 4, 'visitor'],
    'site 1 keeps W2-A station identity, thresholds and reveal');
  assert.equal(site.group.length, 4, 'site 1 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, bayTableOffers[type],
      `station lure group ${type} matches its Bay table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Bay roster');
      assert.ok(labels.some((label) => label.species === species),
        `station species ${species} has a display label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.deepEqual(site.group[1].species, [6, 3, 14], 'water lure offer is 6,3,14');
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local station species set');
  for (const group of site.group) {
    const town = contract.station[0].group.find((g) => g.lure_type === group.lure_type);
    assert.notDeepEqual(group.species, town.species,
      `Bay lure group ${group.lure_type} offers a distinct habitat triple`);
  }

  // Draw facts match the beta rates for shared species in authored order.
  assert.equal(bay.draw.chance.length, bay.encounters.allowed_species.length);
  assert.deepEqual(bay.draw.chance.map((row) => row.species), bay.encounters.allowed_species,
    'Bay draw rows cover the allowed species in authored order');
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  for (const row of bay.draw.chance) {
    assert.equal(row.percent, betaRates.get(row.species),
      `shared species ${row.species} keeps the beta draw rate`);
  }

  // Renewable water lure plot: plot 1 yields item 4 (water tier 1), and the
  // packed reward mapping carries both plots plus shared GATHER draw pairs.
  assert.deepEqual(
    [bay.plant_source.plot_index, bay.plant_source.lure_type, bay.plant_source.lure_tier,
      bay.plant_source.item_id, bay.plant_source.count],
    [1, 1, 1, 4, 1],
    'plot 1 is the water tier-1 lure source');
  const descriptor = readText('fxdata/generated/rewards.txt');
  const array = (name) => {
    const match = descriptor.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `rewards.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };
  const plotItem = array('plotItem');
  const plotCount = array('plotCount');
  assert.equal(plotItem.length, 8);
  assert.equal(plotCount.length, 8);
  assert.deepEqual(plotItem.slice(0, 2), [1, 4], 'plot rewards pin beta item 1 and Bay item 4');
  assert.deepEqual(plotCount.slice(0, 2), [1, 1], 'both plots yield one lure');
  assert.deepEqual(plotItem.slice(2, 3), [10], 'Huskfield shipping plot 2 yields item 10');
  assert.deepEqual(plotCount.slice(2, 3), [1], 'Huskfield plot yields one lure');
  assert.deepEqual(plotItem.slice(3, 4), [2], 'Dewcap shipping plot 3 yields item 2');
  assert.deepEqual(plotCount.slice(3, 4), [1], 'Dewcap plot yields one lure');
  assert.deepEqual(plotItem.slice(4, 5), [7], 'Market plot 4 yields item 7');
  assert.deepEqual(plotCount.slice(4, 5), [1], 'Market plot yields one lure');
  assert.deepEqual(plotItem.slice(5, 6), [11], 'Crystal plot 5 yields item 11');
  assert.deepEqual(plotCount.slice(5, 6), [1], 'Crystal plot yields one lure');
  assert.deepEqual(plotItem.slice(6, 7), [5], 'Fossil plot 6 yields water tier-2 item 5');
  assert.deepEqual(plotCount.slice(6, 7), [1], 'Fossil plot yields one lure');
  assert.ok(plotItem.slice(7).every((byte) => byte === 255), 'unused plots stay sentinel 255');
  assert.ok(plotCount.slice(7).every((byte) => byte === 0), 'unused plot counts stay zero');
  const rewardFixture = readText('tst/fxdatatest/generated/reward_data.hpp');
  assert.ok(rewardFixture.includes('plotSlotCount = 8;'), 'reward fixture publishes eight plot slots');
  assert.ok(rewardFixture.includes('plotItem[] PROGMEM = { 1, 4, 10, 2, 7, 11, 5'),
    'reward fixture publishes the beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil plot rewards');
  const drawPair = array('drawPair');
  const materialItem = array('materialItem');
  for (const row of bay.draw.chance) {
    assert.equal(drawPair[row.species * 2], materialItem[row.species],
      `species ${row.species} GATHER draw item matches its material item`);
    assert.equal(drawPair[row.species * 2 + 1], row.percent,
      `species ${row.species} GATHER draw rate matches the shared fact`);
  }
  for (const fieldOnly of [17, 18]) {
    assert.deepEqual(drawPair.slice(fieldOnly * 2, fieldOnly * 2 + 2), [255, 0],
      `field-only species ${fieldOnly} stays out of wild GATHER draws`);
  }
  for (const row of marketCityContract.draw.chance) {
    assert.equal(drawPair[row.species * 2], materialItem[row.species],
      `Market species ${row.species} GATHER draw item matches its material item`);
    assert.equal(drawPair[row.species * 2 + 1], row.percent,
      `Market species ${row.species} GATHER draw rate matches the contract`);
  }

  // Boss contract, appended trainer row 25 and append-only flag allocation.
  assert.deepEqual(
    [bay.boss.species, bay.boss.level, bay.boss.trainer_row, bay.boss.trainer,
      bay.boss.gather_allowed, bay.boss.escape_allowed, bay.boss.repeat_reward,
      bay.boss.victory_flag],
    [8, 10, 25, true, false, false, false, 'flag_shellstone_complete'],
    'Bay boss is single BiggestSquid level 10 on trainer row 25');
  const opponentsSource = readText('fxdata/generated/opponents.txt');
  const seedBytes = (index) => {
    const match = opponentsSource.match(
      new RegExp(`uint8_t opponent_seed_${index}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `opponents.txt declares row ${index}`);
    return match[1].split(',').map((v) => v.trim()).filter((v) => v !== '').map(Number);
  };
  const row24 = seedBytes(24);
  const row25 = seedBytes(25);
  assert.equal(row24[0], 31);
  assert.equal(row24[1], 8, 'row 24 stays ardu at level 8');
  assert.equal(row25[0], 8, 'row 25 species is BiggestSquid (8)');
  assert.equal(row25[1], 10, 'row 25 level is 10');
  assert.equal(row25[3], 255, 'row 25 is a single creature');
  const row26 = seedBytes(26);
  assert.equal(row26[0], 4, 'row 26 shipping species is ScatterCrab (4)');
  assert.equal(row26[1], 12, 'row 26 shipping level is 12');
  assert.equal(row26[3], 255, 'row 26 is a single creature');
  assert.ok(opponentsSource.includes('opponent_seed_28['),
    'final opponent row 28 appends after row 27');
  assert.ok(opponentsSource.includes('opponent_seed_29['),
    'shipping Crystal opponent row 29 appends after row 28');
  assert.ok(opponentsSource.includes('opponent_seed_30['),
    'shipping Fossil opponent row 30 appends after row 29');
  assert.ok(!opponentsSource.includes('opponent_seed_31['), 'no opponent rows after 30');
  const opponentFixture = readText('tst/fxdatatest/generated/opponent_data.hpp');
  assert.ok(opponentFixture.includes('opponentSeedCount = 31;'),
    'packed opponent fixture keeps rows 0..30');

  const flagsHeader = readText('src/flags/flags.hpp');
  const generatedFlags = [...flagsHeader.matchAll(/uint16_t (flag_[a-z0-9_]+) = (\d+);/g)]
    .map((match) => [match[1], Number(match[2])]);
  assert.deepEqual(generatedFlags, [
    ['flag_beta_complete', 0], ['flag_door', 1], ['flag_gift', 2],
    ['flag_lesson', 3], ['flag_started', 4], ['flag_shellstone_complete', 5],
    ['flag_huskfield_complete', 6], ['flag_dewcap_complete', 7],
    ['flag_market_complete', 8], ['flag_crystal_complete', 9],
    ['flag_fossil_complete', 10],
    ['flag_arena_market_0', 12], ['flag_arena_market_1', 13],
    ['flag_arena_market_2', 14],
  ], 'base/area flags 0..10 stay put and arena flags stay fixed at 12..14');

  // Repeat-safe victory: trainer_win guards trainer 24 before 25, only
  // trainer_win sets flag_shellstone_complete, and the boss face prints the
  // cleared line + stop under the flag before train 25.
  const handlers = [...worldMap.npcs, ...worldMap.scripts]
    .map((obj) => obj.script).filter((text) => typeof text === 'string');
  const trainerWin = handlers.find((text) => text.startsWith('on trainer_win;'));
  const bayBossFace = handlers.find((text) => text.startsWith(
    'on face; if flag_shellstone_complete'));
  assert.ok(trainerWin && bayBossFace, 'trainer_win and Bay boss face exist');
  assert.ok(trainerWin.includes('if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE};'),
    'trainer 24 branch keeps the A1 beta outcome');
  assert.ok(trainerWin.includes('if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared};'),
    'trainer 25 branch sets Shellstone completion and a short clear page');
  assert.ok(trainerWin.indexOf('if trainer 24 set flag_beta_complete;') <
    trainerWin.indexOf('if trainer 25 set flag_shellstone_complete;'),
    'trainer 24 guards precede trainer 25 guards');
  assert.ok(bayBossFace.indexOf('if flag_shellstone_complete say {Bay cleared};') <
    bayBossFace.indexOf('if flag_shellstone_complete stop;') &&
    bayBossFace.indexOf('if flag_shellstone_complete stop;') < bayBossFace.indexOf('train 25;'),
    'boss face clears/stop under the flag before train 25');
  assert.ok(bayBossFace.endsWith('train 25;'));
  const setters = handlers.filter((text) => /\bset flag_shellstone_complete\b/.test(text));
  assert.deepEqual(setters, [trainerWin],
    'only trainer_win sets flag_shellstone_complete');
  // Say lines fit the 18-character page line cap for every authored handler.
  for (const obj of [...worldMap.npcs, ...worldMap.scripts]) {
    if (typeof obj.script !== 'string') continue;
    for (const match of obj.script.matchAll(/say \{([^}]*)\}/g)) {
      for (const line of match[1].split('|')) {
        assert.ok([...line].length <= 18, `say line exceeds 18 chars: ${line}`);
      }
    }
  }
});


// ---------------------------------------------------------------------------
// W3-A · Huskfield Village terrain, landmarks and gated two-way link
// (CreatureGathererFX-jp8.12.5).
// ---------------------------------------------------------------------------
test('Huskfield Village contract, terrain, landmarks, links and sealed south edge', () => {
  const h = huskfieldContract;
  assert.equal(h.contract, 'area');
  assert.equal(h.slug, 'huskfield-village');
  assert.equal(h.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [h.area.min_x, h.area.max_x, h.area.min_y, h.area.max_y],
    [48, 71, 8, 19],
  );
  assert.deepEqual(
    [h.area.start_x, h.area.start_y, h.area.rest_x, h.area.rest_y,
      h.area.box_x, h.area.box_y, h.area.plant_x, h.area.plant_y,
      h.area.boss_x, h.area.boss_y],
    [49, 10, 53, 11, 52, 10, 53, 12, 64, 10],
  );
  assert.deepEqual(
    [h.plant_source.plot_index, h.plant_source.lure_type, h.plant_source.lure_tier,
      h.plant_source.item_id, h.plant_source.count],
    [2, 3, 1, 10, 1],
    'Huskfield plot index 2 yields earth tier-1 item 10',
  );
  assert.deepEqual(
    [h.boss.species, h.boss.level, h.boss.trainer_row, h.boss.trainer,
      h.boss.gather_allowed, h.boss.escape_allowed, h.boss.repeat_reward,
      h.boss.victory_flag],
    [4, 12, 26, true, false, false, false, 'flag_huskfield_complete'],
    'Huskfield boss is single ScatterCrab level 12 on trainer row 26');
  const links = h.link;
  assert.equal(links.length, 2, 'exactly the two A2<->A3 links are declared');
  assert.deepEqual(links[0], {
    from: 'shellstone-bay', x: 47, y: 10, to: 'huskfield-village',
    arrive_x: 49, arrive_y: 10, flag: 'flag_shellstone_complete',
  }, 'A2->A3 departure is gated by flag_shellstone_complete');
  assert.deepEqual(links[1], {
    from: 'huskfield-village', x: 48, y: 11, to: 'shellstone-bay',
    arrive_x: 46, arrive_y: 10,
  }, 'A3->A2 return is ungated');
  assert.equal(h.station.length, 1);
  const allowed = new Set(h.encounters.allowed_species);
  assert.deepEqual(h.encounters.allowed_species, [3, 9, 12, 14],
    'Huskfield roster is the shipping-safe [3,9,12,14]');
  for (const species of h.encounters.allowed_species) {
    assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Huskfield');
  }
  assert.deepEqual([h.encounters.level_min, h.encounters.level_max], [6, 8]);
  assert.equal(h.encounters.table_count, 5);
  assert.equal(h.encounters.slots_per_table, 10);
  assert.deepEqual(h.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]]);
  const finalHuskTables = [
    [3, 12, 14, 3, 12, 14, 3, 12, 9, 3],
    [9, 12, 3, 12, 3, 14, 12, 3, 9, 14],
    [12, 14, 3, 12, 14, 3, 12, 14, 9, 3],
    [14, 9, 3, 14, 12, 3, 14, 12, 9, 3],
    [14, 12, 9, 14, 12, 3, 14, 12, 14, 9],
  ];
  assert.deepEqual(h.encounters.table.map((t) => t.species), finalHuskTables,
    'Huskfield ships the final earth/plant-weighted tables');
  const earthPlant = new Set([3, 12, 14]);
  for (const table of h.encounters.table) {
    assert.equal(table.species.length, 10, `Huskfield table ${table.name} has ten slots`);
    let weighted = 0;
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Huskfield table ${table.name} uses roster species`);
      if (earthPlant.has(species)) weighted += 1;
    }
    assert.ok(weighted >= 8, `Huskfield table ${table.name} is earth/plant weighted`);
  }
  const baseCounts = new Map();
  for (const species of h.encounters.table[0].species) {
    baseCounts.set(species, (baseCounts.get(species) ?? 0) + 1);
  }
  assert.ok((baseCounts.get(3) ?? 0) >= 3 && (baseCounts.get(12) ?? 0) >= 3,
    'Huskfield base table favors SkitterCrab (3) and hedge (12)');
  for (const species of allowed) assert.ok(baseCounts.has(species), `base includes species ${species}`);
  assert.equal(h.draw.chance.length, h.encounters.allowed_species.length);
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  assert.deepEqual(h.draw.chance.map((row) => row.species), h.encounters.allowed_species);
  for (const row of h.draw.chance) {
    assert.equal(row.percent, betaRates.get(row.species),
      `Huskfield shared species ${row.species} keeps its beta draw rate`);
  }
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const huskThemed = new Map(h.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  const huskTableOffers = [0, 1, 2, 3].map((type) => tripleOf(huskThemed.get(type)));
  assert.deepEqual(huskTableOffers,
    [[9, 12, 3], [12, 14, 3], [14, 9, 3], [14, 12, 9]],
    'Huskfield table-derived station offers pin final triples');
  assert.equal(new Set(huskTableOffers.map((t) => t.join(','))).size, 4,
    'four Huskfield table offer triples are distinct ordered triples');
  assert.equal(new Set(huskTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Huskfield table offer triples are distinct species sets');
  const site = h.station[0];
  assert.deepEqual(
    [site.id, site.x, site.y, site.habitat, site.tracks, site.ready, site.frame_base, site.reveal],
    [2, 52, 10, 'village', 6, 12, 4, 'visitor'],
    'site 2 keeps the W3-A village station identity, thresholds and reveal');
  assert.equal(site.group.length, 4, 'site 2 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  const labelSpecies = new Set([
    ...labels.map((label) => label.species),
    ...((h.labels && h.labels.creature) || []).map((label) => label.species),
  ]);
  assert.ok(h.labels && h.labels.creature.some((label) => label.species === 12 &&
    label.text === 'hedge' && label.width === 25),
  'Huskfield contract supplies the hedge display width for site 2');
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, huskTableOffers[type],
      `station lure group ${type} matches its Huskfield table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Huskfield roster');
      assert.ok(labelSpecies.has(species), `station species ${species} has a display label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local Huskfield station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local Huskfield station species set');
  for (const group of site.group) {
    const town = contract.station[0].group.find((g) => g.lure_type === group.lure_type);
    const bay = bayContract.station[0].group.find((g) => g.lure_type === group.lure_type);
    assert.notDeepEqual(group.species, town.species,
      `Huskfield lure group ${group.lure_type} differs from the town triple`);
    assert.notDeepEqual(group.species, bay.species,
      `Huskfield lure group ${group.lure_type} differs from the Bay triple`);
  }
  const stationsSource = readText('fxdata/generated/stations.txt');
  const stationArray = (name) => {
    const match = stationsSource.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `stations.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };
  assert.deepEqual(stationArray('count'), [7], 'station descriptor keeps seven sites');
  assert.deepEqual(stationArray('siteId').slice(0, 3), [0, 1, 2]);
  assert.deepEqual(stationArray('siteX').slice(0, 3), [9, 27, 52]);
  assert.deepEqual(stationArray('siteY').slice(0, 3), [2, 10, 10]);
  assert.deepEqual(stationArray('groupMask').slice(0, 3), [15, 15, 15],
    'site 2 offers all four lure groups in the packed descriptor');
  assert.deepEqual(stationArray('groupSpecies').slice(24, 36),
    [9, 12, 3, 12, 14, 3, 14, 9, 3, 14, 12, 9],
    'packed site 2 group triples match the final Huskfield table offers');
  assert.deepEqual(stationArray('siteId').slice(3, 4), [3], 'W4-A site 3 appends');
  assert.deepEqual(stationArray('siteId').slice(4, 5), [4], 'W5-A site 4 appends');
  assert.deepEqual(stationArray('siteId').slice(5, 6), [5], 'W6-A site 5 appends');
  assert.deepEqual(stationArray('siteId').slice(6), [6], 'W7-A site 6 appends');

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;

  assert.equal(tileAt(49, 10), 777, 'entry/start (49,10) is dry trail');
  assert.equal(safeWalkable(49, 10), true, 'arrival (49,10) is safe walkable');
  assert.equal(tileAt(48, 11), 778, 'return trigger (48,11) is dry lane');
  assert.equal(safeWalkable(48, 11), true, 'return trigger (48,11) is safe walkable');
  assert.equal(tileAt(48, 10), 776, 'A3 entry gatepost (48,10) is solid scenery');
  assert.equal(isWalkableWord(word(48, 10)), false, 'A3 (48,10) stays solid');
  assert.equal(tileAt(53, 11), 771, 'rest (53,11) is quiet safe ground');
  assert.equal(safeWalkable(53, 11), true, 'rest cell is safe walkable');
  assert.equal(tileAt(52, 10), 545, 'box/station prop (52,10) is the spare box GID');
  assert.equal((word(52, 10) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries compiled spare bit');
  assert.equal(isWalkableWord(word(52, 10)), false, 'box prop is non-walkable');
  assert.equal(tileAt(53, 12), 551, 'plot 2 (53,12) is the plantable plot GID');
  assert.equal((word(53, 12) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries compiled plantable bit');
  assert.equal(isWalkableWord(word(53, 12)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(64, 10), 785, 'boss (64,10) is the solid husk-pod landmark');
  assert.equal(isWalkableWord(word(64, 10)), false, 'boss tile is non-walkable');
  assert.equal(tileAt(63, 10), 777, 'boss approach (63,10) is dry trail');
  assert.equal(safeWalkable(63, 10), true, 'boss approach (63,10) is safe walkable');
  assert.equal(tileAt(51, 9), 783, 'house/granary door landmark is near entry');
  assert.equal(isWalkableWord(word(51, 9)), false, 'house door is non-walkable');
  assert.equal(tileAt(54, 12), 772, 'decorative seedpod ground near the plot is safe walkable');
  assert.equal(safeWalkable(54, 12), true, 'decorative seeds are not an encounter patch');

  // Huskfield walking graph: 82 walkable cells (6 wild), all reachable from
  // the entry, spanning all nine chunks; the safe route reaches landmarks and
  // bypasses the single wheat patch.
  const huskReach = bfsReachable(word, 49, 10);
  assert.ok(huskReach.has('48,11') && huskReach.has('63,10'));
  let huskWalkable = 0;
  let huskWild = 0;
  const huskChunks = new Set();
  const huskTiles = new Set();
  const wildCells = [];
  for (let y = 8; y <= 19; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      if (!isWalkableWord(word(x, y))) continue;
      huskWalkable += 1;
      huskTiles.add(tileAt(x, y));
      if (wildWalkable(x, y)) {
        huskWild += 1;
        wildCells.push(`${x},${y}`);
      }
      huskChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(huskWalkable, 85, 'Huskfield has 85 walkable cells (82 original plus 3 A3/A4 boundary cells)');
  assert.equal(huskWild, 6, 'Huskfield has one six-cell marked encounter patch');
  assert.equal(huskReach.size, huskWalkable, 'all Huskfield walkable cells connect to the entry');
  const expectedWild = [];
  for (let y = 14; y <= 15; y += 1) for (let x = 57; x <= 59; x += 1) expectedWild.push(`${x},${y}`);
  assert.deepEqual(wildCells.sort(), expectedWild.sort(),
    'Huskfield wild cells are the single wheat patch at x57..59,y14..15');
  assert.deepEqual([...huskChunks].sort((a, b) => a - b),
    [70, 71, 72, 102, 103, 104, 134, 135, 136], 'Huskfield reaches all nine chunks');
  for (const key of huskReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 48 && x <= 71 && y >= 8 && y <= 19,
      `Huskfield walking stays inside its bounds: (${x},${y})`);
  }
  // Safe connectivity excludes only the visible wheat patch; every landmark
  // approach and the return trigger remain on safe ground.
  const safeHusk = new Set([...huskReach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return !wildWalkable(x, y);
  }));
  const safeSeen = new Set(['49,10']);
  const queue = [[49, 10]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${x + dx},${y + dy}`;
      if (safeHusk.has(key) && !safeSeen.has(key)) {
        safeSeen.add(key);
        queue.push([x + dx, y + dy]);
      }
    }
  }
  assert.equal(safeSeen.size, safeHusk.size, 'all 79 safe Huskfield cells connect to the entry');
  for (const [name, x, y] of [
    ['arrival', 49, 10], ['return', 48, 11], ['rest', 53, 11],
    ['box approach', 52, 11], ['plant approach', 52, 12],
    ['boss approach', 63, 10], ['door approach', 51, 10],
    ['wild patch north approach', 58, 13], ['wild patch south approach', 58, 16],
    ['A4 connector', 60, 17], ['A4 arrival', 60, 18], ['A4 departure', 60, 19],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe Huskfield route reaches ${name} (${x},${y})`);
  }
  // Every visible library GID on the authored terrain carries its explicit
  // TSX role; only shared library GIDs and the pinned box/plant props are used.
  const props = new Map();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    const values = {};
    for (const prop of match[2].matchAll(/name="(\w+)" type="bool" value="(true|false)"/g)) {
      values[prop[1]] = prop[2] === 'true';
    }
    props.set(Number(match[1]) + 1, values);
  }
  for (const gid of huskTiles) {
    assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
      `Huskfield terrain GID ${gid} is shared library art or a pinned prop`);
    assert.ok(props.has(gid), `Huskfield terrain GID ${gid} has explicit TSX properties`);
  }
  assert.equal(props.get(771).walkable, true);
  assert.equal(props.get(774).walkable, true);
  assert.equal(props.get(774).encounter, true);
  assert.equal(props.get(785).walkable, false);
  assert.equal(props.get(783).walkable, false);

  // A3/A4 additive boundary: (60,17) connector, (60,18) arrival and
  // (60,19) departure are safe walkable A3 cells; every other y=19 cell stays
  // solid, A4 (60,20) stays solid beside the departure and A4 (61,20) is the
  // return trigger beside solid A3 (61,19); no ordinary walkable crossing.
  for (const [x, y] of [[60, 17], [60, 18], [60, 19]]) {
    assert.equal(isWalkableWord(word(x, y)), true, `A3 boundary (${x},${y}) is walkable`);
    assert.equal(safeWalkable(x, y), true, `A3 boundary (${x},${y}) is safe non-encounter`);
  }
  for (let x = 48; x <= 71; x += 1) {
    if (x !== 60) assert.equal(isWalkableWord(word(x, 19)), false, `south edge (${x},19) stays solid`);
    assert.equal(isWalkableWord(word(x, 19)) && isWalkableWord(word(x, 20)), false,
      `no walkable A3/A4 boundary pair on column ${x}`);
  }
  assert.equal(isWalkableWord(word(61, 19)), false, 'A3 (61,19) stays solid beside A4 return');
  assert.equal(isWalkableWord(word(60, 20)), false, 'A4 (60,20) stays solid beside A3 departure');
  assert.equal(isWalkableWord(word(61, 20)), true, 'A4 return (61,20) is walkable');
  const declaredKnownWarps = new Set([
    '20,10->24,10', '24,11->20,9',
    '47,10->49,10', '48,11->46,10',
    '60,19->60,21', '61,20->60,18',
    '48,26->46,26', '47,27->49,26',
    '36,31->36,33', '37,32->36,30',
    '47,38->49,38', '48,39->46,38', // A6<->A7 W7-A gated entry / ungated return
  ]);
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      if (x >= 48 && x <= 71 && y >= 44 && y <= 55) {
        assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens the unbuilt A8 region`);
      }
      if (y >= 56) assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens a later region`);
      const targetKnown = (x >= 8 && x <= 23 && y <= 11) ||
        (x >= 24 && x <= 47 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 32 && y <= 43) ||
        (x >= 48 && x <= 71 && y >= 32 && y <= 43);
      if (targetKnown) {
        assert.ok(declaredKnownWarps.has(`${script.x},${script.y}->${x},${y}`),
          `only declared links cross area boundaries: (${script.x},${script.y})->(${x},${y})`);
      }
    }
  }
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(48, 11), 'on stand; warp 46 10;', 'A3 return is ungated');
  assert.equal(oneAt(53, 11), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(52, 10),
    'on face; if station 2 busy say {Another box|holds your lure}; if station 2 busy stop; station 2;');
  assert.equal(oneAt(53, 12),
    'on face; if stage 2 0 plant 2; if stage 2 1 say {Growing}; if stage 2 1 stop; if stage 2 2 say {Growing}; if stage 2 2 stop; harvest 2; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(64, 10),
    'on face; if flag_huskfield_complete say {Village cleared}; if flag_huskfield_complete stop; train 26;',
    'boss face is repeat-safe: cleared line and stop under flag_huskfield_complete, otherwise train row 26');
  assert.equal(oneAt(60, 19), 'on stand; if flag_huskfield_complete warp 60 21;',
    'A3 departure to Dewcap Grove is guarded by flag_huskfield_complete');
  for (const [x, y] of [[49, 10], [46, 10], [60, 18]]) {
    assert.equal(scriptsAt(x, y).length, 0, `arrival (${x},${y}) has no trigger/auto-warp`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `arrival (${x},${y}) has no NPC script`);
  }
  const bossFace = worldMap.scripts.find((s) => s.x === 64 && s.y === 10).script;
  assert.ok(bossFace.indexOf('if flag_huskfield_complete say {Village cleared};') <
    bossFace.indexOf('if flag_huskfield_complete stop;') &&
    bossFace.indexOf('if flag_huskfield_complete stop;') < bossFace.indexOf('train 26;'),
    'Huskfield boss face clears/stops under the flag before train 26');
  assert.ok(bossFace.endsWith('train 26;'));

  // Shipping trainer row 26 and append-only flag id 6.
  const opponentsSource = readText('fxdata/generated/opponents.txt');
  const row26 = opponentsSource.match(/uint8_t opponent_seed_26\[\] = \{([^}]*)\};/);
  assert.ok(row26, 'opponents.txt declares row 26');
  const seed26 = row26[1].split(',').map((v) => Number(v.trim()));
  assert.equal(seed26[0], 4, 'row 26 species is ScatterCrab (4)');
  assert.equal(seed26[1], 12, 'row 26 level is 12');
  assert.equal(seed26[3], 255, 'row 26 is a single creature');
  const flagsHeader = readText('src/flags/flags.hpp');
  assert.match(flagsHeader, /uint16_t flag_huskfield_complete = 6;/,
    'flag_huskfield_complete appends at id 6 after Shellstone');

  // trainer_win global: preserve trainer 24/25 branches, append trainer 26
  // completion branch within the existing 128-byte global slot.
  const handlers = [...worldMap.npcs, ...worldMap.scripts]
    .map((obj) => obj.script).filter((text) => typeof text === 'string');
  const trainerWin = handlers.find((text) => text.startsWith('on trainer_win;'));
  assert.ok(trainerWin, 'trainer_win global handler exists');
  assert.ok(trainerWin.startsWith(
    'on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE}; if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared};'),
  'trainer 24 and trainer 25 branches are preserved exactly');
  assert.ok(trainerWin.includes(
    'if trainer 26 set flag_huskfield_complete; if trainer 26 say {Village cleared};'),
  'trainer 26 sets flag_huskfield_complete and the cleared page after trainer 24/25');
  assert.ok(trainerWin.includes(
    'if trainer 27 set flag_dewcap_complete; if trainer 27 say {Grove cleared};'),
  'trainer 27 follows trainer 26');
  assert.ok(trainerWin.indexOf('if trainer 24 set flag_beta_complete;') <
    trainerWin.indexOf('if trainer 25 set flag_shellstone_complete;') &&
    trainerWin.indexOf('if trainer 25 set flag_shellstone_complete;') <
    trainerWin.indexOf('if trainer 26 set flag_huskfield_complete;'),
    'trainer 24, 25 and 26 guard branches stay in order');
  assert.deepEqual(handlers.filter((text) => /\bset flag_huskfield_complete\b/.test(text)),
    [trainerWin], 'only trainer_win sets flag_huskfield_complete');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  const trainerWinBlob = scriptsHeader.match(/uint8_t blob2051\[\] = \{([^}]*)\};/);
  assert.ok(trainerWinBlob, 'generated scripts.hpp declares global slot 2051');
  const trainerWinBytes = trainerWinBlob[1].split(',').filter((v) => v.trim() !== '').length;
  assert.ok(trainerWinBytes > 0 && trainerWinBytes <= 128,
    `trainer_win global slot uses ${trainerWinBytes}/128 bytes`);
});


// ---------------------------------------------------------------------------
// W4-A · Dewcap Grove terrain, landmarks and gated two-way link
// (CreatureGathererFX-jp8.12.8).
// ---------------------------------------------------------------------------
test('Dewcap Grove contract, terrain, landmarks, links and sealed west edge', () => {
  const d = dewcapContract;
  assert.equal(d.contract, 'area');
  assert.equal(d.slug, 'dewcap-grove');
  assert.equal(d.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [d.area.min_x, d.area.max_x, d.area.min_y, d.area.max_y],
    [48, 71, 20, 31],
  );
  assert.deepEqual(
    [d.area.start_x, d.area.start_y, d.area.rest_x, d.area.rest_y,
      d.area.box_x, d.area.box_y, d.area.plant_x, d.area.plant_y,
      d.area.boss_x, d.area.boss_y],
    [60, 21, 56, 23, 57, 21, 56, 24, 52, 26],
  );
  assert.deepEqual(
    [d.plant_source.plot_index, d.plant_source.lure_type, d.plant_source.lure_tier,
      d.plant_source.item_id, d.plant_source.count],
    [3, 0, 2, 2, 1],
    'Dewcap plot index 3 yields spirit tier-2 item 2',
  );
  assert.deepEqual(
    [d.boss.species, d.boss.level, d.boss.trainer_row, d.boss.trainer,
      d.boss.gather_allowed, d.boss.escape_allowed, d.boss.repeat_reward,
      d.boss.victory_flag],
    [29, 14, 27, true, false, false, false, 'flag_dewcap_complete'],
    'Dewcap boss is single dragon level 14 on trainer row 27');
  const links = d.link;
  assert.equal(links.length, 2, 'exactly the two A3<->A4 links are declared; no A5 link');
  assert.deepEqual(links[0], {
    from: 'huskfield-village', x: 60, y: 19, to: 'dewcap-grove',
    arrive_x: 60, arrive_y: 21, flag: 'flag_huskfield_complete',
  }, 'A3->A4 departure is gated by flag_huskfield_complete');
  assert.deepEqual(links[1], {
    from: 'dewcap-grove', x: 61, y: 20, to: 'huskfield-village',
    arrive_x: 60, arrive_y: 18,
  }, 'A4->A3 return is ungated');
  for (const link of links) {
    assert.notEqual(link.to, 'market-city', 'exit west to A5 stays sealed');
    assert.ok(link.arrive_x >= 48, 'no A3/A4 link arrives west into A5 bounds');
  }
  assert.equal(d.station.length, 1);
  const allowed = new Set(d.encounters.allowed_species);
  assert.deepEqual(d.encounters.allowed_species, [0, 6, 9, 12, 13],
    'Dewcap roster is the shipping-safe [0,6,9,12,13]');
  for (const species of d.encounters.allowed_species) {
    assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Dewcap');
  }
  assert.deepEqual([d.encounters.level_min, d.encounters.level_max], [8, 10]);
  assert.equal(d.encounters.table_count, 5);
  assert.equal(d.encounters.slots_per_table, 10);
  assert.deepEqual(d.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]]);
  const finalDewTables = [
    [9, 6, 12, 9, 6, 12, 9, 13, 12, 0],
    [9, 12, 6, 9, 12, 9, 6, 12, 13, 0],
    [6, 9, 0, 6, 6, 9, 12, 6, 12, 9],
    [13, 9, 6, 9, 6, 12, 9, 6, 12, 13],
    [12, 9, 13, 12, 9, 12, 6, 9, 12, 6],
  ];
  assert.deepEqual(d.encounters.table.map((t) => t.species), finalDewTables,
    'Dewcap ships the final spirit/water/plant-weighted tables');
  const spiritWaterPlant = new Set([6, 9, 12]);
  for (const table of d.encounters.table) {
    assert.equal(table.species.length, 10, `Dewcap table ${table.name} has ten slots`);
    let weighted = 0;
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Dewcap table ${table.name} uses roster species`);
      if (spiritWaterPlant.has(species)) weighted += 1;
    }
    assert.ok(weighted >= 8, `Dewcap table ${table.name} is spirit/water/plant weighted`);
  }
  const baseCounts = new Map();
  for (const species of d.encounters.table[0].species) {
    baseCounts.set(species, (baseCounts.get(species) ?? 0) + 1);
  }
  assert.ok((baseCounts.get(9) ?? 0) >= 2 && (baseCounts.get(12) ?? 0) >= 2 &&
    (baseCounts.get(6) ?? 0) >= 2, 'Dewcap base table favors bell, hedge and squid');
  for (const species of allowed) assert.ok(baseCounts.has(species), `base includes species ${species}`);
  assert.equal(d.draw.chance.length, d.encounters.allowed_species.length);
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  assert.deepEqual(d.draw.chance.map((row) => row.species), d.encounters.allowed_species);
  for (const row of d.draw.chance) {
    assert.equal(row.percent, betaRates.get(row.species),
      `Dewcap shared species ${row.species} keeps its beta draw rate`);
  }
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const dewThemed = new Map(d.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  const dewTableOffers = [0, 1, 2, 3].map((type) => tripleOf(dewThemed.get(type)));
  assert.deepEqual(dewTableOffers,
    [[9, 12, 6], [6, 9, 0], [13, 9, 6], [12, 9, 13]],
    'Dewcap table-derived station offers pin final triples');
  assert.equal(new Set(dewTableOffers.map((t) => t.join(','))).size, 4,
    'four Dewcap table offer triples are distinct ordered triples');
  assert.equal(new Set(dewTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Dewcap table offer triples are distinct species sets');
  const site = d.station[0];
  assert.deepEqual([site.id, site.x, site.y, site.habitat, site.tracks, site.ready,
    site.frame_base, site.reveal], [3, 57, 21, 'grove', 6, 12, 4, 'visitor']);
  assert.equal(site.group.length, 4, 'site 3 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  const labelSpecies = new Set([
    ...labels.map((label) => label.species),
    ...((huskfieldContract.labels && huskfieldContract.labels.creature) || []).map((label) => label.species),
  ]);
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, dewTableOffers[type],
      `station lure group ${type} matches its Dewcap table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Dewcap roster');
      assert.ok(labelSpecies.has(species), `station species ${species} has a label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local Dewcap station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local Dewcap station species set');
  for (const group of site.group) {
    for (const [name, other] of [['town', contract.station[0]], ['Bay', bayContract.station[0]],
      ['Huskfield', huskfieldContract.station[0]]]) {
      const previous = other.group.find((g) => g.lure_type === group.lure_type);
      assert.notDeepEqual(group.species, previous.species,
        `Dewcap lure group ${group.lure_type} differs from the ${name} triple`);
    }
  }
  const stationsSource = readText('fxdata/generated/stations.txt');
  const stationArray = (name) => {
    const match = stationsSource.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `stations.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };
  assert.deepEqual(stationArray('count'), [7], 'station descriptor keeps seven sites');
  assert.deepEqual(stationArray('siteId').slice(0, 4), [0, 1, 2, 3]);
  assert.deepEqual(stationArray('siteX').slice(0, 4), [9, 27, 52, 57]);
  assert.deepEqual(stationArray('siteY').slice(0, 4), [2, 10, 10, 21]);
  assert.deepEqual(stationArray('groupMask').slice(0, 4), [15, 15, 15, 15],
    'site 3 offers all four lure groups in the packed descriptor');
  assert.deepEqual(stationArray('groupSpecies').slice(36, 48),
    [9, 12, 6, 6, 9, 0, 13, 9, 6, 12, 9, 13],
    'packed site 3 group triples match the final Dewcap table offers');
  assert.deepEqual(stationArray('siteId').slice(4, 5), [4], 'W5-A site 4 appends');
  assert.deepEqual(stationArray('siteId').slice(5, 6), [5], 'W6-A site 5 appends');
  assert.deepEqual(stationArray('siteId').slice(6), [6], 'W7-A site 6 appends');

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;
  const props = new Map();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    const values = {};
    for (const prop of match[2].matchAll(/name="(\w+)" type="bool" value="(true|false)"/g)) {
      values[prop[1]] = prop[2] === 'true';
    }
    props.set(Number(match[1]) + 1, values);
  }
  const waterBit = (x, y) => ((word(x, y) >> PROP_SHIFT) & (1 << 1)) !== 0;

  // Named landmarks and additive A3/A4 boundary cells.
  assert.equal(tileAt(60, 21), 777, 'entry/start (60,21) is dry trail');
  assert.equal(safeWalkable(60, 21), true, 'A4 arrival (60,21) is safe walkable');
  assert.equal(tileAt(61, 20), 778, 'A4 return trigger (61,20) is dry lane');
  assert.equal(safeWalkable(61, 20), true, 'A4 return trigger is safe walkable');
  assert.equal(tileAt(60, 20), 787, 'A4 (60,20) is solid canopy beside A3 departure');
  assert.equal(isWalkableWord(word(60, 20)), false, 'A4 (60,20) stays solid');
  assert.equal(tileAt(60, 19), 778, 'A3 departure (60,19) is walkable lane');
  assert.equal(tileAt(60, 18), 778, 'A3 arrival (60,18) is walkable lane');
  assert.equal(safeWalkable(60, 19) && safeWalkable(60, 18), true);
  assert.equal(tileAt(56, 23), 771, 'rest (56,23) is quiet safe ground');
  assert.equal(safeWalkable(56, 23), true, 'rest cell is safe walkable');
  assert.equal(tileAt(57, 21), 545, 'box/station prop (57,21) is the spare box GID');
  assert.equal((word(57, 21) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries compiled spare bit');
  assert.equal(isWalkableWord(word(57, 21)), false, 'box prop is non-walkable');
  assert.equal(tileAt(56, 24), 551, 'plot 3 (56,24) is the plantable plot GID');
  assert.equal((word(56, 24) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries compiled plantable bit');
  assert.equal(isWalkableWord(word(56, 24)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(52, 26), 790, 'boss (52,26) is a giant dewcap landmark tile');
  assert.equal(isWalkableWord(word(52, 26)), false, 'boss tile is non-walkable');
  assert.equal(tileAt(53, 26), 777, 'boss approach (53,26) is dry trail');
  assert.equal(safeWalkable(53, 26), true, 'boss approach (53,26) is safe walkable');
  // Giant spotted cap pond landmark: giant 2x2 cap at (58,25)..(59,26), pond
  // water non-walkable with white ripples/lilies only on water.
  assert.deepEqual(
    [tileAt(58, 25), tileAt(59, 25), tileAt(58, 26), tileAt(59, 26)],
    [789, 790, 791, 792], 'pond giant dewcap 2x2 landmark');
  for (let y = 25; y <= 27; y += 1) {
    for (let x = 60; x <= 62; x += 1) {
      assert.equal(isWalkableWord(word(x, y)), false, `pond water (${x},${y}) is non-walkable`);
      assert.equal(waterBit(x, y), true, `pond water (${x},${y}) has the water property`);
      assert.ok([794, 795].includes(tileAt(x, y)), `pond cell (${x},${y}) is ripples/lily water`);
    }
  }
  // Smaller caps beside a gap in the canopy are wild cap cells, and the
  // mossy encounter patch sits away from the entry path.
  for (const [x, y] of [[65, 25], [65, 26]]) {
    assert.equal(tileAt(x, y), 788, `smaller cap wild cell (${x},${y})`);
    assert.equal(wildWalkable(x, y), true, `smaller cap (${x},${y}) is wild encounter`);
  }
  const mossCells = [];
  for (let y = 27; y <= 28; y += 1) for (let x = 55; x <= 57; x += 1) mossCells.push(`${x},${y}`);
  for (const key of mossCells) {
    const [x, y] = key.split(',').map(Number);
    assert.equal(tileAt(x, y), 786, `moss patch cell ${key} is GID 786`);
    assert.equal(wildWalkable(x, y), true, `moss patch cell ${key} is wild encounter`);
  }

  // Dewcap walking graph: 69 walkable cells (61 + 8 additive A4/A5 boundary
  // connectors; 8 wild: 6 moss + 2 caps), all reachable from entry, spanning
  // all nine chunks; safe route reaches landmarks and bypasses the wild patches.
  const dewReach = bfsReachable(word, 60, 21);
  assert.ok(dewReach.has('61,20') && dewReach.has('53,26'));
  let dewWalkable = 0;
  let dewWild = 0;
  const dewChunks = new Set();
  const dewTiles = new Set();
  const wildCells = [];
  for (let y = 20; y <= 31; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      if (!isWalkableWord(word(x, y))) continue;
      dewWalkable += 1;
      dewTiles.add(tileAt(x, y));
      if (wildWalkable(x, y)) {
        dewWild += 1;
        wildCells.push(`${x},${y}`);
      }
      dewChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(dewWalkable, 69, 'Dewcap has 69 walkable cells including 8 A4/A5 boundary cells');
  assert.equal(dewWild, 8, 'Dewcap has eight wild cells (6 moss + 2 caps)');
  assert.equal(dewReach.size, dewWalkable, 'all Dewcap walkable cells connect to the entry');
  assert.deepEqual(wildCells.sort(), [...mossCells, '65,25', '65,26'].sort(),
    'Dewcap wild cells are exactly the moss patch and smaller cap gap');
  assert.deepEqual([...dewChunks].sort((a, b) => a - b),
    [166, 167, 168, 198, 199, 200, 230, 231, 232], 'Dewcap reaches all nine chunks');
  for (const key of dewReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 48 && x <= 71 && y >= 20 && y <= 31,
      `Dewcap walking stays inside its bounds: (${x},${y})`);
  }
  const safeDew = new Set([...dewReach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return !wildWalkable(x, y);
  }));
  const safeSeen = new Set(['60,21']);
  const queue = [[60, 21]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${x + dx},${y + dy}`;
      if (safeDew.has(key) && !safeSeen.has(key)) {
        safeSeen.add(key);
        queue.push([x + dx, y + dy]);
      }
    }
  }
  assert.equal(safeSeen.size, safeDew.size, 'all 61 safe Dewcap cells connect to the entry');
  for (const [name, x, y] of [
    ['arrival', 60, 21], ['return', 61, 20], ['rest', 56, 23],
    ['box approach', 57, 22], ['plant approach', 55, 24],
    ['boss approach', 53, 26], ['moss south approach', 56, 29],
    ['smaller cap approach', 64, 25],
    ['A5 departure', 48, 26], ['A5 arrival', 49, 26],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe Dewcap route reaches ${name} (${x},${y})`);
  }
  for (const gid of dewTiles) {
    assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
      `Dewcap terrain GID ${gid} is shared library art or a pinned prop`);
    assert.ok(props.has(gid), `Dewcap terrain GID ${gid} has explicit TSX properties`);
  }
  assert.equal(props.get(786).walkable, true);
  assert.equal(props.get(786).encounter, true);
  assert.equal(props.get(788).encounter, true);
  assert.equal(props.get(794).water, true);
  assert.equal(props.get(795).water, true);
  assert.equal(props.get(794).walkable, false);
  assert.equal(props.get(787).walkable, false);
  assert.equal(props.get(789).walkable, false);

  // A4/A5 additive boundary: (48,26) departure (778) and (49,26) arrival
  // (777) are safe walkable; connector trail (49,26..28) and lane
  // (49..52,29) joins existing A4 path; every other x=48 cell stays solid and
  // no column has a walkable A4/A5 pair.
  for (const [x, y, gid] of [
    [48, 26, 778], [49, 26, 777], [49, 27, 777], [49, 28, 777],
    [49, 29, 778], [50, 29, 778], [51, 29, 778], [52, 29, 778],
  ]) {
    assert.equal(tileAt(x, y), gid, `A4 boundary connector (${x},${y}) is patch GID ${gid}`);
    assert.equal(safeWalkable(x, y), true, `A4 boundary connector (${x},${y}) is safe walkable`);
  }
  for (let y = 20; y <= 31; y += 1) {
    if (y !== 26) assert.equal(isWalkableWord(word(48, y)), false, `west edge (48,${y}) stays solid`);
    assert.equal(isWalkableWord(word(48, y)) && isWalkableWord(word(47, y)), false,
      `no walkable A4/A5 boundary pair on row ${y}`);
  }
  assert.equal(isWalkableWord(word(48, 25)), false, 'A4 (48,25) stays solid');
  assert.equal(isWalkableWord(word(48, 27)), false, 'A4 (48,27) stays solid beside A5 return');
  assert.equal(isWalkableWord(word(47, 27)), true, 'A5 return (47,27) is walkable');
  assert.equal(isWalkableWord(word(47, 26)), false, 'A5 (47,26) stays solid beside A4 departure');
  assert.equal(isWalkableWord(word(60, 20)), false, 'A4 (60,20) seals the A3 departure below');
  const declaredKnownWarps = new Set([
    '20,10->24,10', '24,11->20,9',
    '47,10->49,10', '48,11->46,10',
    '60,19->60,21', '61,20->60,18',
    '48,26->46,26', '47,27->49,26',
    '36,31->36,33', '37,32->36,30',
    '47,38->49,38', '48,39->46,38', // A6<->A7 W7-A gated entry / ungated return
  ]);
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      if (x >= 48 && x <= 71 && y >= 44 && y <= 55) {
        assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens the unbuilt A8 region`);
      }
      if (y >= 56) assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens a later region`);
      const targetKnown = (x >= 8 && x <= 23 && y <= 11) ||
        (x >= 24 && x <= 47 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 32 && y <= 43) ||
        (x >= 48 && x <= 71 && y >= 32 && y <= 43);
      if (targetKnown) {
        assert.ok(declaredKnownWarps.has(`${script.x},${script.y}->${x},${y}`),
          `only declared links cross area boundaries: (${script.x},${script.y})->(${x},${y})`);
      }
    }
  }
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(61, 20), 'on stand; warp 60 18;', 'A4 return is ungated');
  assert.equal(oneAt(56, 23), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(57, 21),
    'on face; if station 3 busy say {Another box|holds your lure}; if station 3 busy stop; station 3;');
  assert.equal(oneAt(56, 24),
    'on face; if stage 3 0 plant 3; if stage 3 1 say {Growing}; if stage 3 1 stop; if stage 3 2 say {Growing}; if stage 3 2 stop; harvest 3; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(52, 26),
    'on face; if flag_dewcap_complete say {Grove cleared}; if flag_dewcap_complete stop; train 27;',
    'boss face is repeat-safe: cleared line and stop under flag_dewcap_complete, otherwise train row 27');
  assert.equal(oneAt(48, 26), 'on stand; if flag_dewcap_complete warp 46 26;',
    'A4 departure to Market City is guarded by flag_dewcap_complete');
  for (const [x, y] of [[60, 21], [49, 26]]) {
    assert.equal(scriptsAt(x, y).length, 0, `arrival (${x},${y}) has no trigger/auto-warp`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `arrival (${x},${y}) has no NPC script`);
  }
  const bossFace = worldMap.scripts.find((s) => s.x === 52 && s.y === 26).script;
  assert.ok(bossFace.indexOf('if flag_dewcap_complete say {Grove cleared};') <
    bossFace.indexOf('if flag_dewcap_complete stop;') &&
    bossFace.indexOf('if flag_dewcap_complete stop;') < bossFace.indexOf('train 27;'),
    'Dewcap boss face clears/stops under the flag before train 27');
  assert.ok(bossFace.endsWith('train 27;'));

  // Shipping trainer row 27 (dragon species 29 level 14), trainer_win branch
  // and append-only flag id 7.
  const opponentsSource = readText('fxdata/generated/opponents.txt');
  const row27 = opponentsSource.match(/uint8_t opponent_seed_27\[\] = \{([^}]*)\};/);
  assert.ok(row27, 'opponents.txt declares row 27');
  const seed27 = row27[1].split(',').map((v) => Number(v.trim()));
  assert.equal(seed27[0], 29, 'row 27 species is dragon (29)');
  assert.equal(seed27[1], 14, 'row 27 level is 14');
  assert.equal(seed27[3], 255, 'row 27 is a single creature');
  const flagsHeader = readText('src/flags/flags.hpp');
  assert.match(flagsHeader, /uint16_t flag_dewcap_complete = 7;/,
    'flag_dewcap_complete appends at id 7 after Huskfield');
  const handlers = [...worldMap.npcs, ...worldMap.scripts]
    .map((obj) => obj.script).filter((text) => typeof text === 'string');
  const trainerWin = handlers.find((text) => text.startsWith('on trainer_win;'));
  assert.ok(trainerWin, 'trainer_win global handler exists');
  assert.ok(trainerWin.startsWith(
    'on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE}; if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared}; if trainer 26 set flag_huskfield_complete; if trainer 26 say {Village cleared};'),
  'trainer 24, 25 and 26 branches are preserved exactly');
  assert.ok(trainerWin.includes(
    'if trainer 27 set flag_dewcap_complete; if trainer 27 say {Grove cleared};'),
  'trainer 27 sets flag_dewcap_complete and the cleared page');
  assert.ok(trainerWin.indexOf('if trainer 24 set flag_beta_complete;') <
    trainerWin.indexOf('if trainer 25 set flag_shellstone_complete;') &&
    trainerWin.indexOf('if trainer 25 set flag_shellstone_complete;') <
    trainerWin.indexOf('if trainer 26 set flag_huskfield_complete;') &&
    trainerWin.indexOf('if trainer 26 set flag_huskfield_complete;') <
    trainerWin.indexOf('if trainer 27 set flag_dewcap_complete;'),
    'trainer 24, 25, 26 and 27 guard branches stay in order');
  assert.deepEqual(handlers.filter((text) => /\bset flag_dewcap_complete\b/.test(text)),
    [trainerWin], 'only trainer_win sets flag_dewcap_complete');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  const trainerWinBlob = scriptsHeader.match(/uint8_t blob2051\[\] = \{([^}]*)\};/);
  assert.ok(trainerWinBlob, 'generated scripts.hpp declares global slot 2051');
  const trainerWinBytes = trainerWinBlob[1].split(',').filter((v) => v.trim() !== '').length;
  assert.ok(trainerWinBytes > 0 && trainerWinBytes <= 128,
    `trainer_win global slot uses ${trainerWinBytes}/128 bytes`);
});


// ---------------------------------------------------------------------------
// W5-A · Market City terrain, landmarks and gated two-way link
// (CreatureGathererFX-jp8.12.11).
// ---------------------------------------------------------------------------
test('Market City contract, terrain, landmarks, reserved shop/arena access and sealed south edge', () => {
  const m = marketCityContract;
  assert.equal(m.contract, 'area');
  assert.equal(m.slug, 'market-city');
  assert.equal(m.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [m.area.min_x, m.area.max_x, m.area.min_y, m.area.max_y],
    [24, 47, 20, 31],
  );
  assert.deepEqual(
    [m.area.start_x, m.area.start_y, m.area.rest_x, m.area.rest_y,
      m.area.box_x, m.area.box_y, m.area.plant_x, m.area.plant_y,
      m.area.boss_x, m.area.boss_y],
    [46, 26, 40, 26, 40, 24, 39, 24, 30, 26],
  );
  assert.deepEqual(
    [m.plant_source.plot_index, m.plant_source.lure_type, m.plant_source.lure_tier,
      m.plant_source.item_id, m.plant_source.count],
    [4, 2, 1, 7, 1],
    'Market plot index 4 yields wind tier-1 item 7',
  );
  assert.deepEqual(
    [m.boss.species, m.boss.level, m.boss.trainer_row, m.boss.trainer,
      m.boss.gather_allowed, m.boss.escape_allowed, m.boss.repeat_reward,
      m.boss.victory_flag],
    [24, 16, 28, true, false, false, false, 'flag_market_complete'],
    'Market boss is single zap level 16 on trainer row 28');
  const links = m.link;
  assert.equal(links.length, 2, 'Market contract declares its two A4<->A5 links; A5<->A6 links live in Crystal Cavern');
  assert.deepEqual(links[0], {
    from: 'dewcap-grove', x: 48, y: 26, to: 'market-city',
    arrive_x: 46, arrive_y: 26, flag: 'flag_dewcap_complete',
  }, 'A4->A5 departure is gated by flag_dewcap_complete');
  assert.deepEqual(links[1], {
    from: 'market-city', x: 47, y: 27, to: 'dewcap-grove',
    arrive_x: 49, arrive_y: 26,
  }, 'A5->A4 return is ungated');
  for (const link of links) {
    assert.ok(link.arrive_x >= 24, 'no arrival outside A4/A5 here');
  }
  assert.equal(m.station.length, 1);
  const allowed = new Set(m.encounters.allowed_species);
  assert.deepEqual(m.encounters.allowed_species, [9, 10, 11, 13, 24],
    'Market roster is the shipping-safe [9,10,11,13,24]');
  for (const species of m.encounters.allowed_species) {
    assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Market');
  }
  assert.deepEqual([m.encounters.level_min, m.encounters.level_max], [10, 12]);
  assert.equal(m.encounters.table_count, 5);
  assert.equal(m.encounters.slots_per_table, 10);
  assert.deepEqual(m.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]]);
  const finalMarketTables = [
    [13, 9, 13, 9, 10, 13, 9, 11, 13, 24],
    [13, 9, 10, 13, 9, 13, 13, 9, 13, 9],
    [9, 10, 11, 13, 9, 13, 9, 13, 9, 13],
    [13, 11, 9, 13, 9, 13, 13, 9, 13, 9],
    [10, 13, 24, 13, 9, 13, 9, 13, 9, 13],
  ];
  assert.deepEqual(m.encounters.table.map((t) => t.species), finalMarketTables,
    'Market ships the final wind/spirit-weighted tables');
  const windSpirit = new Set([9, 13]);
  for (let index = 0; index < m.encounters.table.length; index += 1) {
    const table = m.encounters.table[index];
    assert.equal(table.species.length, 10, `Market table ${table.name} has ten slots`);
    let weighted = 0;
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Market table ${table.name} uses roster species`);
      if (windSpirit.has(species)) weighted += 1;
    }
    const minimum = index === 0 ? 7 : 8;
    assert.ok(weighted >= minimum,
      `Market table ${table.name} is wind/spirit weighted (${weighted}/10)`);
  }
  const baseCounts = new Map();
  for (const species of m.encounters.table[0].species) {
    baseCounts.set(species, (baseCounts.get(species) ?? 0) + 1);
  }
  for (const species of allowed) assert.ok(baseCounts.has(species), `Market base includes species ${species}`);
  assert.equal(m.draw.chance.length, m.encounters.allowed_species.length);
  assert.deepEqual(m.draw.chance.map((row) => row.species), m.encounters.allowed_species);
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  const expectedMarketRates = new Map([[9, 75], [10, 50], [11, 50], [13, 50], [24, 50]]);
  for (const row of m.draw.chance) {
    assert.ok(row.percent >= 1 && row.percent <= 100);
    assert.equal(row.percent, expectedMarketRates.get(row.species),
      `Market species ${row.species} ships its authored draw rate`);
    if (betaRates.has(row.species)) {
      assert.equal(row.percent, betaRates.get(row.species),
        `Market shared species ${row.species} keeps its beta draw rate`);
    } else {
      assert.equal(row.percent, 50,
        `Market new species ${row.species} uses the shared-safe 50% rate`);
    }
  }
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const marketThemed = new Map(m.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  const marketTableOffers = [0, 1, 2, 3].map((type) => tripleOf(marketThemed.get(type)));
  assert.deepEqual(marketTableOffers,
    [[13, 9, 10], [9, 10, 11], [13, 11, 9], [10, 13, 24]],
    'Market table-derived station offers pin final triples');
  assert.equal(new Set(marketTableOffers.map((t) => t.join(','))).size, 4,
    'four Market table offer triples are distinct ordered triples');
  assert.equal(new Set(marketTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Market table offer triples are distinct species sets');
  const site = m.station[0];
  assert.deepEqual([site.id, site.x, site.y, site.habitat, site.tracks, site.ready,
    site.frame_base, site.reveal], [4, 40, 24, 'market', 6, 12, 4, 'visitor']);
  assert.equal(site.group.length, 4, 'site 4 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  const labelSpecies = new Set([
    ...labels.map((label) => label.species),
    ...((huskfieldContract.labels && huskfieldContract.labels.creature) || []).map((label) => label.species),
    ...((m.labels && m.labels.creature) || []).map((label) => label.species),
  ]);
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, marketTableOffers[type],
      `station lure group ${type} matches its Market table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Market roster');
      assert.ok(labelSpecies.has(species), `station species ${species} has a label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local Market station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local Market station species set');
  for (const group of site.group) {
    for (const [name, other] of [['town', contract.station[0]], ['Bay', bayContract.station[0]],
      ['Huskfield', huskfieldContract.station[0]], ['Dewcap', dewcapContract.station[0]]]) {
      const previous = other.group.find((g) => g.lure_type === group.lure_type);
      assert.notDeepEqual(group.species, previous.species,
        `Market lure group ${group.lure_type} differs from the ${name} triple`);
    }
  }
  assert.ok(m.labels && m.labels.creature.some((label) => label.species === 10 &&
    label.text === 'ember' && label.width === 25), 'Market label supplies ember width');
  assert.ok(m.labels.creature.some((label) => label.species === 11 &&
    label.text === 'cuircuit' && label.width === 40), 'Market label supplies cuircuit width');
  assert.ok(m.labels.creature.some((label) => label.species === 24 &&
    label.text === 'zap' && label.width === 15), 'Market label supplies zap width');
  const stationsSource = readText('fxdata/generated/stations.txt');
  const stationArray = (name) => {
    const match = stationsSource.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `stations.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };
  assert.deepEqual(stationArray('count'), [7], 'station descriptor keeps seven sites');
  assert.deepEqual(stationArray('siteId'), [0, 1, 2, 3, 4, 5, 6]);
  assert.deepEqual(stationArray('siteX'), [9, 27, 52, 57, 40, 40, 53]);
  assert.deepEqual(stationArray('siteY'), [2, 10, 10, 21, 24, 33, 38]);
  assert.deepEqual(stationArray('groupMask'), [15, 15, 15, 15, 15, 15, 15],
    'sites 4/5/6 each offer all four lure groups');
  assert.deepEqual(stationArray('groupSpecies').slice(36, 48),
    [9, 12, 6, 6, 9, 0, 13, 9, 6, 12, 9, 13],
    'packed site 3 group triples stay the final Dewcap table offers');
  assert.deepEqual(stationArray('groupSpecies').slice(48, 60),
    [13, 9, 10, 9, 10, 11, 13, 11, 9, 10, 13, 24],
    'packed site 4 group triples match the final Market table offers');
  assert.deepEqual(stationArray('groupSpecies').slice(60, 72),
    [9, 14, 10, 14, 10, 15, 9, 10, 15, 15, 14, 9],
    'packed site 5 group triples match the final Crystal table offers');
  assert.deepEqual(stationArray('groupSpecies').slice(72, 84),
    [9, 15, 14, 14, 3, 15, 3, 9, 15, 14, 9, 3],
    'packed site 6 group triples match the final Fossil table offers');

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;
  const props = new Map();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    const values = {};
    for (const prop of match[2].matchAll(/name="(\w+)" type="bool" value="(true|false)"/g)) {
      values[prop[1]] = prop[2] === 'true';
    }
    props.set(Number(match[1]) + 1, values);
  }

  // Landmarks, A4/A5 boundary and reserved SS-3/AR-3 face targets.
  assert.equal(tileAt(46, 26), 826, 'entry/start (46,26) is safe street');
  assert.equal(safeWalkable(46, 26), true, 'A5 arrival (46,26) is safe walkable');
  assert.equal(tileAt(47, 27), 826, 'A5 return trigger (47,27) is safe street');
  assert.equal(safeWalkable(47, 27), true, 'A5 return trigger is safe walkable');
  assert.equal(tileAt(47, 26), 770, 'A5 (47,26) is solid shade beside A4 departure');
  assert.equal(isWalkableWord(word(47, 26)), false, 'A5 (47,26) stays solid');
  assert.equal(tileAt(48, 26), 778, 'A4 departure (48,26) is walkable lane');
  assert.equal(tileAt(49, 26), 777, 'A4 arrival (49,26) is walkable trail');
  assert.equal(safeWalkable(48, 26) && safeWalkable(49, 26), true);
  // Additive A5/A6 boundary: connector (36,29) and arrival (36,30) safe
  // pavers GID 825 link to the row-28 plaza; departure (36,31) safe street GID
  // 826 carries the gated stand script. All other y29..y31 cells stay solid.
  assert.equal(tileAt(36, 29), 825, 'A5/A6 connector (36,29) is pavers GID 825');
  assert.equal(tileAt(36, 30), 825, 'A5 arrival (36,30) is safe pavers GID 825');
  assert.equal(tileAt(36, 31), 826, 'A5 departure (36,31) is safe street GID 826');
  assert.equal(safeWalkable(36, 29) && safeWalkable(36, 30) && safeWalkable(36, 31), true);
  assert.equal(isWalkableWord(word(36, 32)), false, 'A6 (36,32) stays solid above arrival');
  assert.equal(tileAt(40, 26), 771, 'rest (40,26) is quiet safe ground');
  assert.equal(safeWalkable(40, 26), true, 'rest cell is safe walkable');
  assert.equal(tileAt(40, 24), 545, 'box/station prop (40,24) is the spare box GID');
  assert.equal((word(40, 24) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries compiled spare bit');
  assert.equal(isWalkableWord(word(40, 24)), false, 'box prop is non-walkable');
  assert.equal(tileAt(39, 24), 551, 'plot 4 (39,24) is the plantable plot GID');
  assert.equal((word(39, 24) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries compiled plantable bit');
  assert.equal(isWalkableWord(word(39, 24)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(30, 26), 815, 'boss (30,26) is the solid market-hall landmark');
  assert.equal(isWalkableWord(word(30, 26)), false, 'boss tile is non-walkable');
  assert.equal(tileAt(29, 26), 826, 'boss approach (29,26) is safe street');
  assert.equal(safeWalkable(29, 26), true, 'boss approach (29,26) is safe walkable');
  // SS-3 shop face target (script authored at (35,22)) with dry approach
  // (35,23); AR-3 arena face target (script authored at (42,22)) with dry
  // approach (42,23).
  assert.equal(tileAt(35, 22), 813, 'shop face target is the sprout-shop door GID 813');
  assert.equal(isWalkableWord(word(35, 22)), false, 'shop face target is non-walkable');
  assert.equal(tileAt(35, 23), 825, 'shop face approach is safe pavers GID 825');
  assert.equal(safeWalkable(35, 23), true, 'shop face approach is safe walkable');
  assert.equal(tileAt(42, 22), 817, 'arena face target is the market-hall tile GID 817');
  assert.equal(isWalkableWord(word(42, 22)), false, 'arena target is non-walkable');
  assert.equal(tileAt(42, 23), 825, 'arena face approach is safe pavers GID 825');
  assert.equal(safeWalkable(42, 23), true, 'arena face approach is safe walkable');
  // Market style landmarks: sprout shop 3x2, left flats, glass tower, crossing
  // patch aligned with the shop door on the main street row.
  assert.deepEqual(
    [tileAt(34, 21), tileAt(35, 21), tileAt(36, 21),
      tileAt(34, 22), tileAt(35, 22), tileAt(36, 22)],
    [809, 810, 811, 812, 813, 814], 'sprout-shop 3x2 landmark');
  assert.deepEqual(
    [tileAt(38, 21), tileAt(39, 21), tileAt(38, 22), tileAt(39, 22)],
    [819, 820, 821, 822], 'glass tower 2x2 landmark');
  const crossingCells = [];
  for (let x = 34; x <= 36; x += 1) crossingCells.push(`${x},25`);
  for (const key of crossingCells) {
    const [x, y] = key.split(',').map(Number);
    assert.equal(tileAt(x, y), 827, `crossing cell ${key} is GID 827`);
    assert.equal(wildWalkable(x, y), true, `crossing cell ${key} is wild encounter`);
  }
  assert.equal(safeWalkable(35, 24), true, 'shop apron (35,24) above the crossing stays safe');

  // Market walking graph: 90 walkable cells (87 original + three A5/A6
  // boundary cells; 3 wild crossing cells on the main route only), all
  // reachable, spanning all nine chunks; safe route reaches every landmark
  // and both reserved approaches.
  const marketReach = bfsReachable(word, 46, 26);
  assert.ok(marketReach.has('47,27') && marketReach.has('29,26'));
  let marketWalkable = 0;
  let marketWild = 0;
  const marketChunks = new Set();
  const marketTiles = new Set();
  const wildCells = [];
  for (let y = 20; y <= 31; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      if (!isWalkableWord(word(x, y))) continue;
      marketWalkable += 1;
      marketTiles.add(tileAt(x, y));
      if (wildWalkable(x, y)) {
        marketWild += 1;
        wildCells.push(`${x},${y}`);
      }
      marketChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(marketWalkable, 90, 'Market has 90 walkable cells including three A5/A6 boundary cells');
  assert.equal(marketWild, 3, 'Market has one three-cell crossing patch');
  assert.equal(marketReach.size, marketWalkable, 'all Market walkable cells connect to the entry');
  assert.deepEqual(wildCells.sort(), crossingCells.sort(),
    'Market wild cells are exactly the plaza crossing at x34..36,y25');
  assert.deepEqual([...marketChunks].sort((a, b) => a - b),
    [163, 164, 165, 195, 196, 197, 227, 228, 229], 'Market reaches all nine chunks');
  for (const key of marketReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 24 && x <= 47 && y >= 20 && y <= 31,
      `Market walking stays inside its bounds: (${x},${y})`);
  }
  const safeMarket = new Set([...marketReach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return !wildWalkable(x, y);
  }));
  const safeSeen = new Set(['46,26']);
  const queue = [[46, 26]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${x + dx},${y + dy}`;
      if (safeMarket.has(key) && !safeSeen.has(key)) {
        safeSeen.add(key);
        queue.push([x + dx, y + dy]);
      }
    }
  }
  assert.equal(safeSeen.size, safeMarket.size, 'all 87 safe Market cells connect to the entry');
  for (const [name, x, y] of [
    ['arrival', 46, 26], ['return', 47, 27], ['rest', 40, 26],
    ['box approach', 40, 25], ['plant approach', 39, 25],
    ['boss approach', 29, 26],
    ['shop face approach', 35, 23], ['arena face approach', 42, 23],
    ['A5/A6 connector', 36, 29], ['A5/A6 arrival', 36, 30],
    ['A5/A6 departure', 36, 31], ['crossing bypass', 35, 24],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe Market route reaches ${name} (${x},${y})`);
  }
  for (const gid of marketTiles) {
    assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
      `Market terrain GID ${gid} is shared library art or a pinned prop`);
    assert.ok(props.has(gid), `Market terrain GID ${gid} has explicit TSX properties`);
  }
  assert.equal(props.get(825).walkable, true);
  assert.equal(props.get(825).encounter, false);
  assert.equal(props.get(826).walkable, true);
  assert.equal(props.get(827).walkable, true);
  assert.equal(props.get(827).encounter, true);
  assert.equal(props.get(813).walkable, false);
  assert.equal(props.get(817).walkable, false);

  // Additive A5/A6 boundary: only (36,31) is walkable on y=31 and only
  // (36,30) on y=30; (36,29) is the sole connector on y=29. No column has a
  // walkable A5/A6 pair, A6 (36,32) stays solid, and no warp opens A7/later.
  for (let x = 24; x <= 47; x += 1) {
    if (x !== 36) assert.equal(isWalkableWord(word(x, 31)), false, `south edge (${x},31) stays solid`);
    if (x !== 36) assert.equal(isWalkableWord(word(x, 30)), false, `A5 (${x},30) stays solid`);
    if (x !== 36) assert.equal(isWalkableWord(word(x, 29)), false, `A5 (${x},29) stays solid`);
    assert.equal(isWalkableWord(word(x, 31)) && isWalkableWord(word(x, 32)), false,
      `no walkable A5/A6 boundary pair on column ${x}`);
  }
  assert.equal(isWalkableWord(word(36, 29)), true, 'A5 connector (36,29) is walkable');
  assert.equal(isWalkableWord(word(36, 30)), true, 'A5 arrival (36,30) is walkable');
  assert.equal(isWalkableWord(word(36, 31)), true, 'A5 departure (36,31) is walkable');
  assert.equal(isWalkableWord(word(37, 31)), false, 'A5 (37,31) stays solid beside A6 return');
  assert.equal(isWalkableWord(word(36, 32)), false, 'A6 (36,32) stays solid beside A5 departure');
  const declaredKnownWarps = new Set([
    '20,10->24,10', '24,11->20,9',
    '47,10->49,10', '48,11->46,10',
    '60,19->60,21', '61,20->60,18',
    '48,26->46,26', '47,27->49,26',
    '36,31->36,33', '37,32->36,30',
    '47,38->49,38', '48,39->46,38', // A6<->A7 W7-A gated entry / ungated return
  ]);
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      if (x >= 48 && x <= 71 && y >= 44 && y <= 55) {
        assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens the unbuilt A8 region`);
      }
      if (y >= 56) assert.fail(`warp (${script.x},${script.y})->(${x},${y}) opens a later region`);
      const targetKnown = (x >= 8 && x <= 23 && y <= 11) ||
        (x >= 24 && x <= 47 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 8 && y <= 19) ||
        (x >= 48 && x <= 71 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 20 && y <= 31) ||
        (x >= 24 && x <= 47 && y >= 32 && y <= 43) ||
        (x >= 48 && x <= 71 && y >= 32 && y <= 43);
      if (targetKnown) {
        assert.ok(declaredKnownWarps.has(`${script.x},${script.y}->${x},${y}`),
          `only declared links cross area boundaries: (${script.x},${script.y})->(${x},${y})`);
      }
    }
  }
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(47, 27), 'on stand; warp 49 26;', 'A5 return is ungated');
  assert.equal(oneAt(36, 31), 'on stand; if flag_market_complete warp 36 33;',
    'A5 departure to Crystal Cavern is guarded by flag_market_complete');
  assert.equal(oneAt(40, 26), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(40, 24),
    'on face; if station 4 busy say {Another box|holds your lure}; if station 4 busy stop; station 4;');
  assert.equal(oneAt(39, 24),
    'on face; if stage 4 0 plant 4; if stage 4 1 say {Growing}; if stage 4 1 stop; if stage 4 2 say {Growing}; if stage 4 2 stop; harvest 4; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(30, 26),
    'on face; if flag_market_complete say {Market cleared}; if flag_market_complete stop; train 28;',
    'boss face is repeat-safe: cleared line and stop under flag_market_complete, otherwise train row 28');
  // SS-3 shop 0 and AR-3 arena face scripts at their authored targets; both
  // approach pavers stay script-free safe walkable cells.
  for (const [x, y] of [[46, 26], [49, 26], [36, 29], [36, 30], [35, 23], [42, 23]]) {
    assert.equal(scriptsAt(x, y).length, 0,
      `arrival/approach cell (${x},${y}) has no trigger/auto-warp/script`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `arrival/approach cell (${x},${y}) has no NPC script`);
  }
  const shopFaceText = 'on face; shop 0;';
  const arenaFaceText = 'on face; if !flag_arena_market_0 arena 0; if !flag_arena_market_1 arena 1; if !flag_arena_market_2 arena 2; arena 2;';
  assert.equal(oneAt(35, 22), shopFaceText,
    'SS-3 shop face at door (35,22) opens shop 0');
  assert.equal(oneAt(42, 22), arenaFaceText,
    'AR-3 arena face at market-hall (42,22) selects sequential bouts');
  assert.ok(!worldMap.npcs.some((npc) => npc.x === 35 && npc.y === 22),
    'shop face target has no NPC script');
  assert.ok(!worldMap.npcs.some((npc) => npc.x === 42 && npc.y === 22),
    'arena face target has no NPC script');
  const bossFace = worldMap.scripts.find((s) => s.x === 30 && s.y === 26).script;
  assert.ok(bossFace.indexOf('if flag_market_complete say {Market cleared};') <
    bossFace.indexOf('if flag_market_complete stop;') &&
    bossFace.indexOf('if flag_market_complete stop;') < bossFace.indexOf('train 28;'),
    'Market boss face clears/stops under the flag before train 28');
  assert.ok(bossFace.endsWith('train 28;'));
  const allHandlers = [...worldMap.npcs, ...worldMap.scripts]
    .map((obj) => obj.script).filter((text) => typeof text === 'string');
  const shopScripts = worldMap.scripts.filter((s) =>
    typeof s.script === 'string' && /\bshop\s+\d+;/.test(s.script));
  assert.deepEqual(shopScripts.map((s) => [s.x, s.y, s.script]),
    [[35, 22, shopFaceText]],
    'only the A5 shop-front face script invokes shop 0');
  const arenaScripts = worldMap.scripts.filter((s) =>
    typeof s.script === 'string' && /\barena\s+\d+;/.test(s.script));
  assert.deepEqual(arenaScripts.map((s) => [s.x, s.y, s.script]),
    [[42, 22, arenaFaceText]],
    'only the A5 arena-landmark face script invokes arena bouts');
  assert.equal(m.field, undefined, 'no A5 field rows');
  assert.equal(shopScripts.some((s) => s.script.includes('say {')), false,
    'shop face script queues no dialog pages');
  assert.equal(arenaScripts.some((s) => s.script.includes('say {')), false,
    'arena face script queues no dialog pages');
  const shopScriptsHeader = readText('fxdata/generated/scripts.hpp');
  const shopSlotMatch = shopScriptsHeader.match(/uint8_t blob164\[\] = \{([^}]*)\};/);
  assert.ok(shopSlotMatch, 'generated scripts.hpp declares chunk 164 slot');
  const shopSlotBytes = shopSlotMatch[1].split(',')
    .map((v) => v.trim()).filter((v) => v !== '').map(Number);
  assert.deepEqual(shopSlotBytes.slice(0, 7), [2, 35, 22, 3, 25, 0, 0],
    'chunk 164 opens with the (35,22) face record [Shop=25, shop 0, End]');
  assert.ok(shopSlotBytes.length > 0 && shopSlotBytes.length <= 128,
    `shop face chunk slot uses ${shopSlotBytes.length}/128 bytes`);
  const arenaSlotMatch = shopScriptsHeader.match(/uint8_t blob165\[\] = \{([^}]*)\};/);
  assert.ok(arenaSlotMatch, 'generated scripts.hpp declares chunk 165 slot');
  const arenaSlotBytes = arenaSlotMatch[1].split(',')
    .map((v) => v.trim()).filter((v) => v !== '').map(Number);
  assert.deepEqual(arenaSlotBytes.slice(0, 10),
    [2, 42, 22, 21, 15, 1, 16, 2, 26, 0],
    'chunk 165 opens with the (42,22) face record and guarded arena 0');
  assert.ok(arenaSlotBytes.length > 0 && arenaSlotBytes.length <= 128,
    `arena face chunk slot uses ${arenaSlotBytes.length}/128 bytes`);

  // SS-3 shop 0 rows: exact pinned order, Tools schema/caps, no other shops.
  const shopRows = m.shop;
  assert.ok(Array.isArray(shopRows), 'Market contract authors [[shop]] rows');
  assert.deepEqual(shopRows, [
    { id: 0, kind: 'consumable', item_id: 0, price: 10 },
    { id: 0, kind: 'consumable', item_id: 1, price: 20 },
    { id: 0, kind: 'consumable', item_id: 2, price: 35 },
    { id: 0, kind: 'lure', item_id: 0, price: 10 },
    { id: 0, kind: 'lure', item_id: 1, price: 25 },
    { id: 0, kind: 'lure', item_id: 2, price: 50 },
    { id: 0, kind: 'lure', item_id: 6, price: 10 },
    { id: 0, kind: 'lure', item_id: 7, price: 25 },
  ], 'shop 0 preserves the pinned eight rows and authored order');
  assert.equal(shopRows.length, 8, 'shop 0 is at the 8-row cap');
  assert.equal(new Set(shopRows.map((row) => row.id)).size, 1, 'all rows belong to shop 0');
  const shopKeys = new Set();
  for (const row of shopRows) {
    assert.equal(row.id, 0, 'shop row id is 0');
    assert.ok(row.kind === 'consumable' || row.kind === 'lure', 'shop row kind is valid');
    const maxItem = row.kind === 'consumable' ? 7 : 23;
    assert.ok(Number.isInteger(row.item_id) && row.item_id >= 0 && row.item_id <= maxItem,
      `shop row ${row.kind} item id is within Tools schema`);
    assert.ok(Number.isInteger(row.price) && row.price >= 1 && row.price <= 255,
      'shop row price is within 1..255');
    const key = `${row.kind}:${row.item_id}`;
    assert.ok(!shopKeys.has(key), `shop row ${key} is unique`);
    shopKeys.add(key);
  }
  for (const [name, other] of [['beta', contract], ['Bay', bayContract],
    ['Huskfield', huskfieldContract], ['Dewcap', dewcapContract]]) {
    assert.equal(other.shop, undefined, `${name} authors no shop rows`);
    assert.equal(other.arena, undefined, `${name} authors no arena rows`);
  }
  const shopsSource = readText('fxdata/generated/shops.txt');
  assert.match(shopsSource, /uint8_t count\[\] = \{ 8 \};/,
    'packed shops descriptor count is 8');
  assert.match(shopsSource,
    /uint8_t rows\[\] = \{ 0, 0, 0, 10, 0, 0, 1, 20, 0, 0, 2, 35, 0, 1, 0, 10, 0, 1, 1, 25, 0, 1, 2, 50, 0, 1, 6, 10, 0, 1, 7, 25 \};/,
    'packed shops descriptor matches contract row order and values');
  const shopFixture = readText('tst/fxdatatest/generated/shop_data.hpp');
  assert.match(shopFixture, /constexpr uint8_t shopCount = 1;/,
    'generated shop fixture declares one shop');
  assert.match(shopFixture, /constexpr uint8_t rowCount = 8;/,
    'generated shop fixture declares eight rows');
  assert.match(shopFixture,
    /const uint8_t rows\[\] PROGMEM = \{ 0, 0, 0, 10, 0, 0, 1, 20, 0, 0, 2, 35, 0, 1, 0, 10, 0, 1, 1, 25, 0, 1, 2, 50, 0, 1, 6, 10, 0, 1, 7, 25 \};/,
    'generated shop fixture rows match the packed descriptor');

  // AR-3 arena rows: exact pinned order, Tools schema/caps, fixed flag bits.
  const arenaRows = m.arena;
  assert.ok(Array.isArray(arenaRows), 'Market contract authors [[arena]] rows');
  assert.deepEqual(arenaRows, [
    { id: 0, trainer: 26, reward: 20, flag: 'flag_arena_market_0' },
    { id: 1, trainer: 27, reward: 30, flag: 'flag_arena_market_1' },
    { id: 2, trainer: 28, reward: 60, flag: 'flag_arena_market_2' },
  ], 'arena rows preserve pinned ids, trainers, rewards and flags');
  assert.ok(arenaRows.length >= 1 && arenaRows.length <= 8, 'arena bouts fit the 8-bout cap');
  assert.deepEqual(arenaRows.map((row) => row.id), [0, 1, 2],
    'arena ids are contiguous from 0');
  const opponentCount = readText('data/opponents.csv').trim().split(/\r?\n/).length - 1;
  assert.equal(opponentCount, 31, 'opponents 0..30 bound arena trainers');
  const reservedBaseFlags = new Set([
    'flag_beta_complete', 'flag_door', 'flag_gift', 'flag_lesson',
    'flag_started', 'flag_shellstone_complete', 'flag_huskfield_complete',
    'flag_dewcap_complete', 'flag_market_complete', 'flag_crystal_complete',
    'flag_fossil_complete', 'flag_reliquary_complete',
  ]);
  const arenaFlagKeys = new Set();
  for (const row of arenaRows) {
    assert.ok(Number.isInteger(row.trainer) && row.trainer >= 0 &&
      row.trainer < opponentCount, `arena trainer ${row.trainer} is within packed rows`);
    assert.ok(Number.isInteger(row.reward) && row.reward >= 1 && row.reward <= 100,
      'arena reward is within 1..100');
    assert.match(row.flag, /^flag_[a-z0-9_]+$/, 'arena flag is a lowercase flag name');
    assert.ok(!reservedBaseFlags.has(row.flag), 'arena flag is outside reserved base bits 0..11');
    assert.ok(!arenaFlagKeys.has(row.flag), 'arena flag is unique');
    arenaFlagKeys.add(row.flag);
  }
  const arenaFlagsHeader = readText('src/flags/flags.hpp');
  assert.match(arenaFlagsHeader, /uint16_t flag_arena_market_0 = 12;/);
  assert.match(arenaFlagsHeader, /uint16_t flag_arena_market_1 = 13;/);
  assert.match(arenaFlagsHeader, /uint16_t flag_arena_market_2 = 14;/);
  assert.match(arenaFlagsHeader, /uint16_t flag_crystal_complete = 9;/);
  assert.match(arenaFlagsHeader, /uint16_t flag_fossil_complete = 10;/);
  assert.ok(!/uint16_t flag_[a-z0-9_]+ = 11;/.test(arenaFlagsHeader),
    'reserved base bit 11 remains a hole');
  const flagArrayHeader = readText('src/flags/flag_bit_array.hpp');
  assert.match(flagArrayHeader, /FLAG_BIT_ARRAY\[2\]/,
    'flag bit array spans through arena bit 14');
  const arenaSource = readText('fxdata/generated/arenaBouts.txt');
  assert.match(arenaSource, /uint8_t count\[\] = \{ 3 \};/,
    'packed arenaBouts descriptor count is 3');
  assert.match(arenaSource,
    /uint8_t rows\[\] = \{ 26, 20, 1, 16, 27, 30, 1, 32, 28, 60, 1, 64 \};/,
    'packed arenaBouts rows match fixed trainer/reward/flag bytes');
  const arenaFixture = readText('tst/fxdatatest/generated/arena_bout_data.hpp');
  assert.match(arenaFixture, /constexpr uint8_t arenaBoutCount = 3;/,
    'generated arena fixture declares three bouts');
  assert.match(arenaFixture,
    /const uint8_t arenaBoutRows\[\] PROGMEM = \{ 26, 20, 1, 16, 27, 30, 1, 32, 28, 60, 1, 64 \};/,
    'generated arena fixture rows match the packed descriptor');

  // Shipping trainer row 28 (zap species 24 level 16) and flags id 8.
  const opponentsSource = readText('fxdata/generated/opponents.txt');
  const row28 = opponentsSource.match(/uint8_t opponent_seed_28\[\] = \{([^}]*)\};/);
  assert.ok(row28, 'opponents.txt declares row 28');
  const seed28 = row28[1].split(',').map((v) => Number(v.trim()));
  assert.equal(seed28[0], 24, 'row 28 shipping species is zap (24)');
  assert.equal(seed28[1], 16, 'row 28 shipping level is 16');
  assert.equal(seed28[3], 255, 'row 28 is a single creature');
  const row29 = opponentsSource.match(/uint8_t opponent_seed_29\[\] = \{([^}]*)\};/);
  assert.ok(row29, 'opponents.txt declares row 29');
  const seed29 = row29[1].split(',').map((v) => Number(v.trim()));
  assert.equal(seed29[0], 30, 'row 29 species is skull (30)');
  assert.equal(seed29[1], 18, 'row 29 level is 18');
  assert.equal(seed29[3], 255, 'row 29 is a single creature');
  const flagsHeader = readText('src/flags/flags.hpp');
  assert.match(flagsHeader, /uint16_t flag_market_complete = 8;/,
    'flag_market_complete appends at id 8 after Dewcap');
  const flagsHpp = flagsHeader;
  assert.match(flagsHpp, /flag_dewcap_complete = 7;/);

  // trainer_win global appends trainer 28 without changing trainer 24..27;
  // only trainer_win sets flag_market_complete.
  const marketTrainerWin = allHandlers.find((text) => text.startsWith('on trainer_win;'));
  assert.ok(marketTrainerWin, 'trainer_win global handler exists');
  const preserved24to27 = 'on trainer_win; if trainer 24 set flag_beta_complete; if trainer 24 say {You won the area|B then SAVE}; if trainer 25 set flag_shellstone_complete; if trainer 25 say {Bay cleared}; if trainer 26 set flag_huskfield_complete; if trainer 26 say {Village cleared}; if trainer 27 set flag_dewcap_complete; if trainer 27 say {Grove cleared};';
  assert.ok(marketTrainerWin.startsWith(preserved24to27),
    'trainer 24..27 prefix stays byte-identical');
  assert.ok(marketTrainerWin.includes(
    'if trainer 28 set flag_market_complete; if trainer 28 say {Market cleared};'),
  'trainer 28 sets flag_market_complete and the cleared page');
  assert.ok(marketTrainerWin.indexOf('if trainer 27 set flag_dewcap_complete;') <
    marketTrainerWin.indexOf('if trainer 28 set flag_market_complete;'),
    'trainer 28 follows trainer 27 in the trainer_win guard order');
  assert.deepEqual(allHandlers.filter((text) => /\bset flag_market_complete\b/.test(text)),
    [marketTrainerWin], 'only trainer_win sets flag_market_complete');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  const trainerWinBlob = scriptsHeader.match(/uint8_t blob2051\[\] = \{([^}]*)\};/);
  assert.ok(trainerWinBlob, 'generated scripts.hpp declares global slot 2051');
  const trainerWinBytes = trainerWinBlob[1].split(',').filter((v) => v.trim() !== '').length;
  assert.ok(trainerWinBytes > 0 && trainerWinBytes <= 128,
    `trainer_win global slot uses ${trainerWinBytes}/128 bytes`);
});


// ---------------------------------------------------------------------------
// W6-A · Crystal Cavern terrain, landmarks and gated two-way link
// (CreatureGathererFX-jp8.12.14).
// ---------------------------------------------------------------------------
test('Crystal Cavern contract, terrain, landmarks, links and A6/A7 boundary', () => {
  const m = crystalContract;
  assert.equal(m.contract, 'area');
  assert.equal(m.slug, 'crystal-cavern');
  assert.equal(m.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [m.area.min_x, m.area.max_x, m.area.min_y, m.area.max_y],
    [24, 47, 32, 43],
  );
  assert.deepEqual(
    [m.area.start_x, m.area.start_y, m.area.rest_x, m.area.rest_y,
      m.area.box_x, m.area.box_y, m.area.plant_x, m.area.plant_y,
      m.area.boss_x, m.area.boss_y],
    [36, 33, 40, 34, 40, 33, 41, 34, 30, 38],
  );
  assert.deepEqual(
    [m.plant_source.plot_index, m.plant_source.lure_type, m.plant_source.lure_tier,
      m.plant_source.item_id, m.plant_source.count],
    [5, 3, 2, 11, 1],
    'Crystal plot index 5 yields earth tier-2 item 11',
  );
  assert.deepEqual(
    [m.boss.species, m.boss.level, m.boss.trainer_row, m.boss.trainer,
      m.boss.gather_allowed, m.boss.escape_allowed, m.boss.repeat_reward,
      m.boss.victory_flag],
    [30, 18, 29, true, false, false, false, 'flag_crystal_complete'],
    'Crystal boss is single skull level 18 on trainer row 29',
  );
  const links = m.link;
  assert.equal(links.length, 2, 'Crystal declares its two A5<->A6 links; A6/A7 links live in Fossil Grotto');
  assert.deepEqual(links[0], {
    from: 'market-city', x: 36, y: 31, to: 'crystal-cavern',
    arrive_x: 36, arrive_y: 33, flag: 'flag_market_complete',
  }, 'A5->A6 departure is gated by flag_market_complete');
  assert.deepEqual(links[1], {
    from: 'crystal-cavern', x: 37, y: 32, to: 'market-city',
    arrive_x: 36, arrive_y: 30,
  }, 'A6->A5 return is ungated');
  assert.ok(!links.some((link) => link.to === 'fossil-grotto'),
    'A6/A7 links live in the Fossil Grotto contract');
  for (const link of links) {
    assert.ok(link.arrive_x >= 24, 'no arrival outside A5/A6');
  }
  assert.equal(m.station.length, 1);
  const allowed = new Set(m.encounters.allowed_species);
  assert.deepEqual(m.encounters.allowed_species, [9, 10, 14, 15],
    'Crystal roster is the shipping-safe [9,10,14,15]');
  for (const species of m.encounters.allowed_species) {
    assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Crystal');
  }
  assert.deepEqual([m.encounters.level_min, m.encounters.level_max], [12, 14]);
  assert.equal(m.encounters.table_count, 5);
  assert.equal(m.encounters.slots_per_table, 10);
  assert.deepEqual(m.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]]);
  const finalCrystalTables = [
    [14, 9, 15, 14, 10, 9, 14, 15, 9, 10],
    [9, 14, 10, 9, 14, 15, 9, 10, 14, 15],
    [14, 10, 15, 14, 14, 10, 9, 14, 15, 10],
    [9, 10, 15, 9, 10, 14, 15, 9, 10, 14],
    [15, 14, 9, 15, 14, 15, 9, 10, 15, 14],
  ];
  assert.deepEqual(m.encounters.table.map((t) => t.species), finalCrystalTables,
    'Crystal ships the final earth/spirit/fire-weighted tables');
  const earthSpiritFire = new Set([9, 10, 14, 15]);
  for (const table of m.encounters.table) {
    assert.equal(table.species.length, 10, `Crystal table ${table.name} has ten slots`);
    let weighted = 0;
    let earth = 0;
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Crystal table ${table.name} uses roster species`);
      if (earthSpiritFire.has(species)) weighted += 1;
      if (species === 14 || species === 15) earth += 1;
    }
    assert.ok(weighted >= 8, `Crystal table ${table.name} is earth/spirit/fire weighted (${weighted}/10)`);
    assert.ok(earth >= 4 && table.species.includes(9) && table.species.includes(10),
      `Crystal table ${table.name} keeps earth weight with spirit/fire present`);
    for (const species of allowed) {
      assert.ok(table.species.includes(species), `Crystal table ${table.name} includes species ${species}`);
    }
  }
  const baseCounts = new Map();
  for (const species of m.encounters.table[0].species) {
    baseCounts.set(species, (baseCounts.get(species) ?? 0) + 1);
  }
  assert.ok((baseCounts.get(14) ?? 0) >= 2 && (baseCounts.get(15) ?? 0) >= 2 &&
    (baseCounts.get(9) ?? 0) >= 2 && (baseCounts.get(10) ?? 0) >= 1,
    'Crystal base favors earth rock/wiggleworm and spirit bell');
  for (const species of allowed) assert.ok(baseCounts.has(species), `base includes species ${species}`);
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  const expectedCrystalRates = new Map([[9, 75], [10, 50], [14, 50], [15, 50]]);
  assert.equal(m.draw.chance.length, m.encounters.allowed_species.length);
  assert.deepEqual(m.draw.chance.map((row) => row.species), m.encounters.allowed_species);
  for (const row of m.draw.chance) {
    assert.equal(row.percent, expectedCrystalRates.get(row.species));
    if (betaRates.has(row.species)) {
      assert.equal(row.percent, betaRates.get(row.species),
        `Crystal shared species ${row.species} keeps its beta draw rate`);
    } else {
      assert.equal(row.percent, 50, 'Crystal new species 15 uses the shared-safe 50% rate');
    }
  }
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const crystalThemed = new Map(m.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  const crystalTableOffers = [0, 1, 2, 3].map((type) => tripleOf(crystalThemed.get(type)));
  assert.deepEqual(crystalTableOffers,
    [[9, 14, 10], [14, 10, 15], [9, 10, 15], [15, 14, 9]],
    'Crystal table-derived station offers pin final triples');
  assert.equal(new Set(crystalTableOffers.map((t) => t.join(','))).size, 4,
    'four Crystal table offer triples are distinct ordered triples');
  assert.equal(new Set(crystalTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Crystal table offer triples are distinct species sets');
  const site = m.station[0];
  assert.deepEqual([site.id, site.x, site.y, site.habitat, site.tracks, site.ready,
    site.frame_base, site.reveal], [5, 40, 33, 'crystal', 6, 12, 4, 'visitor']);
  assert.equal(site.group.length, 4, 'site 5 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  const labelSpecies = new Set([
    ...labels.map((label) => label.species),
    ...((huskfieldContract.labels && huskfieldContract.labels.creature) || []).map((label) => label.species),
    ...((marketCityContract.labels && marketCityContract.labels.creature) || []).map((label) => label.species),
    ...((m.labels && m.labels.creature) || []).map((label) => label.species),
  ]);
  assert.ok(m.labels && m.labels.creature.some((label) => label.species === 15 &&
    label.text === 'wiggleworm' && label.width === 50),
  'Crystal label supplies wiggleworm width for site 5');
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, crystalTableOffers[type],
      `station lure group ${type} matches its Crystal table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Crystal roster');
      assert.ok(labelSpecies.has(species), `station species ${species} has a label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local Crystal station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local Crystal station species set');
  for (const group of site.group) {
    for (const [name, other] of [['town', contract.station[0]], ['Bay', bayContract.station[0]],
      ['Huskfield', huskfieldContract.station[0]], ['Dewcap', dewcapContract.station[0]],
      ['Market', marketCityContract.station[0]]]) {
      const previous = other.group.find((g) => g.lure_type === group.lure_type);
      assert.notDeepEqual(group.species, previous.species,
        `Crystal lure group ${group.lure_type} differs from the ${name} triple`);
    }
  }
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_crystal_complete = 9;/,
    'flag_crystal_complete takes reserved base bit 9 without moving arena flags');
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_arena_market_0 = 12;/);
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_arena_market_2 = 14;/);

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;
  const props = new Map();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    const values = {};
    for (const prop of match[2].matchAll(/name="(\w+)" type="bool" value="(true|false)"/g)) {
      values[prop[1]] = prop[2] === 'true';
    }
    props.set(Number(match[1]) + 1, values);
  }

  // Boundaries: A5 departure/arrival cells and A6 arrival/return; no walkable
  // A5/A6 vertical pair, A6 (36,32) solid, A7 east edge sealed.
  assert.equal(tileAt(36, 31), 826, 'A5 departure (36,31) is safe street');
  assert.equal(safeWalkable(36, 31), true, 'A5 departure is walkable non-encounter');
  assert.equal(tileAt(36, 30), 825, 'A5 arrival (36,30) is safe pavers');
  assert.equal(safeWalkable(36, 30), true, 'A5 arrival is safe walkable');
  assert.equal(tileAt(36, 32), 835, 'A6 (36,32) is solid shadow beside A5 departure');
  assert.equal(isWalkableWord(word(36, 32)), false, 'A6 (36,32) stays solid');
  assert.equal(tileAt(36, 33), 832, 'A6 arrival (36,33) is safe grit floor');
  assert.equal(safeWalkable(36, 33), true, 'A6 arrival is safe walkable');
  assert.equal(tileAt(37, 32), 832, 'A6 return trigger (37,32) is safe grit floor');
  assert.equal(safeWalkable(37, 32), true, 'A6 return trigger is safe walkable');
  for (let x = 24; x <= 47; x += 1) {
    assert.equal(isWalkableWord(word(x, 31)) && isWalkableWord(word(x, 32)), false,
      `no walkable A5/A6 boundary pair on column ${x}`);
  }
  assert.equal(tileAt(46, 38), 832, 'A6 arrival (46,38) is safe grit floor');
  assert.equal(safeWalkable(46, 38), true, 'A6 arrival is safe walkable');
  assert.equal(tileAt(47, 38), 832, 'A6 departure (47,38) is safe grit floor');
  assert.equal(safeWalkable(47, 38), true, 'A6 departure is walkable non-encounter');
  assert.equal(isWalkableWord(word(47, 39)), false, 'A6 (47,39) stays solid beside A7 return');
  for (let y = 32; y <= 43; y += 1) {
    if (y !== 38) assert.equal(isWalkableWord(word(47, y)), false, `A6 east edge (47,${y}) stays solid`);
    assert.equal(isWalkableWord(word(47, y)) && isWalkableWord(word(48, y)), false,
      `no walkable A6/A7 boundary pair on row ${y}`);
  }
  assert.equal(isWalkableWord(word(48, 38)), false, 'A7 (48,38) stays solid beside A6 departure');

  // Landmarks and terrain roles.
  assert.equal(tileAt(36, 33), 832, 'entry/start is safe floor');
  assert.equal(tileAt(40, 34), 832, 'rest (40,34) is safe floor');
  assert.equal(safeWalkable(40, 34), true, 'rest cell is safe walkable');
  assert.equal(tileAt(40, 33), 545, 'box/station prop (40,33) is spare box');
  assert.equal((word(40, 33) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries spare bit');
  assert.equal(isWalkableWord(word(40, 33)), false, 'box prop is non-walkable');
  assert.equal(tileAt(41, 34), 551, 'plant plot 5 (41,34) is plantable plot');
  assert.equal((word(41, 34) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries plantable bit');
  assert.equal(isWalkableWord(word(41, 34)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(30, 38), 838, 'boss tile (30,38) is solid split-geode landmark');
  assert.equal(isWalkableWord(word(30, 38)), false, 'boss tile is non-walkable');
  assert.equal(tileAt(28, 38), 838, 'second geode flanks the boss approach (29,38)');
  assert.equal(tileAt(29, 38), 832, 'boss approach (29,38) is safe floor');
  assert.equal(safeWalkable(29, 38), true, 'boss approach is safe walkable');
  assert.equal(tileAt(35, 33), 836, 'entrance lantern landmark (35,33) GID 836');
  assert.equal(tileAt(38, 33), 836, 'entrance lantern landmark (38,33) GID 836');
  assert.equal(isWalkableWord(word(35, 33)), false, 'lantern landmark is solid');
  assert.equal(tileAt(28, 32), 830, 'white crystal facet quartz (28,32) GID 830');
  assert.equal(tileAt(29, 32), 831, 'white crystal facet spar (29,32) GID 831');
  assert.deepEqual(
    [tileAt(32, 40), tileAt(33, 40), tileAt(32, 41), tileAt(33, 41)],
    [846, 847, 846, 847], 'crystal pool water 2x2 landmark');
  for (const [x, y] of [[32, 40], [33, 40], [32, 41], [33, 41]]) {
    assert.equal(isWalkableWord(word(x, y)), false, `water (${x},${y}) is blocked`);
    assert.equal(props.get(tileAt(x, y)).water, true, `water (${x},${y}) has water role`);
    assert.equal(wildWalkable(x, y), false, `water (${x},${y}) is not an encounter cell`);
  }
  // Dry cave floor wild patch (GID 833 flecks), not water.
  const wildCells = [];
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      if (wildWalkable(x, y)) {
        wildCells.push(`${x},${y}`);
        assert.equal(tileAt(x, y), 833, `wild cell (${x},${y}) is dry cave flecks`);
        assert.equal(props.get(833).water ?? false, false, 'wild floor is not water');
      }
    }
  }
  assert.deepEqual(wildCells.sort(), ['36,41', '37,41', '38,41'],
    'Crystal wild cells are exactly the three-cell dry floor patch');
  assert.deepEqual(
    [tileAt(36, 41), tileAt(37, 41), tileAt(38, 41)],
    [833, 833, 833], 'wild patch GID 833 flecks');

  // Walking graph: 95 walkable / 3 wild / 92 safe (two additive A6/A7
  // boundary cells), all reachable, all nine chunks; safe route reaches every
  // landmark and reserved approach.
  const crystalReach = bfsReachable(word, 36, 33);
  let crystalWalkable = 0;
  let crystalWild = 0;
  const crystalChunks = new Set();
  const crystalTiles = new Set();
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 24; x <= 47; x += 1) {
      crystalTiles.add(tileAt(x, y));
      if (!isWalkableWord(word(x, y))) continue;
      crystalWalkable += 1;
      if (wildWalkable(x, y)) crystalWild += 1;
      crystalChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(crystalWalkable, 95, 'Crystal has 95 walkable cells including two A6/A7 boundary cells');
  assert.equal(crystalWild, 3, 'Crystal has one three-cell dry cave wild patch');
  assert.equal(crystalReach.size, crystalWalkable, 'all Crystal walkable cells connect to entry');
  assert.deepEqual([...crystalChunks].sort((a, b) => a - b),
    [259, 260, 261, 291, 292, 293, 323, 324, 325], 'Crystal reaches all nine chunks');
  for (const key of crystalReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 24 && x <= 47 && y >= 32 && y <= 43,
      `Crystal walking stays inside its bounds: (${x},${y})`);
  }
  const safeCrystal = new Set([...crystalReach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return !wildWalkable(x, y);
  }));
  const safeSeen = new Set(['36,33']);
  const queue = [[36, 33]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${x + dx},${y + dy}`;
      if (safeCrystal.has(key) && !safeSeen.has(key)) {
        safeSeen.add(key);
        queue.push([x + dx, y + dy]);
      }
    }
  }
  assert.equal(safeSeen.size, safeCrystal.size, 'all 92 safe Crystal cells connect to entry');
  for (const [name, x, y] of [
    ['arrival', 36, 33], ['return', 37, 32], ['rest approach', 40, 35],
    ['box approach', 40, 34], ['plant approach', 41, 35],
    ['boss approach', 29, 38], ['wild entry', 39, 41],
    ['A6/A7 arrival', 46, 38], ['A6/A7 departure', 47, 38],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe Crystal route reaches ${name} (${x},${y})`);
  }
  for (const gid of crystalTiles) {
    assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
      `Crystal terrain GID ${gid} is shared library art or a pinned prop`);
    assert.ok(props.has(gid), `Crystal terrain GID ${gid} has explicit TSX properties`);
  }
  assert.deepEqual([...crystalTiles].sort((a, b) => a - b),
    [545, 551, 830, 831, 832, 833, 834, 835, 836, 837, 838, 846, 847],
    'Crystal uses 11 shared library GIDs plus the two pinned props');
  for (const gid of [...crystalTiles].filter((v) => v >= 769 && v <= 848)) {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      assert.equal(typeof props.get(gid)[name], 'boolean',
        `Crystal library GID ${gid} has explicit TSX role ${name}`);
    }
  }
  assert.equal(props.get(832).walkable, true);
  assert.equal(props.get(832).encounter ?? false, false);
  assert.equal(props.get(833).walkable, true);
  assert.equal(props.get(833).encounter, true);
  assert.equal(props.get(830).walkable ?? false, false);
  assert.equal(props.get(831).walkable ?? false, false);
  assert.equal(props.get(834).walkable ?? false, false);
  assert.equal(props.get(835).walkable ?? false, false);
  assert.equal(props.get(836).walkable ?? false, false);
  assert.equal(props.get(837).walkable ?? false, false);
  assert.equal(props.get(838).walkable ?? false, false);
  assert.equal(props.get(846).water, true);
  assert.equal(props.get(847).water, true);

  // Sealed A7 boundary: no link/warp opens A7 bounds x48..71 y32..43 or later.
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      assert.equal(x >= 48 && x <= 71 && y >= 44 && y <= 55, false,
        'no warp opens the unbuilt A8 region');
      assert.equal(y >= 56, false, 'no warp opens a later region');
    }
  }
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(36, 31), 'on stand; if flag_market_complete warp 36 33;',
    'A5 departure is gated by flag_market_complete');
  assert.equal(oneAt(37, 32), 'on stand; warp 36 30;', 'A6 return trigger is ungated');
  assert.equal(oneAt(47, 38), 'on stand; if flag_crystal_complete warp 49 38;',
    'A6 departure to Fossil Grotto is guarded by flag_crystal_complete');
  assert.equal(oneAt(40, 34), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(40, 33),
    'on face; if station 5 busy say {Another box|holds your lure}; if station 5 busy stop; station 5;');
  assert.equal(oneAt(41, 34),
    'on face; if stage 5 0 plant 5; if stage 5 1 say {Growing}; if stage 5 1 stop; if stage 5 2 say {Growing}; if stage 5 2 stop; harvest 5; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(30, 38),
    'on face; if flag_crystal_complete say {Cavern cleared}; if flag_crystal_complete stop; train 29;',
    'Crystal boss face is repeat-safe with Cavern cleared before train 29');
  for (const [x, y] of [[36, 30], [36, 33], [40, 32], [40, 35], [41, 35], [29, 38], [36, 32], [46, 38]]) {
    assert.equal(scriptsAt(x, y).length, 0, `quiet/reserved cell (${x},${y}) has no script`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `quiet/reserved cell (${x},${y}) has no NPC script`);
  }
  assert.ok(!worldMap.npcs.some((npc) => (npc.x === 36 && npc.y === 31) ||
    (npc.x === 37 && npc.y === 32) || (npc.x === 40 && npc.y === 34) ||
    (npc.x === 40 && npc.y === 33) || (npc.x === 41 && npc.y === 34) ||
    (npc.x === 30 && npc.y === 38)), 'Crystal landmarks carry no NPC scripts');
  const crystalTrainerWin = worldMap.scripts.find(
    (s) => typeof s.script === 'string' && s.script.startsWith('on trainer_win;'));
  assert.ok(crystalTrainerWin, 'trainer_win global handler exists');
  assert.ok(crystalTrainerWin.script.includes(
    'if trainer 29 set flag_crystal_complete; if trainer 29 say {Cavern cleared};'),
  'trainer 29 sets flag_crystal_complete and the Cavern cleared page');
  assert.ok(crystalTrainerWin.script.endsWith(
    'if trainer 30 set flag_fossil_complete; if trainer 30 say {Grotto cleared};'),
  'trainer 30 appends after the trainer 29 cleared branch');
  assert.ok(crystalTrainerWin.script.indexOf('if trainer 28 set flag_market_complete;') <
    crystalTrainerWin.script.indexOf('if trainer 29 set flag_crystal_complete;'),
    'trainer 29 follows trainer 28 in the trainer_win guard order');
  assert.deepEqual(worldMap.scripts.filter((s) => /\bset flag_crystal_complete\b/.test(s.script)),
    [crystalTrainerWin], 'only trainer_win sets flag_crystal_complete');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  for (const [slot, limit] of [[228, 12], [260, 38], [261, 81], [291, 20], [293, 12]]) {
    const match = scriptsHeader.match(new RegExp(`uint8_t blob${slot}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `generated scripts.hpp declares Crystal chunk ${slot} slot`);
    const bytes = match[1].split(',').filter((v) => v.trim() !== '').length;
    assert.ok(bytes > 0 && bytes <= 128, `Crystal chunk ${slot} slot uses ${bytes}/128 bytes`);
    assert.ok(bytes >= limit, `Crystal chunk ${slot} slot size ${bytes} >= expected ${limit}`);
  }
});


// ---------------------------------------------------------------------------
// W7-A · Fossil Grotto terrain, landmarks, reserved FF-5 targets and link
// (CreatureGathererFX-jp8.12.17).
// ---------------------------------------------------------------------------
test('Fossil Grotto contract, terrain, reserved field targets, links and sealed A8 boundary', () => {
  const m = fossilContract;
  assert.equal(m.contract, 'area');
  assert.equal(m.slug, 'fossil-grotto');
  assert.equal(m.encounters_source, '../../fxdata/data/encounters.txt');
  assert.deepEqual(
    [m.area.min_x, m.area.max_x, m.area.min_y, m.area.max_y],
    [48, 71, 32, 43],
  );
  assert.deepEqual(
    [m.area.start_x, m.area.start_y, m.area.rest_x, m.area.rest_y,
      m.area.box_x, m.area.box_y, m.area.plant_x, m.area.plant_y,
      m.area.boss_x, m.area.boss_y],
    [49, 38, 53, 39, 53, 38, 54, 39, 64, 38],
  );
  assert.deepEqual(
    [m.plant_source.plot_index, m.plant_source.lure_type, m.plant_source.lure_tier,
      m.plant_source.item_id, m.plant_source.count],
    [6, 1, 2, 5, 1],
    'Fossil plot index 6 yields water tier-2 item 5',
  );
  assert.deepEqual(
    [m.boss.species, m.boss.level, m.boss.trainer_row, m.boss.trainer,
      m.boss.gather_allowed, m.boss.escape_allowed, m.boss.repeat_reward,
      m.boss.victory_flag],
    [5, 20, 30, true, false, false, false, 'flag_fossil_complete'],
    'Fossil boss is single shattercrab level 20 on trainer row 30',
  );
  assert.deepEqual(m.field_source, [
    {
      id: 2, kind: 'fish', level_min: 14, level_max: 16,
      tier0: [6, 6, 17, 6, 17, 18, 6, 24, 17, 18],
      tier1: [6, 17, 18, 24, 7, 17, 18, 24, 17, 18],
      tier2: [7, 18, 24, 17, 18, 7, 24, 18, 7, 24],
    },
    {
      id: 3, kind: 'fossil', level_min: 14, level_max: 16,
      tier0: [14, 15, 3, 9, 14, 15, 3, 14, 15, 9],
    },
  ], 'FF-5 authors contiguous Fossil field sources 2 (fish) and 3 (fossil)');
  const allFieldSources = [...bayContract.field_source, ...m.field_source];
  assert.deepEqual(allFieldSources.map((source) => source.id), [0, 1, 2, 3],
    'field sources are contiguous global ids 0..3');
  for (const other of [contract, huskfieldContract, dewcapContract, marketCityContract, crystalContract]) {
    assert.equal(other.field_source, undefined, 'only Shellstone and Fossil author field sources');
  }
  const expectedSource0 = {
    id: 0, kind: 'fish', level_min: 4, level_max: 6,
    tier0: [6, 6, 3, 6, 17, 6, 17, 3, 6, 14],
    tier1: [6, 6, 17, 17, 24, 18, 6, 17, 24, 18],
    tier2: [7, 18, 24, 6, 17, 18, 7, 24, 18, 17],
  };
  const expectedSource1 = {
    id: 1, kind: 'fossil', level_min: 4, level_max: 6,
    tier0: [3, 14, 15, 3, 14, 15, 9, 3, 14, 15],
  };
  assert.deepEqual(bayContract.field_source, [expectedSource0, expectedSource1],
    'FF-4 Shellstone field sources 0/1 stay unchanged');
  for (const source of allFieldSources) {
    assert.deepEqual([source.level_min, source.level_max], source.id < 2 ? [4, 6] : [14, 16],
      `field source ${source.id} level band`);
    const tiers = source.kind === 'fish' ? ['tier0', 'tier1', 'tier2'] : ['tier0'];
    assert.deepEqual(Object.keys(source).filter((key) => /^tier\d$/.test(key)).sort(), tiers,
      `field source ${source.id} rows match its kind`);
    for (const tier of tiers) {
      assert.equal(source[tier].length, 10, `field source ${source.id} ${tier} has ten slots`);
      for (const species of source[tier]) {
        assert.ok(Number.isInteger(species) && species >= 0 && species <= 31,
          `field source ${source.id} species ${species} is within the shipping cap`);
        assert.ok(species !== 21 && species !== 22,
          `field source ${source.id} avoids placeholder species ${species}`);
        assert.ok(creaturesById.has(species),
          `field source ${source.id} species ${species} exists in the canonical roster`);
      }
    }
  }
  assert.equal(m.shop, undefined, 'Fossil contract authors no shop rows');
  assert.equal(m.arena, undefined, 'Fossil contract authors no arena rows');
  const links = m.link;
  assert.equal(links.length, 2, 'exactly the two A6<->A7 links are declared; no A8 link');
  assert.deepEqual(links[0], {
    from: 'crystal-cavern', x: 47, y: 38, to: 'fossil-grotto',
    arrive_x: 49, arrive_y: 38, flag: 'flag_crystal_complete',
  }, 'A6->A7 departure is gated by flag_crystal_complete');
  assert.deepEqual(links[1], {
    from: 'fossil-grotto', x: 48, y: 39, to: 'crystal-cavern',
    arrive_x: 46, arrive_y: 38,
  }, 'A7->A6 return is ungated');
  for (const link of links) {
    assert.notEqual(link.to, 'reliquary-steps', 'exit south to A8 stays sealed');
    assert.notEqual(link.from, 'reliquary-steps', 'no return link from unbuilt A8');
  }
  const allowed = new Set(m.encounters.allowed_species);
  assert.deepEqual(m.encounters.allowed_species, [9, 14, 15, 3],
    'Fossil roster is the shipping-safe [9,14,15,3]');
  for (const species of m.encounters.allowed_species) {
    assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 in Fossil');
  }
  assert.deepEqual([m.encounters.level_min, m.encounters.level_max], [14, 16]);
  assert.equal(m.encounters.table_count, 5);
  assert.equal(m.encounters.slots_per_table, 10);
  assert.deepEqual(m.encounters.table.map((t) => [t.name, t.lure_type]),
    [['base', -1], ['spirit', 0], ['water', 1], ['wind', 2], ['earth', 3]]);
  const finalFossilTables = [
    [14, 3, 15, 9, 14, 3, 15, 14, 9, 3],
    [9, 15, 14, 3, 9, 15, 14, 9, 3, 14],
    [14, 3, 15, 14, 9, 3, 14, 15, 9, 3],
    [3, 9, 15, 14, 3, 9, 15, 3, 14, 9],
    [14, 9, 3, 15, 14, 9, 3, 14, 15, 3],
  ];
  assert.deepEqual(m.encounters.table.map((t) => t.species), finalFossilTables,
    'Fossil ships the final water/earth/spirit-weighted tables');
  const earthSpirit = new Set([9, 14, 15, 3]);
  for (const table of m.encounters.table) {
    assert.equal(table.species.length, 10, `Fossil table ${table.name} has ten slots`);
    let weighted = 0;
    let earth = 0;
    for (const species of table.species) {
      assert.ok(allowed.has(species), `Fossil table ${table.name} uses roster species`);
      if (earthSpirit.has(species)) weighted += 1;
      if (species === 14 || species === 15 || species === 3) earth += 1;
    }
    assert.ok(weighted >= 8, `Fossil table ${table.name} is water/earth/spirit weighted (${weighted}/10)`);
    assert.ok(earth >= 7 && table.species.includes(9),
      `Fossil table ${table.name} keeps earth weight with spirit present`);
    for (const species of allowed) {
      assert.ok(table.species.includes(species), `Fossil table ${table.name} includes species ${species}`);
    }
  }
  const baseCounts = new Map();
  for (const species of m.encounters.table[0].species) {
    baseCounts.set(species, (baseCounts.get(species) ?? 0) + 1);
  }
  assert.ok((baseCounts.get(14) ?? 0) >= 3 && (baseCounts.get(3) ?? 0) >= 3 &&
    (baseCounts.get(15) ?? 0) >= 2 && (baseCounts.get(9) ?? 0) >= 2,
    'Fossil base favors earth rock/SkitterCrab and spirit bell');
  for (const species of allowed) assert.ok(baseCounts.has(species), `base includes species ${species}`);
  const betaRates = new Map(contract.draw.chance.map((row) => [row.species, row.percent]));
  const expectedFossilRates = new Map([[9, 75], [14, 50], [15, 50], [3, 75]]);
  assert.equal(m.draw.chance.length, m.encounters.allowed_species.length);
  assert.deepEqual(m.draw.chance.map((row) => row.species), m.encounters.allowed_species);
  for (const row of m.draw.chance) {
    assert.equal(row.percent, expectedFossilRates.get(row.species));
    if (betaRates.has(row.species)) {
      assert.equal(row.percent, betaRates.get(row.species),
        `Fossil shared species ${row.species} keeps its shared draw rate`);
    }
  }
  assert.equal(m.station.length, 1);
  const site = m.station[0];
  assert.deepEqual([site.id, site.x, site.y, site.habitat, site.tracks, site.ready,
    site.frame_base, site.reveal], [6, 53, 38, 'fossil', 6, 12, 4, 'visitor']);
  const tripleOf = (table) => {
    const out = [];
    for (const species of table.species) {
      if (!out.includes(species)) out.push(species);
      if (out.length === 3) break;
    }
    return out;
  };
  const fossilThemed = new Map(m.encounters.table.filter((t) => t.lure_type >= 0)
    .map((t) => [t.lure_type, t]));
  const fossilTableOffers = [0, 1, 2, 3].map((type) => tripleOf(fossilThemed.get(type)));
  assert.deepEqual(fossilTableOffers,
    [[9, 15, 14], [14, 3, 15], [3, 9, 15], [14, 9, 3]],
    'Fossil table-derived station offers pin final triples');
  assert.equal(new Set(fossilTableOffers.map((t) => t.join(','))).size, 4,
    'four Fossil table offer triples are distinct ordered triples');
  assert.equal(new Set(fossilTableOffers.map((t) => [...t].sort((a, b) => a - b).join(','))).size, 4,
    'four Fossil table offer triples are distinct species sets');
  assert.equal(site.group.length, 4, 'site 6 offers all four lure groups');
  assert.deepEqual(site.group.map((g) => g.lure_type), [0, 1, 2, 3]);
  const labelSpecies = new Set([
    ...labels.map((label) => label.species),
    ...((huskfieldContract.labels && huskfieldContract.labels.creature) || []).map((label) => label.species),
    ...((marketCityContract.labels && marketCityContract.labels.creature) || []).map((label) => label.species),
    ...((crystalContract.labels && crystalContract.labels.creature) || []).map((label) => label.species),
  ]);
  for (let type = 0; type < 4; type += 1) {
    assert.deepEqual(site.group[type].species, fossilTableOffers[type],
      `station lure group ${type} matches its Fossil table offer triple`);
    for (const species of site.group[type].species) {
      assert.ok(allowed.has(species), 'station offer uses the Fossil roster');
      assert.ok(labelSpecies.has(species), `station species ${species} has a label row`);
      assert.ok(species >= 0 && species < 32, 'no expansion species 32..63 offered');
    }
  }
  assert.equal(new Set(site.group.map((g) => g.species.join(','))).size, 4,
    'no duplicate local Fossil station triple');
  assert.equal(new Set(site.group.map((g) => [...g.species].sort((a, b) => a - b).join(','))).size, 4,
    'no duplicate local Fossil station species set');
  for (const group of site.group) {
    for (const [name, other] of [['town', contract.station[0]], ['Bay', bayContract.station[0]],
      ['Huskfield', huskfieldContract.station[0]], ['Dewcap', dewcapContract.station[0]],
      ['Market', marketCityContract.station[0]], ['Crystal', crystalContract.station[0]]]) {
      const previous = other.group.find((g) => g.lure_type === group.lure_type);
      assert.notDeepEqual(group.species, previous.species,
        `Fossil lure group ${group.lure_type} differs from the ${name} triple`);
    }
  }
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_fossil_complete = 10;/,
    'flag_fossil_complete takes reserved base bit 10 without moving arena flags');
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_arena_market_0 = 12;/);
  assert.match(readText('src/flags/flags.hpp'), /uint16_t flag_arena_market_2 = 14;/);
  assert.ok(!/uint16_t flag_[a-z0-9_]+ = 11;/.test(readText('src/flags/flags.hpp')),
    'reserved base bit 11 remains a hole');
  const opponentsSource = readText('fxdata/generated/opponents.txt');
  const row30 = opponentsSource.match(/uint8_t opponent_seed_30\[\] = \{([^}]*)\};/);
  assert.ok(row30, 'opponents.txt declares row 30');
  const seed30 = row30[1].split(',').map((v) => Number(v.trim()));
  assert.equal(seed30[0], 5, 'row 30 species is shattercrab (5)');
  assert.equal(seed30[1], 20, 'row 30 level is 20');
  assert.equal(seed30[3], 255, 'row 30 is a single creature');

  const word = loadGeneratedCollision();
  const tileAt = (x, y) => tileIdOf(word(x, y));
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const wildWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) !== 0;
  const props = new Map();
  for (const match of readText('maps/tiles.tsx')
    .matchAll(/<tile id="(\d+)"[^>]*>([\s\S]*?)<\/tile>/g)) {
    const values = {};
    for (const prop of match[2].matchAll(/name="(\w+)" type="bool" value="(true|false)"/g)) {
      values[prop[1]] = prop[2] === 'true';
    }
    props.set(Number(match[1]) + 1, values);
  }

  // A6/A7 boundary: A6 arrival/departure safe floor; A7 arrival/return safe
  // floor; no ordinary walkable pair across x47/x48; A7 (48,38) solid.
  assert.equal(tileAt(46, 38), 832, 'A6 arrival (46,38) is safe grit floor');
  assert.equal(safeWalkable(46, 38), true, 'A6 arrival is safe walkable');
  assert.equal(tileAt(47, 38), 832, 'A6 departure (47,38) is safe grit floor');
  assert.equal(safeWalkable(47, 38), true, 'A6 departure is walkable non-encounter');
  assert.equal(tileAt(48, 38), 770, 'A7 (48,38) is solid shade beside A6 departure');
  assert.equal(isWalkableWord(word(48, 38)), false, 'A7 (48,38) stays solid');
  assert.equal(tileAt(48, 39), 832, 'A7 return trigger (48,39) is safe grit floor');
  assert.equal(safeWalkable(48, 39), true, 'A7 return trigger is safe walkable');
  assert.equal(tileAt(49, 38), 832, 'A7 arrival (49,38) is safe grit floor');
  assert.equal(safeWalkable(49, 38), true, 'A7 arrival is safe walkable');
  assert.equal(isWalkableWord(word(47, 39)), false, 'A6 (47,39) stays solid beside A7 return');
  for (let y = 32; y <= 43; y += 1) {
    assert.equal(isWalkableWord(word(47, y)) && isWalkableWord(word(48, y)), false,
      `no walkable A6/A7 boundary pair on row ${y}`);
  }
  for (let y = 32; y <= 43; y += 1) {
    assert.equal(isWalkableWord(word(71, y)), false, `Fossil east edge (71,${y}) stays solid`);
  }
  for (let x = 48; x <= 71; x += 1) {
    assert.equal(isWalkableWord(word(x, 43)), false, `Fossil south edge (${x},43) stays solid`);
  }
  assert.equal(tileAt(60, 43), 845, 'A8-exit arch (60,43) is solid fossil ribs GID 845');
  assert.equal(isWalkableWord(word(60, 43)), false, 'Fossil (60,43) A8 exit stays sealed');

  // Terrain roles and landmarks.
  assert.equal(tileAt(49, 38), 832, 'entry/start is safe grit floor');
  assert.equal(tileAt(53, 39), 832, 'rest (53,39) is safe grit floor');
  assert.equal(safeWalkable(53, 39), true, 'rest cell is safe walkable');
  assert.equal(tileAt(53, 38), 545, 'box/station (53,38) is spare box GID 545');
  assert.equal((word(53, 38) >> PROP_SHIFT) & (1 << 5), 1 << 5, 'box carries spare bit');
  assert.equal(isWalkableWord(word(53, 38)), false, 'box prop is non-walkable');
  assert.equal(tileAt(54, 39), 551, 'plant plot 6 (54,39) is plantable plot GID 551');
  assert.equal((word(54, 39) >> PROP_SHIFT) & (1 << 2), 1 << 2, 'plot carries plantable bit');
  assert.equal(isWalkableWord(word(54, 39)), false, 'plot prop is non-walkable');
  assert.equal(tileAt(64, 38), 845, 'boss tile (64,38) is solid fossil ribs GID 845');
  assert.equal(isWalkableWord(word(64, 38)), false, 'boss tile is non-walkable');
  assert.equal(tileAt(63, 38), 832, 'boss approach (63,38) is safe grit floor');
  assert.equal(safeWalkable(63, 38), true, 'boss approach is safe walkable');
  assert.deepEqual(
    [tileAt(56, 38), tileAt(57, 38), tileAt(56, 39), tileAt(57, 39)],
    [840, 841, 842, 843], 'four-tile ammonite landmark GIDs 840..843');
  for (const [x, y] of [[56, 38], [57, 38], [56, 39], [57, 39]]) {
    assert.equal(isWalkableWord(word(x, y)), false, `ammonite (${x},${y}) is blocked`);
    assert.equal(props.get(tileAt(x, y)).water ?? false, false, 'ammonite is dry landmark');
  }
  assert.equal(tileAt(62, 37), 846, 'lake-edge fishing target (62,37) is blocked lake GID 846');
  assert.equal(isWalkableWord(word(62, 37)), false, 'lake fishing target is non-walkable');
  assert.equal(props.get(846).water, true, 'lake target has water role');
  assert.equal(safeWalkable(62, 38), true, 'lake fishing approach (62,38) is dry safe floor');
  assert.equal(tileAt(62, 38), 832, 'lake fishing approach GID 832');
  assert.equal(tileAt(56, 39), 842, 'ammonite fossil target (56,39) is GID 842');
  assert.equal(isWalkableWord(word(56, 39)), false, 'ammonite fossil target is non-walkable');
  assert.equal(safeWalkable(56, 40), true, 'ammonite fossil approach (56,40) is dry safe floor');
  assert.equal(tileAt(56, 40), 832, 'ammonite fossil approach GID 832');
  let fossilWater = 0;
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      if (props.get(tileAt(x, y)).water) {
        fossilWater += 1;
        assert.equal(isWalkableWord(word(x, y)), false, `lake water (${x},${y}) is blocked`);
        assert.equal(wildWalkable(x, y), false, `lake water (${x},${y}) has no encounter`);
        assert.ok([846, 847].includes(tileAt(x, y)), `lake water (${x},${y}) uses lake/spring GIDs`);
      }
    }
  }
  assert.equal(fossilWater, 32, 'Fossil lake spans 32 blocked water tiles');
  // Dry fossil-floor encounter patch (GID 839 bones), not water.
  const wildCells = [];
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      if (wildWalkable(x, y)) {
        wildCells.push(`${x},${y}`);
        assert.equal(tileAt(x, y), 839, `wild cell (${x},${y}) is dry fossil bones`);
        assert.equal(props.get(839).water ?? false, false, 'wild floor is not water');
      }
    }
  }
  assert.deepEqual(wildCells.sort(), ['67,40', '68,40', '69,40'],
    'Fossil wild cells are exactly the three-cell dry fossil-floor patch');
  assert.deepEqual(
    [tileAt(67, 40), tileAt(68, 40), tileAt(69, 40)],
    [839, 839, 839], 'wild patch GID 839 bones');

  // Walking graph: 176 walkable / 3 wild / 173 safe, all reachable, all nine
  // chunks; dry safe route reaches every landmark, reserved field approach
  // and wild-patch entry without crossing water or wild ground.
  const fossilReach = bfsReachable(word, 49, 38);
  let fossilWalkable = 0;
  let fossilWild = 0;
  const fossilChunks = new Set();
  const fossilTiles = new Set();
  for (let y = 32; y <= 43; y += 1) {
    for (let x = 48; x <= 71; x += 1) {
      fossilTiles.add(tileAt(x, y));
      if (!isWalkableWord(word(x, y))) continue;
      fossilWalkable += 1;
      if (wildWalkable(x, y)) fossilWild += 1;
      fossilChunks.add(Math.floor(y / 4) * 32 + Math.floor(x / 8));
    }
  }
  assert.equal(fossilWalkable, 176, 'Fossil has 176 walkable cells');
  assert.equal(fossilWild, 3, 'Fossil has one three-cell dry fossil-floor wild patch');
  assert.equal(fossilReach.size, fossilWalkable, 'all Fossil walkable cells connect to entry');
  assert.deepEqual([...fossilChunks].sort((a, b) => a - b),
    [262, 263, 264, 294, 295, 296, 326, 327, 328], 'Fossil reaches all nine chunks');
  for (const key of fossilReach) {
    const [x, y] = key.split(',').map(Number);
    assert.ok(x >= 48 && x <= 71 && y >= 32 && y <= 43,
      `Fossil walking stays inside its bounds: (${x},${y})`);
  }
  const safeFossil = new Set([...fossilReach].filter((key) => {
    const [x, y] = key.split(',').map(Number);
    return !wildWalkable(x, y);
  }));
  const safeSeen = new Set(['49,38']);
  const queue = [[49, 38]];
  while (queue.length) {
    const [x, y] = queue.shift();
    for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      const key = `${x + dx},${y + dy}`;
      if (safeFossil.has(key) && !safeSeen.has(key)) {
        safeSeen.add(key);
        queue.push([x + dx, y + dy]);
      }
    }
  }
  assert.equal(safeSeen.size, safeFossil.size, 'all 173 safe Fossil cells connect to entry');
  for (const [name, x, y] of [
    ['arrival', 49, 38], ['return', 48, 39], ['rest approach', 53, 40],
    ['box approach', 53, 39], ['plant approach', 54, 40],
    ['ammonite fossil approach', 56, 40], ['lake fishing approach', 62, 38],
    ['boss approach', 63, 38], ['wild entry', 66, 40],
  ]) {
    assert.ok(safeSeen.has(`${x},${y}`), `safe Fossil route reaches ${name} (${x},${y})`);
  }
  for (const gid of fossilTiles) {
    assert.ok((gid >= 769 && gid <= 848) || gid === 545 || gid === 551,
      `Fossil terrain GID ${gid} is shared library art or a pinned prop`);
    assert.ok(props.has(gid), `Fossil terrain GID ${gid} has explicit TSX properties`);
  }
  assert.deepEqual([...fossilTiles].sort((a, b) => a - b),
    [545, 551, 770, 805, 828, 829, 832, 837, 839, 840, 841, 842, 843, 844, 845, 846, 847],
    'Fossil uses 15 shared library GIDs plus the two pinned props');
  for (const gid of [...fossilTiles].filter((v) => v >= 769 && v <= 848)) {
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      assert.equal(typeof props.get(gid)[name], 'boolean',
        `Fossil library GID ${gid} has explicit TSX role ${name}`);
    }
  }
  assert.equal(props.get(832).walkable, true);
  assert.equal(props.get(832).encounter, false);
  assert.equal(props.get(839).walkable, true);
  assert.equal(props.get(839).encounter, true);
  assert.equal(props.get(846).water, true);
  assert.equal(props.get(847).water, true);
  assert.equal(props.get(846).walkable, false);
  assert.equal(props.get(847).walkable, false);
  for (const gid of [770, 828, 829, 837, 840, 841, 842, 843, 844, 845]) {
    assert.equal(props.get(gid).walkable, false, `Fossil solid GID ${gid} is blocked`);
  }

  // Sealed A8 boundary: no warp/link opens A8 bounds x48..71 y44..55 or later.
  for (const script of worldMap.scripts) {
    for (const match of script.script.matchAll(/\bwarp\s+(\d+)\s+(\d+);/g)) {
      const x = Number(match[1]); const y = Number(match[2]);
      assert.equal(x >= 48 && x <= 71 && y >= 44 && y <= 55, false,
        'no warp opens the unbuilt A8 region');
      assert.equal(y >= 56, false, 'no warp opens a later region');
    }
  }
  const fieldObjects = [...worldMap.scripts, ...worldMap.npcs]
    .filter((obj) => typeof obj.script === 'string' && /\bfield\s+\d+/.test(obj.script));
  const a7FieldObjects = fieldObjects.filter((obj) =>
    obj.x >= m.area.min_x && obj.x <= m.area.max_x &&
    obj.y >= m.area.min_y && obj.y <= m.area.max_y);
  assert.deepEqual(
    a7FieldObjects.map((obj) => [obj.x, obj.y, obj.script]).sort((a, b) => a[1] - b[1] || a[0] - b[0]),
    [[62, 37, 'on face; field 2;'], [56, 39, 'on face; field 3;']],
    'only the two reserved Fossil face targets carry FF-5 field scripts');
  assert.deepEqual(
    fieldObjects.map((obj) => [obj.x, obj.y, obj.script]).sort((a, b) => a[1] - b[1] || a[0] - b[0]),
    [[25, 9, 'on face; field 0;'], [34, 17, 'on face; field 1;'],
      [62, 37, 'on face; field 2;'], [56, 39, 'on face; field 3;']],
    'the four field face scripts are exactly the reserved Bay and Fossil targets');
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const oneAt = (x, y) => {
    const found = scriptsAt(x, y);
    assert.equal(found.length, 1, `one script at (${x},${y})`);
    return found[0].script;
  };
  assert.equal(oneAt(48, 39), 'on stand; warp 46 38;', 'A7 return trigger is ungated');
  assert.equal(oneAt(62, 37), 'on face; field 2;',
    'lake fishing target (62,37) faces the Fossil fish source');
  assert.equal(oneAt(56, 39), 'on face; field 3;',
    'ammonite fossil target (56,39) faces the Fossil fossil source');
  assert.equal(oneAt(53, 39), 'on face; heal; say {Party rested};');
  assert.equal(oneAt(53, 38),
    'on face; if station 6 busy say {Another box|holds your lure}; if station 6 busy stop; station 6;');
  assert.equal(oneAt(54, 39),
    'on face; if stage 6 0 plant 6; if stage 6 1 say {Growing}; if stage 6 1 stop; if stage 6 2 say {Growing}; if stage 6 2 stop; harvest 6; if ok say {Lure picked}; if !ok say {Bag full};');
  assert.equal(oneAt(64, 38),
    'on face; if flag_fossil_complete say {Grotto cleared}; if flag_fossil_complete stop; train 30;',
    'Fossil boss face is repeat-safe with Grotto cleared before train 30');
  for (const [x, y] of [[46, 38], [49, 38], [48, 38], [53, 40], [54, 40],
    [56, 40], [62, 38], [63, 38], [60, 43]]) {
    assert.equal(scriptsAt(x, y).length, 0, `quiet/reserved cell (${x},${y}) has no script`);
    assert.ok(!worldMap.npcs.some((npc) => npc.x === x && npc.y === y),
      `quiet/reserved cell (${x},${y}) has no NPC script`);
  }
  const fossilTrainerWin = worldMap.scripts.find(
    (s) => typeof s.script === 'string' && s.script.startsWith('on trainer_win;'));
  assert.ok(fossilTrainerWin, 'trainer_win global handler exists');
  assert.ok(fossilTrainerWin.script.endsWith(
    'if trainer 30 set flag_fossil_complete; if trainer 30 say {Grotto cleared};'),
  'trainer 30 sets flag_fossil_complete and the Grotto cleared page');
  assert.ok(fossilTrainerWin.script.indexOf('if trainer 29 set flag_crystal_complete;') <
    fossilTrainerWin.script.indexOf('if trainer 30 set flag_fossil_complete;'),
    'trainer 30 follows trainer 29 in the trainer_win guard order');
  assert.deepEqual(worldMap.scripts.filter((s) => /\bset flag_fossil_complete\b/.test(s.script)),
    [fossilTrainerWin], 'only trainer_win sets flag_fossil_complete');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  const slotBytes = (slot) => {
    const match = scriptsHeader.match(new RegExp(`uint8_t blob${slot}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `generated scripts.hpp declares Fossil chunk ${slot} slot`);
    return match[1].split(',').map((v) => v.trim()).filter((v) => v !== '').map(Number);
  };
  for (const [slot, limit] of [[294, 89], [295, 20], [296, 20], [326, 61], [327, 7]]) {
    const bytes = slotBytes(slot).length;
    assert.ok(bytes > 0 && bytes <= 128, `Fossil chunk ${slot} slot uses ${bytes}/128 bytes`);
    assert.ok(bytes >= limit, `Fossil chunk ${slot} slot size ${bytes} >= expected ${limit}`);
  }
  // FF-5 local-only face records: field2 at (62,37) in chunk 295, field3 at
  // (56,39) in chunks 294/295/327; body length 3 is [Field=24, source, End],
  // so each record has zero say pages and each slot stays <=128 B.
  const field2Record = [2, 62, 37, 3, 24, 2, 0];
  const field3Record = [2, 56, 39, 3, 24, 3, 0];
  const includesRecord = (slot, record) => {
    const bytes = slotBytes(slot);
    for (let i = 0; i + record.length <= bytes.length; i += 1) {
      if (record.every((value, offset) => bytes[i + offset] === value)) return true;
    }
    return false;
  };
  assert.equal(includesRecord(295, field2Record), true,
    'field 2 record is packed in chunk 295 with source operand 2 and no say pages');
  assert.equal(includesRecord(294, field3Record), true,
    'field 3 record is packed in chunk 294 with source operand 3 and no say pages');
  assert.equal(includesRecord(295, field3Record), true,
    'field 3 record is packed in chunk 295 with source operand 3 and no say pages');
  assert.deepEqual(slotBytes(327), field3Record,
    'field 3 approach chunk 327 carries only the 7-byte field 3 face record');
  const fieldSourceDescriptor = readText('fxdata/generated/fieldSources.txt');
  const fieldArray = (name) => {
    const match = fieldSourceDescriptor.match(new RegExp(`uint8_t ${name}\\[\\] = \\{([^}]*)\\};`));
    assert.ok(match, `fieldSources.txt declares ${name}`);
    return match[1].trim() === '' ? [] : match[1].split(',').map((v) => Number(v.trim()));
  };
  assert.deepEqual(fieldArray('count'), [4], 'packed fieldSources count is four');
  assert.deepEqual(fieldArray('fieldSourceDefs'),
    [0, 0, 3, 0, 1, 3, 1, 0, 0, 4, 3, 0, 1, 7, 1, 0],
    'packed field source defs preserve Shellstone 0/1 and append Fossil 2/3');
  assert.deepEqual(fieldArray('fieldSourceTables'), [
    6, 6, 3, 6, 17, 6, 17, 3, 6, 14, 4, 6,
    6, 6, 17, 17, 24, 18, 6, 17, 24, 18, 4, 6,
    7, 18, 24, 6, 17, 18, 7, 24, 18, 17, 4, 6,
    3, 14, 15, 3, 14, 15, 9, 3, 14, 15, 4, 6,
    6, 6, 17, 6, 17, 18, 6, 24, 17, 18, 14, 16,
    6, 17, 18, 24, 7, 17, 18, 24, 17, 18, 14, 16,
    7, 18, 24, 17, 18, 7, 24, 18, 7, 24, 14, 16,
    14, 15, 3, 9, 14, 15, 3, 14, 15, 9, 14, 16,
  ], 'packed field source rows match the four authored sources');
  const trainerWinBlob = scriptsHeader.match(/uint8_t blob2051\[\] = \{([^}]*)\};/);
  assert.ok(trainerWinBlob, 'generated scripts.hpp declares global slot 2051');
  const trainerWinBytes = trainerWinBlob[1].split(',').filter((v) => v.trim() !== '').length;
  assert.ok(trainerWinBytes > 0 && trainerWinBytes <= 128,
    `trainer_win global slot uses ${trainerWinBytes}/128 bytes`);
});

test('all four field faces have safe dry approaches, packed face records and packed source operands', () => {
  const word = loadGeneratedCollision();
  const safeWalkable = (x, y) => isWalkableWord(word(x, y)) &&
    ((word(x, y) >> PROP_SHIFT) & (1 << 4)) === 0;
  const safeReach = (startX, startY) => {
    const visited = new Set();
    if (!safeWalkable(startX, startY)) return visited;
    const queue = [[startX, startY]];
    visited.add(`${startX},${startY}`);
    while (queue.length) {
      const [x, y] = queue.shift();
      for (const [dx, dy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
        const nx = x + dx;
        const ny = y + dy;
        const key = `${nx},${ny}`;
        if (visited.has(key) || !safeWalkable(nx, ny)) continue;
        visited.add(key);
        queue.push([nx, ny]);
      }
    }
    return visited;
  };
  const baySafe = safeReach(24, 10);
  const fossilSafe = safeReach(49, 38);
  const fieldDescriptor = readText('fxdata/generated/fieldSources.txt');
  const countMatch = fieldDescriptor.match(/uint8_t count\[\] = \{([^}]*)\};/);
  assert.ok(countMatch, 'fieldSources.txt declares count');
  const fieldSourceCount = Number(countMatch[1].trim());
  assert.equal(fieldSourceCount, 4, 'packed field source count is four');
  const scriptsHeader = readText('fxdata/generated/scripts.hpp');
  const slots = new Map();
  for (const match of scriptsHeader.matchAll(/uint8_t blob(\d+)\[\] = \{([^}]*)\};/g)) {
    const bytes = match[2].split(',').map((v) => v.trim()).filter((v) => v !== '').map(Number);
    slots.set(Number(match[1]), bytes);
  }
  const includesRecord = (slot, record) => {
    const bytes = slots.get(slot);
    if (!bytes) return false;
    for (let i = 0; i + record.length <= bytes.length; i += 1) {
      if (record.every((value, offset) => bytes[i + offset] === value)) return true;
    }
    return false;
  };
  const scriptsAt = (x, y) => worldMap.scripts.filter((s) => s.x === x && s.y === y);
  const faces = [
    { source: 0, target: [25, 9], approach: [25, 10], reach: baySafe },
    { source: 1, target: [34, 17], approach: [34, 18], reach: baySafe },
    { source: 2, target: [62, 37], approach: [62, 38], reach: fossilSafe },
    { source: 3, target: [56, 39], approach: [56, 40], reach: fossilSafe },
  ];
  for (const { source, target, approach, reach } of faces) {
    const [x, y] = target;
    const [ax, ay] = approach;
    assert.equal(scriptsAt(x, y).length, 1, `one field face script at (${x},${y})`);
    assert.equal(scriptsAt(x, y)[0].script, `on face; field ${source};`);
    assert.ok(source < fieldSourceCount, `field ${source} names a packed field source`);
    assert.equal(isWalkableWord(word(x, y)), false, `field target (${x},${y}) is blocked`);
    assert.equal(safeWalkable(ax, ay), true,
      `field ${source} approach (${ax},${ay}) is dry safe walkable`);
    assert.ok(reach.has(`${ax},${ay}`),
      `field ${source} approach (${ax},${ay}) connects to the area entry over safe ground`);
    const record = [2, x, y, 3, 24, source, 0];
    const addressableChunks = new Set();
    for (const [dx, dy] of [[0, -1], [1, 0], [0, 1], [-1, 0]]) {
      const nx = x + dx;
      const ny = y + dy;
      if (nx < 0 || ny < 0 || nx >= 256 || ny >= 256) continue;
      addressableChunks.add(Math.floor(ny / 4) * 32 + Math.floor(nx / 8));
    }
    for (const chunk of addressableChunks) {
      assert.equal(includesRecord(chunk, record), true,
        `field ${source} face record is packed in adjacent player chunk ${chunk}`);
    }
  }
});

function mapInBounds(x, y) {
  return (x >= 8 && x <= 23 && y >= 0 && y <= 11) ||
    (x >= 24 && x <= 47 && y >= 8 && y <= 19) ||
    (x >= 48 && x <= 71 && y >= 8 && y <= 19) ||
    (x >= 48 && x <= 71 && y >= 20 && y <= 31) ||
    (x >= 24 && x <= 47 && y >= 20 && y <= 31) ||
    (x >= 24 && x <= 47 && y >= 32 && y <= 43) ||
        (x >= 48 && x <= 71 && y >= 32 && y <= 43);
}

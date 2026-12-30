// Check live area contracts against generated data after make gen.
import test from 'node:test';
import {scaledXP} from '../balance/collection.mjs';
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
// strings, integers, booleans, arrays and inline bounds tables. Enough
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
  if (value.startsWith('{') && value.endsWith('}')) {
    return Object.fromEntries(splitTopLevel(value.slice(1, -1)).map((field) => {
      const eq = field.indexOf('=');
      assert.ok(eq > 0, 'expected a key in an inline table');
      return [field.slice(0, eq).trim(), parseTomlScalar(field.slice(eq + 1))];
    }));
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
  const lines = text.split(/\r?\n/);
  for (let i = 0; i < lines.length; i++) {
    const rawLine = lines[i];
    let line = stripTomlComment(rawLine).trim();
    if (/^\w+\s*=\s*\[/.test(line)) {
      while (!line.endsWith(']')) {
        assert.ok(++i < lines.length, 'unterminated multiline array');
        line += stripTomlComment(lines[i]).trim();
      }
    }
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
    throw new Error('stale/missing generated collision: run `make gen` before `node --test tools/tests/open-bay-contracts_test.mjs`');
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

function bfsReachable(word, startX, startY, exits = new Set(), started = false) {
  const visited = new Set();
  const key = (x, y) => `${x},${y}`;
  if (!isWalkableWord(word(startX, startY))) return visited;
  const queue = [[startX, startY]];
  visited.add(key(startX, startY));
  while (queue.length) {
    const [x, y] = queue.shift();
    if (exits.has(key(x, y))) continue;
    const edges = [[x+1,y],[x-1,y],[x,y+1],[x,y-1]];
    // The starter unlocks only the Trail stair. No captain clear or
    // regional objective is assumed here.
    const door = worldMap.scripts.find(s => s.x === x && s.y === y &&
      s.script.startsWith('on stand;'));
    // The lobby can send a beginner back, skip a solved trial, or enter
    // the trial. Follow only the first available exit in authored order.
    for (const command of door?.script.split(';').slice(1) ?? []) {
      const match = command.trim().match(/^(?:if (!?)(flag_\w+) )?(.*)$/);
      const [, negate, flag, op] = match;
      if (flag && (flag === 'flag_started' && started) === Boolean(negate)) continue;
      if (op.startsWith('say ')) continue;
      const warp = op.match(/^warp (\d+) (\d+)$/);
      if (warp) edges.push(warp.slice(1).map(Number));
      break;
    }
    for (const [nx, ny] of edges) {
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

  assert.equal(contract.plant_source, undefined);

  assert.equal(encounters.table.length, 5);
  for (const table of encounters.table) {
    assert.ok([-1, 0, 1, 2, 3].includes(table.lure_type), `table ${table.name} lure_type in -1..3`);
    assert.equal(table.species.length, 10, `table ${table.name} has exactly ten slots`);
    for (const species of table.species) {
      assert.ok(allowedSpecies.has(species), `table ${table.name} species ${species} is allowed`);
      assert.ok(creaturesById.has(species), `table ${table.name} species ${species} exists`);
    }
  }
  assert.ok(Number.isInteger(boss.level) && boss.level >= 1 && boss.level <= 24);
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
test('authored area is connected start->box->rest->boss and back', () => {
  const word = loadGeneratedCollision();
  assert.ok(isWalkableWord(word(area.start_x, area.start_y)), 'start must be walkable');

  const initial = bfsReachable(word, area.start_x, area.start_y);
  assert.ok(reachablePoint(initial, word, area.box_x, area.box_y));
  assert.ok(!reachablePoint(initial, word, area.boss_x, area.boss_y));
  const fromStart = bfsReachable(word, area.start_x, area.start_y, new Set(), true);
  const checks = [
    ['box', area.box_x, area.box_y],
    ['rest', area.rest_x, area.rest_y],
    ['boss', area.boss_x, area.boss_y],
  ];
  for (const [name, x, y] of checks) {
    assert.ok(reachablePoint(fromStart, word, x, y), `${name} (${x},${y}) must be reachable from start`);
  }

  // Explicit return route: BFS from the boss approach must reach start and the
  // other landmarks. Doors are directional, so check the return independently.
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
// The campaign uses per-member awards. The cross-language test checks the
// entire XP grid against the shipping LevelCurve.hpp implementation.
test('cubic curve and scaled wild victories to the level-8 edge', () => {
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
  const LEVEL_EXP = Array.from({ length: 25 }, (_, n) => n * n * n);
  assert.equal(LEVEL_EXP[24], 13824);
  assert.equal(LEVEL_EXP[3], 27, 'level-3 threshold is 27');
  assert.equal(LEVEL_EXP[8], 512, 'level-8 threshold is 512');

  // First-stage evolution is the level-8 edge in the contract.
  const firstStageLevel = Math.min(...edges.map((e) => e.level));
  assert.equal(firstStageLevel, 8, 'the first evolution edge is level 8');
  const startLevel = starter.level;
  assert.equal(startLevel, 3, 'shared offer level is 3 (contract)');
  const expToEdge = LEVEL_EXP[firstStageLevel] - LEVEL_EXP[startLevel];
  assert.equal(expToEdge, 485, 'exp from level 3 to the level-8 edge is 512-27');

  const {level_min:lo, level_max:hi} = encounters;
  assert.deepEqual([lo,hi], [2,5]);
  // Compare fixed-foe bounds. In play, party average selects the actual level.
  const counts = [];
  for (let foe=lo; foe<=hi; foe++) {
    let xp = LEVEL_EXP[startLevel], wins = 0;
    while (xp < LEVEL_EXP[firstStageLevel]) {
      const gain = scaledXP(foe, Math.floor(Math.cbrt(xp)), hi);
      assert.ok(gain > 0);
      xp += gain;
      wins++;
    }
    counts.push(wins);
  }
  assert.deepEqual(counts, [28,10,7,6]);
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
  const regions = [contract, bayContract, huskfieldContract, dewcapContract,
                   marketCityContract, crystalContract, fossilContract];
  const fieldSpecies = new Set(regions.flatMap(region => region.encounters.allowed_species));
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
        `species ${species} material is the authored lure of its folded type group`);
      assert.ok(materialItem[species] / 3 < 4, `species ${species} material type is 0..3`);
      assert.equal(materialCount[species], 1, `species ${species} material count is exact`);
    } else {
      assert.equal(materialItem[species], 255, `species ${species} material sentinel`);
      assert.equal(materialCount[species], 0, `species ${species} material count sentinel`);
    }
  }

  // Reconcile repeated species across all seven regions before checking the cart.
  const chanceBySpecies = new Map();
  for (const region of regions) {
    for (const {species, percent, tier = 2} of region.draw.chance) {
      assert.equal(tier, 2);
      if (chanceBySpecies.has(species)) {
        assert.equal(percent, chanceBySpecies.get(species), 'conflicting draw chance for ' + species);
      }
      chanceBySpecies.set(species, percent);
    }
  }
  const drawPair = array('drawPair');
  assert.equal(drawPair.length, creatures.length * 2);
  for (let species = 0; species < creatures.length; species += 1) {
    const expected = chanceBySpecies.has(species)
      ? [materialItem[species], chanceBySpecies.get(species)] : [255, 0];
    assert.deepEqual(drawPair.slice(2 * species, 2 * species + 2), expected,
      'draw item and chance for species ' + species);
  }
  assert.deepEqual(drawPair.slice(24 * 2, 24 * 2 + 2), [5, 50],
    'Market species 24 draws zap material at 50%');
  assert.deepEqual(drawPair.slice(15 * 2, 15 * 2 + 2), [11, 50],
    'Crystal species 15 draws earth material at 50%');
  // Golden offer triples (P00): starter, then lure groups 0..3 = first three
  // distinct species per authored table, at the shared starter level.
  assert.deepEqual(array('offerSpecies'),
    Array(5).fill([0, 3, 6]).flat(), 'starter and four encounter-derived offers');
  assert.deepEqual(array('offerLevel'), [starter.level], 'one shared offer level');

  for (const area of regions) assert.equal(area.plant_source, undefined);
  assert.deepEqual(drawPair.slice(80,82), [5,75], 'Conelet draws Sponge');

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

const ENCOUNTER_TABLE_BYTES = 12;
const ENCOUNTER_SLOT_COUNT = 10;
const HABITATS = readJson('open-bay-contracts.json').encounters.habitats;
const MAINLAND_TABLE_COUNT = 7 * 5;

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

test('packed encounter tables equal the beta, Bay, Huskfield, Dewcap, Market, Crystal and Fossil table groups', () => {
  const { tables } = parseEncounterSource();
  assert.equal(tables.length, (MAINLAND_TABLE_COUNT + HABITATS.length) * ENCOUNTER_TABLE_BYTES,
    'encounters.txt packs seven mainland groups followed by each habitat table');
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

test('all habitats have live tiles and the wild roster excludes exactly five species', () => {
  const { zones, tables } = parseEncounterSource();
  const word = loadGeneratedCollision();
  const active = new Set();
  for (let offset = 0; offset < zones.length; offset += 10) {
    const chunk = zones[offset] + 256 * zones[offset + 1];
    if (chunk === 0xffff) break;
    const base = zones[offset + 2];
    const left = (chunk % 32) * 8;
    const top = Math.floor(chunk / 32) * 4;
    for (let y = top; y < top + 4; y++) {
      for (let x = left; x < left + 8; x++) {
        const tile = word(x, y);
        if (isWalkableWord(tile) && (tile & 0x4000)) active.add(base);
      }
    }
  }
  for (const [index, habitat] of HABITATS.entries()) {
    const base = MAINLAND_TABLE_COUNT + index;
    const offset = base * ENCOUNTER_TABLE_BYTES;
    assert.ok(active.has(base), habitat.name + ' has a live encounter tile');
    assert.deepEqual(tables.slice(offset, offset + ENCOUNTER_TABLE_BYTES),
      [...habitat.species, ...habitat.levels], habitat.name);
  }
  const species = new Set();
  for (const base of active) {
    const offset = base * ENCOUNTER_TABLE_BYTES;
    for (const id of tables.slice(offset, offset + ENCOUNTER_SLOT_COUNT)) species.add(id);
  }
  // This check covers wild encounters only. Station recruitment has its own contract.
  const excluded = new Set([21, 67, 91, 104, 116]);
  assert.deepEqual(species, new Set([...creaturesById.keys()].filter(id => !excluded.has(id))));
});

test('collectors use independent opponent rows within the saved defeat bitset', () => {
  // biug.8 cutover: placed trainer records own the dense defeat rows
  // (sorted-key allocation); no opponents.csv rows remain.
  const trainers = worldMap.trainers ?? [];
  assert.equal(trainers.length, 108, 'every placed trainer resolves once');
  const keys = new Set();
  const sortedKeys = trainers.map(t => t.key).sort();
  const roster = new Set();
  for (const trainer of trainers) {
    assert.ok(!keys.has(trainer.key), 'duplicate trainer key ' + trainer.key);
    keys.add(trainer.key);
    const denseRow = sortedKeys.indexOf(trainer.key);
    assert.ok(denseRow < 128, 'trainer ' + trainer.key + ' dense row leaves the save bitset');
    for (const stage of trainer.stages) {
      if (!stage.battle) continue;
      for (const member of stage.battle.team) roster.add(member.creature.toLowerCase());
    }
  }
  assert.deepEqual(roster, new Set(creatures.map(c => c.name.toLowerCase())),
    'active teams on the map cover the full creature roster');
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

test('offshore landings lead to each chest, collector and return pad without walking through warps', () => {
  const word = loadGeneratedCollision();
  const exits = new Set(worldMap.scripts
    .filter(r => r.script.startsWith('on stand;') && r.script.includes('warp '))
    .map(r => `${r.x},${r.y}`));
  const trainers = new Map();
  const sortedKeys = (worldMap.trainers ?? []).map(t => t.key).sort();
  for (const trainer of worldMap.trainers ?? []) {
    trainers.set(sortedKeys.indexOf(trainer.key), [trainer.x, trainer.y]);
  }
  const routes = [
    // Start, return pads, chests, and dense trainer-row id lists (biug.8).
    [[74, 64], [[74, 65]], [[65, 64], [69, 44], [50, 46], [55, 58]], [[3, 17, 41, 67, 72, 81, 91, 94], [76, 89, 13, 46]]],
    [[99, 50], [[99, 51], [91, 56], [106, 57]], [[99, 60], [103, 45], [122, 59], [116, 50]],
      [[1, 82], [4, 9, 33, 54, 86], [37, 48, 53, 55, 57]]],
    [[100, 196], [[100, 197], [135, 195]], [[115, 186]], [[21, 69, 42, 74]]],
    [[149, 184], [[149, 185], [169, 196]], [[162, 194]], [[51, 30, 14, 83]]],
    [[90, 74], [[89, 74], [94, 73], [112, 73], [114, 74]], [], [[2, 61]]],
  ];
  for (const [[x, y], pads, chests, ranges] of routes) {
    const reached = bfsReachable(word, x, y, exits);
    for (const pad of pads) {
      assert.ok(exits.has(String(pad)) && reached.has(String(pad)), 'exit ' + pad);
    }
    for (const exit of exits) reached.delete(exit);
    for (const [cx, cy] of chests) {
      assert.equal(tileIdOf(word(cx, cy)), 419, 'closed chest ' + [cx, cy]);
      assert.ok(reachablePoint(reached, word, cx, cy), 'chest ' + [cx, cy]);
    }
    for (const range of ranges) {
      const ids = Array.isArray(range) ? range : [range];
      for (const id of ids) {
        assert.ok(reachablePoint(reached, word, ...trainers.get(id)), 'collector ' + id);
      }
    }
  }
});

test('captain clubs have trophy doors and preserve the Dewcap mushroom', () => {
  const {tiles} = readJson('maps/world_map.json');
  for (const [x,y] of [[44,73],[36,80],[32,25],[69,29],[235,150],[117,72]]) {
    assert.deepEqual(tiles[y-1].slice(x-1,x+2), [199,200,201]);
    // The Trail entrance is a walk-in door with the same trophy facade.
    assert.deepEqual(tiles[y].slice(x-1,x+2), [207,x===44 ? 907 : 208,209]);
  }
  assert.deepEqual(tiles[107].slice(219,222), [704,705,706]);
  assert.deepEqual(tiles[108].slice(219,222), [707,208,708]);
  assert.deepEqual(tiles[30].slice(67,69), [171,172]);
  assert.deepEqual(tiles[31].slice(67,69), [180,181]);
});

test('each trial connects the lobby to a guarded captain with no wild encounters', () => {
  const word = loadGeneratedCollision();
  const keys = worldMap.trainers.map(t => t.key).sort();
  const areas = [contract, bayContract, huskfieldContract, dewcapContract,
    marketCityContract, crystalContract, fossilContract];
  const script = (x,y,event) => worldMap.scripts.find(s => s.x === x && s.y === y &&
    s.script.startsWith('on ' + event + ';'))?.script;
  for (const [i, {area: a}] of areas.entries()) {
    const {boss_x:x, boss_y:y} = a;
    const inTrial = p => p.min_x <= x && p.max_x >= x && p.min_y <= y && p.max_y >= y;
    const bounds = a.extra_bounds.find(inTrial);
    assert.ok(bounds, 'captain inside the detached trial');
    const {min_x, max_x, min_y, max_y} = bounds;
    const width = max_x-min_x+1, height = max_y-min_y+1;
    assert.deepEqual([width,height], i<4 ? [16,8] : [24,12]);
    const occupants = worldMap.trainers.filter(t => t.x >= min_x && t.x <= max_x &&
      t.y >= min_y && t.y <= max_y);
    const captain = occupants.find(t => t.role === 'captain');
    assert.deepEqual([captain.x,captain.y], [x,y]);
    const members = occupants.filter(t => t.key.startsWith('zz-club-'));
    assert.equal(members.length, [1,1,2,1,2,2,2][i]);
    const lobby = 20 + i*16;
    const stairs = script(lobby,9,'face');
    assert.ok(stairs.includes('warp '+x+' '+(max_y-1)+';'), captain.name+' trial entry');
    const cleared = captain.stages.find(s=>s.key==='first').battle.win.set[0];
    assert.ok(stairs.includes('if '+cleared+' warp '+x+' '+(y+1)+';'), captain.name+' shortcut');
    assert.equal(script(x,max_y,'stand'), 'on stand; warp '+lobby+' 10;');
    assert.ok(script(x+1,max_y,'face')?.includes('say {'), 'entrance sign');
    const gate = script(x,y+2,'stand');
    assert.equal(word(x,y+2) >> PROP_SHIFT, 37, 'gate runs on entry');
    assert.ok(isWalkableWord(word(x,y+1)), 'clear space to challenge the captain');
    for (const member of members) {
      assert.ok(!isWalkableWord(word(member.x,member.y)), member.name);
      assert.ok(gate.includes('defeated '+keys.indexOf(member.key)+' '), member.name+' required');
    }
    for (let v=min_y; v<=max_y; ++v) for (let u=min_x; u<=max_x; ++u) {
      const cell = word(u,v);
      assert.equal(tileIdOf(cell),worldMap.tiles[v][u],'regenerate trial tile '+[u,v]);
      assert.ok(!(cell & 0x4000),'encounter in trial at '+[u,v]);
      if (u===min_x || u===max_x || v===min_y || v===max_y && u!==x)
        assert.ok(!isWalkableWord(cell),'unsealed trial at '+[u,v]);
    }
  }
});

test('Market gates land on clear streets and museum cases follow the questbook', () => {
  const word = loadGeneratedCollision();
  const scripts = (x, y) => worldMap.scripts.filter(s => s.x === x && s.y === y).map(s => s.script);
  for (const [x, y, u, v] of [
    [119,28,186,114], [186,113,119,29],
    [132,28,221,114], [221,113,132,29],
    [124,32,203,125], [203,126,124,33],
    [203,109,235,117], [235,119,203,110], [236,119,203,110],
  ]) {
    for (const event of ['stand', 'face']) {
      assert.ok(scripts(x,y).includes(`on ${event}; warp ${u} ${v};`), `${event} at ${x},${y}`);
    }
    assert.ok(word(x,y) & 1024);
    assert.ok(word(u,v) & 1024);
    assert.ok(!scripts(u,v).some(s => s.startsWith('on stand;')));
  }
  const cases = worldMap.scripts.filter(s => s.x >= 224 && s.x < 248 &&
    [110,114].includes(s.y) && worldMap.tiles[s.y][s.x] === worldMap.tiles[110][226]);
  assert.equal(cases.length, 16);
  const [plaque] = scripts(242,117);
  for (const {reward, steps:[[flag]]} of readJson('data/questbook.json').slice(40,56)) {
    const exhibit = cases.find(s => s.script.includes(`if !${flag} stop; say {${reward}|`));
    assert.ok(exhibit, reward);
    assert.ok(word(exhibit.x, exhibit.y + 1) & 1024);
    assert.ok(plaque.includes(`if !${flag} stop;`));
  }
});

test('Crystal crossing requires the spillway and leaves the fossil floor optional', () => {
  const word = loadGeneratedCollision();
  // The VM bounces the player back here until the B3 exit releases the ladder.
  assert.equal(word(148,47) >> 10, 37, 'ladder must trigger on movement');
  const upper = bfsReachable(word, 150, 41, new Set(['148,47', '150,40']));
  for (const tile of ['141,44', '187,157', '196,149', '220,148', '203,148', '220,154'])
    assert.ok(upper.has(tile), 'missing approach to ' + tile);
  assert.ok(!upper.has('152,52'), 'cliff bypasses the crossing');
  assert.ok(!upper.has('228,148'), 'unlocked route bypasses the spillway plates');

  const hall = bfsReachable(word, 228, 148, new Set(['229,154', '228,147']));
  for (const tile of ['229,153', '227,157', '235,151', '243,157'])
    assert.ok(hall.has(tile), 'B3 approach blocked at ' + tile);
  const beds = bfsReachable(word, 211, 173, new Set(['211,174']));
  assert.ok(beds.has('218,166'), 'facing the fossil seam');
  assert.ok(beds.has('204,163') && (word(204,163) & 0x4000), 'western wild beds');
  assert.ok(worldMap.scripts.some(s => s.x === 218 && s.y === 165 && s.script.includes('field 9;')));
  const lower = bfsReachable(word, 152, 52);
  for (const tile of ['148,46', '151,57', '152,63'])
    assert.ok(lower.has(tile), 'lower trail blocked at ' + tile);
});

test('Regional paths use the captain flags and have clear approaches on both sides', () => {
  const word = loadGeneratedCollision();
  const flags = readText('src/flags/flags.hpp');
  const routes = [
    ['beta',40,74,1,0], ['shellstone',28,36,0,1], ['huskfield',63,30,-1,0],
    ['dewcap',111,28,-1,0], ['market',150,39,0,-1], ['crystal',136,80,1,0],
    ['fossil',115,74,1,0],
  ];
  for (const [i,[name,x,y,dx,dy]] of routes.entries()) {
    const flag = 'flag_' + name + '_complete';
    assert.ok(flags.includes(flag + ' = ' + (i ? i + 3 : 0) + ';'), flag);
    assert.equal(tileIdOf(word(x,y)), 652+i);
    assert.ok(!isWalkableWord(word(x,y)), 'raw map starts closed');
    for (const sign of [-1,1]) assert.ok(isWalkableWord(word(x+sign*dx,y+sign*dy)), name);
    assert.ok(worldMap.scripts.some(s => s.x === x+dx && s.y === y+dy &&
      s.script.includes('if !' + flag + ' say')), 'locked hint for ' + name);
  }
  const arrows = new Set([238,301,302,304,305,307,308,310,311,313,314,316,317,
                          318,319,320,321,322,370,371,395,396,439,440]);
  for (const row of worldMap.tiles) assert.ok(!row.some(gid => arrows.has(gid)), 'obsolete arrow');
});

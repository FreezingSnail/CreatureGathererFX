// Run after make gen. Inspect the cart the AVR reads, including the cached
// encounter rows, rather than counting ids in unused lure-biased tables.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';

const read = path => readFileSync(new URL('../../' + path, import.meta.url));
const cart = read('dist/fxdata-data.bin');
const map = JSON.parse(read('maps/world_map.json'));
const addr = Object.fromEntries([...read('src/fxdata.h').toString().matchAll(
  /constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi
)].map(([, name, value]) => [name, Number(value)]));

const regional = [
  [], // Starter area supplies all four renewable lure types.
  [40, 41, 42, 43, 44], // Shellstone Bay
  [32, 33, 34, 39], // Huskfield Village
  [35, 36, 37, 38, 60, 61], // Dewcap Grove
  [21, 22, 53, 54, 55, 56, 57], // Market City
  [48, 49, 50, 51, 52], // Crystal Cavern
  [45, 46, 47, 58, 59, 62, 63], // Fossil Grotto
];

function tile(x, y) {
  const chunk = (y >> 2) * 32 + (x >> 3);
  return cart.readUInt16BE(addr.map_data + chunk * 64 + ((y & 3) * 8 + (x & 7)) * 2);
}

function approach(command) {
  const scripts = map.scripts.filter(s => s.script.startsWith('on face;') &&
    s.script.endsWith(command + ';'));
  assert.equal(scripts.length, 1, command);
  const {x, y} = scripts[0];
  assert.ok(tile(x, y + 1) & 0x0400, command + ' has a walkable approach');
  return [x, y];
}

function checkSources(data) {
  const wild = new Set();
  for (let chunk = 0; chunk < 2048; ++chunk) {
    const row = addr.encounter_rows + chunk * 16;
    if (data[row + 13] !== 1) continue;
    for (let i = 0; i < 32; ++i) {
      const word = data.readUInt16BE(addr.map_data + chunk * 64 + i * 2);
      if ((word & 0x4400) !== 0x4400) continue; // walkable + encounter
      wild.add(data.subarray(row, row + 12).toString('hex'));
      break;
    }
  }

  const lures = new Set();
  for (const id of data.subarray(addr.tables, addr.tables + 10)) {
    const draw = addr.drawPair + id * 2;
    if (data[draw + 1] > 0) lures.add(data[draw]);
  }
  assert.deepEqual(lures, new Set([2, 5, 8, 11]));

  const available = new Set();
  for (const [site, ids] of regional.entries()) {
    const base = addr.tables + site * 5 * 12;
    assert.ok(wild.has(data.subarray(base, base + 12).toString('hex')), 'wild region ' + site);
    const row = data.subarray(base, base + 10);
    assert.equal(data[addr.siteId + site], site);
    const coords = approach('station ' + site);
    assert.deepEqual(coords, [data[addr.siteX + site], data[addr.siteY + site]]);
    assert.ok(tile(...coords) & 0x8000, 'station prop ' + site);
    const choices = new Set();
    for (const lure of lures) {
      const type = Math.floor(lure / 3);
      assert.ok(data[addr.groupMask + site] & (1 << type));
      const start = addr.groupSpecies + site * 12 + type * 3;
      for (const id of data.subarray(start, start + 3)) choices.add(id);
    }
    for (const id of ids) {
      assert.ok(row.includes(id), 'missing wild species ' + id);
      assert.ok(choices.has(id), 'missing station species ' + id);
    }
    for (const id of choices) available.add(id);
  }

  for (let source = 0; source < 4; ++source) {
    approach('field ' + source);
    const offset = addr.fieldSourceDefs + source * 4;
    const [kind, first, count] = data.subarray(offset, offset + 3);
    assert.equal(kind, source % 2);
    assert.equal(count, kind === 0 ? 3 : 1);
    // The renewable water lure is tier 2. Fossils require no lure.
    const start = addr.fieldSourceTables + (first + count - 1) * 12;
    for (const id of data.subarray(start, start + 10)) available.add(id);
  }
  for (let id = 0; id < 64; ++id) assert.ok(available.has(id), 'missing recruit ' + id);
  assert.equal(available.size, 64);
}

test('all 64 species have renewable sources and regional encounters use live tiles', () => {
  checkSources(cart);
});

test('a missing box choice or fossil-only recruit breaks coverage', () => {
  const data = Buffer.from(cart);
  data.fill(9, addr.groupSpecies + 6 * 12, addr.groupSpecies + 6 * 12 + 3);
  assert.throws(() => checkSources(data), /missing station species 58/);
  const fossils = Buffer.from(cart);
  const start = addr.fieldSourceTables + 7 * 12;
  fossils[start + 1] = 14;
  assert.throws(() => checkSources(fossils), /missing recruit 30/);
});

test('the packed roster has 64 record/mask pairs, 128 poses and the capsule evolution', () => {
  const poses = new Set();
  const frameBytes = 48 * 6 * 2; // six pages with interleaved masks
  assert.deepEqual([...cart.subarray(addr.battleSprites48, addr.battleSprites48 + 4)], [0, 48, 0, 48]);
  for (let id = 0; id < 64; ++id) {
    const record = addr.creatureData + id * 6;
    assert.equal(cart[record], id);
    assert.equal(cart[record + 5], cart[addr.attackMask + id]);
    for (let side = 0; side < 2; ++side) {
      const start = addr.battleSprites48 + 4 + (id * 2 + side) * frameBytes;
      poses.add(cart.subarray(start, start + frameBytes).toString('hex'));
    }
  }
  assert.equal(poses.size, 128);
  const index = cart.subarray(addr.evolutionSource, addr.evolutionTarget).indexOf(21);
  assert.ok(index >= 0);
  assert.equal(cart[addr.evolutionTarget + index], 22);
  assert.equal(cart[addr.evolutionLevel + index], 14);
});

test('the offline gallery lists the actual box, Pure Water and fossil choices', () => {
  const html = read('docs/battle-roster-balance.html').toString();
  const regions = JSON.parse(html.match(/const regions = (\[[\s\S]*?\n\]);/)[1]);
  assert.equal(regions.length, regional.length);
  for (const [site, region] of regions.entries()) {
    const start = addr.groupSpecies + 12 * site;
    assert.deepEqual(region.offers, [...cart.subarray(start, start + 12)]);
    if (site !== 1 && site !== 6) continue;
    const row = addr.fieldSourceTables + (site === 1 ? 2 : 6) * 12;
    assert.deepEqual(region.fish, [...cart.subarray(row, row + 10)]);
    assert.deepEqual(region.fossil, [...cart.subarray(row + 12, row + 22)]);
  }
});

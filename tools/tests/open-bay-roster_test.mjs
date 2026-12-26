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
  [53, 54, 55, 56, 57], // Market City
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
    if (site === 4) {
      for (const id of [21, 22]) {
        assert.ok(!row.includes(id), 'unexpected Market wild species ' + id);
        assert.ok(choices.has(id), 'missing Market station species ' + id);
      }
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
    const slots = [];
    for (let row = first + count - 1; row >= first; --row) {
      const start = addr.fieldSourceTables + row * 12;
      for (const id of data.subarray(start, start + 10)) {
        if (kind || !slots.includes(id)) slots.push(id);
      }
    }
    const start = addr.fieldChoices + source * 33;
    const levels = addr.fieldSourceTables + first * 12 + 10;
    assert.deepEqual([...data.subarray(start, start + 33)], [
      ...slots, ...Array(30 - slots.length).fill(255), slots.length, data[levels], data[levels + 1]
    ], 'packed field choices ' + source);
    for (const id of slots) available.add(id);
  }
  // A box recruit may evolve twice. Expand only reachable links with legal thresholds.
  const count=addr.evolutionTarget-addr.evolutionSource;
  assert.equal(count,50);
  for(let step=0;step<2;step++) {
    const reached=new Set(available);
    for(let i=0;i<count;i++){
      const level=data[addr.evolutionLevel+i];
      assert.ok(level>=1 && level<=24);
      if(reached.has(data[addr.evolutionSource+i]))available.add(data[addr.evolutionTarget+i]);
    }
  }
  for (let id = 0; id < 128; ++id) assert.ok(available.has(id), 'missing recruit ' + id);
  assert.equal(available.size, 128);
}

test('all 128 species have renewable sources and regional encounters use live tiles', () => {
  checkSources(cart);
});

test('a missing box choice or fossil-only recruit breaks coverage', () => {
  const data = Buffer.from(cart);
  data.fill(9, addr.groupSpecies + 6 * 12, addr.groupSpecies + 6 * 12 + 3);
  assert.throws(() => checkSources(data), /missing station species 58/);
  const fossils = Buffer.from(cart);
  const start = addr.fieldSourceTables + 7 * 12;
  fossils[start + 1] = 14;
  assert.throws(() => checkSources(fossils), /packed field choices 3/);
  fossils[addr.fieldChoices + 3 * 33 + 1] = 14;
  assert.throws(() => checkSources(fossils), /missing recruit 30/);
});

test('the packed roster has 128 record/mask pairs, 256 poses and the capsule evolution', () => {
  const poses = new Set();
  const frameBytes = 48 * 6 * 2; // six pages with interleaved masks
  assert.deepEqual([...cart.subarray(addr.battleSprites48, addr.battleSprites48 + 4)], [0, 48, 0, 48]);
  for (let id = 0; id < 128; ++id) {
    const record = addr.creatureData + id * 6;
    assert.equal(cart[record], id);
    assert.equal(cart[record + 5], cart[addr.attackMask + id]);
    for (let side = 0; side < 2; ++side) {
      const start = addr.battleSprites48 + 4 + (id * 2 + side) * frameBytes;
      poses.add(cart.subarray(start, start + frameBytes).toString('hex'));
    }
  }
  assert.equal(poses.size, 256);
  const index = cart.subarray(addr.evolutionSource, addr.evolutionTarget).indexOf(21);
  assert.ok(index >= 0);
  assert.equal(cart[addr.evolutionTarget + index], 22);
  assert.equal(cart[addr.evolutionLevel + index], 14);
});

test('the offline gallery lists the actual box, fishing and fossil choices', () => {
  const html = read('docs/battle-roster-balance.html').toString();
  const regions = JSON.parse(html.match(/const regions = (\[[\s\S]*?\n\]);/)[1]);
  assert.equal(regions.length, regional.length);
  for (const [site, region] of regions.entries()) {
    const start = addr.groupSpecies + 12 * site;
    assert.deepEqual(region.offers, [...cart.subarray(start, start + 12)]);
    if (site !== 1 && site !== 6) continue;
    const row = addr.fieldChoices + (site === 1 ? 0 : 2) * 33;
    assert.deepEqual(region.fish, [...cart.subarray(row, row + cart[row + 30])]);
    assert.deepEqual(region.fossil, [...cart.subarray(row + 33, row + 33 + cart[row + 63])]);
  }
});

test('packed names, moves, HP seeds and all evolution routes match the level-24 roster', () => {
  const creatures=JSON.parse(read('data/json/creatures.json'));
  const strings=new Map([...read('data/text/strings.txt').toString().matchAll(/creature(\d+)\s*=\s*"([^"]+)"/g)].map(m=>[+m[1],m[2]]));
  const folded={spirit:1,elder:1,water:2,wind:2,earth:4,fire:8,lightning:8,plant:16};
  assert.equal(creatures.length,128);
  const targets=new Set();
  const widths=read('src/lib/ReadData.cpp').toString().split('nameWidths[] PROGMEM = {')[1].split('};')[0]
    .match(/0x[0-9a-f]+/gi).flatMap(pair=>[5*(pair&15),5*(pair>>4)]);
  assert.equal(widths.length,creatures.length);
  for(const {id,hp,moves} of creatures){
    assert.equal(widths[id],5*(strings.get(id).length+1),'width '+id);
    assert.equal(cart.readUIntBE(addr.CreatureNames+3*id,3),addr['creature'+id],'name '+id);
    assert.equal(cart[addr.creatureData+6*id+4],hp);
    assert.equal(cart[addr.attackMask+id],moves.reduce((mask,m)=>mask|folded[m],0));
  }
  const edges=new Map();
  for(let i=0;i<addr.evolutionTarget-addr.evolutionSource;i++){
    const id=cart[addr.evolutionSource+i],target=cart[addr.evolutionTarget+i];
    assert.equal(cart[addr.evolutionLevel+i],creatures[id].evelevel);
    assert.ok(target<128 && !targets.has(target));
    edges.set(id,target);
    targets.add(target);
  }
  assert.equal(edges.size,50);
  assert.equal([...edges.keys()].filter(id=>targets.has(id)).length,12);
  for(const id of [33,49])assert.equal(creatures[id].evelevel,20);
  for(let i=0;i<addr.learnLevel-addr.learnSpecies;i++){
    const id=cart[addr.learnSpecies+i],bit=cart[addr.learnMask+i];
    assert.equal(bit & cart[addr.attackMask+id],bit,'unexpected learned move '+id);
  }
});

test('all seven former plots are readable, non-walkable regional clues',()=>{
  const signs=[[81,73],[32,75],[21,28],[72,28],[127,28],[152,42],[131,74]];
  for(const [x,y] of signs){
    const face=map.scripts.filter(s=>s.x===x && s.y===y && s.script.startsWith('on face;'));
    assert.equal(face.length,1);
    assert.match(face[0].script,/^on face; say \{[^}]+\};$/);
    assert.equal(tile(x,y)&1023,776);
    assert.equal(tile(x,y)&0x0400,0);
    assert.ok([[1,0],[-1,0],[0,1],[0,-1]].some(([a,b])=>tile(x+a,y+b)&0x0400));
  }
  for(const event of [...map.scripts,...map.npcs])
    assert.doesNotMatch(event.script,/\b(?:plant|harvest|if stage) \d/);
});

test('each mainland station can reach its marked collection door on foot', () => {
  const doors = [];
  for (let y = 0; y < map.height; y++) for (let x = 0; x < map.width; x++) {
    const word = tile(x, y);
    if (!(word & 0x2000)) continue; // legacy lureBox bit now marks storage
    assert.equal(word, 783 | 0x2000, 'only a blocked collection door carries bit 3');
    assert.deepEqual(map.tiles[y - 1].slice(x - 1, x + 2), [779, 780, 781]);
    assert.deepEqual(map.tiles[y].slice(x - 1, x + 3), [782, 783, 784, 776]);
    assert.equal(tile(x, y + 1) & 0x4400, 0x0400, 'safe doorstep');
    doors.push([x, y + 1]);
  }
  assert.equal(doors.length, regional.length);
  for (const site of regional.keys()) {
    const start = [cart[addr.siteX + site], cart[addr.siteY + site] + 1];
    const queue = [start];
    const seen = new Set([String(start)]);
    for (const [x, y] of queue) {
      for (const cell of [[x-1,y], [x+1,y], [x,y-1], [x,y+1]]) {
        if (seen.has(String(cell)) || !(tile(...cell) & 0x0400)) continue;
        seen.add(String(cell));
        queue.push(cell);
      }
    }
    const nearby = doors.filter(cell => seen.has(String(cell)));
    assert.equal(nearby.length, 1, 'accessible house at site ' + site);
    doors.splice(doors.indexOf(nearby[0]), 1);
  }
});

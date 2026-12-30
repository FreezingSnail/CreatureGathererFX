// Run after make gen. Inspect the cart the AVR reads, including the cached
// encounter rows, rather than counting ids in unused lure-biased tables.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import {beaconGrant,ciderGrant,moonGrant,echoGrant} from '../balance/recruits.mjs';

const read = path => readFileSync(new URL('../../' + path, import.meta.url));
const cart = read('dist/fxdata-data.bin');
const map = JSON.parse(read('maps/world_map.json'));
const addr = Object.fromEntries([...read('src/fxdata.h').toString().matchAll(
  /constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi
)].map(([, name, value]) => [name, Number(value)]));

const evolutionOnly = [1, 2, 4, 5, 7, 8, 69, 71, 73, 76, 78, 79,
  82, 85, 88, 90, 93, 97, 106, 109, 110, 119, 120, 122, 126];

function visitors(data, route) {
  const start = addr.lureRoutes + 5 * route;
  return [...data.subarray(start, start + 3)];
}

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
      assert.ok(!data.subarray(row,row+10).includes(91), 'BuoyBud in wild encounters');
      assert.ok(!data.subarray(row,row+10).includes(67), 'SugarGlass in wild encounters');
      for(const id of [104,116])assert.ok(!data.subarray(row,row+10).includes(id), 'quest species in wild '+id);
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
      for (const id of visitors(data, site * 4 + type)) choices.add(id);
    }
    if (site === 4) {
      for (const id of [21, 22]) {
        assert.ok(!row.includes(id), 'unexpected Market wild species ' + id);
        assert.ok(choices.has(id), 'missing Market station species ' + id);
      }
    }
    for (const id of ids) {
      assert.ok(row.includes(id), 'missing wild species ' + id);
    }
    for (const id of choices) available.add(id);
  }

  // Each special lure can be earned again by repeating the DRAW chain.
  const reachable = new Set(lures);
  const draws = new Set();
  for (const lure of reachable) {
    const routes = lure < 12 ? regional.map((_, site) => site * 4 + Math.floor(lure / 3)) : [lure + 16];
    for (const route of routes) {
      const ids = visitors(data, route);
      const offset = addr.lureRoutes + 5 * route;
      if (lure >= 12) {
        assert.ok(data[addr.lureSites + lure - 12] < regional.length);
        for (const id of ids) available.add(id);
      }
      const cursor = data[offset + 3];
      if (cursor === 255) continue;
      assert.ok(cursor < 3);
      const reward = data[offset + 4];
      assert.ok(reward >= 12 && reward <= 21);
      draws.add(route);
      reachable.add(reward);
    }
  }
  assert.equal(draws.size, 11);
  assert.equal(reachable.size, 14);

  let nextRow = 0;
  for (const [source, baits] of [[5,13],[5],[5,21],[18],[5],[11],[5,12],[16],[5,16],[17],[13,18]].entries()) {
    approach('field ' + source);
    const def = addr.fieldSourceDefs + source * 4;
    const kind = Number([1,3,5,7,9].includes(source));
    assert.deepEqual([...data.subarray(def,def+4)], [kind,nextRow,baits.length,0]);
    const start = addr.fieldChoices + source * 16;
    assert.deepEqual([...data.subarray(start,start+2)], [baits[0],baits[1]??255]);
    for (const [i,bait] of baits.entries()) {
      assert.ok(reachable.has(bait), 'renewable bait ' + bait);
      const row = addr.fieldSourceTables + nextRow++ * 12;
      const ids = [...new Set(data.subarray(row,row+10))];
      assert.ok(ids.length >= 1 && ids.length <= 4);
      const pool = start + 2 + 7*i;
      assert.deepEqual([...data.subarray(pool,pool+7)], [
        ...ids, ...Array(4-ids.length).fill(255), ids.length, data[row+10], data[row+11]
      ], 'packed field choices ' + source);
      for (const id of ids) available.add(id);
    }
  }
  for (const id of data.subarray(addr.offerSpecies, addr.offerSpecies + 3)) assert.ok(available.has(id));
  for (const id of evolutionOnly) assert.ok(!available.has(id), 'direct evolution-only species ' + id);
  assert.ok(available.has(65), "HoneyPot is a Moonbloom visitor");
  assert.ok(available.has(80), "SporeKing is an Old Seed visitor");
  const directCount = available.size;
  // A box recruit may evolve twice. Expand only reachable links with legal thresholds.
  const count=addr.evolutionTarget-addr.evolutionSource;
  assert.equal(count,49);
  for(let step=0;step<2;step++) {
    const reached=new Set(available);
    for(let i=0;i<count;i++){
      const level=data[addr.evolutionLevel+i];
      assert.ok(level>=1 && level<=24);
      if(reached.has(data[addr.evolutionSource+i]))available.add(data[addr.evolutionTarget+i]);
    }
  }
  const {id:companion}=beaconGrant(data,addr);
  assert.ok(!available.has(companion), 'BuoyBud leaked into renewable sources');
  available.add(companion);
  const {id:sugar}=ciderGrant(data,addr);
  assert.ok(!available.has(sugar), 'SugarGlass leaked into renewable sources');
  available.add(sugar);
  for(const grant of [moonGrant,echoGrant]){
    const {id}=grant(data,addr);
    assert.ok(!available.has(id), 'quest companion leaked into renewable sources '+id);
    available.add(id);
  }
  for (let id = 0; id < 128; ++id) assert.ok(available.has(id), 'missing recruit ' + id);
  assert.equal(available.size, 128);
  assert.equal(directCount, 99);
}

test('124 renewable species and four quest companions cover the roster', () => {
  checkSources(cart);
});

test('only the lighthouse grants BuoyBud after Beacon delivery', () => {
  const grants=map.scripts.filter(s=>s.script.includes('grant_companion 91;'));
  assert.deepEqual(grants.map(s=>[s.x,s.y]),[[27,77]]);
  assert.ok(grants[0].script.startsWith('on face;'));
  assert.ok(tile(27,76)&0x0400);
  assert.ok(map.scripts.some(s=>s.x===19&&s.y===73&&s.script.includes('set flag_zz_beacon;')));
  const broken=Buffer.from(cart);
  const {offset}=beaconGrant(cart,addr);
  broken[offset+1]=90;
  assert.throws(()=>checkSources(broken),/Beacon grant/);
  const leak=Buffer.from(cart);
  leak[addr.lureRoutes+5]=91;
  assert.throws(()=>checkSources(leak),/BuoyBud leaked/);
});

test('only the orchard fir grants SugarGlass after Gil issues Caramel', () => {
  const grants=map.scripts.filter(s=>s.script.includes('grant_companion 67;'));
  assert.deepEqual(grants.map(s=>[s.x,s.y]),[[22,53]]);
  assert.ok(grants[0].script.startsWith('on face;'));
  assert.ok(tile(22,52)&0x0400);
  assert.ok(map.scripts.some(s=>s.x===29&&s.y===55&&
    s.script.includes('if flag_zzz_cider_apple set flag_zzz_cider_caramel;')));
  assert.deepEqual(visitors(cart,36),[66,65,117]);
  const {offset}=ciderGrant(cart,addr);
  for(const delta of [-3,1,6]){
    const broken=Buffer.from(cart);
    broken[offset+delta]^=1;
    assert.throws(()=>checkSources(broken),/Caramel grant/);
  }
  const leak=Buffer.from(cart);
  leak[addr.lureRoutes+5]=67;
  assert.throws(()=>checkSources(leak),/SugarGlass leaked/);
});

test('only the garden and Reliquary offer LilyStar and Carillon', () => {
  assert.deepEqual(visitors(cart,35),[29,107,80]);
  for(const [grant,id,x,y] of [[moonGrant,104,152,142],[echoGrant,116,149,165]]){
    const handlers=map.scripts.filter(s=>s.script.includes('grant_companion '+id+';'));
    assert.deepEqual(handlers.map(s=>[s.x,s.y]),[[x,y]]);
    assert.ok(tile(x,y+1)&0x0400);
    const {offset}=grant(cart,addr);
    for(const delta of [-3,1,6]){
      const broken=Buffer.from(cart);
      broken[offset+delta]^=1;
      assert.throws(()=>checkSources(broken),/grant/);
    }
    const leak=Buffer.from(cart);
    leak[addr.lureRoutes+5]=id;
    assert.throws(()=>checkSources(leak),/quest companion leaked/);
  }
});

test('a leaked evolution or missing fossil-only recruit breaks coverage', () => {
  const data = Buffer.from(cart);
  data[addr.lureRoutes] = 7;
  assert.throws(() => checkSources(data), /direct evolution-only species 7/);
  const special = Buffer.from(cart);
  special[addr.lureRoutes + 5 * 37] = 8;
  assert.throws(() => checkSources(special), /direct evolution-only species 8/);
  const fossils = Buffer.from(cart);
  fossils[addr.fieldSourceTables + 7 * 12 + 1] = 14;
  assert.throws(() => checkSources(fossils), /packed field choices 5/);
  fossils[addr.fieldChoices + 5 * 16 + 3] = 14;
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
    assert.deepEqual(region.offers, [0, 1, 2, 3].flatMap(type => visitors(cart, site * 4 + type)));
    const special = [];
    for (let i = 0; i < 10; ++i) {
      if (cart[addr.lureSites + i] !== site) continue;
      const lure = read('data/text/strings.txt').toString().match(new RegExp('lureType' + (i + 4) + ' = "([^"]+)"'))[1];
      special.push({lure, ids: visitors(cart, 28 + i)});
    }
    assert.deepEqual(region.special, special);
    const fields = [];
    for (const [source,area] of [1,1,6,6,0,1,2,4,4,5,1].entries()) {
      if (site !== area) continue;
      const start = addr.fieldChoices + source * 16;
      for (let i=0; i<2 && cart[start+i]!==255; ++i) {
        const p = start + 2 + i*7;
        fields.push({source,bait:cart[start+i],ids:[...cart.subarray(p,p+cart[p+4])]});
      }
    }
    assert.deepEqual(region.fields, fields);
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
  assert.equal(edges.size,49);
  assert.equal([...edges.keys()].filter(id=>targets.has(id)).length,11);
  for(const id of [33,49])assert.equal(creatures[id].evelevel,20);
  const additions=[];
  for(let i=0;i<addr.learnLevel-addr.learnSpecies;i++){
    const id=cart[addr.learnSpecies+i],bit=cart[addr.learnMask+i];
    if(!(bit & cart[addr.attackMask+id])) additions.push([id,cart[addr.learnLevel+i],bit]);
  }
  assert.deepEqual(additions,[[14,10,folded.plant],[28,14,folded.plant]]);
  assert.equal(edges.get(27),28);
  assert.equal(cart[addr.growthTargets+14*128+27],28);
  for(const [id,level,move] of additions){
    const kit=cart[addr.attackMask+id];
    const outcome=l=>cart[addr.growthMasks+l*4096+id*32+kit];
    assert.equal(outcome(level-1),kit);
    assert.equal(outcome(level),kit|move);
    assert.equal(outcome(level+1),kit|move);
  }
});

test('all seven former plots are readable, non-walkable regional clues',()=>{
  const signs=[[81,73],[32,75],[21,28],[72,28],[213,112],[181,148],[131,74]];
  for(const [x,y] of signs){
    const face=map.scripts.filter(s=>s.x===x && s.y===y && s.script.startsWith('on face;'));
    assert.equal(face.length,1);
    assert.match(face[0].script,/^on face;(?: say \{[^}]+\};)+$/);
    assert.equal(tile(x,y)&1023,776);
    assert.equal(tile(x,y)&0x0400,0);
    assert.ok([[1,0],[-1,0],[0,1],[0,-1]].some(([a,b])=>tile(x+a,y+b)&0x0400));
  }
  for(const event of [...map.scripts,...map.npcs])
    assert.doesNotMatch(event.script,/\b(?:plant|harvest|if stage) \d/);
});

test('all seven club lobbies offer healing and party access on the entrance row', () => {
  for (let x = 18; x <= 114; x += 16) {
    assert.ok(map.scripts.some(s => s.x === x && s.y === 9 && /^on face; rest;/.test(s.script)));
    assert.equal(tile(x + 1, 9), 783 | 0x2000);
    for (let dx = 0; dx <= 2; dx++) assert.equal(tile(x + dx, 10) & 0x4400, 0x0400);
  }
});

test('settlements and the first walk to the meadow are safe', () => {
  const towns = [[70,68,87,83], [27,68,39,78], [34,79,39,81], [16,20,38,29],
    [64,20,76,32], [184,104,223,127], [233,149,238,153], [116,68,135,74]];
  for (const [x0,y0,x1,y1] of towns) {
    for (let y = y0; y <= y1; y++) for (let x = x0; x <= x1; x++)
      assert.equal(tile(x,y) & 0x4000, 0, 'wild tile at ' + [x,y]);
    for (const {x,y,script} of map.scripts)
      if (x >= x0 && x <= x1 && y >= y0 && y <= y1)
        assert.doesNotMatch(script, /(?:station|field) [0-9]+;|heal;/);
  }
  assert.equal(tile(68,75) & 1023, 545);
  for (let x = 68; x <= 81; x++) assert.equal(tile(x,76) & 0x4400, 0x0400);
});

test('world travel reaches interaction approaches and has walkable landings', () => {
  // Geometry only. Treat conditional warps as available, including shortcuts.
  const walkable = (x, y) => x >= 0 && y >= 0 && x < map.width && y < map.height &&
    (tile(x, y) & 0x0400) !== 0;
  const sides = (x, y) => [[x-1,y], [x+1,y], [x,y-1], [x,y+1]];
  const links = new Map();
  const events = [...map.scripts, ...map.npcs];
  const start = map.npcs.find(t => t.script === '@start');
  for (const {x,y,script} of events) {
    const sources = script.startsWith('on face;') ? sides(x,y) : [[x,y]];
    for (const [,u,v] of script.matchAll(/\bwarp (\d+) (\d+);/g)) {
      assert.ok(walkable(+u,+v), 'blocked warp from ' + [x,y] + ' to ' + [u,v]);
      for (const p of sources) {
        const key = p.join();
        if (!links.has(key)) links.set(key, []);
        links.get(key).push([+u,+v]);
      }
    }
  }
  const seen = new Set();
  const queue = [[start.x,start.y]];
  for (const [x,y] of queue) {
    const key = [x,y].join();
    if (seen.has(key) || !walkable(x,y)) continue;
    seen.add(key);
    queue.push(...sides(x,y), ...(links.get(key) ?? []));
  }
  for (const {x,y,script} of events) {
    if (script.startsWith('on stand;'))
      assert.ok(seen.has([x,y].join()), 'unreachable stand trigger at ' + [x,y]);
  }
  for (const {x,y} of [...map.trainers, ...events.filter(t => t.script.startsWith('on face;'))])
    assert.ok(sides(x,y).some(p => seen.has(p.join())), 'no reachable approach at ' + [x,y]);
});

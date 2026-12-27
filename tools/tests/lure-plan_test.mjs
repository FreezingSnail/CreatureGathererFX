import test from 'node:test';
import assert from 'node:assert/strict';
import {lurePlan} from '../balance/lure-plan.mjs';
import {readLureSources} from '../balance/lure-sources.mjs';

const sources = readLureSources();
const {lures, regions, routes, secrets} = lurePlan();
const ordinary = ['Spirit', 'Water', 'Wind', 'Earth'];
const terminal = ['Elder', 'Moonlight', 'Abyss'];
const keys = new Set(routes.map(r => r.region + '/' + r.lure));
const validId = id => Number.isInteger(id) && id >= 0 && id < 128;
const station = (region, lure) => {
  const row = routes.find(r => r.region === region && r.lure === lure);
  assert.ok(row, 'Missing station route ' + region + '/' + lure);
  return row;
};

// Use the packed sources independently of the proposed graph. A draw is
// earned at its station on its input lure, never by merely owning a species.
function reachable(blocked = null) {
  const items = new Set([
    ...sources.wild.flat().filter(w => w.chance > 0).map(w => w.type),
  ].map(type => ordinary[type]));
  assert.deepEqual(items, new Set(ordinary));
  const ids = new Set(sources.starter);
  for (const field of sources.fields) for (const id of field.ids) ids.add(id);
  let size;
  do {
    size = items.size + ids.size;
    for (const r of routes) {
      if (r === blocked || !items.has(r.lure)) continue;
      for (const id of r.ids) ids.add(id);
      if (r.draw) items.add(r.draw.lure);
    }
    for (const [from, {to}] of Object.entries(sources.edges)) {
      if (ids.has(Number(from))) ids.add(to);
    }
  } while (size !== items.size + ids.size);
  return {items, ids};
}

test('seven stations retain all 28 ordinary routes and valid three-way choices', () => {
  assert.equal(regions.length, 7);
  assert.equal(new Set(regions).size, 7);
  assert.equal(lures.length, 14);
  assert.equal(new Set(lures).size, 14);
  assert.deepEqual(lures.slice(0, 4), ordinary);
  assert.deepEqual(new Set(lures.slice(-3)), new Set(terminal));
  assert.equal(keys.size, routes.length);
  for (let region = 0; region < 7; region++) {
    ordinary.forEach((lure, type) => {
      const route = station(region, lure);
      sources.stations[region][type].forEach((id, slot) => {
        if (!secrets.includes(id) && id!==65 && id!==80) assert.equal(route.ids[slot], id);
      });
    });
  }
  for (const r of routes) {
    assert.ok(Number.isInteger(r.region) && r.region >= 0 && r.region < 7);
    assert.ok(lures.includes(r.lure));
    assert.equal(r.ids.length, 3);
    assert.equal(new Set(r.ids).size, 3);
    assert.ok(r.ids.every(validId));
    if (r.draw === null) continue;
    assert.ok(r.ids.includes(r.draw.id));
    assert.ok(lures.includes(r.draw.lure) && !ordinary.includes(r.draw.lure));
  }
});

test('six regional counters remain on their original locally obtainable lures', () => {
  const hints = [['Wind',13], ['Earth',89], ['Spirit',64], ['Wind',19], ['Water',11], ['Spirit',27]];
  hints.forEach(([lure, id], region) => {
    const type = ordinary.indexOf(lure);
    assert.ok(sources.wild[region].some(w => w.type === type && w.chance > 0));
    assert.ok(sources.stations[region][type].includes(id));
    assert.ok(station(region, lure).ids.includes(id));
  });
});

test('the draw graph has no cycles, including cycles with other entrances', () => {
  const visiting = new Set(), done = new Set();
  function visit(lure) {
    assert.ok(!visiting.has(lure), 'Cycle through ' + lure);
    if (done.has(lure)) return;
    visiting.add(lure);
    for (const r of routes) if (r.lure === lure && r.draw) visit(r.draw.lure);
    visiting.delete(lure);
    done.add(lure);
  }
  lures.forEach(visit);
  assert.equal(routes.filter(r => r.draw).length, 11);
  assert.deepEqual(routes.filter(r => r.draw?.lure === 'Honeycomb').map(r => r.lure).sort(), ['Amber','Spore']);
});

test('starting lures reach every item and 124 species after evolution', () => {
  const {items, ids} = reachable();
  assert.deepEqual(items, new Set(lures));
  assert.equal(ids.size,124);
  for(const id of sources.companions)ids.add(id);
  assert.deepEqual(ids, new Set(Array.from({length:128}, (_,id) => id)));
});

test('seven secrets require their terminal station with no alternate recruitment path', () => {
  const groups = {Moonlight:[66,65,117], Abyss:[95,112,103], Elder:[29,107,80]};
  const expected = Object.values(groups).flat();
  assert.equal(secrets.length, 7);
  assert.deepEqual(new Set(secrets), new Set(expected.filter(id=>id!==65 && id!==80)));
  const final = routes.filter(r => terminal.includes(r.lure));
  assert.equal(final.length, 3);
  assert.deepEqual(new Set(final.map(r => r.lure)), new Set(terminal));
  assert.deepEqual(new Set(final.flatMap(r => r.ids)), new Set(expected));
  for (const r of final) {
    assert.equal(r.draw, null);
    assert.deepEqual(new Set(r.ids), new Set(groups[r.lure]));
    const {ids} = reachable(r);
    for (const id of r.ids) {
      if (id===80) {
        assert.equal(sources.edges[38].to,80);
        assert.ok(ids.has(id), 'SporeKeeper evolves into SporeKing');
        continue;
      }
      if (id===65) {
        assert.equal(sources.edges[64].to,65);
        assert.ok(ids.has(id), 'Syrupip evolves into HoneyPot');
        continue;
      }
      assert.ok(!ids.has(id), 'Alternative route to #' + id);
      assert.ok(!sources.starter.includes(id));
      assert.ok(!sources.fields.some(f => f.ids.includes(id)));
      assert.ok(!Object.values(sources.edges).some(e => e.to === id));
    }
  }
});

test('Dragon requires the precise Spirit → Pearl → Prism → Elder station sequence', () => {
  for (const [region,lure,id,next] of [
    [1,'Spirit',86,'Pearl'], [5,'Pearl',52,'Prism'], [3,'Prism',61,'Elder'],
  ]) {
    const step = station(region, lure);
    assert.deepEqual(step.draw, {id,lure:next});
    assert.deepEqual(routes.filter(r => r.draw?.lure === next), [step]);
    assert.ok(!reachable(step).ids.has(29), 'Dragon bypasses ' + lure);
  }
  assert.ok(station(3,'Elder').ids.includes(29));
});

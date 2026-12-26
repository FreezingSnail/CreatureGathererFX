import {readFileSync} from 'node:fs';
import test from 'node:test';
import assert from 'node:assert/strict';
import {campaignData} from '../balance/campaign-data.mjs';
import {baseFightOdds, packedLureRoutes, regionalOffers} from '../balance/regional-offers.mjs';
import {readRecruits} from '../balance/recruits.mjs';

test('regional station pools follow packed common routes and reachable special chains', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  const expected = [
    [0, 3, 6, 9, 13, 14],
    [6, 17, 40, 41, 43, 44, 84, 86, 89],
    [16, 25, 26, 32, 33, 39, 64],
    [19, 20, 35, 36, 37, 60, 68, 75, 77],
    [11, 21, 22, 23, 53, 55, 56, 125],
    [24, 27, 48, 49, 51, 52, 92, 108],
    [31, 42, 44, 58, 59, 62, 63, 84, 105],
  ];
  assert.equal(regions.length, 7);
  regions.forEach((pool, region) => {
    assert.deepEqual(pool.map(row => row.id), expected[region]);
    assert.equal(new Set(pool.map(row => row.id)).size, pool.length);
    for (const offer of pool) {
      assert.equal(offer.level, 3);
      assert.equal(offer.stationOnly, !data.legs[region].wild.some(wild => wild.id === offer.id));
      assert.equal(offer.localStationOnly,
        offer.stationOnly && !readRecruits().offers[region].some(row => row.source !== 'Station' && row.id === offer.id));
      assert.ok(offer.stationSources.length > 0);
    }
  });
  assert.ok(regions[2].find(row => row.id === 64).stationSources.some(s => s.route === 28 && s.prerequisiteLure === 12));
  assert.ok(!regions[2].some(row => row.id === 66 || row.id === 67),
    'Moonlight route is unavailable before its lure source');
  assert.ok(!regions[3].some(row => row.id === 29),
    'Elder route is unavailable before Prism can be acquired in Crystal');
});

test('all 38 live routes expose their packed visitor and draw fields', () => {
  const routes = packedLureRoutes();
  assert.equal(routes.length, 38);
  assert.deepEqual(routes[2].ids, [0, 13, 9]);
  assert.equal(routes[2].drawCursor, 1);
  assert.equal(routes[2].drawReward, 12);
  assert.deepEqual(routes[28].ids, [64, 32, 39]);
  assert.equal(routes[28].site, 2);
  assert.equal(routes[28].lureId, 12);
  assert.equal(routes[37].site, 6);
  assert.deepEqual(routes[37].ids, [95, 112, 103]);
});

test('wild draw odds and lure item IDs are attached to each actual packed route', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  for (const [region, pool] of regions.entries()) {
    for (const offer of pool) {
      for (const source of offer.stationSources) {
        if (source.special) {
          assert.ok(source.route >= 28 && source.route < 38);
          assert.equal(source.lureId, source.route - 16);
          assert.equal(source.foes.length, 0);
          continue;
        }
        assert.equal(source.route, region * 4 + source.lureType);
        assert.ok(source.lureType >= 0 && source.lureType < 4);
        assert.ok(source.lureIds.length > 0);
        for (const foe of source.foes) {
          assert.ok(foe.weight > 0);
          assert.equal(foe.drawChance, data.draw(foe.id, region).chance);
          assert.equal(foe.route, source.route);
          assert.ok(source.lureIds.includes(foe.lureId));
          assert.ok(data.draw(foe.id, region).offers.some(row => row.id === offer.id));
        }
      }
    }
  }
  const trailCloud = regions[0].find(row => row.id === 13);
  assert.ok(trailCloud.stationSources.some(source => source.route === 2 &&
    source.drawCursor === 1 && source.drawReward === 12));
  const shellBorer = regions[1].find(row => row.id === 89);
  const earth = shellBorer.stationSources.find(source => source.route === 7);
  assert.deepEqual(earth.foes.map(row => [row.id, row.drawChance]), [[3, 75], [43, 50]]);
});

test('field-source alternatives stay separate from station route pools', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  assert.ok(regions[1].find(row => row.id === 41).fieldSources.includes('Fishing'));
  assert.equal(regions[1].find(row => row.id === 41).localStationOnly, false);
  assert.ok(regions[1].find(row => row.id === 84).localStationOnly);
  for (const id of [45, 46, 47]) {
    assert.ok(readRecruits().offers[6].some(row => row.id === id && row.source === 'Fishing'));
    assert.ok(!regions[6].some(row => row.id === id));
  }
});

test('base-table odds combine encounter weights and packed item drop chances', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  const cloud = regions[0].find(row => row.id === 13);
  const route = cloud.stationSources.find(source => source.route === 2);
  assert.equal(baseFightOdds(data, 0, route, 5), 1 - 0.75 ** 5);
  assert.equal(baseFightOdds(data, 0, route, 10), 1 - 0.75 ** 10);
  assert.equal(baseFightOdds(data, 2, regions[2].find(row => row.id === 64)
    .stationSources.find(source => source.route === 28), 5), null);
});

test('each regional sign names a visitor available with the indicated local lure', () => {
  const load = path => JSON.parse(readFileSync(new URL('../../' + path, import.meta.url)));
  const {scripts} = load('maps/world_map.json');
  const roster = load('data/json/creatures.json');
  const routes = packedLureRoutes();
  const pools = regionalOffers(campaignData());
  const lures = ['Bell', 'Sponge', 'Dandelion', 'Acorn'];
  const signs = [16, 36, 44, 50, 56, 64];
  const visitors = [13, 89, 64, 19, 11, 27];
  for (const [site, id] of visitors.entries()) {
    const sign = scripts.find(s => s.id === signs[site]).script;
    const recruit = pools[site].find(row => row.id === id);
    assert.ok(sign.toLowerCase().includes(roster[id].name.toLowerCase()), sign);
    assert.ok(recruit.stationSources.some(source => {
      const route = routes[source.route];
      return !source.special && route.site === site && route.ids.includes(id)
        && sign.includes(lures[route.lureType]);
    }), sign);
  }
});

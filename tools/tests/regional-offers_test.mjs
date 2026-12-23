import test from 'node:test';
import assert from 'node:assert/strict';
import {campaignData} from '../balance/campaign-data.mjs';
import {regionalOffers} from '../balance/regional-offers.mjs';
import {readRecruits} from '../balance/recruits.mjs';

test('regional station pools include only packed local-draw reachable offers', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  const expected = [
    [0, 3, 6, 9, 13, 14],
    [6, 17, 40, 41, 43, 44, 84, 86, 89],
    [16, 25, 26, 33, 34, 39, 64, 66, 67],
    [19, 20, 29, 35, 36, 37, 38, 60, 61, 68, 75, 77],
    [11, 21, 22, 24, 53, 54, 56, 117, 125],
    [27, 48, 51, 52, 92, 112],
    [45, 46, 47, 58, 59, 62, 63, 103, 104],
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
});

test('lure source odds stay attached to each local foe and station triple', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  for (const [region, pool] of regions.entries()) {
    for (const offer of pool) {
      for (const source of offer.stationSources) {
        assert.ok(source.lureType >= 0 && source.lureType < 4);
        assert.equal(source.lureId, source.lureType * 3 + source.tier);
        for (const foe of source.foes) {
          assert.ok(foe.weight > 0);
          assert.equal(foe.drawChance, data.draw(foe.id, region).chance);
          assert.ok(data.draw(foe.id, region).offers.some(row => row.id === offer.id));
        }
      }
    }
  }
  const trailNine = regions[0].find(row => row.id === 9);
  const groupZero = trailNine.stationSources.find(row => row.lureType === 0);
  assert.deepEqual(groupZero.foes.map(row => [row.id, row.drawChance]), [[9, 75], [10, 50]]);
});

test('field-source alternatives remain distinct from station recruits', () => {
  const data = campaignData();
  const regions = regionalOffers(data);
  assert.ok(regions[1].find(row => row.id === 41).fieldSources.includes('Fishing'));
  assert.equal(regions[1].find(row => row.id === 41).localStationOnly, false);
  assert.ok(regions[1].find(row => row.id === 86).localStationOnly);
  assert.ok(regions[6].find(row => row.id === 45).fieldSources.includes('Fishing'));
  assert.equal(regions[6].find(row => row.id === 45).localStationOnly, false);
});

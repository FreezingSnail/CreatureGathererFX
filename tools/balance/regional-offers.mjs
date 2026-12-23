// Recruit pool reachable by spending successful local wild-draw lures at each
// area's packed station. Station inventory is deliberately distinct from
// creatures fought locally and from direct field-source catches.
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {campaignData} from './campaign-data.mjs';
import {readRecruits} from './recruits.mjs';

const read = path => readFileSync(new URL('../../' + path, import.meta.url));

function packedStations() {
  const header = read('src/fxdata.h').toString();
  const namespace = name => {
    const body = header.match(new RegExp(`namespace ${name}\\s*\\{([^}]*)\\}`))?.[1];
    if (!body) throw new Error(`Missing packed ${name} namespace`);
    return Object.fromEntries([...body.matchAll(/constexpr uint24_t (\w+)\s*= (0x[\da-f]+);/gi)]
      .map(([, key, value]) => [key, Number(value)]));
  };
  const stations = namespace('Stations');
  const rewards = namespace('Rewards');
  const cart = read('dist/fxdata-data.bin');
  const addr = {
    count: stations.count,
    siteId: stations.siteId,
    groupMask: stations.groupMask,
    groupSpecies: stations.groupSpecies,
    drawPair: rewards.drawPair,
    offerLevel: rewards.offerLevel,
  };
  const count = cart[addr.count];
  const rows = new Map();
  for (let row = 0; row < count; row++) {
    const siteId = cart[addr.siteId + row];
    rows.set(siteId, {
      row,
      mask: cart[addr.groupMask + row],
      groups: Array.from({length: 4}, (_, lureType) =>
        [...cart.subarray(addr.groupSpecies + row * 12 + lureType * 3,
                          addr.groupSpecies + row * 12 + lureType * 3 + 3)]),
    });
  }
  return {addr, cart, rows};
}

/**
 * Return seven arrays of unique recruits available at the local station before
 * its area's captain. An entry is included only if a local wild species has a
 * nonzero packed draw chance for a lure group accepted by that station.
 * `stationOnly` marks species absent from that area's ordinary wild table.
 * Direct fishing/fossil sources are reported separately by the CLI report.
 */
export function regionalOffers(data) {
  const {addr, cart, rows} = packedStations();
  const field = readRecruits().offers.map(items => {
    const byId = new Map();
    for (const item of items) {
      if (item.source === 'Station') continue;
      const sources = byId.get(item.id) ?? [];
      if (!sources.includes(item.source)) sources.push(item.source);
      byId.set(item.id, sources);
    }
    return byId;
  });
  return data.legs.map((leg, region) => {
    const station = rows.get(region);
    if (!station) throw new Error(`Missing packed station for region ${region}`);
    const local = new Map(leg.wild.map(row => [row.id, row.weight]));
    const bySpecies = new Map();
    for (const foe of leg.wild) {
      const itemId = cart[addr.drawPair + foe.id * 2];
      const drawChance = cart[addr.drawPair + foe.id * 2 + 1];
      if (itemId === 255 || drawChance === 0) continue;
      const lureType = Math.floor(itemId / 3);
      const tier = itemId % 3;
      if (lureType > 3 || !(station.mask & (1 << lureType))) continue;

      const triple = station.groups[lureType];
      const packedDraw = data.draw(foe.id, region);
      if (packedDraw.chance !== drawChance ||
          packedDraw.offers.map(row => row.id).some((id, i) => id !== triple[i])) {
        throw new Error(`Packed draw and station triple disagree for region ${region}, species ${foe.id}`);
      }
      for (const id of triple) {
        if (!bySpecies.has(id)) {
          bySpecies.set(id, {
            id,
            level: cart[addr.offerLevel],
            stationOnly: !local.has(id),
            localWild: local.has(id) ? [{id, weight: local.get(id)}] : [],
            fieldSources: field[region].get(id) ?? [],
            localStationOnly: !local.has(id) && !field[region].has(id),
            stationSources: [],
          });
        }
        const offer = bySpecies.get(id);
        let source = offer.stationSources.find(row => row.lureType === lureType);
        if (!source) {
          source = {lureType, lureId: itemId, tier, foes: []};
          offer.stationSources.push(source);
        }
        if (!source.foes.some(row => row.id === foe.id))
          source.foes.push({id: foe.id, weight: foe.weight, drawChance});
      }
    }
    return [...bySpecies.values()].sort((a, b) => a.id - b.id);
  });
}

function report(data = campaignData()) {
  const pools = regionalOffers(data);
  const names = read('data/json/creatures.json').toString();
  const creatureNames = JSON.parse(names).map(row => row.name);
  console.log('# Regional station recruit offers\n');
  console.log('Each pool contains unique species reachable by winning a local wild GATHER attempt, then spending the resulting tier-2 lure at that region’s packed station. Each accepted GATHER attempt takes one battle turn and rolls the foe’s authored chance; listed percentages are per attempt, not per encounter. A GATHER draw grants a lure and does not capture the foe. Stations are authored at their regional site IDs and have no separate campaign-flag unlock in the station table; reaching the map site is required. One active station visit is supported at a time. A visit needs six manual steps to reach tracks and twelve to become ready, then a return to the site and available collection storage to commit the choice. Station-only means absent from the local ordinary encounter table. Local station-only means also absent from that region’s direct fishing/fossil alternatives; it makes no claim about other regions. Levels are the packed station offer level.\n');
  console.log('| Region | Station recruits | Station-only | Local station-only | Local wild | Field-source alternatives |');
  console.log('| --- | --- | --- | --- | --- | --- |');
  pools.forEach((pool, region) => {
    const leg = data.legs[region];
    const local = new Set(leg.wild.map(row => row.id));
    const station = new Set(pool.map(row => row.id));
    const fieldRows = readRecruits().offers[region].filter(row => row.source === 'Fishing' || row.source === 'Fossil');
    const format = ids => ids.map(id => `${creatureNames[id]} (${id})`).join(', ') || '—';
    console.log(`| ${leg.name.replace(' Captain', '')} | ${format([...station])} | ${format(pool.filter(row => row.stationOnly).map(row => row.id))} | ${format(pool.filter(row => row.localStationOnly).map(row => row.id))} | ${format([...local])} | ${format([...new Set(fieldRows.map(row => row.id))])} |`);
  });
  console.log('\nLure-source coverage by region:\n');
  pools.forEach((pool, region) => {
    const sources = new Map();
    for (const offer of pool) for (const source of offer.stationSources) {
      if (!sources.has(source.lureType)) sources.set(source.lureType, source);
    }
    const details = [...sources.values()].sort((a, b) => a.lureType - b.lureType)
      .map(source => `type ${source.lureType}, item ${source.lureId} (tier ${source.tier}), foes ${source.foes.map(foe => `${foe.id} at ${foe.drawChance}%`).join('/')}`);
    console.log(`- ${data.legs[region].name}: ${details.join('; ') || 'no local station-compatible draw'}.`);
  });
  console.log('\nField-source alternatives do not enter station pools. Fishing takes the highest available tier of its required lure type (the source searches tier 2 down to 0), then rolls from its authored table; fossil sources use their authored table without spending a lure. These sources can overlap local wild or station species. Region 6 is the final Grotto captain area; no later captain is modeled.\n');
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href)
  report();

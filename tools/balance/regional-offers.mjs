// Recruit pool from the live packed lure routes. Common route access begins
// with local successful wild GATHER draws. Special routes enter the campaign
// pool only after an earlier reachable route can draw their special lure.
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {campaignData} from './campaign-data.mjs';
import {readRecruits} from './recruits.mjs';

const read = path => readFileSync(new URL('../../' + path, import.meta.url));

export function packedLureRoutes() {
  const header = read('src/fxdata.h').toString();
  const match = key => header.match(new RegExp(`constexpr uint24_t ${key}\\s*=\\s*(0x[\\da-f]+);`, 'i'));
  const address = key => {
    const row = match(key);
    if (!row) throw new Error(`Missing packed ${key} address`);
    return Number(row[1]);
  };
  const stationNamespace = header.match(/namespace Stations\s*\{([^}]*)\}/)?.[1];
  if (!stationNamespace) throw new Error('Missing packed Stations namespace');
  const stationAddress = key => {
    const row = stationNamespace.match(new RegExp(`constexpr uint24_t ${key}\\s*=\\s*(0x[\\da-f]+);`, 'i'));
    if (!row) throw new Error(`Missing packed Stations::${key} address`);
    return Number(row[1]);
  };
  const cart = read('dist/fxdata-data.bin');
  const base = address('lureRoutes');
  const siteBase = address('lureSites');
  const stationCount = cart[stationAddress('count')];
  const siteIds = cart.subarray(stationAddress('siteId'),
    stationAddress('siteId') + stationCount);
  const masks = cart.subarray(stationAddress('groupMask'),
    stationAddress('groupMask') + stationCount);
  const maskBySite = new Map([...siteIds].map((site, i) => [site, masks[i]]));
  const routes = Array.from({length: 38}, (_, route) => {
    const offset = base + route * 5;
    const special = route >= 28;
    const lureId = special ? route - 16 : (route % 4) * 3;
    return {
      route,
      site: special ? cart[siteBase + lureId - 12] : Math.floor(route / 4),
      lureId: special ? lureId : null,
      lureType: special ? null : route % 4,
      tier: null,
      accepted: special || Boolean(maskBySite.get(Math.floor(route / 4)) & (1 << (route % 4))),
      ids: [...cart.subarray(offset, offset + 3)],
      drawCursor: cart[offset + 3],
      drawReward: cart[offset + 4],
      special,
    };
  });
  return routes;
}

/**
 * Seven unique recruit pools, indexed by region. Each object contains packed
 * route provenance. A common route is reachable when any local foe can drop
 * that lure type. Special routes require that the corresponding lure has been
 * drawn from a previously reachable route (including an earlier route in the
 * current region). Draw and KEEP are alternatives, so the pool describes
 * possible recruits across choices, not a guaranteed full roster.
 */
export function regionalOffers(data = campaignData()) {
  const routes = packedLureRoutes();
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
  const availableSpecial = new Set();
  return data.legs.map((leg, region) => {
    const local = new Map(leg.wild.map(row => [row.id, row.weight]));
    const reachable = new Map();
    for (const route of routes) {
      if (route.special || route.site !== region || !route.accepted) continue;
      const foes = leg.wild.flatMap(foe => {
        const draw = data.draw(foe.id, region);
        if (draw.route !== route.route || draw.chance === 0) return [];
        return [{id: foe.id, weight: foe.weight, drawChance: draw.chance,
          lureId: draw.item, route: draw.route}];
      });
      if (foes.length) reachable.set(route.route, {route, foes});
    }

    // Reach special lure routes in this region. A prior common or special
    // route can award the lure. Keep a separate source record for this chain.
    let changed = true;
    while (changed) {
      changed = false;
      for (const route of routes) {
        if (!route.special || route.site !== region ||
            !availableSpecial.has(route.lureId) || reachable.has(route.route)) continue;
        reachable.set(route.route, {route, foes: [], prerequisiteLure: route.lureId});
        changed = true;
      }
      for (const {route} of reachable.values()) {
        if (route.drawReward >= 12 && route.drawReward < 22 &&
            !availableSpecial.has(route.drawReward)) {
          availableSpecial.add(route.drawReward);
          changed = true;
        }
      }
    }

    const bySpecies = new Map();
    for (const {route, foes, prerequisiteLure} of reachable.values()) {
      for (const id of route.ids) {
        if (id === 255) continue;
        let offer = bySpecies.get(id);
        if (!offer) {
          offer = {
            id,
            level: data.legs[region].offers[0]?.level ?? 3,
            stationOnly: !local.has(id),
            localWild: local.has(id) ? [{id, weight: local.get(id)}] : [],
            fieldSources: field[region].get(id) ?? [],
            localStationOnly: !local.has(id) && !field[region].has(id),
            stationSources: [],
          };
          bySpecies.set(id, offer);
        }
        const lureIds = [...new Set(foes.map(foe => foe.lureId))];
        offer.stationSources.push({
          route: route.route,
          lureId: route.special ? route.lureId : lureIds[0],
          lureIds,
          lureType: route.lureType,
          tier: route.special ? null : lureIds[0] % 3,
          special: route.special,
          prerequisiteLure,
          drawCursor: route.drawCursor,
          drawReward: route.drawReward,
          foes,
        });
      }
    }
    return [...bySpecies.values()].sort((a, b) => a.id - b.id);
  });
}

// Chance of a successful *lure acquisition* over N ordinary table fights,
// conditional on winning each fight and spending a turn on GATHER every time.
// It excludes station travel, selection among the three visitors, and any
// battle loss. Special routes have no direct wild source and return null.
export function baseFightOdds(data, region, source, fights) {
  if (source.special || fights < 0) return null;
  const totalWeight = data.legs[region].wild.reduce((sum, foe) => sum + foe.weight, 0);
  const p = source.foes.reduce((sum, foe) =>
    sum + foe.weight * foe.drawChance / (totalWeight * 100), 0);
  return 1 - (1 - p) ** fights;
}

function report(data = campaignData()) {
  const pools = regionalOffers(data);
  const creatureNames = JSON.parse(read('data/json/creatures.json').toString())
    .map(row => row.name);
  const format = ids => ids.map(id => `${creatureNames[id]} (${id})`).join(', ') || '—';
  console.log('# Regional station recruit offers\n');
  console.log('Pools follow the packed 38-route table. Common routes are available after a local ordinary wild GATHER draw yields their lure type; the percentages below are per successful battle GATHER attempt, before the authored draw chance. Special routes require a special lure drawn from an earlier reachable route. Using DRAW and keeping a visitor are mutually exclusive. These are possible species across choices, not guaranteed acquisitions. GATHER uses one turn; route access also requires storage space, a station visit, six manual steps to tracks and twelve to readiness, then returning to the station. Collection levels are the packed station offer level. Direct fishing/fossil sources are listed separately and do not enter station pools.\n');
  console.log('| Region | Route recruits | Local station-only | Local wild | Field-source alternatives |');
  console.log('| --- | --- | --- | --- | --- |');
  pools.forEach((pool, region) => {
    const leg = data.legs[region];
    const local = new Set(leg.wild.map(row => row.id));
    const fieldRows = readRecruits().offers[region]
      .filter(row => row.source === 'Fishing' || row.source === 'Fossil');
    console.log(`| ${leg.name.replace(' Captain', '')} | ${format(pool.map(row => row.id))} | ${format(pool.filter(row => row.localStationOnly).map(row => row.id))} | ${format([...local])} | ${format([...new Set(fieldRows.map(row => row.id))])} |`);
  });
  console.log('\nReachable route sources:\n');
  pools.forEach((pool, region) => {
    const rows = [];
    for (const offer of pool) for (const source of offer.stationSources) {
      const key = `${source.route}/${source.lureId}`;
      if (rows.some(row => row.key === key)) continue;
      rows.push({key, source});
    }
    console.log(`- ${data.legs[region].name}: ` + rows.map(({source}) => {
      const input = source.special ? `special lure ${source.lureId}` :
        `lure ids ${source.lureIds.join('/')}, foes ${source.foes.map(f => `${f.id} ${f.drawChance}%`).join('/')}`;
      const reward = source.drawReward < 22 && source.drawReward >= 12
        ? `; DRAW visitor ${source.drawCursor} yields lure ${source.drawReward}` : '';
      return `route ${source.route} [${source.lureId}] ${input}${reward}`;
    }).join('; ') || 'none');
  });
  console.log('\nA route offer is one turn to reach through local encounters only if the party wins and chooses GATHER. The probability over N base-table fights is computed from each local foe’s table weight and packed lure draw chance; it excludes battle win rate and choice to GATHER. Special-lure routes have additional prerequisite and travel cost.\n');
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href)
  report();

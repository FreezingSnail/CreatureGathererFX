import {pathToFileURL} from 'node:url';
import {campaignData} from './campaign-data.mjs';
import {journey} from './campaign-routes.mjs';
import {formerPlots} from './plant-access.mjs';
import {lurePlan} from './lure-plan.mjs';

const groups = ['Spirit', 'Water', 'Wind', 'Earth'];
const encounterStepRate = 0.10;
const plantCycleSteps = [129, 256]; // two 128-step ticks; ticker phase at planting varies

export function plantEffort(family) {
  const data = campaignData();
  const sources = lurePlan();
  const drawById = new Map(sources.draws.map(draw => [draw.id, draw]));
  return data.legs.map((leg, region) => {
    const type = family ?? Math.floor(formerPlots[region]/3);
    function targetRateForBase(base) {
      const table = data.wildByBase[base];
      const tableWeight = table.reduce((sum, row) => sum + row.weight, 0);
      return table.reduce((sum, row) => {
        const draw = drawById.get(row.id);
        return sum + row.weight / tableWeight * (draw?.type === type ? draw.chance / 100 : 0);
      }, 0);
    }
    const targetRate = targetRateForBase(leg.base);
    const routeBases = journey[region].rolls;
    const routeSteps = routeBases.length;
    const routeWild = routeSteps * encounterStepRate;
    const routeFailure = routeBases.reduce((failure, base) => failure * (1 - encounterStepRate * targetRateForBase(base)), 1);
    return {
      region: leg.name, type: groups[type], targetRate,
      routeSteps, routeWild,
      routeTargetChance: 1 - routeFailure,
      expectedRouteTargets: routeBases.reduce((sum, base) => sum + encounterStepRate * targetRateForBase(base), 0),
      expectedWildBattlesToTarget: targetRate ? 1 / targetRate : Infinity,
      expectedEncounterTileStepsToTarget: targetRate ? 1 / (encounterStepRate * targetRate) : Infinity,
      shopAlternative: sources.shop.includes(type),
      plantCycleSteps,
    };
  });
}

// Only the first lure in each chain costs wild encounters. Pick the cheaper
// of the two Honeycomb branches separately for each sourcing policy.
export function secretEffort() {
  const {routes, regions} = lurePlan();
  const chains = groups.map((lure, type) => {
    const rows = plantEffort(type);
    let visit = routes.find(r => r.lure === lure && r.draw);
    const local = visit.region;
    const best = rows.reduce((top, r, i) => r.targetRate > rows[top].targetRate ? i : top, 0);
    const seen = new Set();
    while (visit.draw) {
      if (seen.has(visit)) throw new Error('Circular route from '+lure);
      seen.add(visit);
      visit = routes.find(r => r.lure === visit.draw.lure);
    }
    return {lure, end:visit.lure, start:regions[local], local:rows[local].targetRate,
      source:regions[best], best:rows[best].targetRate};
  });
  function total(key) {
    const ends = new Set(chains.map(c => c.end));
    return [...ends].reduce((sum, end) =>
      sum + 3 / Math.max(...chains.filter(c => c.end === end).map(c => c[key])), 0);
  }
  return {chains, local:total('local'), best:total('best')};
}

function pct(value) { return `${(100 * value).toFixed(1)}%`; }
export function report() {
  const rows = plantEffort();
  const out = [
    'Plant removal effort study (packed authored data; expectation model)',
    'Assumptions: ordinary encounter-prop steps trigger a wild battle at 10%; each wild battle gets one GATHER attempt; target lure success is the foe draw-pair chance. A failed GATHER costs a battle turn; a won battle still awards normal XP. Route path counts come from campaign-routes.mjs.',
    'In the historical comparison, a plot gave one fixed lure on each mature harvest; planting to maturity takes 129–256 manual steps depending on ticker phase, which overlap travel. Removal means earning the same lure group through GATHER.',
    '',
    '| Region | Plot lure | Chance per wild battle | Route wilds expected | Route chance of ≥1 replacement | Expected wild encounters per lure | Encounter-tile steps per lure | Shop type available |',
    '|---|---|---:|---:|---:|---:|---:|---|',
  ];
  for (const r of rows) out.push(`| ${r.region} | ${r.type} | ${pct(r.targetRate)} | ${r.routeWild.toFixed(2)} | ${pct(r.routeTargetChance)} | ${r.expectedWildBattlesToTarget.toFixed(1)} | ${r.expectedEncounterTileStepsToTarget.toFixed(1)} | ${r.shopAlternative ? 'yes' : 'no'} |`);
  out.push('',
    'Interpretation: the plot is a guaranteed, passive group-specific source once mature. A one-pass fixture route usually does not replace it reliably in low-encounter regions, especially Trail, Market, and Crystal; even where route odds are higher, those odds depend on taking the modeled GATHER action in every wild battle. GATHER does not catch the foe, so it adds turns to collection; it does not inherently sacrifice XP, because winning the encounter still pays normal XP. The study does not model the chance that extra turns cause a defeat, repeated GATHER attempts within one battle, healing, player detours, or later route revisits. Quality is ignored here. Use plant-access.mjs to compare fishing tiers.');
  const secret = secretEffort();
  out.push('', 'Secret trio starts, one GATHER roll per relevant encounter');
  for (const c of secret.chains) out.push(c.lure+' → '+c.end+' | '+c.start+' '+pct(c.local)+' | '+c.source+' '+pct(c.best));
  out.push('Expected wild encounters for nine secrets, no starting stock or travel costs, choosing the cheaper branch for each trio',
    'Local '+secret.local.toFixed(1)+' / preferred source '+secret.best.toFixed(1));
  return out.join('\n');
}

if (process.argv[1] && pathToFileURL(process.argv[1]).href === import.meta.url) console.log(report());

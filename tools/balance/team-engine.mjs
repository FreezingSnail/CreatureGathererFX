import {hp, leads, cancelReply} from './sweep.mjs';

const MAX_ROUNDS = 200;
const SWITCH_HIT = 6;

function random32(state) {
  state.value ^= state.value << 13;
  state.value ^= state.value >>> 17;
  state.value ^= state.value << 5;
  return state.value >>> 0;
}

function roll(state, n) { return random32(state) % n; }

function alive(hps, index) { return hps[index] > 0; }

function firstLive(hps, excluded) {
  for (let i = 0; i < 3; i++) if (i !== excluded && alive(hps, i)) return i;
  return -1;
}

function hasLive(hps) { return hps[0] > 0 || hps[1] > 0 || hps[2] > 0; }

function chooseAttack(creature, opponent, rules, policy, lastAttack, state) {
  const moves = creature.moves;
  if (policy === 'uniform') return moves[roll(state, moves.length)];

  if (policy === 'reader' && lastAttack >= 0) {
    let counterCount = 0;
    for (let i = 0; i < moves.length; i++)
      if (rules.chart[moves[i]][lastAttack] === 2) counterCount++;
    if (counterCount && roll(state, 2) === 0) {
      let choice = roll(state, counterCount);
      for (let i = 0; i < moves.length; i++) {
        const move = moves[i];
        if (rules.chart[move][lastAttack] === 2 && choice-- === 0) return move;
      }
    }
  }

  // Match sweep's tier policy: prefer a move with the strongest self-type
  // matchup against the current defender, uniformly breaking ties.
  let best = -Infinity, count = 0, selected = moves[0];
  for (let i = 0; i < moves.length; i++) {
    const move = moves[i];
    const score = rules.hits[opponent.mask][move][move];
    if (score > best) { best = score; count = 1; selected = move; }
    else if (score === best && roll(state, ++count) === 0) selected = move;
  }
  return selected;
}

function switchTarget(team, hps, current, opponent, rules, lastAttack, observation, usedObservation) {
  // Public-state heuristic: switch only when the opponent's revealed last
  // attack beats every active move and a live reserve has a winning counter.
  // Its defense must not be weak to that attack; neutral is acceptable. Prefer
  // the eligible reserve with the best matchup against the visible opponent.
  if (lastAttack < 0 || !rules.chart[lastAttack] || observation === usedObservation) return -1;
  for (let i = 0; i < team[current].moves.length; i++)
    if (rules.chart[lastAttack][team[current].moves[i]] !== 2) return -1;

  let chosen = -1, best = -Infinity;
  for (let candidate = 0; candidate < 3; candidate++) {
    if (candidate === current || !alive(hps, candidate)) continue;
    let hasCounter = false, notWeak = true;
    for (let i = 0; i < team[candidate].moves.length; i++)
      if (rules.chart[team[candidate].moves[i]][lastAttack] === 2) hasCounter = true;
    for (let type = 0; type < rules.chart.length; type++)
      if ((team[candidate].mask & (1 << type)) && rules.chart[lastAttack][type] === 2) notWeak = false;
    if (!hasCounter || !notWeak) continue;
    let score = 0;
    for (let i = 0; i < team[candidate].moves.length; i++)
      score += rules.hits[opponent.mask][team[candidate].moves[i]][team[candidate].moves[i]];
    if (score > best) { best = score; chosen = candidate; }
  }
  return chosen;
}

function incomingDamage(attacker, incoming, rules, base = SWITCH_HIT) {
  let modifier = 1;
  let resisted = false;
  for (let type = 0; type < rules.chart.length; type++) {
    if (!(incoming.mask & (1 << type))) continue;
    const value = rules.chart[attacker][type];
    if (value === 2) { modifier = 1.5; break; }
    if (value === 0.5) resisted = true;
  }
  if (modifier === 1 && resisted) modifier = 0.5;
  return Math.max(1, Math.round(base * modifier));
}

/**
 * Resolve a hidden-pick three-creature match. Teams are arrays of three
 * sweep roster rows ({book,name,seed,moves,mask}); masks, moves and chart
 * indices use the same type order as charts() in run.mjs.
 */
export function duel(teamA, teamB, rule, options = {}) {
  const level = options.level ?? 16;
  const policyA = options.policyA ?? 'reader';
  const policyB = options.policyB ?? policyA;
  if (teamA.length !== 3 || teamB.length !== 3) throw new Error('Each team must have three creatures');
  for (const policy of [policyA, policyB])
    if (!['uniform', 'tier', 'reader'].includes(policy)) throw new Error('Unknown policy: ' + policy);

  const hpA = [hp(teamA[0].seed, level), hp(teamA[1].seed, level), hp(teamA[2].seed, level)];
  const hpB = [hp(teamB[0].seed, level), hp(teamB[1].seed, level), hp(teamB[2].seed, level)];
  const rng = {value: (options.seed ?? 1) >>> 0 || 1};
  let activeA = 0, activeB = 0, lastA = -1, lastB = -1, rounds = 0;
  let seqA = 0, seqB = 0, usedA = -1, usedB = -1;
  const switches = [0, 0], attacks = [0, 0];

  while (rounds < MAX_ROUNDS && hasLive(hpA) && hasLive(hpB)) {
    // Select attacks before resolving either switch; neither side can see the
    // opponent's current action or selected incoming creature.
    const moveA = chooseAttack(teamA[activeA], teamB[activeB], rule, policyA, lastB, rng);
    const moveB = chooseAttack(teamB[activeB], teamA[activeA], rule, policyB, lastA, rng);
    let targetA = options.swapA ? switchTarget(teamA, hpA, activeA, teamB[activeB], rule, lastB, seqB, usedA) : -1;
    let targetB = options.swapB ? switchTarget(teamB, hpB, activeB, teamA[activeA], rule, lastA, seqA, usedB) : -1;
    const oldA = activeA, oldB = activeB;
    if (targetA >= 0) { switches[0]++; usedA = seqB; }
    else attacks[0]++;
    if (targetB >= 0) { switches[1]++; usedB = seqA; }
    else attacks[1]++;
    resolveHits(teamA, teamB, hpA, hpB, oldA, oldB, targetA, targetB,
      targetA < 0 ? moveA : -1, targetB < 0 ? moveB : -1, rule, rounds + 1, options.timing);
    if (targetA >= 0) activeA = targetA;
    if (targetB >= 0) activeB = targetB;
    rounds++;
    if (targetA < 0) { lastA = moveA; seqA++; }
    if (targetB < 0) { lastB = moveB; seqB++; }

    // A KO during a tactical switch returns to the previous active if it
    // survived; otherwise use the first living bench slot in roster order.
    if (!alive(hpA, activeA) && hasLive(hpA)) activeA = alive(hpA, oldA) ? oldA : firstLive(hpA, activeA);
    if (!alive(hpB, activeB) && hasLive(hpB)) activeB = alive(hpB, oldB) ? oldB : firstLive(hpB, activeB);
  }

  const winner = !hasLive(hpA) && !hasLive(hpB) ? -1 : !hasLive(hpA) ? 1 : !hasLive(hpB) ? 0 : -2;
  return {winner, rounds, switches, attacks};
}

export {MAX_ROUNDS};

// src/lib/random.cpp: a committed opponent pick consumes even bound-one draws.
// The player policy uses its own sweep stream and never advances the game RNG.
function battleRoll(rng, bound) {
  let x = rng.value;
  x ^= (x << 7) & 65535;
  x ^= x >>> 9;
  x ^= (x << 8) & 65535;
  rng.value = x;
  return ((x >>> 8) * bound) >>> 8;
}

function predict(history, persona, rng) {
  if (!history.length || persona === 'reader') return history.at(-1);
  const n = history.length - Number(persona === 'anti_repeat');
  if (!n) return history.at(-1);
  const counts = [0, 0, 0, 0, 0];
  for (let i = 0; i < n; i++) counts[history[i]]++;
  const best = Math.max(...counts);
  const ties = [];
  for (let i = 0; i < counts.length; i++) if (counts[i] === best) ties.push(i);
  return ties[battleRoll(rng, ties.length)];
}

// BattleSession::duelCommitOpponent and DuelKernel::predictPlayerType.
function commitOpponent(team, hps, active, player, rule, persona, rate, history, rng) {
  const moves = team[active].moves;
  if (!moves.length) return {move: -1};
  let pool;
  if (persona !== 'random' && battleRoll(rng, 100) < rate) {
    const guess = predict(history, persona, rng);
    if (guess !== undefined) {
      const beats = move => rule.chart[move][guess] === 2;
      pool = moves.filter(beats);
      if (!pool.length) {
        const target = team.findIndex((member, i) =>
          i !== active && alive(hps, i) && member.moves.some(beats));
        if (target >= 0) return {target, move: -1};
      }
    }
    // Even an opening read with no history bypasses the tier preference.
    if (!pool?.length) pool = moves;
  } else {
    const hits = rule.hits[player.mask];
    const best = Math.max(...moves.map(m => hits[m][m]));
    pool = moves.filter(m => hits[m][m] === best);
  }
  return {move: pool[battleRoll(rng, pool.length)]};
}

function campaignDamage(move, reply, victim, switched, rule) {
  if (move < 0) return 0;
  if (reply < 0) return incomingDamage(move, victim, rule, switched ? SWITCH_HIT : 14);
  return rule.hits[victim.mask][move][reply];
}

// Resolve both committed choices against the bodies actually exposed.
// The caller sends in the selected reserve even after a slow outgoing KO.
function resolveHits(teamA, teamB, hpA, hpB, a, b, targetA, targetB, x, y, rule, round, timing = rule.timing) {
  const firstA = leads(teamA[a], teamB[b], round);
  if (targetA >= 0 && (firstA || timing === 'stock')) a = targetA;
  if (targetB >= 0 && (!firstA || timing === 'stock')) b = targetB;
  let da = campaignDamage(y, x, teamA[a], targetA >= 0, rule);
  let db = campaignDamage(x, y, teamB[b], targetB >= 0, rule);
  if (x >= 0 && y >= 0) {
    if (firstA && cancelReply(timing, hpB[b], db, rule.chart, x, y)) da = 0;
    if (!firstA && cancelReply(timing, hpA[a], da, rule.chart, y, x)) db = 0;
  }
  hpA[a] = Math.max(0, hpA[a] - da);
  hpB[b] = Math.max(0, hpB[b] - db);
}

/**
 * One combat-only encounter, optionally trying GATHER on turn one. Supply
 * sweep rows (ascending unique folded moves) with level and optional current
 * hp. Optional bag counts [16 HP, 32 HP] are copied and carried out.
 * Slot order is permanent. The seed's low 16 bits start at opponent commit.
 * Default wild AI uses tier preference. Pass trainer persona and percentage
 * readRate from duel.toml. Only voluntary switches count. As in duel(), -2
 * indicates the study round limit, including mutually unusable kits.
 */
export function campaignDuel(teamA, teamB, rule, {
  timing, seed = 1, swapA = false, policyA = 'reader', persona = 'random', readRate = 0, bag: inventory, gatherChance = 0, oneItem = false,
} = {}) {
  if (![teamA, teamB].every(team => team.length >= 1 && team.length <= 3))
    throw Error('Each campaign team needs one to three creatures');
  if (!['reader', 'uniform', 'tier'].includes(policyA)) throw Error('Unknown policy: ' + policyA);
  if (!['random', 'reader', 'frequency', 'anti_repeat'].includes(persona))
    throw Error('Unknown persona: ' + persona);
  const bag = inventory?.slice();
  const current = row => row.hp ?? hp(row.seed, row.level);
  const hpA = teamA.map(current), hpB = teamB.map(current);
  const player = {value: seed >>> 0 || 1}, opponent = {value: (seed & 65535) || 1};
  const history = [], switches = [0, 0];
  let usedItem = false, gathered = false, a = firstLive(hpA), b = firstLive(hpB), rounds = 0;
  let lastB = -1, observation = 0, used = -1;
  while (a >= 0 && b >= 0 && rounds < MAX_ROUNDS) {
    const oldA = a, oldB = b;
    const {move: moveB, target: targetB = -1} =
      commitOpponent(teamB, hpB, b, teamA[a], rule, persona, readRate, history, opponent);
    // Study policy: spend the largest fully useful heal before considering
    // a switch. The active takes the committed attack as a default win.
    let heal = 0;
    const gathering = !rounds && gatherChance > 0;
    if (gathering) gathered = battleRoll(opponent, 100) < gatherChance;
    if (!gathering && bag && !(oneItem && usedItem) && hpA[a] <= 20) {
      const missing = hp(teamA[a].seed, teamA[a].level) - hpA[a];
      if (missing >= 32 && bag[1] > 0) { heal = 32; bag[1]--; }
      else if (missing >= 16 && bag[0] > 0) { heal = 16; bag[0]--; }
      hpA[a] += heal;
      if (heal) usedItem = true;
    }
    const targetA = !gathering && !heal && swapA
      ? switchTarget(teamA, hpA, a, teamB[b], rule, lastB, observation, used) : -1;
    const moveA = gathering || heal || targetA >= 0 || !teamA[a].moves.length ? -1
      : chooseAttack(teamA[a], teamB[b], rule, policyA, lastB, player);
    resolveHits(teamA, teamB, hpA, hpB, a, b, targetA, targetB, moveA, moveB, rule, rounds + 1, timing);
    if (targetA >= 0) { a = targetA; switches[0]++; used = observation; }
    if (targetB >= 0) { b = targetB; switches[1]++; }
    if (moveA >= 0) {
      if (history.length === 8) history.shift();
      history.push(moveA);
    }
    if (moveB >= 0) { lastB = moveB; observation++; }
    if (!hpA[a]) a = hpA[oldA] ? oldA : firstLive(hpA);
    if (!hpB[b]) b = hpB[oldB] ? oldB : firstLive(hpB);
    rounds++;
  }
  const winner = a < 0 ? (b < 0 ? -1 : 1) : b < 0 ? 0 : -2;
  const result = {winner, rounds, switches, hpA, hpB};
  if (gatherChance) result.gathered = gathered;
  if (bag) result.bag = bag;
  return result;
}

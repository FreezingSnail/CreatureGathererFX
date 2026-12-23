import {hp} from './sweep.mjs';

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

function incomingDamage(attacker, incoming, rules) {
  let modifier = 1;
  let resisted = false;
  for (let type = 0; type < rules.chart.length; type++) {
    if (!(incoming.mask & (1 << type))) continue;
    const value = rules.chart[attacker][type];
    if (value === 2) { modifier = 1.5; break; }
    if (value === 0.5) resisted = true;
  }
  if (modifier === 1 && resisted) modifier = 0.5;
  return Math.max(1, Math.round(SWITCH_HIT * modifier));
}

/**
 * Resolve a simultaneous three-creature match. Teams are arrays of three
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
    if (targetA >= 0) activeA = targetA;
    if (targetB >= 0) activeB = targetB;
    if (targetA >= 0) switches[0]++;
    if (targetB >= 0) switches[1]++;

    if (targetA >= 0) usedA = seqB;
    if (targetB >= 0) usedB = seqA;
    if (targetA < 0) attacks[0]++;
    if (targetB < 0) attacks[1]++;

    let damageA = 0, damageB = 0;
    if (targetA >= 0 && targetB >= 0) {
      // Double switch has no attacks or damage.
    } else if (targetA >= 0) {
      damageA = incomingDamage(moveB, teamA[activeA], rule);
    } else if (targetB >= 0) {
      damageB = incomingDamage(moveA, teamB[activeB], rule);
    } else {
      damageA = rule.hits[teamA[activeA].mask][moveB][moveA];
      damageB = rule.hits[teamB[activeB].mask][moveA][moveB];
    }

    hpA[activeA] = Math.max(0, hpA[activeA] - damageA);
    hpB[activeB] = Math.max(0, hpB[activeB] - damageB);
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

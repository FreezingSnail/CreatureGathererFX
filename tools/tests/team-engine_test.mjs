import test from 'node:test';
import assert from 'node:assert/strict';
import {charts} from '../balance/run.mjs';
import {campaignDuel, duel, MAX_ROUNDS} from '../balance/team-engine.mjs';

const team = (book, move, mask = 1, seed = 0, reserveMove = move, reserveMask = mask) => [0, 1, 2].map(i => ({
  book: book + i, name: `c${book + i}`, seed,
  moves: [i === 0 ? move : reserveMove], mask: i === 0 ? mask : reserveMask,
}));

const CYCLE = [[1, 2, 0.5], [0.5, 1, 2], [2, 0.5, 1]];

function rules({power = 0, chart = CYCLE} = {}) {
  const hits = Array.from({length: 8}, (_, mask) => Array.from({length: 3}, (_, x) =>
    Array.from({length: 3}, (_, y) => mask ? power : 0)));
  return {chart, hits};
}

test('returns reproducible three-creature result with per-side action counts', () => {
  const a = team(1, 0), b = team(4, 1);
  const options = {level: 8, seed: 42, policyA: 'uniform', policyB: 'reader'};
  const first = duel(a, b, rules({power: 19}), options);
  assert.deepEqual(duel(a, b, rules({power: 19}), options), first);
  assert.ok([0, 1, -1, -2].includes(first.winner));
  assert.ok(first.rounds > 0 && first.rounds <= MAX_ROUNDS);
  assert.equal(first.switches.length, 2);
  assert.equal(first.attacks.length, 2);
  assert.ok(first.attacks[0] <= first.rounds && first.attacks[1] <= first.rounds);
});

test('stock simultaneous KOs advance in original bench order and can end as a draw', () => {
  const result = duel(team(1, 0), team(4, 1), rules({power: 100}), {
    timing: 'stock', level: 1, seed: 7, policyA: 'tier', policyB: 'tier',
  });
  assert.equal(result.winner, -1);
  assert.equal(result.rounds, 3);
  assert.deepEqual(result.switches, [0, 0]);
});

test('tactical switch requires revealed counter and records single switch attack damage', () => {
  const a = team(1, 0, 1, 8, 1, 4), b = team(4, 2, 1, 8);
  const result = duel(a, b, rules({power: 4}), {
    level: 1, seed: 3, policyA: 'uniform', policyB: 'uniform', swapA: true,
  });
  assert.ok(result.switches[0] > 0, 'A switches to a reserve that counters and resists B');
  assert.equal(result.switches[1], 0);
  assert.ok(result.attacks[0] < result.rounds, 'switching spends A action');
});

test('a last attack that fails to beat every active move does not trigger a switch', () => {
  const a = team(1, 0, 1, 8, 1, 4), b = team(4, 1, 1, 8);
  const result = duel(a, b, rules({power: 4}), {
    level: 1, seed: 3, policyA: 'uniform', policyB: 'uniform', swapA: true,
  });
  assert.equal(result.switches[0], 0);
});

test('zero-damage cycle hits bounded timeout', () => {
  const result = duel(team(1, 0), team(4, 1), rules(), {seed: 1, policyA: 'tier'});
  assert.equal(result.winner, -2);
  assert.equal(result.rounds, MAX_ROUNDS);
});

test('rejects unsupported team lengths and policies', () => {
  assert.throws(() => duel(team(1, 0).slice(0, 2), team(4, 1), rules()), /three creatures/);
  assert.throws(() => duel(team(1, 0), team(4, 1), rules(), {policyA: 'greedy'}), /Unknown policy/);
});

test('stock both promoted members can switch together without taking damage',()=>{
  const trio=team(1,0);
  trio[1].moves=[1];
  trio[2].moves=[2];
  trio[2].mask=4;
  const result=duel(trio,trio,rules({power:16}),{level:1,swapA:true,swapB:true,timing:'stock'});
  // Each slot takes two attacks. After the lead KOs the new member switches
  // once on the previous observation and cannot use that observation again.
  assert.equal(result.rounds,7);
  assert.deepEqual(result.switches,[1,1]);
  assert.deepEqual(result.attacks,[6,6]);
  assert.equal(result.winner,-1);
});

test('opponent picks against outgoing defense but hits the incoming mask',()=>{
  const a=team(1,0,2,0,1,4), b=team(4,2,1,1);
  a[2].moves=[0];
  a[2].mask=2;
  b.forEach(x=>x.moves=[2,0]);
  const r=rules();
  // Attack 2 is preferred against the outgoing member, attack 0 against
  // the reserve. On entry 2 is neutral against mask 4 but loses to move 1.
  r.hits[2][2][2]=9;
  r.hits[2][2][0]=2;
  r.hits[4][0][0]=9;
  r.hits[4][0][1]=9;
  const result=duel(a,b,r,{level:1,policyA:'tier',swapA:true});
  // 16 hits each for slots 0 and 2. Slot 1 takes 6 on entry plus three
  // nine-point hits. Choosing after the switch or using its moves takes 4.
  assert.equal(result.rounds,36);
  assert.equal(result.winner,1);
  assert.deepEqual(result.switches,[1,0]);
});

const live = charts()[0];
const member = (type, hp, moves = [type]) => ({mask: 1 << type, moves, hp, seed: 0, level: 1});

test('campaign cancels the first KO reply and gives the second round to the tied foe', () => {
  const a = [member(0, 0), member(1, 6), member(3, 6)];
  const b = [member(1, 6), member(3, 6)];
  assert.deepEqual(campaignDuel(a, b, live), {
    winner: 0, rounds: 2, switches: [0, 0], hpA: [0, 5, 6], hpB: [0, 0],
  });
  assert.equal(a[1].hp, 6);
  assert.equal(b[1].hp, 6);
});

test('wild tier picks water over fire against spirit, dealing 21 and receiving 1', () => {
  const a = [member(0, 21)], b = [member(1, undefined, [1, 3])];
  assert.deepEqual(campaignDuel(a, b, live), {
    winner: 1, rounds: 1, switches: [0, 0], hpA: [0], hpB: [31],
  });
  // Seed 2: roll(100) fires and the next byte selects the second slot.
  const opts = {persona: 'reader', readRate: 50, seed: 2};
  assert.equal(campaignDuel(a, [member(1, 7, [1, 3])], live, opts).winner, 0);
});

test('read after first reveal switches to first living counter and takes resisted switch hit', () => {
  for (const persona of ['reader', 'frequency', 'anti_repeat']) {
    const result = campaignDuel([member(1, 22)],
      [member(0, 22), member(4, 20), member(4, 20)], live, {persona, readRate: 100});
    // Water hits spirit for 21, incoming plant for 3, then deals 1 chip.
    assert.deepEqual(result, {
      winner: 1, rounds: 3, switches: [0, 1], hpA: [0], hpB: [1, 16, 20],
    });
  }
});

test('player tactical switch spends an action and a fainted incoming returns to outgoing', () => {
  const result = campaignDuel([member(0, 22), member(4, 3)], [{...member(1, 32), seed: 1}], live, {swapA: true});
  assert.deepEqual(result, {
    winner: 1, rounds: 3, switches: [1, 0], hpA: [0, 0], hpB: [30],
  });
});

test('WAIT receives default-win damage and two waits hit the study cap', () => {
  const waits = [member(0, 21, [])];
  assert.deepEqual(campaignDuel([member(1, 2)], waits, live), {
    winner: 0, rounds: 1, switches: [0, 0], hpA: [2], hpB: [0],
  });
  assert.equal(campaignDuel(waits, waits, live).winner, -2);
});

test('healing spends a turn before the enemy hit, using the largest fully useful item', () => {
  const bag = [1, 1];
  const opponent = [member(1, 6)];
  // Water trade deals 6. Default win on the item turn deals 14.
  const small = campaignDuel([member(1, 16)], opponent, live, {bag});
  assert.deepEqual(small, {
    winner: 0, rounds: 2, switches: [0, 0], hpA: [12], hpB: [0], bag: [0, 1],
  });
  const large = campaignDuel([{...member(1, 12), level: 8}], opponent, live, {bag});
  assert.deepEqual(large, {
    winner: 0, rounds: 2, switches: [0, 0], hpA: [24], hpB: [0], bag: [1, 0],
  });
  assert.deepEqual(bag, [1, 1]);
});

test('a first-turn draw can succeed before a lethal reply, without attacking', () => {
  const result=campaignDuel([member(0,10)],[member(1,20)],live,{gatherChance:100});
  assert.equal(result.gathered,true);
  assert.equal(result.winner,1);
  assert.deepEqual(result.hpB,[20]);
});

test('campaign speed uses the outgoing seed, not level or injuries, for slow switch KO', () => {
  const a = [{...member(0, 22), seed: 9, level: 24}, member(4, 3)];
  const b = [{...member(1, 32), seed: 4}];
  assert.deepEqual(campaignDuel(a, b, live, {swapA: true}), {
    winner: 0, rounds: 4, switches: [1, 0], hpA: [0, 2], hpB: [0],
  });
});

test('fastWin skips the weak reply even when the foe survives, stock and ordered differ at KO', () => {
  const a = [member(1, 12)], b = [{...member(3, 22), seed: 1}];
  for (const [timing, remaining] of [['stock', 10], ['ordered', 11], ['fastWin', 12]]) {
    const result = campaignDuel(a, b, live, {timing});
    assert.deepEqual(result.hpA, [remaining]);
    assert.equal(result.rounds, 2);
  }
});

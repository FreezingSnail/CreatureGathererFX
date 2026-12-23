import test from 'node:test';
import assert from 'node:assert/strict';
import {duel, MAX_ROUNDS} from '../balance/team-engine.mjs';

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

test('simultaneous KOs advance in original bench order and can end as a draw', () => {
  const result = duel(team(1, 0), team(4, 1), rules({power: 100}), {
    level: 1, seed: 7, policyA: 'tier', policyB: 'tier',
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

test('both promoted members can switch together without taking damage',()=>{
  const trio=team(1,0);
  trio[1].moves=[1];
  trio[2].moves=[2];
  trio[2].mask=4;
  const result=duel(trio,trio,rules({power:16}),{level:1,swapA:true,swapB:true});
  // Each slot takes two attacks. After the lead KOs the new member switches
  // once on the previous observation and cannot use that observation again.
  assert.equal(result.rounds,7);
  assert.deepEqual(result.switches,[1,1]);
  assert.deepEqual(result.attacks,[6,6]);
  assert.equal(result.winner,-1);
});

test('opponent picks against outgoing defense but hits the incoming mask',()=>{
  const a=team(1,0,2,0,1,4), b=team(4,2);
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

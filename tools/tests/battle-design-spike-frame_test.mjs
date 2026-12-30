// Run: node --test tools/tests/battle-design-spike-frame_test.mjs
// Renders the duel mock (mock/index.html browser boot path) headlessly.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createRequire } from 'node:module';
import { createHarness } from '../battle-design-spike-frame.mjs';

const require = createRequire(import.meta.url);
const mock = require('../../mock/battle-mock.js');

const hash = (frame) => {
  let value = 2166136261;
  for (const pixel of frame) { value ^= pixel; value = Math.imul(value, 16777619); }
  return value >>> 0;
};

test('setup scene draws sprites, names and rows without errors', () => {
  const harness = createHarness();
  harness.advances(2);
  assert.ok(harness.whitePixels() > 200, 'setup has content');
  assert.ok(harness.spritePixels() > 200, 'both 48x48 sprites drawn');
});

test('duel mode reveals picks and resolves a round', () => {
  const harness = createHarness({ search: '?seed=7' });
  harness.advances(2);
  harness.press('z'); // A FIGHT
  harness.advances(2);
  const choice = hash(harness.frame);
  assert.ok(harness.spritePixels() > 200, 'battle keeps sprites visible');
  harness.press('z'); // pick the first attack type
  harness.advances(2);
  const reveal = hash(harness.frame);
  assert.notEqual(reveal, choice, 'footer swaps to reveal');
  harness.advances(10, 100); // reveal 550 ms + result paints
  assert.notEqual(hash(harness.frame), reveal, 'result frame differs');
});

test('variant windows honor the seed query', () => {
  const harness = createHarness({ duel: 'wheel', scoring: 'bonus', search: '?seed=4242' });
  harness.advances(2);
  const state = harness.state();
  assert.equal(state.seed, 4242);
  assert.equal(state.duel.kind, 'wheel');
  assert.equal(state.duel.scoring, 'bonus');
  harness.press('z');
  harness.advances(2);
  assert.equal(state.scene, 'battle');
  assert.ok(harness.spritePixels() > 200, 'duel battle renders');
});

test('pure RPS window boots with flat scoring from its body attribute', () => {
  const harness = createHarness({ duel: 'wheel', scoring: 'flat' });
  harness.advances(2);
  const state = harness.state();
  assert.equal(state.duel.kind, 'wheel');
  assert.equal(state.duel.scoring, 'flat');
  harness.press('z');
  harness.advances(2);
  assert.equal(state.scene, 'battle');
  harness.press('z');
  harness.advances(8, 100);
  const lines = harness.state().duelState.lines[0];
  assert.ok(/RPS (WIN|LOSE)|TRADE/.test(lines), lines);
});

test('bonus window boots with bonus scoring and draws type badges', () => {
  const harness = createHarness({ duel: 'wheel', scoring: 'bonus' });
  harness.advances(2);
  const state = harness.state();
  assert.equal(state.duel.scoring, 'bonus');
  harness.press('z');
  harness.advances(2);
  assert.equal(state.scene, 'battle');
  let badgePixels = 0;
  for (let y = 37; y < 47; y++) {
    for (let x = 0; x < 22; x++) badgePixels += harness.frame[y * 128 + x];
    for (let x = 106; x < 128; x++) badgePixels += harness.frame[y * 128 + x];
  }
  assert.ok(badgePixels > 20, `type badges painted (${badgePixels} pixels)`);
});

test('type table can be chosen from the query and from the in-window selector', () => {
  // Launcher passes ?matrix=N; the duel boots with that table.
  const harness = createHarness({ duel: 'wheel', scoring: 'bonus', search: '?seed=77&matrix=5' });
  harness.advances(2);
  assert.equal(harness.state().duel.matrixId, '5');
  // In-window selector switches the live table and resets to setup.
  harness.setControl('duel-matrix', '4');
  assert.equal(harness.state().duel.matrixId, '4');
  assert.equal(harness.state().scene, 'setup');
  // Invalid query values are ignored (falls back to the demo default 5).
  const fallback = createHarness({ duel: 'wheel', search: '?matrix=99' });
  fallback.advances(2);
  assert.equal(fallback.state().duel.matrixId, '5');
  // The demo default with no query at all is also 5.
  const defaulted = createHarness({ duel: 'wheel' });
  defaulted.advances(2);
  assert.equal(defaulted.state().duel.matrixId, '5');
  // Battle starts fine on the folded table.
  harness.press('z');
  harness.advances(2);
  assert.equal(harness.state().scene, 'battle');
});

test('stance duel boots from its dataset and resolves a round', () => {
  const harness = createHarness({ duel: 'stances', search: '?seed=12' });
  harness.advances(2);
  assert.equal(harness.state().duel.kind, 'stances');
  harness.press('z');
  harness.advances(2);
  assert.equal(harness.state().scene, 'battle');
  harness.press('z');
  harness.advances(8, 100);
  assert.ok(harness.state().duelState.lines[0].length > 0, 'stance round resolved');
});

test('sample team selects drive the duel party with retyped members', () => {
  const harness = createHarness({ duel: 'wheel', scoring: 'bonus', search: '?seed=99' });
  harness.advances(2);
  harness.setControl('duel-matrix', '5');
  harness.setControl('team-you', 'balanced');
  harness.setControl('team-foe', 'anchors');
  const state = harness.state();
  assert.equal(state.duel.matrixId, '5');
  assert.equal(state.duel.presetYou, 'balanced');
  assert.equal(state.duel.presetFoe, 'anchors');
  harness.press('z');
  harness.advances(2);
  assert.equal(state.scene, 'battle');
  assert.equal(state.duelState.partyTypes[0].join('/'), 'water/earth/plant');
  assert.equal(state.duelState.partyTypes[1].join('/'), 'water/water/earth');
  assert.ok(state.duelState.hp[0].length === 3 && state.duelState.hp[1].length === 3);
});

test('timing comparison restarts the same teams and separates two visible impacts', () => {
  const harness = createHarness({ duel: 'wheel', scoring: 'bonus', search: '?seed=4242' });
  harness.advances(2);
  harness.setControl('team-you', 'balanced');
  harness.setControl('team-foe', 'trap');
  const state = harness.state();
  const tickMs = 1000 / 52;
  const copyHp = (rows) => Array.from(rows, (row) => Array.from(row));
  let teams = null;
  const comparisons = {};

  for (const timing of ['stock', 'fastWin', 'ordered']) {
    harness.setControl('duel-timing', timing);
    assert.equal(state.duel.timing, timing);
    assert.equal(state.duelState.phase, 'choice');
    const teamKey = JSON.stringify(state.duelState.partyIndex);
    if (teams === null) teams = teamKey;
    assert.equal(teamKey, teams, `${timing} restarts the same teams`);
    const startingHp = copyHp(state.duelState.hp);

    harness.press('z');
    harness.advance(0);
    assert.equal(state.duelState.phase, 'reveal', `${timing} starts reveal`);
    assert.ok(Math.abs(state.duelState.timer - 2 * tickMs) < 1e-6,
      `${timing} reveal opens for two ticks`);
    harness.advance(tickMs);
    assert.equal(state.duelState.phase, 'reveal', `${timing} keeps the first reveal tick`);
    assert.ok(Math.abs(state.duelState.timer - tickMs) < 1e-6,
      `${timing} has one reveal tick left`);
    harness.advance(tickMs);
    assert.equal(state.duelState.phase, 'result', `${timing} resolves after two reveal ticks`);
    assert.ok(Math.abs(state.duelState.timer - 68 * tickMs) < 1e-6,
      `${timing} result lasts 16 + 16 + 36 ticks`);

    const visibleHp = () => copyHp(mock.impactFrame(state).duelState.hp);
    assert.deepEqual(visibleHp(), startingHp, `${timing} starts both impacts at original HP`);
    const impact = state.duelState.impact;
    assert.equal(state.duelState.first, 0, `${timing} fixture gives player first move`);
    assert.equal(mock.duelValue(state, impact.moves[0], impact.moves[1]), 2,
      `${timing} fixture is a player type win`);
    assert.equal(impact.canceled, timing === 'fastWin', `${timing} reply behavior`);

    harness.advances(16, tickMs);
    assert.equal(state.duelState.phase, 'result', `${timing} keeps result after first impact`);
    assert.ok(Math.abs(state.duelState.timer - 52 * tickMs) < 1e-5,
      `${timing} has completed its first 16 ticks`);
    const at16 = visibleHp();
    if (timing === 'stock') {
      assert.deepEqual(at16, copyHp(state.duelState.hp),
        'stock applies both impacts during the first 16 ticks');
    } else {
      const firstImpactHp = startingHp.map((row) => Array.from(row));
      firstImpactHp[1][impact.slots[1]] -= impact.damage[1];
      assert.deepEqual(at16, firstImpactHp,
        `${timing} shows only the faster player's first impact after 16 ticks`);
    }

    harness.advances(16, tickMs);
    assert.equal(state.duelState.phase, 'result', `${timing} keeps result after second impact`);
    assert.ok(Math.abs(state.duelState.timer - 36 * tickMs) < 1e-5,
      `${timing} begins its 36 tick result dwell`);
    const finalHp = copyHp(state.duelState.hp);
    assert.deepEqual(visibleHp(), finalHp, `${timing} finishes both impact HP changes`);
    comparisons[timing] = { at16, finalHp };

    harness.advances(35, tickMs);
    assert.equal(state.duelState.phase, 'result', `${timing} keeps the final dwell tick`);
    harness.advance(tickMs);
    assert.equal(state.duelState.phase, 'choice', `${timing} completes its 36 tick dwell`);
  }

  assert.notDeepEqual(comparisons.stock.at16, comparisons.ordered.at16,
    'simultaneous and ordered comparisons show different HP after 16 ticks');
  assert.notDeepEqual(comparisons.fastWin.finalHp, comparisons.ordered.finalHp,
    'fastWin cancels the winning faster side reply');
});

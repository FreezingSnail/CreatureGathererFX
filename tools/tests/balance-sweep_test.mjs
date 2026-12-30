import test from 'node:test';
import assert from 'node:assert/strict';
import {loadMock} from '../battle-duel-spike.mjs';
import {charts, roster} from '../balance/run.mjs';
import {hp, matchup, sweep} from '../balance/sweep.mjs';

const settings = {level:16,trials:32,seed:42,policy:'reader'};
const [current, a, b] = charts();
const water = {book:1, mask:2, moves:[1], seed:8};
const fire = {book:2, mask:8, moves:[3], seed:8};

test('lookup uses advantage first, preserves mock fixtures and flips exactly two edges',()=>{
  const mock = loadMock();
  const before = JSON.stringify([mock.DATA.creatures,mock.MATRIX_DATA]);
  charts();
  assert.equal(JSON.stringify([mock.DATA.creatures,mock.MATRIX_DATA]),before);
  assert.equal(current.hits[8|16][1][3],21);
  assert.equal(current.hits[2][3][1],1);
  for (const rule of [a,b]) {
    assert.ok(rule.chart.every(row=>row.filter(x=>x===2).length===2));
    assert.equal(rule.chart.flat().filter((v,i)=>v!==current.chart.flat()[i]).length,4);
  }
});

test('tied round 14 goes to B, stock can draw and changing the chart reverses the winner',()=>{
  assert.equal(hp(8,16),82);
  assert.equal(hp(16,24),142);
  assert.deepEqual(matchup(water,fire,current,settings),{wins:32,losses:0,draws:0,rounds:128});
  assert.equal(matchup(water,fire,b,settings).losses,32);
  assert.equal(matchup(water,{...water,book:2},current,settings).losses,32);
  assert.equal(matchup(water,{...water,book:2},current,{...settings,timing:'stock'}).draws,32);
});

test('same stream per pair, even after roster reorder or filtering',()=>{
  const pool = roster().slice(0,10);
  for(const policy of ['reader','tier','uniform']){
    const opts = {...settings, policy};
    const result = sweep(pool,current,opts);
    assert.equal(result.games,45*32);
    assert.deepEqual(result,sweep([...pool].reverse(),current,opts));
    assert.deepEqual(result.rows[0].pairs[2],sweep(pool.slice(0,2),current,opts).rows[0].pairs[2]);
    for(const row of result.rows) {
      assert.equal(row.wins+row.draws+row.losses,9*32);
      for(const other of result.rows.filter(x=>x!==row))
        assert.equal(row.pairs[other.book].wins,other.pairs[row.book].losses);
    }
  }
});

test('clone sweeps alternate tie priority without changing fixed-side comparisons', () => {
  const clone = {...water, book: 20};
  for (const timing of ['ordered', 'fastWin', 'stock']) {
    const opts = {...settings, timing};
    const result = sweep([clone, water], current, opts);
    const pair = result.rows[0].pairs[20];
    assert.deepEqual(result, sweep([water, clone], current, opts));
    assert.equal(result.rows[0].score, 50);
    assert.equal(pair.wins, timing === 'stock' ? 0 : 16);
    assert.equal(pair.losses, pair.wins);
    assert.equal(pair.draws, timing === 'stock' ? 32 : 0);
    assert.equal(matchup(water, clone, current, opts).wins, 0);
  }
  const odd = sweep([water, clone], current, {...settings, trials: 5});
  assert.deepEqual(odd.rows[0].pairs[20], {wins: 2, losses: 3, draws: 0, rounds: 70});
});

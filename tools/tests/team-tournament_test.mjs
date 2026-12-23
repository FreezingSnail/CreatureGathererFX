import test from 'node:test';
import assert from 'node:assert/strict';
import {charts,roster} from '../balance/run.mjs';
import {combinations,tournament,restrict} from '../balance/teams.mjs';

const pool=roster().slice(0,8);
const rule=charts()[0];
const options={level:16,seed:42,screen:12,holdout:24,keep:10,pairs:100};

test('all unordered trios exactly once',()=>{
  const teams=combinations(Array.from({length:78},(_,i)=>i));
  assert.equal(teams.length,76076);
  assert.equal(new Set(teams.map(t=>t.join(','))).size,teams.length);
  assert.ok(teams.every(([a,b,c])=>a<b&&b<c));
});

test('deterministic screening, fresh scores, mirrored policy pairs and counts',()=>{
  const a=tournament(pool,rule,options);
  assert.deepEqual(a,tournament(pool,rule,options));
  assert.equal(a.screen.count,56);
  assert.equal(a.finalists.length,10);
  assert.equal(a.reference.count,10);
  assert.equal(a.species.reduce((n,s)=>n+s.uses,0),a.threshold*3);
  const peers=a.finalists.filter(t=>t.peer);
  assert.equal(peers.length,a.threshold);
  assert.ok(peers.every(t=>t.peer.games===36*(a.threshold-1)));
  assert.equal(peers.reduce((n,t)=>n+t.peer.wins-t.peer.losses,0),0);
  for(const t of a.finalists){
    assert.equal(t.wins+t.losses+t.draws+t.timeouts,24);
    assert.ok(a.rankings.slice(0,10).some(r=>r.slice(0,3).join()===t.books.join()));
  }
  for(const t of a.experiments)assert.equal(t.games,200);
  assert.ok(a.experiments.at(-1).decisive>0);
  assert.equal(a.experiments.at(-1).switches,0);
});

test('move cap preserves roster and only removes available attacks',()=>{
  const before=structuredClone(pool);
  const changed=restrict(pool,1,1);
  assert.deepEqual(pool,before);
  assert.ok(changed.every((a,i)=>a.moves.length===1&&pool[i].moves.includes(a.moves[0])));
  assert.deepEqual(restrict(pool,5,42),before);
});

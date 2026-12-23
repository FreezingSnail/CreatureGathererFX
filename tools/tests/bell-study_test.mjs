import test from 'node:test';
import assert from 'node:assert/strict';
import {summarizeCapture,pairedRates,playerBellVariant} from '../balance/bell-study.mjs';

test('summarizes Bell presence, lead share, win association and modal party',()=>{
  const rows=[
    {leg:0,team:[{original:9},{original:1},{original:2}],win:true},
    {leg:0,team:[{original:1},{original:9},{original:2}],win:false},
    {leg:1,team:[{original:3},{original:4},{original:5}],win:true},
    {leg:1,team:[{original:3},{original:4},{original:5}],win:false},
  ];
  const s=summarizeCapture(rows,2);
  assert.equal(s.overall.presentPct,50);
  assert.equal(s.overall.leadPct,25);
  assert.equal(s.overall.presentWinPct,50);
  assert.equal(s.overall.absentWinPct,50);
  assert.deepEqual(s.legs[1].modal,['3,4,5',2]);
});

test('computes paired per-captain rates and changed outcome share',()=>{
  const a=[{leg:0,win:false},{leg:0,win:true},{leg:1,win:false},{leg:1,win:false}];
  const b=[{leg:0,win:true},{leg:0,win:true},{leg:1,win:false},{leg:1,win:true}];
  const rows=pairedRates(a,b,2);
  assert.equal(rows[0].baselinePct,50);
  assert.equal(rows[0].treatmentPct,100);
  assert.equal(rows[0].changedPct,50);
  assert.equal(rows[1].deltaPct,50);
  assert.throws(()=>pairedRates(a.slice(1),b,2),/same length/);
});

test('Bell rescue changes affect player draws only and preserve authored Bell rows',()=>{
  const source={
    roster:Array.from({length:10},(_,id)=>({name:`S${id}`,seed:id===9?13:5,moves:id===9?[0,3,4]:[1]})),
    legs:[{name:'Trail',captain:[{id:9,level:6,moves:[0]}],offers:[],wild:[]}],
    wildByBase:{0:[]},learn:{9:[[4,1]]},draw:()=>({chance:100,offers:[{id:9,level:3},{id:1,level:3}] }),
  };
  const original={...source.roster[9],moves:[...source.roster[9].moves]};
  const moves=playerBellVariant(source,'one-move');
  assert.deepEqual(source.roster[9],original);
  assert.deepEqual(moves.legs[0].captain[0],source.legs[0].captain[0]);
  assert.deepEqual(moves.draw(0,0).offers.map(x=>x.id),[128,1]);
  assert.deepEqual(moves.roster[128].moves,[0]);
  assert.equal(moves.learn[128].length,0);
  const hp=playerBellVariant(source,'lower-hp');
  assert.equal(hp.roster[128].seed,8);
  assert.equal(source.roster[9].seed,13);
  const absent=playerBellVariant(source,'no-bell');
  assert.deepEqual(absent.draw(0,0).offers.map(x=>x.id),[1]);
});

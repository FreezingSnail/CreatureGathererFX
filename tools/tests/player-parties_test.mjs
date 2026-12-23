import test from 'node:test';
import assert from 'node:assert/strict';
import {summarize} from '../balance/player-parties.mjs';

const data={
  roster:[0,1,2,3].map(id=>({name:`Species${id}`})),
  legs:[{name:'Trail Captain'},{name:'Shellstone Captain'}],
};
const member=(original,id,origin,slot,level)=>({original,id,origin,slot,level});

test('summarizes ordered party signatures, original recruits, levels and acquisition origins',()=>{
  const snapshots=[
    {leg:0,team:[member(0,0,0,0,6),member(1,1,0,1,5),member(2,2,0,2,4)]},
    {leg:1,team:[member(0,0,0,0,7),member(1,1,0,1,6),member(2,3,1,2,5)]},
    {leg:1,team:[member(0,0,0,0,9),member(1,1,0,1,7),member(2,3,1,2,6)]},
  ];
  const result=summarize(data,snapshots);
  assert.equal(result.samples,3);
  assert.equal(result.outsideCount,2);
  assert.equal(result.outsidePercent,200/3);
  assert.equal(result.legs[0].outsidePercent,0);
  assert.equal(result.legs[1].top.share,100);
  assert.equal(result.legs[1].top.members[2].meanLevel,5.5);
  assert.equal(result.species.find(x=>x.name==='Species2').count,3);
  assert.equal(result.regions.Starter.count,3);
  assert.equal(result.regions['Trail Captain'].count,4);
  assert.equal(result.regions['Shellstone Captain'].count,2);
});

test('uses actual selected member counts as share denominators for short parties',()=>{
  const result=summarize(data,[
    {leg:0,team:[member(0,0,0,0,3),member(1,1,0,1,3)]},
    {leg:0,team:[member(0,0,0,0,4),member(1,1,0,1,4),member(2,2,0,2,4)]},
  ]);
  assert.equal(result.legs[0].members,5);
  assert.equal(result.regions.Starter.percent,40);
  assert.equal(result.legs[0].species.find(x=>x.name==='Species0').percent,40);
  assert.equal(result.legs[0].regions['Trail Captain'].percent,60);
});

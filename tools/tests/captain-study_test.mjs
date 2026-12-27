import test from 'node:test'
import assert from 'node:assert/strict'
import {campaignData} from '../balance/campaign-data.mjs'
import {simulate} from '../balance/campaign.mjs'
import {evaluate,originalSingleTeams,proposed} from '../balance/captain-study.mjs'

test('live captain trios use the Orchard species and levels in battle order',()=>{
  assert.deepEqual(campaignData().legs.map(l=>l.captain.map(m=>[m.id,m.level])),[
    [[10,4],[9,6],[1,8]], [[43,8],[41,10],[8,13]],
    [[9,10],[39,12],[33,15]], [[35,12],[38,14],[61,17]],
    [[55,14],[54,16],[24,19]], [[49,18],[52,19],[50,21]],
    [[58,21],[62,22],[47,23]],
  ])
})

test('packed club members precede their regional captain in difficulty',()=>{
  const {legs}=campaignData()
  assert.deepEqual(legs.map(l=>l.members.map(m=>m.name)),[
    ['Pip'],['Neri'],['May','Reed'],['Fern'],['Luz','Volt'],['Iris','Joss'],['Marl','Opal']
  ])
  for(const {captain,members} of legs)for(const {id,team} of members){
    assert.ok(id>=97&&id<108,'club rows keep the existing trainers in place')
    assert.equal(team.length,id===97?1:2)
    assert.ok(team.every(m=>m.moves.length&&m.level>0&&m.level<captain.at(-1).level))
  }
})

test('historical trio proposal keeps the original ace last and never reuses a partner',()=>{
  const base=originalSingleTeams(),plan=proposed()
  const partners=new Set()
  assert.equal(plan.legs.length,7)
  for(const [i,leg] of plan.legs.entries()){
    const {captain}=leg
    assert.equal(captain.length,3)
    assert.equal(new Set(captain.map(c=>c.id)).size,3)
    const original=base.legs[i].captain.at(-1)
    assert.equal(captain[2].id,original.id)
    assert.equal(captain[2].level,original.level)
    assert.deepEqual(captain[2].moves,i?original.moves:[0,2])
    for(const m of captain)assert.equal(m.mask??plan.roster[m.id].mask,plan.roster[m.id].mask)
    for(const [k,m] of captain.slice(0,2).entries()){
      assert.ok(m.level>0 && m.level<=captain[k+1].level)
      assert.ok(m.moves.length && m.moves.every(move=>plan.roster[m.id].moves.includes(move)))
      partners.add(m.id)
    }
  }
  assert.equal(partners.size,14)
})

test('validation runs complete campaigns on paired seed ranges',()=>{
  const runs=12,offset=8000
  const [rested,carry]=evaluate(runs,offset)
  assert.deepEqual(rested,simulate(proposed(),runs,{gather:true,interval:1,offset}))
  assert.deepEqual(carry,simulate(proposed(),runs,{gather:true,interval:3,items:true,oneItem:true,offset}))
})

test('comparison baseline preserves the seven original single-member captains',()=>{
  const source=campaignData(),baseline=originalSingleTeams(source)
  assert.deepEqual(baseline.legs.map(l=>l.captain.length),Array(7).fill(1))
  assert.deepEqual(baseline.legs.map(l=>[l.captain[0].id,l.captain[0].level]),[
    [31,8],[8,10],[4,12],[29,14],[24,16],[30,18],[5,20],
  ])
  assert.deepEqual(baseline.legs[1].captain[0].moves,[1,3])
})

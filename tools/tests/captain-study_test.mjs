import test from 'node:test'
import assert from 'node:assert/strict'
import {campaignData} from '../balance/campaign-data.mjs'
import {simulate} from '../balance/campaign.mjs'
import {evaluate,originalSingleTeams,proposed} from '../balance/captain-study.mjs'

test('seven local trios keep the original ace last and never reuse a partner',()=>{
  const base=campaignData(),plan=proposed()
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
      assert.ok(leg.wild.some(w=>w.id===m.id))
      assert.ok(m.level>0 && m.level<=captain[k+1].level)
      assert.ok(m.moves.length && m.moves.every(move=>plan.roster[m.id].moves.includes(move)))
      partners.add(m.id)
    }
  }
  assert.equal(partners.size,14)
  const packed=rows=>rows.map(l=>l.captain.map(({id,level,moves})=>({id,level,moves})))
  assert.deepEqual(packed(plan.legs),packed(base.legs))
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

import test from 'node:test'
import assert from 'node:assert/strict'
import {proposed} from '../balance/captain-study.mjs'
import {candidates,checks,snapshots,original} from '../balance/huskfield-study.mjs'

const data=proposed()
test('native grid covers distinct legal trios with fixed ScatterCrab ace',()=>{
  const rows=[...candidates(),...candidates(true)]
  assert.equal(candidates().length,9)
  assert.equal(new Set(rows.map(t=>JSON.stringify(t.map(m=>[m.id,m.moves])))).size,225)
  for(const team of rows){
    assert.deepEqual(team.map(m=>m.level),[10,12,12])
    assert.equal(team[2].id,4)
    assert.equal(new Set(team.map(m=>m.id)).size,3)
    for(const m of team.slice(0,2))assert.ok(data.legs[2].wild.some(w=>w.id===m.id))
    for(const m of team)assert.ok(m.moves.length&&m.moves.every(t=>data.roster[m.id].moves.includes(t)))
  }
})

test('BorerBit defense and actual damage distinguish Earth trades, Plant chip and Water coverage',()=>{
  const {rule:{hits},roster}=data
  assert.deepEqual(roster[89].moves,[2])
  assert.equal(roster[89].mask,6)
  assert.deepEqual(original.map(m=>hits[m.mask][2][2]),[6,9,6])
  assert.equal(hits[6][2][2],3)
  assert.equal(hits[6][3][2],1)
  assert.equal(hits[6][4][2],3)
  assert.equal(hits[6][1][2],21)
  assert.equal(hits[4][2][1],2)
  assert.equal(hits[16][2][4],21)
  assert.equal(hits[4][2][3],14)
})

test('coverage keeps defenses and ace while paired routes share the captain seed',()=>{
  const team=checks.at(-1)[1]
  assert.deepEqual(team.map(m=>[m.id,m.level,m.moves]),[[12,12,[4]],[14,8,[1]],[4,12,[3]]])
  for(const m of team)assert.equal(m.mask,data.roster[m.id].mask)
  const samples=[false,true].map(reserve=>snapshots(20,130000,{id:89,level:3},reserve))
  assert.deepEqual(...samples.map(xs=>xs.map(r=>r.options.seed)))
  for(const [i,rows] of samples.entries())for(const {team} of rows){
    assert.equal(team[0].id,89)
    assert.equal(team[0].slot,i?2:0)
  }
})

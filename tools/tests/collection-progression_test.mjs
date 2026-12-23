import assert from 'node:assert/strict'
import test from 'node:test'
import {collectionStudy,profiles,rewards,scaledXP} from '../balance/collection.mjs'
import {readRecruits} from '../balance/recruits.mjs'

const recruits=readRecruits()
const data={
  recruits,
  bands:[[5,5]],
  journey:Array.from({length:7},()=>({boss:{base:0,peak:8},rolls:[]}))
}
const options={...profiles[1],ko:0,wins:[1,1],reward:rewards.flat}
const run=overrides=>collectionStudy(data,{...options,...overrides},1).sample

test('survivors each receive the entire wild award and storage holds XP',()=>{
  const sample=run({counts:[4,4,4,4,4,4,4]})
  assert.deepEqual(sample[0].map(m=>m.xp),[67,67,67,27])
  assert.deepEqual(sample[6].map(m=>m.xp),[307,307,307,27])
  const rotated=run({counts:[4,4,4,4,4,4,4],policy:'rotate'})
  assert.equal(rotated[1][3].xp,67)
  assert.equal(rotated[1].reduce((sum,m)=>sum+m.xp,0),4*27+6*40)
})

test('one KO misses the wild award, and captain XP only affects later arrivals',()=>{
  const ko=run({ko:1})
  assert.equal(ko[0].filter(m=>m.xp===27).length,1)
  const sample=run({trainerRate:3})
  assert.equal(sample[0][0].xp,67)
  assert.equal(sample[1][0].xp,107+3*8*8)
})

test('starter evolves at 8 and 16, retains XP and stops at 24',()=>{
  const sample=run({wins:[12,12]})
  const start=sample[0][0].original
  assert.equal(sample[0][0].id,start)
  assert.equal(sample[1][0].id,recruits.edges[start].to)
  const end=run({wins:[50,50]})[6][0]
  assert.equal(end.id,recruits.edges[recruits.edges[start].to].to)
  assert.equal(end.xp,13824)
  assert.equal(end.lv,24)
})

test('persistent profiles replay deterministically and keep the starter when anchored',()=>{
  for(const p of profiles){
    const sample=run({...p,policy:'anchor'})
    assert.deepEqual(sample,run({...p,policy:'anchor'}))
    assert.deepEqual(sample.map(row=>row.length),p.counts)
    assert.ok(sample.every(row=>row[0].paid>=p.wins[0]))
    for(const row of sample)for(const m of row){
      if(m.source==='Station')assert.equal(m.start,recruits.level)
      if(m.source==='Fishing'||m.source==='Fossil'){
        const offer=recruits.offers.flat().find(o=>o.source===m.source&&o.id===m.original&&o.lo<=m.start&&m.start<=o.hi)
        assert.ok(offer)
      }
    }
  }
})

test('scaled rewards taper per member and use mainland progression in dungeons',()=>{
  assert.deepEqual([19,20,21,22].map(l=>scaledXP(16,l,16)),[768,384,192,0])
  assert.equal(scaledXP(19,20,16),513)
  assert.equal(scaledXP(19,20),1026)
  assert.equal(scaledXP(5,20,16),0)
  assert.equal(scaledXP(16,3,16),37)
  assert.equal(scaledXP(24,24),0)
  for(let l=1;l<24;l++){
    let last=0
    for(let f=1;f<=24;f++){
      const gain=scaledXP(f,l,16)
      assert.ok(Number.isInteger(gain) && gain>=last && gain<=(l+1)**3-l**3)
      last=gain
    }
  }
})

test('firmware and atlas agree for every member, wild level and campaign stage', async t=>{
  const {execFileSync}=await import('node:child_process')
  const {mkdtempSync,rmSync}=await import('node:fs')
  const {tmpdir}=await import('node:os')
  const {fileURLToPath}=await import('node:url')
  const dir=mkdtempSync(tmpdir()+'/cgfx-xp-')
  t.after(()=>rmSync(dir,{recursive:true,force:true}))
  const exe=dir+'/xp'
  const stages=[5,6,8,10,12,14,16,24]
  execFileSync(process.env.CXX||'c++',['-std=c++11','-I',fileURLToPath(new URL('../../src',import.meta.url)),'-x','c++','-','-o',exe],{input:`
#include "creature/LevelCurve.hpp"
#include <stdio.h>
int main(){
  const uint8_t stages[]={${stages.join(',')}};
  for(auto ref:stages)for(int l=1;l<=LEVEL_MAX;l++)for(int f=1;f<=LEVEL_MAX;f++){
    const auto gain=scaledWildXpGain(f,l,ref);
    const auto start=levelExpThreshold(l);
    printf("%u\\n",unsigned(clampLevelExp(start+gain)-start));
  }
}
`})
  const gains=execFileSync(exe,{encoding:'utf8'}).trim().split('\n').map(Number)
  let i=0
  for(const ref of stages)for(let l=1;l<=24;l++)for(let f=1;f<=24;f++)
    assert.equal(gains[i++],scaledXP(f,l,ref),`foe ${f}, member ${l}, reference ${ref}`)
  assert.equal(gains.length,i)
})

test('the default campaign reward stops weak farming and resumes in stronger regions',()=>{
  const study={...data,bands:[[5,5],[16,16]],journey:[
    data.journey[0],{boss:{base:1,peak:20},rolls:[]}
  ]}
  const [trail,fossil]=collectionStudy(study,{...profiles[1],ko:0,wins:[80,80]},1).sample
  assert.deepEqual(trail.map(m=>m.lv),[11,11,11])
  assert.deepEqual(fossil.map(m=>m.lv),[22,22,22])
})

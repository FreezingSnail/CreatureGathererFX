import test from 'node:test';
import assert from 'node:assert/strict';
import {campaignData} from '../balance/campaign-data.mjs';
import {journey} from '../balance/campaign-routes.mjs';
import {award, cases, simulate} from '../balance/campaign.mjs';
import {hp} from '../balance/sweep.mjs';
import {execFileSync} from 'node:child_process';
import {mkdtempSync, rmSync, readFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {fileURLToPath} from 'node:url';

test('campaign data joins authored roster, firmware rules, route and recruit tables', () => {
  const data = campaignData();
  assert.ok(data.roster.length > 100);
  assert.equal(data.roster[0].book, 1);
  assert.ok(data.rule.chart.length > 0 && data.rule.hits);
  assert.equal(data.legs.length, 7);
  assert.deepEqual(data.legs.map(leg => leg.mainland), [5, 6, 8, 10, 12, 14, 16]);
  for (const leg of data.legs) {
    assert.equal(leg.captain.length, 3);
    assert.ok(leg.captain.every(m => Number.isInteger(m.id) && m.level > 0));
    assert.ok(leg.wild.length > 0 && leg.wild.every(w => w.weight > 0));
    assert.ok(leg.offers.length > 0 && leg.offers.every(o => Number.isInteger(o.id) && o.level > 0));
    assert.ok(Number.isFinite(leg.natural) && leg.natural >= 0);
    assert.ok(['random', 'reader', 'frequency', 'anti_repeat'].includes(leg.persona));
    assert.ok(leg.readRate >= 0 && leg.readRate <= 75);
  }
  assert.equal(data.starter.length, 3);
  for (const [source, edge] of Object.entries(data.edges)) {
    assert.ok(Number(source) >= 0 && Number.isInteger(edge.target));
    assert.ok(edge.level > 0);
  }
  assert.ok(data.wildByBase[5]);
});


test('use the authored trainer kit even when the species default differs', () => {
  const data=campaignData();
  assert.deepEqual(data.legs.map(l=>l.captain.length),Array(7).fill(3));
  const boss=data.legs[1].captain[2];
  assert.deepEqual(boss.moves,[0]);
  assert.notDeepEqual(boss.moves,data.roster[boss.id].moves);
  const raw=readFileSync(new URL('../../fxdata/generated/raw_map.bin',import.meta.url));
  const rolls=journey.map(({paths})=>paths.reduce((n,path)=>n+path.slice(1).filter(([x,y])=>
    raw.readUInt16LE(2*(x+256*y)) & (16<<10)).length,0));
  assert.deepEqual(rolls,[8,17,15,42,17,2,24]);
  assert.deepEqual(data.legs.map(l=>Math.round(l.natural*10)),rolls);
  assert.equal(data.draw(0,0).chance,75);
});

test('compiled duel damage matches all 375 attack pairs and defenses',t=>{
  const dir=mkdtempSync(tmpdir()+'/campaign-');
  t.after(()=>rmSync(dir,{recursive:true,force:true}));
  const exe=dir+'/damage';
  execFileSync(process.env.CXX||'c++',['-std=c++17','-I',fileURLToPath(new URL('../../src',import.meta.url)),'-x','c++','-','-o',exe],{input:`
#include "engine/battle/DuelKernel.hpp"
#include <stdio.h>
int main(){
  using namespace duel;
  for(int mask=1;mask<32;mask++){
    uint8_t types[5],n=0;
    for(int i=0;i<5;i++)if(mask&(1<<i))types[n++]=i;
    if(n>2)continue;
    for(int a=0;a<5;a++)for(int b=0;b<5;b++){
      auto rel=relation(a,b);
      auto base=rel==REL_WIN?DMG_WIN:rel==REL_LOSE?DMG_CHIP:DMG_TRADE;
      printf("%d ",scaleDamage(base,creatureModifier(a,types,n)));
    }
  }
}`});
  const {rule}=campaignData();
  const expected=[];
  for(let mask=1;mask<32;mask++)if(mask.toString(2).split('1').length<=3)
    expected.push(...rule.hits[mask].flat());
  assert.equal(expected.length,375);
  assert.deepEqual(execFileSync(exe,{encoding:'utf8'}).trim().split(' ').map(Number),expected);
});

test('XP skips KO, evolves once and carries missing HP through growth',()=>{
  const data=campaignData();
  const mon={...data.roster[0],id:0,level:7,xp:511,hp:0};
  award(mon,5,5,data);
  assert.equal(mon.xp,511);
  mon.hp=hp(mon.seed,7)-9;
  award(mon,5,5,data);
  assert.equal(mon.id,1);
  assert.equal(mon.level,8);
  assert.equal(mon.hp,hp(mon.seed,8)-9);
});

test('campaign replay is deterministic, counts defeats and keeps controls paired',()=>{
  const data=campaignData();
  const study=cases.map(s=>simulate(data,30,s));
  assert.deepEqual(study[0],simulate(data,30,cases[0]));
  for(const [i,rows] of study.entries())for(const [j,r] of rows.entries()){
    assert.equal(r.attempts,r.wins+r.defeats);
    assert.ok(r.captain<=30 && r.knocked<=r.wins && r.remaining<=r.wins);
    if(cases[i].extra===undefined)assert.equal(r.attempts,study[0][j].attempts);
    if(!cases[i].items)assert.equal(r.used,0);
    if(!i)assert.equal(r.captain,r.fresh);
  }
});

test('study uses the packed combat stats, folded types and kits for all 128 species',()=>{
  const cart=readFileSync(new URL('../../dist/fxdata-data.bin',import.meta.url));
  const header=readFileSync(new URL('../../src/fxdata.h',import.meta.url),'utf8');
  const start=Number(header.match(/creatureData = (0x[0-9a-f]+);/i)[1]);
  const {roster}=campaignData();
  assert.equal(roster.length,128);
  roster.forEach((row,id)=>{
    const p=start+6*id;
    const pair=cart[p+2];
    const mask=(1<<(pair&15))|((pair>>4)===15?0:1<<(pair>>4));
    const kit=row.moves.reduce((m,t)=>m|(1<<t),0);
    assert.deepEqual([row.book-1,row.seed,row.mask,kit],[cart[p],cart[p+4],mask,cart[p+5]]);
  });
});

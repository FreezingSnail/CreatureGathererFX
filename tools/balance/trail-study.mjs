import {mkdirSync, writeFileSync} from 'node:fs';
import {campaignData} from './campaign-data.mjs';
import {simulate} from './campaign.mjs';

const full = campaignData();
const byName = new Map(full.roster.map((m, id) => [m.name.toLowerCase(), id]));
const member = (name, level, moves) => ({id: byName.get(name.toLowerCase()), level, moves});
const candidates = [
  {name:'Ember L4 [3] + Bell L6 [0], Ardu L8 [0,4]', team:[member('ember',4,[3]),member('bell',6,[0]),member('ardu',8,[0,4])]},
  {name:'Ember L4 [3] + Bell L6 [0], Ardu L8 [0,2]', team:[member('ember',4,[3]),member('bell',6,[0]),member('ardu',8,[0,2])]},
  {name:'Ember L4 [3] + Bell L6 [0], Ardu L8 [0,2,3,4]', team:[member('ember',4,[3]),member('bell',6,[0]),member('ardu',8,[0,2,3,4])]},
  {name:'Ember L4 [3,4] + Bell L6 [0], Ardu L8 [0,4]', team:[member('ember',4,[3,4]),member('bell',6,[0]),member('ardu',8,[0,4])]},
  {name:'Ember L4 [3] + Bell L6 [0,4], Ardu L8 [0,4]', team:[member('ember',4,[3]),member('bell',6,[0,4]),member('ardu',8,[0,4])]},
  {name:'Hedge L4 [2] + Bell L6 [0], Ardu L8 [0,4]', team:[member('hedge',4,[2]),member('bell',6,[0]),member('ardu',8,[0,4])]},
  {name:'Hedge L4 [2] + Ember L4 [3], Ardu L8 [0,4]', team:[member('hedge',4,[2]),member('ember',4,[3]),member('ardu',8,[0,4])]},
  {name:'Hedge L4 [2] + Ember L4 [3], Ardu L8 [0,2]', team:[member('hedge',4,[2]),member('ember',4,[3]),member('ardu',8,[0,2])]},
];
for (const c of candidates) for (const m of c.team) if (!Number.isInteger(m.id)) throw Error('Unknown candidate species');

function evaluate(candidate, starter, scenario, runs) {
  const data = {...full, starter:[{id:starter,level:3}], legs:[{...full.legs[0], captain:candidate.team}]};
  return 100*simulate(data,runs,{...scenario,offset:10000})[0].captain/runs;
}

export function runStudy(runs=5000) {
  const starterIds=[0,3,6];
  const rows=[];
  for(const candidate of candidates){
    const outcomes={};
    for(const [label,scenario] of [
      ['fresh',{gather:true,interval:1}],
      ['carry',{gather:true,interval:3,items:true,oneItem:true}],
    ]){
      outcomes[label]=starterIds.map(id=>{
        return evaluate(candidate,id,scenario,runs);
      });
    }
    rows.push({name:candidate.name,team:candidate.team.map(m=>({name:full.roster[m.id].name,...m})),...outcomes});
    console.log(candidate.name, outcomes);
  }
  const lines=['# Trail captain team study','',`${runs} seeded screening runs per starter and scenario (scenario offset 10000). Fresh restores after every fight; carry restores every third fight and allows one earned heal per battle. Player gathers to three. Win rate is the first Trail captain battle.`, '', '| Candidate | Fresh: Snail / Crab / Squid | Carry: Snail / Crab / Squid | Worst starter, carry |','|---|---:|---:|---:|'];
  for(const r of rows) lines.push(`| ${r.name} | ${r.fresh.map(x=>x.toFixed(1)+'%').join(' / ')} | ${r.carry.map(x=>x.toFixed(1)+'%').join(' / ')} | ${Math.min(...r.carry).toFixed(1)}% |`);
  lines.push('', 'Recommended: Ember (zero-based species id 10), level 4, moves [3]; Bell (id 9), level 6, moves [0]; Ardu (id 31), level 8, moves [0,2]. Move ids: 0 Spirit, 1 Water, 2 Earth, 3 Fire, 4 Plant. Ace keeps its authored defense. No partner uses Squid, Rock, Cloud or SkitterCrab.', '');
  const out=new URL('../../build/studies/',import.meta.url);
  mkdirSync(out,{recursive:true});
  writeFileSync(new URL('trail-teams.md',out),lines.join('\n'));
  return rows;
}

if(process.argv[1] && new URL(`file://${process.argv[1]}`).href===import.meta.url) runStudy(Number(process.argv[2]??5000));

import {mkdirSync, writeFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {campaignData} from './campaign-data.mjs';
import {proposed} from './captain-study.mjs';
import {simulate} from './campaign.mjs';

const scenario = (carry, offset) => ({gather:true, interval:carry?3:1, items:carry, oneItem:true, offset});

export function summarize(data, snapshots) {
  const totalMembers=snapshots.reduce((n,s)=>n+s.team.length,0);
  const speciesCounts=new Map(), regionCounts=new Map();
  const legs=data.legs.map((leg,i)=>({name:leg.name, samples:0, members:0, outside:0, trios:new Map(), species:new Map(), regions:new Map()}));
  const regionName=origin=>data.legs[origin]?.name ?? `Origin ${origin}`;
  for(const snapshot of snapshots){
    const {leg:index,team}=snapshot, row=legs[index];
    let hasOutside=false;
    row.samples++;
    row.members+=team.length;
    const signature=team.map(m=>`${m.original}>${m.id}`).join(',');
    let entry=row.trios.get(signature);
    if(!entry){entry={members:team.map(m=>({original:m.original,id:m.id,levels:[]})),count:0};row.trios.set(signature,entry)}
    entry.count++;
    team.forEach((m,slot)=>{
      entry.members[slot].levels.push(m.level);
      const sourceName=data.roster[m.original]?.name ?? `#${m.original}`;
      const species=speciesCounts.get(m.original)??{name:sourceName,count:0};species.count++;speciesCounts.set(m.original,species);
      const perCaptain=row.species.get(m.original)??{name:sourceName,count:0};perCaptain.count++;row.species.set(m.original,perCaptain);
      const acquired=m.slot===0 && m.origin===0 ? 'Starter' : regionName(m.origin);
      regionCounts.set(acquired,(regionCounts.get(acquired)??0)+1);
      row.regions.set(acquired,(row.regions.get(acquired)??0)+1);
      if(m.origin>0)hasOutside=true;
    });
    if(hasOutside)row.outside++;
  }
  const pct=(count,total)=>total?100*count/total:0;
  const outsideCount=legs.reduce((n,row)=>n+row.outside,0);
  const finishRegions=counts=>Object.fromEntries([...counts].sort((a,b)=>a[0].localeCompare(b[0])).map(([name,count])=>[name,{count,percent:pct(count,totalMembers)}]));
  return {
    samples:snapshots.length,
    outsideCount,
    outsidePercent:pct(outsideCount,snapshots.length),
    regions:finishRegions(regionCounts),
    species:[...speciesCounts.values()].sort((a,b)=>b.count-a.count||a.name.localeCompare(b.name)).map(x=>({...x,percent:pct(x.count,totalMembers)})),
    legs:legs.map(row=>{
      const top=[...row.trios.entries()].map(([signature,value])=>({signature,...value,share:pct(value.count,row.samples)})).sort((a,b)=>b.count-a.count||a.signature.localeCompare(b.signature))[0]??null;
      if(top)top.members=top.members.map(m=>({...m,meanLevel:m.levels.reduce((a,b)=>a+b,0)/m.levels.length}));
      return {name:row.name,samples:row.samples,members:row.members,outsideCount:row.outside,outsidePercent:pct(row.outside,row.samples),top,regions:Object.fromEntries([...row.regions].sort((a,b)=>a[0].localeCompare(b[0])).map(([name,count])=>[name,{count,percent:pct(count,row.members)}])),species:[...row.species.values()].sort((a,b)=>b.count-a.count||a.name.localeCompare(b.name)).map(x=>({...x,percent:pct(x.count,row.members)}))};
    }),
  };
}

function capture(source,runs,carry,offset){
  const snapshots=[];
  simulate(source,runs,{...scenario(carry,offset),onCaptain:(leg,team)=>snapshots.push({leg,team:team.map(m=>({...m}))})});
  return snapshots;
}
const pct=value=>value.toFixed(1)+'%';
const pct2=value=>value.toFixed(2)+'%';
const idName=(data,id)=>`${data.roster[id]?.name??`#${id}`} (#${id})`;
function trioText(data,top){
  if(!top)return '—';
  return top.members.map(m=>`${idName(data,m.original)} → ${idName(data,m.id)} L${m.meanLevel.toFixed(1)}`).join(' / ');
}

export function report(runs=5000,offset=50000){
  const data=campaignData(), source=proposed();
  const cases=[['Rested',false],['Carry',true]].map(([name,carry])=>({name,result:summarize(data,capture(source,runs,carry,offset))}));
  const lines=['# Simulated player party composition','',`${runs} paired baseline campaign runs per case, seed IDs ${offset}–${offset+runs-1}, using the proposed captain teams and the same gather policy as captain-study. Rested heals before each fight. Carry rests every third wild fight and allows one earned heal per battle. The party recorded is the simulator’s actual strongest ordered trio at each captain, before the fight.`, '', 'Ordered trio signatures use original recruit identity → current species after evolution; shown levels are mean levels for that exact trio signature. Frequencies and acquisition shares count selected party member appearances. “Outside Trail” means at least one selected member was recruited after leg 0; the initial starter is separate.'];
  for(const {name,result} of cases){
    lines.push('',`## ${name}`, '', '| Captain | Most common ordered trio | Share | Campaigns with member acquired outside Trail |','|---|---|---:|---:|');
    for(const leg of result.legs)lines.push(`| ${leg.name} | ${trioText(data,leg.top)} | ${leg.top?pct(leg.top.share):'—'} | ${pct(leg.outsidePercent)} |`);
    lines.push('', '### Acquisition region share of selected party slots', '', '| Acquisition origin | Slots | Share |','|---|---:|---:|');
    for(const [region,value] of Object.entries(result.regions))lines.push(`| ${region} | ${value.count} | ${pct2(value.percent)} |`);
    lines.push('', `Across all captain snapshots, ${pct(result.outsidePercent)} included at least one party member acquired after Trail.`, '', '### Most frequent original recruit species', '', '| Species | Selected slots | Share |','|---|---:|---:|');
    for(const creature of result.species.slice(0,10))lines.push(`| ${creature.name} | ${creature.count} | ${pct(creature.percent)} |`);
    lines.push('', '### Most frequent original species by captain', '', '| Captain | Top three species by selected-slot share |','|---|---|');
    for(const leg of result.legs)lines.push(`| ${leg.name} | ${leg.species.slice(0,3).map(x=>`${x.name} ${pct(x.percent)}`).join('; ')} |`);
  }
  lines.push('', '## Interpretation', '', 'The proposed pairs were tuned against each region’s natural encounter flow. Their party snapshots therefore measure the recruit and level distribution produced by that same flow, rather than a hand-built fixed team. Gathering stops when the party reaches three; later captures are rare, so most selected parties still come from the starter and Trail recruits. Ordered trios are the team actually selected by accumulated XP at the captain checkpoint.');
  const directory=new URL('../../build/studies/',import.meta.url);mkdirSync(directory,{recursive:true});
  writeFileSync(new URL('player-parties.md',directory),lines.join('\n')+'\n');
  return cases;
}

if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url)report(Number(process.argv[2]??5000),Number(process.argv[3]??50000));

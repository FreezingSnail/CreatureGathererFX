import {mkdirSync, writeFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {campaignData} from './campaign-data.mjs';
import {proposed} from './captain-study.mjs';
import {simulate} from './campaign.mjs';
import {campaignDuel} from './team-engine.mjs';

const BELL=9, PLAYER_BELL=128, RUNS=5000, OFFSET=160000;
const cloneSource=source=>({...source,
  roster:source.roster.map(row=>({...row,moves:[...row.moves]})),
  legs:source.legs.map(leg=>({...leg,captain:leg.captain.map(m=>({...m,moves:[...m.moves]})),offers:leg.offers.map(o=>({...o})),wild:leg.wild.map(w=>({...w}))})),
  wildByBase:Object.fromEntries(Object.entries(source.wildByBase).map(([base,rows])=>[base,rows.map(row=>({...row}))])),
  learn:Object.fromEntries(Object.entries(source.learn).map(([id,rows])=>[id,rows.map(row=>[...row])])),
});

export function summarizeCapture(captures,legCount){
  const total=captures.length, legs=Array.from({length:legCount},(_,i)=>({index:i,total:0,present:0,lead:0,presentWins:0,absentWins:0,absent:0,leadWins:0,nonLeadWins:0,trios:new Map()}));
  let present=0,lead=0,presentWins=0,absentWins=0,absent=0,leadWins=0,nonLeadWins=0;
  for(const row of captures){
    const has=row.team.some(m=>m.original===BELL),isLead=row.team[0]?.original===BELL;
    const target=legs[row.leg];target.total++;
    const signature=row.team.map(m=>m.original).join(',');target.trios.set(signature,(target.trios.get(signature)??0)+1);
    if(has){present++;target.present++;if(row.win){presentWins++;target.presentWins++}}
    else {absent++;target.absent++;if(row.win){absentWins++;target.absentWins++}}
    if(isLead){lead++;target.lead++;if(row.win){leadWins++;target.leadWins++}}
    else if(row.win){nonLeadWins++;target.nonLeadWins++}
  }
  const rate=(wins,count)=>count?100*wins/count:0;
  const finish=row=>({
    snapshots:row.total,present:row.present,presentPct:row.total?100*row.present/row.total:0,
    lead:row.lead,leadPct:row.total?100*row.lead/row.total:0,
    presentWinPct:rate(row.presentWins,row.present),absentWinPct:rate(row.absentWins,row.absent),
    leadWinPct:rate(row.leadWins,row.lead),nonLeadWinPct:rate(row.nonLeadWins,row.total-row.lead),
    modal:[...row.trios].sort((a,b)=>b[1]-a[1]||a[0].localeCompare(b[0]))[0]??null,
  });
  return {total,overall:finish({total,present,lead,presentWins,absentWins,absent,leadWins,nonLeadWins,trios:new Map()}),legs:legs.map(finish)};
}

export function pairedRates(baseline,treatment,legCount){
  if(baseline.length!==treatment.length)throw new Error('Paired samples must have the same length');
  const legs=Array.from({length:legCount},(_,i)=>({base:0,changed:0,up:0,down:0,n:0}));
  for(let i=0;i<baseline.length;i++){
    const a=baseline[i],b=treatment[i];if(a.leg!==b.leg)throw new Error('Paired samples have mismatched captain order');
    const r=legs[a.leg];r.n++;r.base+=a.win;r.changed+=Number(a.win!==b.win);r.up+=Number(!a.win&&b.win);r.down+=Number(a.win&&!b.win);
  }
  return legs.map(x=>({...x,baselinePct:100*x.base/x.n,treatmentPct:100*(x.base+x.up-x.down)/x.n,deltaPct:100*(x.up-x.down)/x.n,changedPct:100*x.changed/x.n}));
}

export function playerBellVariant(source,intervention='baseline',replaceGroup=null,replaceId=null){
  const data=cloneSource(source),originalDraw=data.draw;
  if(intervention==='one-move'||intervention==='lower-hp'){
    data.roster[PLAYER_BELL]={...data.roster[BELL],name:'Bell study copy'};
    data.learn[PLAYER_BELL]=intervention==='one-move'?[]:(data.learn[BELL]??[]).map(row=>[...row]);
    if(intervention==='one-move')data.roster[PLAYER_BELL].moves=[0];
    if(intervention==='lower-hp')data.roster[PLAYER_BELL].seed=8;
  }
  data.draw=(id,region)=>{
    const result=originalDraw(id,region),offers=result.offers??[];
    if(intervention==='no-bell')return {...result,offers:offers.filter(o=>o.id!==BELL)};
    if(intervention==='one-move'||intervention==='lower-hp')return {...result,offers:offers.map(o=>o.id===BELL?{...o,id:PLAYER_BELL}:o)};
    if(intervention==='trail-group'&&region===0&&offers.map(o=>o.id).join(',')===replaceGroup)
      return {...result,offers:offers.map(o=>o.id===BELL?{...o,id:replaceId}:o)};
    return result;
  };
  return data;
}

function capture(source,runs,offset,intervention='baseline',replaceGroup=null,replaceId=null){
  const data=playerBellVariant(source,intervention,replaceGroup,replaceId), offered=new Map(), groups=new Map();
  const offerSets=Array(data.legs.length).fill(0),bellSets=Array(data.legs.length).fill(0),offerCalls=Array(data.legs.length).fill(0),originalDraw=data.draw;
  data.draw=(id,region)=>{
    const result=originalDraw(id,region);
    offerCalls[region]++;
    const offers=result.offers??[];
    if(offers.length){offerSets[region]++;if(offers.some(o=>o.id===BELL))bellSets[region]++}
    const signature=offers.map(o=>o.id).join(',');
    if(offers.length)groups.set(`${region}:${signature}`,(groups.get(`${region}:${signature}`)??0)+1);
    for(const offer of offers)offered.set(offer.id,(offered.get(offer.id)??0)+1);
    return result;
  };
  const captures=[];
  simulate(data,runs,{gather:true,interval:3,items:true,oneItem:true,offset,onCaptain:(leg,team,captain,options)=>{
    const result=campaignDuel(team,captain,data.rule,options);
    if(result.winner===-2)throw new Error('Battle reached duel round limit');
    captures.push({leg,team:team.map(m=>({...m})),win:result.winner===0});
  }});
  return {captures,offers:[...offered].sort((a,b)=>b[1]-a[1]),offerCalls,offerSets,bellSets,groups:[...groups].sort((a,b)=>b[1]-a[1])};
}

const p=n=>n.toFixed(1)+'%';
export function report(runs=RUNS,offset=OFFSET){
  const source=proposed(), legs=source.legs;
  const baseline=capture(source,runs,offset), noBell=capture(source,runs,offset,'no-bell');
  const oneMove=capture(source,runs,offset,'one-move'), lowerHP=capture(source,runs,offset,'lower-hp');
  const trailGroup=baseline.groups.filter(([key])=>key.startsWith('0:')&&key.split(':')[1].split(',').includes(String(BELL))).sort((a,b)=>b[1]-a[1])[0];
  const groupSignature=trailGroup?.[0].split(':')[1];
  const stationIds=legs[0].offers.map(o=>o.id);
  const replacement=stationIds.find(id=>id!==BELL&&!groupSignature.split(',').includes(String(id)));
  const trailSwap=capture(source,runs,offset,'trail-group',groupSignature,replacement);
  const association=summarizeCapture(baseline.captures,legs.length);
  const swapAssociation=summarizeCapture(trailSwap.captures,legs.length);
  const contrasts={noBell:pairedRates(baseline.captures,noBell.captures,legs.length),oneMove:pairedRates(baseline.captures,oneMove.captures,legs.length),lowerHP:pairedRates(baseline.captures,lowerHP.captures,legs.length),trailSwap:pairedRates(baseline.captures,trailSwap.captures,legs.length)};
  const allRows=(result,kind)=>result.map((row,i)=>`| ${legs[i].name} | ${p(row.baselinePct)} | ${p(row.treatmentPct)} | ${row.deltaPct>=0?'+':''}${row.deltaPct.toFixed(1)} pp | ${p(row.changedPct)} |`);
  const lines=['# Bell availability and strength study','',`${runs} paired carry-policy campaign runs per condition using independent run IDs ${offset}–${offset+runs-1}; every condition reuses those IDs for paired comparisons. All seven proposed captain trios are installed. Carry gathers, rests every third wild battle, allows one earned heal per battle, and keeps bag state across the journey. Bell is zero-based species ID 9.`, '', '## Baseline presence and win association', '', '| Captain | Bell in selected party | Bell leads | Win with Bell | Win without Bell | Modal original party | Modal share |', '|---|---:|---:|---:|---:|---|---:|'];
  for(const [i,row] of association.legs.entries()){
    const modal=row.modal;
    lines.push(`| ${legs[i].name} | ${p(row.presentPct)} | ${p(row.leadPct)} | ${p(row.presentWinPct)} | ${p(row.absentWinPct)} | ${modal?.[0]?.split(',').map(id=>source.roster[Number(id)]?.name??id).join(' / ')??'—'} | ${modal?p(100*modal[1]/runs):'—'} |`);
  }
  lines.push('',`Across all selected captain parties, Bell was present in ${p(association.overall.presentPct)} and led in ${p(association.overall.leadPct)}. Win association was ${p(association.overall.presentWinPct)} with Bell present versus ${p(association.overall.absentWinPct)} without; this pools captain difficulties and is descriptive only.`);
  const offerTotal=baseline.offerSets.reduce((a,b)=>a+b,0),bellOffer=baseline.bellSets.reduce((a,b)=>a+b,0),calls=baseline.offerCalls.reduce((a,b)=>a+b,0);
  lines.push('',`Bell appeared in ${bellOffer.toLocaleString()} of ${offerTotal.toLocaleString()} usable recruit offer sets (${p(offerTotal?100*bellOffer/offerTotal:0)}). The simulator requested ${calls.toLocaleString()} draw tables while a party slot was available. This measures possible offer exposure before battle resolution, not successful captures. The most frequent Trail lure offer group was [${groupSignature}], seen ${trailGroup?.[1]??0} times; the bounded station-adjustment simulation replaces Bell in that one group with ${source.roster[replacement]?.name} (#${replacement}). Other draw groups and all wild encounter tables remain intact.`, '', '### Most frequently offered recruits', '', '| Species | Offer slots | Share of offered slots |','|---|---:|---:|');
  const offerSlots=baseline.offers.reduce((n,[,count])=>n+count,0);
  for(const [id,count] of baseline.offers.slice(0,10))lines.push(`| ${source.roster[id]?.name??id} (#${id}) | ${count} | ${p(100*count/offerSlots)} |`);
  for(const [label,result] of [['Remove Bell from player draw offers',contrasts.noBell],['Restrict Bell to move 0',contrasts.oneMove],['Set Bell HP seed to 8',contrasts.lowerHP],[`Replace Bell in one Trail lure group with ${source.roster[replacement]?.name}`,contrasts.trailSwap]]){
    lines.push('',`## Paired check: ${label}`, '', '| Captain | Baseline win | Treatment win | Difference | Paired outcomes changed |','|---|---:|---:|---:|---:|');
    lines.push(...allRows(result,label));
    const total=baseline.captures.length, wins=result.reduce((n,r)=>n+r.base+r.up-r.down,0), base=result.reduce((n,r)=>n+r.base,0),changed=result.reduce((n,r)=>n+r.changed,0);
    lines.push('',`Across all seven captain fights, baseline wins were ${p(100*base/total)} and treatment wins were ${p(100*wins/total)} (${(100*(wins-base)/total).toFixed(1)} net pp); ${p(100*changed/total)} of paired results changed.`);
    if(label.startsWith('Replace Bell in one Trail')){
      const swapOfferTotal=trailSwap.offerSets.reduce((a,b)=>a+b,0),swapBellOffer=trailSwap.bellSets.reduce((a,b)=>a+b,0);
      lines.push('',`After the group swap, Bell appeared in ${p(swapOfferTotal?100*swapBellOffer/swapOfferTotal:0)} of usable offer sets; Bell was present in ${p(swapAssociation.overall.presentPct)} of selected captain parties overall versus ${p(association.overall.presentPct)} at baseline.`);
    }
  }
  lines.push('', '## Interpretation', '', 'Presence and lead-win rates are associations: parties with Bell can differ in XP, other recruited species, current levels, and fight difficulty. The paired remove-offer experiment keeps the seed streams, captain lineups, and wild encounter distributions fixed, but recruits differ after a Bell offer is removed; it estimates the effect of Bell being available as a recruit rather than Bell’s intrinsic strength alone. The move and HP rescue checks remap only player Bell draws to a synthetic roster copy (ID 128), so wild Bell encounters and the authored Trail captain Bell are unchanged. The Trail station check changes one high-frequency draw group only. All interventions are JS-only, not proposed firmware edits.');
  const directory=new URL('../../build/studies/',import.meta.url);mkdirSync(directory,{recursive:true});writeFileSync(new URL('bell.md',directory),lines.join('\n')+'\n');
  return {association,swapAssociation,contrasts,baseline};
}

if(process.argv[1]&&pathToFileURL(process.argv[1]).href===import.meta.url)report(Number(process.argv[2]??RUNS),Number(process.argv[3]??OFFSET));

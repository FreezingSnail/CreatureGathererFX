import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {parseArgs} from 'node:util';
import {charts, roster} from './run.mjs';
import {duel} from './team-engine.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '../..');
const draft = path.join(root,'docs/planning/2026-12-22-lure-collections/round2/roster.csv');
const permutations = [[0,1,2],[1,2,0],[2,0,1],[0,2,1],[1,0,2],[2,1,0]];
const order = (team,k) => permutations[k%6].map(i=>team[i]);

function randomStream(seed) {
  let x = seed || 0x9e3779b9;
  return () => {
    x ^= x << 13;
    x ^= x >>> 17;
    x ^= x << 5;
    return x >>> 0;
  };
}
function shuffled(items, next) {
  const a = items.slice();
  for (let i=a.length-1;i>0;i--) {
    const j = next() % (i+1);
    [a[i],a[j]] = [a[j],a[i]];
  }
  return a;
}
export function combinations(pool) {
  const teams = [];
  for (let i=0;i<pool.length;i++) {
    for (let j=i+1;j<pool.length;j++) {
      for (let k=j+1;k<pool.length;k++) teams.push([pool[i],pool[j],pool[k]]);
    }
  }
  return teams;
}
const stats = () => ({wins:0,losses:0,draws:0,timeouts:0,rounds:0,switches:0});
function record(t,g) {
  if (g.winner===0) t.wins++;
  else if (g.winner===1) t.losses++;
  else if (g.winner===-1) t.draws++;
  else t.timeouts++;
  t.switches+=g.switches[0];
  t.rounds+=g.rounds;
}
function finish(t) {
  const completed=t.wins+t.losses+t.draws;
  return {...t,games:completed+t.timeouts,score:completed?100*(t.wins+0.5*t.draws)/completed:null};
}
const defaults={policyA:'reader',policyB:'reader',swapA:true,swapB:true};
function rate(team,panel,rule,level) {
  const t=stats();
  const orders=permutations.map((_,i)=>order(team,i));
  const opts={...defaults,level};
  for (const {other,seed,k} of panel) {
    opts.seed=seed;
    record(t,duel(orders[k%6],other,rule,opts));
  }
  return finish(t);
}

// Pair each trial with its reversal. The same order and initial seed are used
// for both strategies so that drawing a strong team can't favor one strategy.
export function experiments(teams,rule,{level,seed,pairs}) {
  const next=randomStream(seed ^ 0x712398ab);
  const tests=[
    ['Counter vs uniform',{policyB:'uniform',swapA:false,swapB:false}],
    ['Counter vs best matchup',{policyB:'tier',swapA:false,swapB:false}],
    ['Switch vs stay',{swapB:false}],
    ['Both switch',{}],
    ['Both stay',{swapA:false,swapB:false}],
  ].map(([name,opts])=>({name,opts,t:stats(),repeat:0,decisive:0}));
  for(let n=0;n<pairs;n++){
    const i=next()%teams.length, j=(i+1+next()%(teams.length-1))%teams.length;
    const a=order(teams[i],next()),b=order(teams[j],next());
    const seeds=[next(),next()];
    for (const test of tests) {
      const opts={...defaults,...test.opts,level,seed:seeds[0]};
      const ab=duel(a,b,rule,opts);
      record(test.t,ab);
      record(test.t,duel(b,a,rule,opts));
      if(test.name.startsWith('Both')){
        const again=duel(a,b,rule,{...opts,seed:seeds[1]});
        if(ab.winner>=0&&again.winner>=0){
          test.decisive++;
          if(ab.winner===again.winner)test.repeat++;
        }
      }
    }
  }
  return tests.map(({name,t,repeat,decisive})=>({name,...finish(t),repeat,decisive}));
}

// Play every order against every other order among the leading trios.
function playoffs(finalists,pool,rule,level,seed) {
  const next=randomStream(seed ^ 0x29ba734e);
  const rows=finalists.map(t=>{
    const team=t.books.map(book=>pool.find(a=>a.book===book));
    return {orders:permutations.map((_,i)=>order(team,i)),t:stats()};
  });
  for(const [i,a] of rows.entries()){
    for(const b of rows.slice(i+1)){
      for(const left of a.orders)for(const right of b.orders){
        const g=duel(left,right,rule,{...defaults,level,seed:next()});
        record(a.t,g);
        record(b.t,{...g,winner:g.winner<0?g.winner:1-g.winner,switches:[g.switches[1]]});
      }
    }
  }
  rows.forEach(({t},i)=>finalists[i].peer=finish(t));
}

export function tournament(pool,rule,settings) {
  const {level,seed,screen,holdout,keep,pairs}=settings;
  const next=randomStream(seed);
  const teams=shuffled(combinations(pool),next);
  if(teams.length<4)throw Error('At least four final forms required');
  const panelOrder=shuffled(teams,next);
  // Small fixture pools repeat opponents, but never reuse a screening opponent
  // in the validation panel.
  const cut=Math.min(screen, Math.floor(teams.length/2));
  const panel=(offset,size,n)=>Array.from({length:n},(_,k)=>({
    other:order(panelOrder[offset+k%size],next()),seed:next(),k
  }));
  const training=panel(0,cut,screen);
  const validation=panel(cut,teams.length-cut,holdout);
  const ranked=teams.map(team=>({team,...rate(team,training,rule,level)}))
    .sort((a,b)=>(b.score??-1)-(a.score??-1));
  const count=Math.min(keep,teams.length);
  const evaluate=({team,score})=>({books:team.map(a=>a.book),screen:score,...rate(team,validation,rule,level)});
  const finalists=ranked.slice(0,count).map(evaluate).sort((a,b)=>(b.score??-1)-(a.score??-1));
  const reference=teams.slice(0,count).map(team=>rate(team,validation,rule,level));
  const threshold=Math.min(count,100,Math.max(2,Math.ceil(count/5)));
  playoffs(finalists.slice(0,threshold),pool,rule,level,seed);
  const species=pool.map(a=>{
    const scores=ranked.filter(r=>r.team.includes(a)&&r.score!==null);
    const uses=finalists.slice(0,threshold).filter(x=>x.books.includes(a.book)).length;
    return {book:a.book,name:a.name,uses,mean:scores.reduce((n,r)=>n+r.score,0)/scores.length};
  }).sort((a,b)=>b.uses-a.uses||b.mean-a.mean);
  const coverage=ranked.reduce((n,r)=>n+(new Set(r.team.flatMap(a=>a.moves)).size===5),0);
  const summary=rows=>{
    const scores=rows.map(r=>r.score).filter(x=>x!==null).sort((a,b)=>a-b);
    const quantile=q=>scores[Math.floor((scores.length-1)*q)]??null;
    return {count:rows.length,p10:quantile(.1),median:quantile(.5),p90:quantile(.9),
      above60:scores.filter(x=>x>=60).length,timeouts:rows.reduce((n,r)=>n+r.timeouts,0)};
  };
  return {pool,rule,settings,screen:summary(ranked),reference:summary(reference),
    validation:summary(finalists),finalists,species,threshold,coverage,
    experiments:experiments(teams,rule,{level,seed,pairs}),
    rankings:ranked.map(r=>[...r.team.map(a=>a.book),r.score,r.wins,r.losses,r.draws,r.timeouts])};
}

export function restrict(pool,cap,seed) {
  return pool.map(a=>({...a,moves:shuffled(a.moves,randomStream(seed ^ Math.imul(a.book,2654435761))).slice(0,cap).sort()}));
}
if(process.argv[1] && path.resolve(process.argv[1])===fileURLToPath(import.meta.url)){
  const limits={level:[16,1,31],seed:[42,0,4294967295],screen:[36,6,600],holdout:[240,6,2400],
    keep:[500,1,5000],pairs:[3000,1,100000],cap:[5,1,5]};
  const {values}=parseArgs({options:Object.fromEntries([...Object.keys(limits),'input','out'].map(k=>[k,{type:'string'}]))});
  const settings={};
  for(const [k,[fallback,min,max]] of Object.entries(limits)){
    const n=Number(values[k]??fallback);
    if(!Number.isInteger(n)||n<min||n>max||(['screen','holdout'].includes(k)&&n%6))throw Error('Invalid '+k);
    settings[k]=n;
  }
  const file=values.input==='authored'?null:values.input??(fs.existsSync(draft)?draft:null);
  settings.source=file?path.relative(root,file):'Authored defaults';
  const pool=roster(file).filter(a=>a.final).sort((a,b)=>a.book-b.book);
  const out=path.resolve(values.out??path.join(root,'build/studies/teams'));
  const {rankings,...result}=tournament(restrict(pool,settings.cap,settings.seed),charts()[0],settings);
  fs.mkdirSync(out,{recursive:true});
  fs.writeFileSync(path.join(out,'screen.csv'),'book1,book2,book3,score,wins,losses,draws,timeouts\n'+rankings.map(r=>r.join(',')).join('\n')+'\n');
  fs.writeFileSync(path.join(out,'teams.json'),JSON.stringify(result));
  const read=f=>fs.readFileSync(path.join(here,f),'utf8');
  const engine=[read('sweep.mjs'),read('team-engine.mjs')].map(s=>s.replace(/^import .*$/gm,'').replace(/^export /gm,'')).join('\n');
  const html=read('teams.html').replace('/*ENGINE*/',()=>engine)
    .replace('/*DATA*/',()=>JSON.stringify(result).replaceAll('<','\\u003c'));
  fs.writeFileSync(path.join(out,'index.html'),html);
  console.log(settings,result.screen,result.reference,result.validation);
  console.table(result.experiments);
  console.log(path.join(out,'index.html'));
}

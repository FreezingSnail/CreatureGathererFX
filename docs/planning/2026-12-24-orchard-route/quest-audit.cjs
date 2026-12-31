// Study-only reference model, not a simulation of the compiled ScriptVM.
const fs=require('node:fs'), assert=require('node:assert/strict');
const plan=require('./world-plan.json'), {quests,ids,chests}=plan;
const book=JSON.parse(fs.readFileSync(__dirname+'/questbook.html','utf8').split('const quests=')[1].split(',samples=')[0]);
const lookup=Object.fromEntries(quests.map(q=>[q.code,q]));
const evidence=q=>q.steps.map(s=>s.key);
const gates=q=>q.requires.map(k=>lookup[k]);
const badge=q=>'club_'+q.code;
const challenge=q=>q.kind==='Challenges';
const success=(q,state)=>challenge(q)?state.has(badge(q)):evidence(q).every(key=>state.has(key))&&gates(q).every(t=>success(t,state));
const canStart=(q,state)=>gates(q).every(t=>success(t,state));
const award=(q,state,key,ok=true)=>{
 if(!ok||!canStart(q,state)||success(q,state))return false;
 const next=challenge(q)?(evidence(q).every(k=>state.has(k))?badge(q):null):evidence(q).find(k=>!state.has(k));
 if(!next||key!==next)return false;
 state.add(key);
 return true;
};
const early=new Set(['presses','flag_signal_bell','flag_heartseed','flag_reliquary_complete','echo_pearl','sprouts',
 ...Object.keys(chests),...Object.keys(ids).filter(k=>/^(b[0-4]|p2[0-5])$/.test(k))]);
const collect=(state,k,ok=true)=>{
 if(!early.has(k)||!ok||state.has(k))return false;
 state.add(k);
 return true;
};
const retryState=s=>new Set(JSON.parse(JSON.stringify([...s])));
const limits={clinic:10,wheel:5,herbs:0,vine:3,cargo:6,moon:8};
function attempt(q,state,n,finish){
 if(finish&&n<=limits[q.code])state.add(q.code+'_best');
}
assert.equal(new Set(quests.map(q=>q.code)).size,38);
assert.equal(book.length,38);
assert.equal(book.flatMap(q=>q.steps).length,46);
const seen=new Set();
for(const q of quests){
 const ui=book.find(t=>t.code===q.code);
 assert.equal(ui.name,q.name);
 assert.equal(ui.steps.length,ui.hints.length);
 assert(ui.hints.every(s=>s.trim()));
 assert(gates(q).every(t=>t&&seen.has(t.code)),q.code);
 seen.add(q.code);
 if(q.requires.length){
  const test=new Set(early);
  // A milestone's existence alone never grants a bound payout.
  assert(!award(q,test,evidence(q).at(-1)),q.code);
 }
 if(challenge(q)){
  assert.equal(ids[badge(q)],q.award);
  if(q.needs==='Counter'){
   assert.equal(Number(q.note.match(/≤ (\d+)/)[1]),limits[q.code]);
   const state=new Set();
   attempt(q,state,0,false);
   attempt(q,state,limits[q.code]+1,true);
   assert(!award(q,state,badge(q)));
   attempt(q,state,limits[q.code],true);
   attempt(q,state,limits[q.code]+1,true);
   assert(award(q,state,badge(q)));
  }
 }
}
function permutations(a){
 return a.length?a.flatMap((x,i)=>permutations(a.filter((_,j)=>j!==i)).map(p=>[x,...p])):[[]];
}
let orders=0;
for(const q of quests.filter(t=>challenge(t)&&t.needs!=='Counter')){
 for(const keys of permutations(evidence(q))){
  const s=new Set();
  for(const k of keys){
   assert(!award(q,s,badge(q)));
   assert(collect(s,k));
   assert(!collect(s,k));
  }
  assert(!success(q,s));
  assert(award(q,s,badge(q)));
  assert(!award(q,retryState(s),badge(q)));
  orders++;
 }
}
function play(earlyFirst){
 let s=new Set();
 const failures=[];
 if(earlyFirst)for(const k of [...early].reverse())collect(s,k);
 for(const q of quests){
  assert(canStart(q,s),q.code);
  for(const k of [...evidence(q),...challenge(q)?[badge(q)]:[]]){
   if(s.has(k))continue;
   if(q.needs==='Counter'&&k.endsWith('_best')){
    attempt(q,s,limits[q.code],true);
    continue;
   }
   const start=[...s];
   const apply=ok=>early.has(k)?collect(s,k,ok):award(q,s,k,ok);
   assert(!apply(false)); // Cancelled interaction, full inventory or failed write
   assert.deepEqual([...s],start);
   failures.push(k);
   s=retryState(s);
   assert(apply(true),k);
   s=retryState(s);
   assert(!apply(true),k);
  }
  assert(success(q,s),q.code);
 }
 assert(quests.every(q=>success(q,s)));
 return {s,failures};
}
const a=play(false),b=play(true);
assert.deepEqual(a.s,b.s);
assert.equal(a.failures.filter(k=>k.endsWith('_paid')).length,12);
assert.equal(a.failures.filter(k=>k.endsWith('_claimed')).length,4);
assert.equal(a.failures.filter(k=>k in chests).length,6);
for(const q of quests.filter(q=>q.kind==='Companions')){
 const pending=new Set(a.s),k=q.code+'_claimed';
 pending.delete(k);
 assert(pending.has(q.code+'_lure'));
 assert(!award(q,pending,'wrong_site'));
 assert(!award(q,pending,k,false));
 assert(!success(q,pending));
 assert(award(q,pending,k));
 assert(!award(q,pending,k));
}
const missing=quests.filter(q=>q.kind==='Favors').filter(q=>{
 const start=q.steps[0].label.split(' ').at(-1);
 const b=book.find(t=>t.code===q.code);
 return !new RegExp('\\b'+start+'\\b','i').test([...b.steps,...b.hints].join(' '));
});
console.log('Reference model passed · 38 quests, 46 hint pairs, 2 clear orders, '+orders+' evidence permutations, 6 score boundaries, '+a.failures.length+' injected failures');
assert.deepEqual(missing.map(q=>q.code),[]);
console.log('All eight favor contacts appear in the Questbook');

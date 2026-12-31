// Run after regenerating the local Orchard study.
const fs=require('fs'),vm=require('vm'),assert=require('assert'),path=require('path');
const base=path.resolve(__dirname,'../../..'),study=base+'/build/orchard-route/study/';
const read=p=>fs.readFileSync(p,'utf8'),local=p=>read(study+p),data=p=>read(base+'/data/'+p);
const gen=p=>base+'/fxdata/generated/'+p;
const arr=(file,key)=>read(gen(file+'.txt')).split(key+'[] = {')[1].split('}')[0].split(',').map(Number);
const roster=JSON.parse(data('json/creatures.json')),bank=JSON.parse(local('collectibles.html').split('const rows=')[1].split(';\n')[0]);
const {regions,places}=vm.runInNewContext(local('bonds.js').split('const bonds=')[0]+'const gPlaces='+local('gather.js').split('const gPlaces=')[1].split('const gSites=')[0]+';({places:gPlaces,regions:gRegions})');
const lures=[...data('text/lure-flavor.md').matchAll(/^## \d+ (.+)$/gm)].map(m=>m[1]);
const wild=JSON.parse(data('lure-sources.toml').split('common = ')[1].trim().replace(/,\s*\]$/,']'));
const art={},nodes={},edges=[];
function node(id,name,group,icon,info=''){
 if(icon){
 const row=bank.find(r=>r.name===icon);assert(row,icon);
 art[icon]??=fs.readFileSync(study+row.portrait).toString('base64')
 }
 nodes[id]={name,group,icon,info}
}
function link(a,b,how,mode='both',via=''){edges.push({a,b,how,mode,via})}
for(const c of roster)node('c'+c.id,c.name,'Creatures',c.name,'#'+String(c.id+1).padStart(3,'0')+' · '+[c.type1,c.type2].filter(t=>t!=='none').join(' / '));
lures.forEach((n,i)=>node('l'+i,n,'Lures',n+(i<4?' · crude':''),i<4?'Common · wild GATHER':'Special · DRAW'));
regions.forEach((n,i)=>node('s'+i,n,'Stations',null,'Choose one visitor after 12 steps.'));
const tiers=['Crude','Fine','Pure'];
wild.forEach((list,k)=>list.forEach(([r,c,p,t])=>link('c'+c,'l'+k,'GATHER · '+regions[r]+' · '+p+'%','both',tiers[t])));
const raw=fs.readFileSync(gen('lureRoutes.bin')),sites=fs.readFileSync(gen('lureSites.bin'));
const routes=[];
for(let i=0;i<38;i++){
 const [a,b,c,d,reward]=raw.slice(i*5,i*5+5),l='l'+(i<28?i%4:i-24),s='s'+(i<28?i>>2:sites[i-28]);
 const visitors=[a,b,c].filter(x=>x!==255).map(x=>'c'+x);
 routes.push({l,s,visitors,draw:d===255?null:visitors[d],reward:d===255?null:'l'+(reward-8)})
}
const field=arr('fieldSources','fieldSourceTables'),defs=arr('fieldSources','fieldSourceDefs');
for(let i=0;i<4;i++){
 const [f,start,count]=defs.slice(i*4,i*4+3),site='f'+i;
 node(site,regions[i<2?1:6]+' · '+(f?'Fossils':'Fishing'),'Field',f?'Fossil Brush':'Sponge · crude',f?'No lure required':'Uses Sponge');
 if(!f)link('l1',site,'Use Sponge');
 for(let j=0;j<count;j++){
 const pool=field.slice(12*(start+j),12*(start+j)+10);
 for(const id of new Set(pool))link(site,'c'+id,f?'Excavate':'Fish','both',(f?'':tiers[j]+' · ')+pool.filter(v=>v===id).length+'/10')
 }
}
const from=arr('evolution','evolutionSource'),levels=arr('evolution','evolutionLevel');
arr('evolution','evolutionTarget').forEach((id,i)=>link('c'+from[i],'c'+id,'Evolve · Lv '+levels[i]));
node('start','Starter choice','Field',null,'Choose one partner');
arr('rewards','offerSpecies').slice(0,3).forEach(id=>link('start','c'+id,'Choose one'));
link('start','l0','Guide gift · once','both','Fine');
const chest=read(base+'/src/engine/world/TreasureData.hpp');
for(const [,x,y,id,label] of chest.matchAll(/\{(\d+), (\d+), (\d+)\}, \/\/ (.*?) -/g)){
 if(+id>=128)continue;
 const k='ch'+x+'_'+y;node(k,label,'Caches',null,'Tile '+x+', '+y);
 link(k,'l'+Math.floor(+id/3),'Chest · once','both',tiers[id%3])
}
const shop=arr('shops','rows');
node('shop','Market City shop','Field',null,'Repeat purchase');
for(let i=0;i<shop.length;i+=4)if(shop[i+1]===1)link('shop','l'+Math.floor(shop[i+2]/3),shop[i+3]+' coins','both',tiers[shop[i+2]%3]);
const ledger=require('./quest-flags.json').rows;
const gates={d0:'Sunken Works',d1:'Rootheart',d2:'Reliquary',d3:'Cider Cellar',d4:'Echo Vault',r3:'Seed Bank',r4:'Salvage Hold',r5:'Moon Garden'};
places.forEach(([,name,verb,id,type,gate,tool],i)=>{
 const p='p'+i;
 node(p,name,'Sites',tool,verb+' · '+(gate?'Requires '+tool:'Open source'));
 if(tool){
 node(gate,gates[gate],'Rooms',null,'Clear room');
 node('t'+i,tool,'Tools',tool,'Permanent unlock');
 link(gate,'t'+i,'Clear','plan');link('t'+i,p,'Unlock','plan')
 }
 if(id>=0)link(p,'l'+(id<12?Math.floor(id/3):id-8),verb+' · proposed renewal','plan');
 else if(id!==-3)link(p,id===-1?'f0':'f3','Uses visitor pool','plan');
 else nodes[p].info='Guild finale · restore all eight sites and KEEP from Old Seed, Moonbloom and Scale routes.'
});
for(const [g,l] of [['r3',11],['r4',13],['r5',12]])link(g,'l'+l,'Chest · once','plan');
const special={};
for(const q of ledger){
 const id='q'+q.code;
 if(q.kind==='Companions'){
 const x=bank.find(r=>r.category==='Quest lures'&&r.detail.endsWith(q.reward));
 const c='c'+roster.find(r=>r.name===q.reward).id,l='offer'+q.code,p='point'+q.code;
 special[c]=p;
 node(id,q.name,'Quests',null,q.steps.slice(0,-2).map(t=>t.label).join(' → '));
 node(l,x.name,'Offerings',x.name,'One use · cannot sell or discard');
 node(p,x.detail.split(' · ')[0],'Sites',x.name,'Press A · full storage preserves the lure');
 link(id,l,'Issue once','plan');link(l,p,'Offer here','plan');link(p,c,'Auto-recruit once','plan')
 }else if(/ lure$/.test(q.reward)&&lures.includes(q.reward.split(' ')[0])){
 node(id,q.name,'Quests',null,q.steps.at(-1).label);link(id,'l'+lures.indexOf(q.reward.split(' ')[0]),'Reward · once','plan')
 }
}
for(const e of edges)assert(nodes[e.a]&&nodes[e.b],JSON.stringify(e));
assert.equal(Object.keys(special).length,4);
const model={nodes,edges,routes,art,special};
const html=read(__dirname+'/economy-template.html').replace('@MODEL@',()=>JSON.stringify(model));
fs.writeFileSync(__dirname+'/economy.html',html);
fs.writeFileSync(study+'economy.html',html.replace('href="README.md"','href="index.html#walk"'));

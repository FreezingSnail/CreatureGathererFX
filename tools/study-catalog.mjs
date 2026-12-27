// Retain the original study's sprite inspector. Its old planning rows provide
// artwork paths only. Rebuild all sources and reward links from campaign data.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const dir='build/orchard-route/study/';
const read=file=>fs.readFileSync(file,'utf8');
const write=(name,body)=>fs.writeFileSync(dir+name,body);
const archive=dir+'archive/prior-gathering-pages/';
fs.mkdirSync(archive,{recursive:true});
for(const name of ['collectibles.html','collectibles.csv','expansion.html'])
  if(!fs.existsSync(archive+name))fs.copyFileSync(dir+name,archive+name);
const template=read(archive+'collectibles.html');
const original=template.match(/const rows=(\[.*?\]);\n/s);
const art=JSON.parse(original[1]);
const book=JSON.parse(read('data/questbook.json'));
const world=JSON.parse(read('maps/world_map.json'));
const shop=read('fxdata/generated/shops.txt').match(/rows\[\] = \{([^}]+)\}/)[1].split(',').map(Number);
const {creatures,lures,routes}=JSON.parse(read(dir+'gather-data.json'));
const notes=kind=>read('data/text/'+kind+'-flavor.md').split(/^## \d+ /m).slice(1).map(s=>s.trim().split(/\n+/));
const flavor=notes('compendium'),supply=notes('consumable'),bait=notes('lure');
const rows=[];
const questLinks=ids=>ids.map(i=>[book[i].title,'index.html?quest='+i]);
const clue=q=>q.steps.map(s=>s.slice(1).join(' ')).join('\n');
const matching=id=>book.flatMap((q,i)=>parseInt(q.portrait,10)===id?[i]:[]);
function add(index,category,name,source,detail,more='',links=[],tags=[]){
  const {mini,portrait}=art[index];
  for(const path of [mini,portrait])assert(fs.existsSync(dir+path),path);
  rows.push({category,name,status:'Game',source,detail,more,links,tags,mini,portrait});
}
for(const [i,c] of creatures.entries()){
  const quests=matching(i+1);
  const source=quests.length?clue(book[quests[0]]):[...new Set(c.sources)].join('\n');
  add(i,'Creatures',c.name,source||'No direct source listed','#'+String(i+1).padStart(3,'0')+' · '+c.types.join(' / '),
    flavor[i][1],questLinks(quests),quests.length?['Companions']:source?[]:['Check route']);
}
function price(kind,id){
  for(let i=0;i<shop.length;i+=4)if(shop[i+1]===kind&&shop[i+2]===id)return 'Market shop · '+shop[i+3]+' coins';
}
for(const [i,name] of lures.entries()){
  const id=i<4?3*i+2:i+8;
  const places=world.scripts.filter(t=>t.script.includes('give_lure '+id+';'));
  const gifts=routes.filter(r=>r.reward===name&&r.draw).map(r=>'Release '+r.draw+' · '+r.site);
  const sources=[price(1,id),...gifts,...places.map(t=>'Map reward · '+t.x+', '+t.y)].filter(Boolean);
  const links=places.map(t=>['Map '+t.x+', '+t.y,'index.html?x='+t.x+'&y='+t.y]);
  add(128+id,'Lures',name,sources.join('\n'),i<4?'Shop lure':'Special lure',
    [bait[i][1],...routes.filter(r=>r.lure===name).map(r=>r.site+' · '+r.visitors.join(', '))].join('\n'),
    [...questLinks(matching(129+id)),...links]);
}
const effects=read('data/consumables.csv').trim().split('\n').filter(s=>/^\d+,/.test(s));
for(const [i,[name,text]] of supply.entries()){
  const [,kind,n]=effects[i].split(',');
  add(150+i,'Supplies',name,price(0,i)||'No shop listing',kind+' · '+n,text);
}
for(let id=159;id<=194;id++){
  const ids=matching(id);
  if(!ids.length)continue;
  const q=book[ids.at(-1)],museum=id<=174;
  add(id-1,museum?'Museum':'Stamps & badges',q.reward,clue(q),q.title,q.done.join(' '),questLinks(ids),
    museum?[id<167?'Hidden finds':'Story exhibits']:[]);
}
const hook=world.scripts.find(t=>t.script.includes('set flag_zzz_tools_hook;'));
add(202,'Tools','Ancient Hook','Pull both winches in Wreck Cove.','Bay inlet','', [['Wreck Cove','index.html?x='+hook.x+'&y='+hook.y]],['Gathering tools']);
add(203,'Tools',book[9].reward,clue(book[9]),book[9].title,'',questLinks([9]),['Gathering tools']);
for(const [n,id] of [4,6,14,16].entries()){
  const q=book[id];
  add(204+n,'Quest lures',art[204+n].name,clue(q),q.reward,q.done.join(' '),questLinks([id]),['Companions']);
}
const header=['category','name','status','source','detail','more','tags'];
write('collectibles.csv',[header,...rows.map(r=>header.map(k=>r[k]))].map(cols=>cols.map(v=>'"'+String(v).replaceAll('"','""')+'"').join(',')).join('\r\n')+'\r\n');
const style='<style>body,main,button,input,select,dialog,th,td,.note,.pill,.download{background:white!important;color:black!important;border-color:black!important}a{color:black}button[aria-pressed=true]{background:black!important;color:white!important}</style>';
write('collectibles.html',template.replace(original[1],()=>JSON.stringify(rows).replaceAll('<','\\u003c'))
 .replace('</style>','</style>'+style)
 .replace(/<div class="note">.*?<\/div>/,'<div class="note"><button id="conflicts">Quest companions and lures →</button> <a href="index.html?quest=8">Fishing Rod · Win it from Angler Kit ↗</a></div>')
 .replace(/<select id="scope".*?<\/select>/,'<input id="scope" type="hidden">')
 .replace(/<footer.*?<\/footer>/s,'<footer>Portrait catalog · <a href="families.html">Evolution families</a> · <a href="gathering-routes.html">Gathering routes</a></footer>')
 .replace('Gatherer’s Guild','Gathering sites'));
const groups=[['Companions',[4,6,14,16]],['Tools',[8,9]],['Club checks',[10,11,12,13,34,35,36,37,38,39]],
  ['Museum',book.flatMap((q,i)=>q.title.startsWith('Exhibit ')?[i]:[])]];
write('expansion.html',`<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>World activities</title>
<style>body{max-width:1100px;margin:24px auto;padding:0 4vw;font:16px/1.45 system-ui}nav{display:flex;flex-wrap:wrap;gap:16px}a{color:inherit}h1,h2{font:normal 36px Georgia}h2{font-size:28px}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,290px),1fr));gap:10px}article{border:1px solid;padding:15px}img{float:right;image-rendering:pixelated;width:72px;margin:0 0 6px 8px}summary{cursor:pointer;margin:8px 0}</style>
<nav><a href="index.html">World map</a><a href="quests.html">All quests</a><a href="collectibles.html">Collectibles</a><a href="market-city.html#museum">Grand Museum</a><a href="clubs.html">Clubs</a></nav>
<h1>World activities</h1><nav>${groups.map(([title])=>'<a href="#'+title.split(' ')[0].toLowerCase()+'">'+title+'</a>').join('')}</nav>
${groups.map(([title,ids])=>`<h2 id="${title.split(' ')[0].toLowerCase()}">${title}</h2><section>${ids.map(i=>{
 const q=book[i];
 return `<article>${q.portrait?'<img alt="" src="../../../images/questbook/'+q.portrait+'.png">':''}<b>${q.reward}</b><br>${q.title}<details><summary>${q.steps.length} steps</summary>${clue(q).split('\n').map(s=>'<p>'+s+'</p>').join('')}</details><a href="index.html?quest=${i}">Find on map ↗</a></article>`;
}).join('')}</section>`).join('')}</html>`);
console.log(rows.length+' illustrated entries · '+rows.filter(r=>r.tags.includes('Check route')).length+' creatures without a listed source');

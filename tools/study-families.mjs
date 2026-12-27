// Use the compiled edges. The roster alone only declares the starter chains.
import fs from 'node:fs';
import assert from 'node:assert/strict';

const dir='build/orchard-route/study';
const art='collectible-art/portraits/creatures';
const images=fs.readdirSync(dir+'/'+art);
const roster=JSON.parse(fs.readFileSync('data/json/creatures.json','utf8'));
const source=fs.readFileSync('fxdata/generated/evolution.txt','utf8');
function column(name){
  const line=source.split('\n').find(s=>s.includes('evolution'+name+'[]'));
  return line.split('{')[1].split('}')[0].split(',').map(Number);
}
const from=column('Source'),to=column('Target'),levels=column('Level');
assert.equal(from.length,to.length);
assert.equal(from.length,levels.length);
const seen=new Set();
const families=roster.filter(c=>!to.includes(c.id)).map(c=>{
  const line=[];
  while(c){
    assert(!seen.has(c.id),'Repeated evolution for '+c.name);
    seen.add(c.id);
    const i=from.indexOf(c.id),number=String(c.id+1).padStart(3,'0');
    const file=images.find(name=>name.startsWith(number+'-'));
    assert(file,'Missing portrait '+number);
    const types=[c.type1,c.type2].filter(t=>t!=='none').join(' / ');
    line.push(`<div><small>#${number}</small><img src="${art}/${file}" alt=""><b>${c.name}</b><small>${types}</small></div>`);
    if(i<0)break;
    line.push(`<span>Lv ${levels[i]}<br>⟶</span>`);
    c=roster.find(v=>v.id===to[i]);
    assert(c);
  }
  return `<article data-size="${(line.length+1)/2}">${line.join('')}</article>`;
});
assert.equal(seen.size,roster.length);
fs.writeFileSync(dir+'/families.html',`<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Evolution families · Open Bay</title>
<style>
body{max-width:1250px;margin:24px auto;padding:0 3vw;font:16px/1.4 system-ui;color:black;background:white}
nav,section,article{display:flex;align-items:center;gap:16px;flex-wrap:wrap}
nav{padding-bottom:16px;border-bottom:1px solid}a{color:inherit}
h1{font:normal clamp(32px,5vw,54px) Georgia;margin:24px 0 4px}
input,select{padding:10px;font:inherit;background:white;color:black;border:1px solid;border-radius:5px;max-width:100%}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,490px),1fr));gap:12px;margin:20px 0}
article{border:1px solid;justify-content:center;text-align:center;padding:18px 4px;gap:4px;flex-wrap:nowrap}
article div{width:24%;overflow-wrap:anywhere;font-size:clamp(11px,2.6vw,15px)}
img{image-rendering:pixelated;display:block;margin:8px auto;width:min(100%,96px)}
span,small{display:block;font:12px monospace;margin-top:5px}
[hidden]{display:none}
</style>
<nav><a href="index.html">World map</a><a href="collectors.html">Collectors</a><a href="collectibles.html">Collectibles</a><a href="economy.html">Gathering</a></nav>
<h1>Evolution families</h1><p>${roster.length} creatures · ${from.length} evolutions. Each arrow shows the level needed for the next form.</p>
<section><input type="search" placeholder="Name, type or number" aria-label="Search"><select aria-label="Family length"><option value="">All families</option><option value="3">Three forms</option><option value="2">Two forms</option><option value="1">Single form</option></select><output></output></section>
<main>${families.join('')}</main>
<script>
const input=document.querySelector('input'),size=document.querySelector('select');
function filter(){
 let count=0;
 for(const family of document.querySelectorAll('article')){
   family.hidden=(size.value&&family.dataset.size!==size.value)||!family.textContent.toLowerCase().includes(input.value.trim().toLowerCase());
   if(!family.hidden)count++;
 }
 document.querySelector('output').textContent=count+' of ${families.length} families';
}
input.oninput=size.onchange=filter;filter();
</script></html>`);
console.log(families.length+' families · '+from.length+' evolutions');

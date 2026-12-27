#!/usr/bin/env node
// Refresh the gathering study's current-game data panels from shipping inputs.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const study = path.join(root, 'build/orchard-route/study');
const archive = path.join(study, 'archive/prior-gathering-pages');
const pageNames = ['economy.html', 'gathering-routes.html', 'gather.html'];
const read = p => fs.readFileSync(path.join(root, p), 'utf8');
const bin = p => fs.readFileSync(path.join(root, p));
const parseArray = (file, name) => {
  const text = read(`fxdata/generated/${file}.txt`), match = text.match(new RegExp(`${name}\\[\\] = \\{([^}]+)\\}`));
  if (!match) throw new Error(`Missing generated table ${file}.${name}`);
  return match[1].split(',').map(s => Number(s.trim())).filter(Number.isFinite);
};
const escape = s => String(s).replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('>', '&gt;').replaceAll('"', '&quot;');

if (!fs.existsSync(study)) throw new Error(`Missing study directory ${study}; build the Orchard study first.`);
fs.mkdirSync(archive, { recursive: true });
for (const name of pageNames) {
  const source = path.join(study, name), saved = path.join(archive, name);
  if (fs.existsSync(source) && !fs.existsSync(saved)) fs.copyFileSync(source, saved);
}

const roster = JSON.parse(read('data/json/creatures.json'));
const lures = [...read('data/text/lure-flavor.md').matchAll(/^##\s+\d+\s+(.+)$/gm)].map(m => m[1].trim());
const supplies = [...read('data/text/consumable-flavor.md').matchAll(/^##\s+\d+\s+(.+)$/gm)].map(m => m[1].trim());
const routeBytes = bin('fxdata/generated/lureRoutes.bin');
const routeSites = bin('fxdata/generated/lureSites.bin');
const regionNames = ['Meadow', 'Orchard Hills', 'River Forks', 'High Woods', 'Moss Hollow', 'Crystal Cavern B1', 'Lake shore'];
const routes = [];
for (let i = 0; i < routeBytes.length / 5; i++) {
  const row = [...routeBytes.slice(i * 5, i * 5 + 5)];
  const site = i < 28 ? i >> 2 : routeSites[i - 28];
  const lure = i < 28 ? i % 4 : i - 24;
  const visitors = row.slice(0, 3).filter(id => id !== 255);
  routes.push({ id: i, station:site, site: regionNames[site], lure: lures[lure], visitors: visitors.map(id => roster[id]?.name ?? `#${id}`), draw: row[3] === 255 ? null : roster[visitors[row[3]]]?.name, reward: row[3] === 255 ? null : lures[row[4] - 8] });
}
if (roster.length !== 128 || routes.length !== 38 || lures.length !== 14) throw new Error(`Unexpected source counts: ${roster.length} creatures, ${routes.length} routes, ${lures.length} lure families`);

const starterIds = parseArray('rewards', 'offerSpecies').slice(0, 3);
const evoFrom = parseArray('evolution', 'evolutionSource'), evoTo = parseArray('evolution', 'evolutionTarget'), evoLv = parseArray('evolution', 'evolutionLevel');
const fieldChoices = parseArray('fieldSources', 'fieldChoices');
const sourceMap = new Map(roster.map(c => [c.name, []]));
for (const id of starterIds) sourceMap.get(roster[id].name)?.push('Starter choice');
for (const r of routes) for (const name of r.visitors) sourceMap.get(name)?.push(`${r.site} · ${r.lure}`);
for (let i = 0; i < evoFrom.length; i++) sourceMap.get(roster[evoTo[i]]?.name)?.push(`Evolve ${roster[evoFrom[i]]?.name} · Lv ${evoLv[i]}`);
const map=JSON.parse(read('maps/world_map.json'));
const action=(kind,id)=>map.scripts.find(t=>t.script.includes(kind+' '+id+';'));
const fieldRegions=['Shellstone Bay','Shellstone Bay','Lake shore','Fossil Grotto','Meadow','Orchard Hills','River Forks','Moss Hollow','Moss Hollow','Crystal Beds','Orchard Hills'];
const defs=parseArray('fieldSources','fieldSourceDefs');
const labels=[];
for(const file of ['data/beta-area.toml',...fs.readdirSync(path.join(root,'data/areas')).filter(n=>n.endsWith('.toml')).map(n=>'data/areas/'+n)]){
  for(const [,title,id] of read(file).matchAll(/^# (.+?) · [^\n]+\n\[\[field_source\]\]\s+id\s*=\s*(\d+)/gm))
    labels[Number(id)]=title;
}
const fieldSites = [];
for(let siteId=0;siteId<fieldChoices.length/16;siteId++){
  const at=siteId*16,baits=fieldChoices.slice(at,at+2);
  const meta={area:fieldRegions[siteId],kind:defs[siteId*4]?'Fossil bed':'Fishing pier'};
  const {x,y}=action('field',siteId);
  meta.name=labels[siteId]??meta.area+' · '+x+', '+y;
  const pools = [];
  for (let offer = 0; offer < 2; offer++) {
    const base = at + 2 + offer * 7, count = fieldChoices[base + 4];
    const species = fieldChoices.slice(base, base + 4).slice(0, count).map(id => roster[id]?.name).filter(Boolean);
    const lureIndex = baits[offer] < 12 ? (baits[offer] - 2) / 3 : baits[offer] - 8;
    if (baits[offer] !== 255 && species.length) pools.push({ bait: lures[lureIndex] ?? `Lure ${baits[offer]}`, species, levels: [fieldChoices[base + 5], fieldChoices[base + 6]] });
    for (const name of species) sourceMap.get(name)?.push(`${meta.name} · ${lures[lureIndex]}`);
  }
  fieldSites.push({ id: siteId, x, y, name: meta.name, area: meta.area, kind: meta.kind, pools });
}

const quests = JSON.parse(read('data/questbook.json'));
const questRows = quests.map((q, i) => ({ title: q.title, reward: q.reward, portrait: q.portrait ? `images/questbook/${q.portrait}.png` : '', steps: q.steps.length, id: i }));
for (const q of quests) if (sourceMap.has(q.reward)) sourceMap.get(q.reward).push(`Questbook · ${q.title}`);
const shopRows = parseArray('shops', 'rows');
const shops = [];
for (let i = 0; i < shopRows.length; i += 4) {
  const [shop, kind, id, price] = shopRows.slice(i, i + 4);
  const lureIndex = id < 12 ? (id - 2) / 3 : id - 8;
  shops.push({ shop, kind: kind === 1 ? 'Lure' : 'Supply', item: kind === 1 ? lures[lureIndex] : supplies[id], price });
}
const current = { counts: { creatures: roster.length, lureFamilies: lures.length, lureRoutes: routes.length, fishingAndDigSites: fieldSites.length, quests: quests.length }, lures, routes, fields: fieldSites, creatures: roster.map(c => ({ name: c.name, types: [c.type1, c.type2].filter(t => t !== 'none'), sources: sourceMap.get(c.name) })), quests: questRows, shops };
fs.writeFileSync(path.join(study, 'gather-data.json'), JSON.stringify(current, null, 2) + '\n');

const link=({x,y},label)=>`<a href="index.html?gather=1&x=${x}&y=${y}">${escape(label)} ↗</a>`;
const art=fs.readdirSync(path.join(study,'collectible-art/portraits/creatures'));
function creature(name){
  const id=roster.findIndex(c=>c.name===name);
  const image=art.find(s=>s.startsWith(String(id+1).padStart(3,'0')+'-'));
  return `<span><img src="collectible-art/portraits/creatures/${image}" alt="">${escape(name)}</span>`;
}
const cards=routes.map(r=>`<tr><td>${link(action('station',r.station),r.site)}</td><th>${r.lure}</th>
<td><div>${r.visitors.map(creature).join('')}</div></td><td>${r.draw?'Draw '+r.draw+' → '+r.reward:'Keep'}</td></tr>`).join('');
const fields=fieldSites.flatMap(s=>s.pools.map(p=>`<tr><td>${link(s,s.name)}<br>${s.kind}</td><th>${p.bait}</th>
<td><div>${p.species.map(creature).join('')}</div></td><td>Lv ${p.levels.join('–')}</td></tr>`)).join('');
const table=(rows,last)=>`<section><table><thead><tr><th>Location</th><th>Lure</th><th>Visitors</th><th>${last}</th></tr></thead><tbody>${rows}</tbody></table></section>`;
const sections={
 'economy.html':['Market shop',`<p>${link({x:131,y:97},'Market City shop')} · Healing is free in every club.</p><table><thead><tr><th>Item</th><th>Type</th><th>Coins</th></tr></thead><tbody>${shops.map(s=>`<tr><th>${s.item}</th><td>${s.kind}</td><td>${s.price}</td></tr>`).join('')}</tbody></table><h2>Draw exchanges</h2>${table(routes.filter(r=>r.draw).map(r=>`<tr><td>${link(action('station',r.station),r.site)}</td><th>${r.lure}</th><td>${creature(r.draw)}</td><td>${r.reward}</td></tr>`).join(''),'Reward')}`],
 'gathering-routes.html':['Lure boxes',`<p>${routes.length} routes across ${regionNames.length} boxes. Select a location to see the box on the map.</p>${table(cards,'Choice')}`],
 'gather.html':['Fishing and fossils',`<p>${fieldSites.length} sites. Each row shows the bait and visitors for one choice.</p>${table(fields,'Levels')}`]
};
for(const [name,[title,body]] of Object.entries(sections)){
  const nav=Object.entries(sections).map(([file,[label]])=>`<a href="${file}">${label}</a>`).join('');
  fs.writeFileSync(path.join(study,name),`<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>${title} · Open Bay</title><style>body{max-width:1120px;margin:24px auto;padding:0 3vw;font:15px/1.45 system-ui}nav,div{display:flex;gap:18px;flex-wrap:wrap}a{color:inherit}nav{border-bottom:1px solid;padding-bottom:16px}h1,h2{font:normal 42px Georgia}h2{font-size:28px}input{padding:10px;font:inherit;border:1px solid;width:min(90%,420px)}section{overflow:auto}table{border-collapse:collapse;width:100%;margin-top:20px}td,th{text-align:left;border-bottom:1px solid;padding:10px}thead{color:white;background:black}span{display:inline-block;text-align:center;font-size:13px}img{display:block;margin:auto;width:48px;image-rendering:pixelated}td div{gap:10px}output{display:block;margin-top:8px}</style>
<nav><a href="index.html">World map</a>${nav}<a href="collectibles.html">Collectibles</a></nav><h1>${title}</h1>
<input type="search" placeholder="Search a place, item or creature" aria-label="Search"><output></output>${body}
<script>const input=document.querySelector('input');input.oninput=()=>{let n=0;for(const row of document.querySelectorAll('tbody tr')){row.hidden=!row.textContent.toLowerCase().includes(input.value.trim().toLowerCase());if(!row.hidden)n++}document.querySelector('output').textContent=n+' matches'};</script></html>`);
}

import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const study = path.join(root, 'build/orchard-route/study');
const planning = path.join(root, 'docs/planning/2026-12-24-orchard-route');
const names = ['collectors.html', 'world-review.html', 'rental.html'];
fs.mkdirSync(study, { recursive: true });
const archive = path.join(study, 'archive', 'before-game-data-sync');
for (const name of names) {
  const current = path.join(study, name), prior = path.join(archive, name);
  if (fs.existsSync(current) && !fs.existsSync(prior)) {
    fs.mkdirSync(archive, { recursive: true });
    fs.copyFileSync(current, prior);
  }
}

const read = file => fs.readFileSync(path.join(root, file), 'utf8');
const world = JSON.parse(read('maps/world_map.json'));
const creatures = JSON.parse(read('data/json/creatures.json'));
const byName = new Map(creatures.map(c => [c.name, c]));
const economy = fs.readFileSync(path.join(planning, 'economy.html'), 'utf8');
const prefix = 'const {nodes:N,edges:E,routes:R,art,special}=';
const begin = economy.indexOf(prefix) + prefix.length;
const end = economy.indexOf(';\n', begin);
if (begin < prefix.length || end < 0) throw new Error('Cannot read Orchard study portrait catalog');
const artData = JSON.parse(economy.slice(begin, end));
const portraits = Object.fromEntries(Object.values(artData.nodes)
  .filter(n => n.group === 'Creatures' && n.icon && artData.art[n.icon])
  .map(n => [n.name, artData.art[n.icon]]));
const tiles = fs.readFileSync(path.join(root, 'images/tiles.png')).toString('base64');
const battleOf = (trainer, key) => trainer.stages.find(s => s.key === key)?.battle;
const teamOf = battle => (battle?.team ?? []).map(c => [c.creature, c.level]);
const kitsOf = battle => (battle?.team ?? []).map(c => c.custom ?? byName.get(c.creature)?.moves ?? []);
const roster = world.trainers.map(t => {
  const first = battleOf(t, 'first');
  if (!first) return null;
  const rematch = battleOf(t, 'rematch');
  const required=t.stages.find(s=>s.key==='first')?.when?.set??[];
  const master=t.role!=='captain'&&required.includes('flag_fossil_complete')&&required.filter(f=>f.endsWith('_complete')).length===7;
  const max = Math.max(...first.team.map(c => c.level));
  const profile = {difficulty: 'Up to Lv '+max, persona:first.persona};
  const role = master ? 'Master' : t.role === 'captain' ? 'Captain' : 'Trainer';
  const area = role === 'Master' ? `Master · map ${t.x}, ${t.y}` : role === 'Captain' ? 'Regional captain' : `Map ${t.x}, ${t.y}`;
  return {
    key: t.key, name: t.name, x: t.x, y: t.y, role, area,
    before: first.before?.replaceAll('|',' ') ?? '',
    refusal:t.stages.find(s=>s.key==='locked')?.say?.replaceAll('|',' '),
    after: first.win?.say?.replaceAll('|', ' ') ?? first.revisit?.replaceAll('|', ' ') ?? '',
    reward: (first.win?.set ?? []).join(', ') || 'Victory recorded',
    original: teamOf(first), team: teamOf(first), originalKits: kitsOf(first), kits: kitsOf(first),
    tiles: world.tiles.slice(Math.max(0,t.y-4),t.y+5).flatMap(row=>row.slice(Math.max(0,t.x-6),t.x+7)),
    difficulty: profile.difficulty, persona: profile.persona,
    ...(rematch ? {rematch:teamOf(rematch), originalRematch:teamOf(rematch), rematchKits:kitsOf(rematch), rematchProfile:{difficulty:'Expert',persona:['random','reader','frequency'].includes(rematch.persona)?rematch.persona:'frequency'}, rematchLine:rematch.revisit?.replaceAll('|',' ') ?? '', } : {}),
  };
}).filter(Boolean);
for (const r of roster) for (const [name] of [...r.team,...r.rematch??[]]) {
  if (!portraits[name]) throw new Error(`Missing study portrait for game trainer creature ${name}`);
}
const captains = roster.filter(r => r.role === 'Captain').map(r => r.key);
const circuit = roster.filter(r => r.role === 'Master').map(r => r.key);
const collectorTemplate = fs.readFileSync(path.join(planning, 'collectors-template.html'), 'utf8')
  .replace("byKey('bosun-lee')", 'byKey(circuit[0]) || roster[0]')
  .replace(/ if\(r.rematch\)\{\s+s\+='\<p>Expected party[^}]+\}/,'')
  .replace("'+refusal+'","'+(r.refusal||refusal)+'")
  .replace(/ if\(r.role==='Master'\)s\+=.*SURPRISE MOVES.*;/,'')
  .replace('</style>','body,button,input,select,article,.card,.msg,small,p,a,nav{color:black!important;background:white!important}button.active{background:black!important;color:white!important}</style>')
  .replace('97 map placements · 7 captain rematches · 8 proposed masters promoted from existing encounters', `${roster.length} collector placements · ${roster.filter(r=>r.rematch).length} captain rematches · ${circuit.length} Masters unlocked after beating all seven captains`)
  .replace('Defeat all seven regional captains to finish the main game and unlock Expert rematches and masters. Victories record eligibility here. Badge redemption, battles and map changes are outside this preview.', 'Lineups, dialogue, coordinates, unlock conditions and victory flags come from maps/world_map.json. Buttons simulate victories in this page only. Masters unlock when flag_fossil_complete is set.')
  .replace('<button id=finish>All masters defeated</button>', '<button id=finish>Mark Masters defeated</button>')
  .replace("const groups={'Masters':r=>r.role==='Master','Mainland guides':r=>r.role==='Guide','Captains':r=>r.role==='Captain','Dungeon collectors':r=>trials.includes(r.area),'Changed teams':r=>changed(r),'All collectors':()=>true};", "const groups={'Masters':r=>r.role==='Master','Captains':r=>r.role==='Captain','All collectors':()=>true};")
  .replace("$('summary').textContent=count(captains)+'/7 stamps eligible · '+count(circuit)+'/8 masters · '+count(captains.map(k=>k+'-rematch'))+'/7 rematches · '+(wins.has('angler-kit')?'Rod acquired':'Rod with Angler Kit')+(count(circuit)===8?' · Final gathering privilege eligible':'');", "$('summary').textContent=count(captains)+'/7 captains defeated · '+count(circuit)+'/8 masters defeated · '+count(captains.map(k=>k+'-rematch'))+'/7 rematches simulated';")
  .replace("</canvas><small>MAP TILE '+r.x+', '+r.y+'</small></div>", "</canvas><a href=\"index.html?x='+r.x+'&y='+r.y+'\">Open map</a><small>MAP TILE '+r.x+', '+r.y+'</small></div>")
  .replace("'<a href=\"README.md\">← Orchard study</a>'", "'<a href=\"index.html\">← Orchard study</a>'")
  .replace('href="README.md"', 'href="index.html"')
  .replace('<div id=summary></div>', '<nav><a href="families.html">Creature families</a> · <a href="world-review.html">World review</a> · <a href="rental.html">Tower practice</a></nav><div id=summary></div>')
const collectorData = JSON.stringify({roster,icons:portraits,tiles,circuit,captains});
fs.writeFileSync(path.join(study, 'collectors.html'), collectorTemplate.replace('@DATA@', collectorData));

function tableRows(source, symbol) {
  const start = source.indexOf(`${symbol}[] = {`);
  if (start < 0) throw new Error(`Missing ${symbol} encounter data`);
  return source.slice(start + symbol.length + 7).split('};')[0].trim().split(/\n/).map(l=>l.trim().replace(/,$/,'')).filter(Boolean).map(l=>l.split(',').map(Number));
}
const encounterSource = read('fxdata/data/encounters.txt');
const tables = tableRows(encounterSource, 'tables');
const zones = tableRows(encounterSource, 'zoneDefs').filter(z=>z[0]+256*z[1]!==65535);
const wild = tables.map((row,id)=>({id,levels:row.slice(-2),chunks:zones.filter(z=>id>=z[2]&&id<z[2]+z[3]).map(z=>z[0]+256*z[1]),creatures:row.slice(0,10).map(i=>creatures[i]?.name??`Species ${i}`)}));
const tower = read('src/engine/arena/ArenaShipping.cpp');
const towerRules = [
  'Bring your party or draft three level-24 rentals. Only rental teams can trade.',
  'Choose three of six at the start of a rental run. After each win, trade one rental for a defeated rival or keep your team.',
  'The rival pool has 12 regular trainers and 4 champion trainers; every fifth floor selects a champion.',
  'The tower heals the party before each floor. A loss or draw ends the run; a run ends after floor 255.',
  'Leaving restores the saved party and live HP. The tower does not roll back bag contents or coins.',
];
if (!tower.includes('rival = streak % 5 == 4') || !tower.includes('streak == 255') || !tower.includes('player.healParty()')) throw new Error('Tower rules source changed; review this study generator');
const worldReview = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>World review · current game data</title><style>body{max-width:1100px;margin:auto;padding:20px;font:16px/1.5 system-ui;color:black;background:white}a{color:inherit}header,article{background:#fff;border:1px solid #ccd7cc;border-radius:10px;padding:14px;margin:12px 0}input,select{font:inherit;padding:8px}article h2{margin:0}small{color:#567}img{width:48px;height:48px;image-rendering:pixelated;vertical-align:middle}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:10px}.item{display:inline-block;margin:4px;padding:6px;background:#eef1e5;border-radius:6px}</style><header><a href="index.html">← Orchard study</a><h1>World review</h1><p>Generated from current map, encounter tables, and shipping Tower rules. Trainer placements: ${roster.length}. Encounter tables: ${wild.length}. Encounter chunks: ${zones.length}.</p><a href="collectors.html">Collectors</a> · <a href="families.html">Creature families</a> · <a href="rental.html">Rental practice</a></header><main><h2>Authored trainer lineups</h2><input id="q" placeholder="Search trainer, key, creature" aria-label="Search trainer"><div id="trainers" class="grid"></div><h2>Wild encounter tables</h2><input id="wq" placeholder="Search species or table" aria-label="Search encounters"><div id="wild" class="grid"></div><h2>Shipping Market Tower</h2><ul>${towerRules.map(s=>`<li>${s}</li>`).join('')}</ul><p>Master encounters are not present as trainer records in maps/world_map.json. Any study-only master teams are proposals and are excluded from the authored roster above.</p></main><script>const d=${JSON.stringify({roster,wild,icons:portraits})};const esc=s=>String(s).replace(/[&<>\"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));function draw(){const q=document.querySelector('#q').value.toLowerCase();document.querySelector('#trainers').innerHTML=d.roster.filter(r=>(r.name+' '+r.key+' '+r.team.flat().join(' ')).toLowerCase().includes(q)).map(r=>'<article><h2>'+esc(r.name)+' · '+esc(r.role)+'</h2><small>'+esc(r.area)+' · map '+r.x+','+r.y+'</small><p>'+r.team.map(([n,l])=>'<span class="item"><img src="data:image/png;base64,'+d.icons[n]+'">'+esc(n)+' · Lv '+l+'</span>').join('')+'</p></article>').join('')}function wild(){const q=document.querySelector('#wq').value.toLowerCase();document.querySelector('#wild').innerHTML=d.wild.filter(r=>('table '+r.id+' '+r.creatures.join(' ')).toLowerCase().includes(q)).map(r=>'<article><h2>Encounter table '+r.id+'</h2><small>Levels '+r.levels.join('–')+' · '+r.chunks.length+' chunks</small><p>'+[...new Set(r.creatures)].map(n=>'<span class="item"><img src="data:image/png;base64,'+d.icons[n]+'">'+esc(n)+' · '+r.creatures.filter(x=>x===n).length*10+'%</span>').join('')+'</p></article>').join('')}document.querySelector('#q').oninput=draw;document.querySelector('#wq').oninput=wild;draw();wild();</script>`;
const syncedWorldReview = worldReview
  .replace('Master encounters are not present as trainer records in maps/world_map.json. Any study-only master teams are proposals and are excluded from the authored roster above.', `${circuit.length} authored Master encounters use their trainers’ current teams, personas, locations and deep links. Defeat all seven captains to challenge them.`)
  .replace(`Encounter chunks: ${zones.length}.`, `Masters: ${circuit.length}. Encounter chunks: ${zones.length}.`)
  .replace("esc(r.area)+' · map '+r.x+','+r.y+'</small><p>'", "esc(r.area)+' · map '+r.x+','+r.y+' · <a href=\"index.html?x='+r.x+'&y='+r.y+'\">Open map</a></small><p>'");
fs.writeFileSync(path.join(study, 'world-review.html'), syncedWorldReview);

// Keep the existing interactive battle practice, but state its scope clearly.
const rentalPath = path.join(study, 'rental.html');
let rental = fs.readFileSync(rentalPath, 'utf8');
rental = rental.replace('<title>Rental Tower · Market City</title>', '<title>Rental battle practice · Market City</title>')
  .replace('Every fifth opponent is a Tower Champion. A defeat or draw ends the run. Your team heals after each win. Rentals stay in the tower. Leaving the page ends this practice run.', 'Practice simulation: 3-on-3 at Lv 24 with a local roster draft. Shipping Market Tower instead rents 3 of 6, heals before floors, offers 3-for-1 trades after wins, and ends on loss/draw or floor 255. See World review for shipping rules.')
  .replace('<header><a href="market-city.html#arena">← Market City Arena</a>', '<header><a href="index.html">← Orchard study</a> · <a href="families.html">Creature families</a> · <a href="world-review.html">World review</a>');
rental=rental.replace(/<p>Practice simulation:.*?<\/p>/,'<p>Practice at level 24 with three rentals or a team you choose. Only rentals can trade. Every fifth floor is a champion. This browser simulation uses the game’s rental hands and opposing teams. It does not load a save or run the firmware battle AI.</p>');
fs.writeFileSync(rentalPath, rental);

// Generate the practice data bundle from the current balance/campaign source.
const rentalData = path.join(study, 'rental-data.mjs');
const result = spawnSync(process.execPath, [rentalData], { cwd: study, stdio: 'inherit' });
if (result.error) throw result.error;
if (result.status !== 0) throw new Error(`Rental practice roster generation failed: ${result.status}`);
console.log(`Generated current game studies: ${roster.length} trainers, ${wild.length} encounter tables, ${zones.length} chunks.`);

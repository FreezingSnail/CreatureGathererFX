// Build the static Glisk baseline. Review changes live in a separate sidecar.
const fs=require('fs'),assert=require('assert');
const read=f=>fs.readFileSync(__dirname+'/'+f,'utf8');
const {nodes,edges,routes,special}=JSON.parse(read('economy.html').split('const {nodes:N,edges:E,routes:R,art,special}=')[1].split(';\n')[0]);
const name=k=>nodes[k].name;
const names=ids=>ids.map(name).join(', ');
const paths=new Set(),blocks=[];
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;');
let section;
function field(key,label,value='',options){
 const path='/'+section+'/'+key;assert(!paths.has(path));paths.add(path);
 const attr='name="'+path+'"';
 const input=Array.isArray(options)?'<select '+attr+'>'+options.map(o=>'<option value="'+esc(o)+'"'+(o===value?' selected':'')+'>'+esc(o)+'</option>').join('')+'</select>':
 options==='long'?'<textarea rows="3" '+attr+'>'+esc(value)+'</textarea>':
 typeof value==='boolean'?'<input type="checkbox" '+attr+(value?' checked':'')+'>':
 '<input '+attr+(typeof value==='number'?' type="number" min="0" max="128" step="1" required':' type="text"')+' value="'+esc(value)+'">';
 return '<p><label>'+esc(label)+' '+input+'</label></p>';
}
function card(key,title,summary,body){
 section=key;
 blocks.push('<section id="'+key+'"><h2>'+esc(title)+'</h2><p>'+esc(summary)+'</p>'+body()+'</section>');
}
const select=(k,label,choices)=>field(k,label,choices[0],choices);
const rank=()=>select('priority','Study priority',['Undecided','Next pass','Later','Cut']);
const note=()=>field('notes','Notes or alternative','','long');
const fish=i=>[...new Set(edges.filter(e=>e.a==='f'+i&&e.how==='Fish'&&!special[e.b]).map(e=>e.b))];
const overlap=routes.find(r=>r.s==='s6'&&r.l==='l1').visitors.filter(c=>fish(2).includes(c));
card('distribution','01  •  Fossil Grotto overlap',names(overlap)+' appear in both Sponge station and fishing pools. ReefReaper also evolves from SiltSkorp. AncientJaw also appears with Acorn.',()=>
 select('reef','ReefReaper',['Undecided','Evolution only','Fishing only','Keep overlap'])+
 ['Platefin','AncientJaw'].map(n=>select(n,n,['Undecided','Fishing only','Station only','Keep overlap'])).join('')+
 field('sponge','Proposed replacement Sponge visitors','')+note());
card('evolution','02  •  Evolution and discovery','50 evolution targets, 24 also directly obtainable in the current tables. Keep evolved forms visible in wild battles. No branching materials or gathering bonuses.',()=>
 select('access','Recruitment',['Mostly evolution only','All evolution only','Keep current overlap','Decide per species'])+
 field('exceptions','Allowed exceptions or late-game shortcuts','','long')+
 field('wild','Allow evolved forms in wild battles',true)+note());
card('targets','03  •  Primary acquisition targets','Starting proposal only. Count each species once. Targets should sum to 128. Glisk does not recalculate the total.',()=>Object.entries({Common:38,Special:22,Fishing:12,Fossils:10,Evolution:42,Quest:4}).map(([k,v])=>field(k,k,v)).join('')+note());
card('fishing','04  •  One Sponge, two regions','The proposed union retains 23 fishable species. Crude or Fine alone strands eight species. Pure alone retains all 128 acquisition paths but loses six fishing options.',()=>
 select('pools','Tier-free pools',['Regional pools','More fishing spots','Pure pool only','Other'])+
 field('exclusive','Species reserved for fishing','','long')+field('fossils','Species reserved for fossils','','long')+note());
card('regions','05  •  Regional ecology','The next seven sections show the authored ten-slot base encounter tables and generated station visitors. Repeated wild names carry extra weight. A star marks an evolved form. Edit the lists as comma-separated names. These are drafts, with no automatic roster validation.',()=>rank()+field('rule','Rule for regional overlap','','long'));
const evolved=new Set(edges.filter(e=>e.how.startsWith('Evolve')).map(e=>e.b));
for(let i=0;i<7;i++){
 const region=name('s'+i),slug=region.toLowerCase().replaceAll(' ','-');
 const src=read('../../../data/'+(i?'areas/'+slug:'beta-area')+'.toml');
 const base=src.match(/name = "base"\s+lure_type = -1\s+species = \[([^\]]+)\]/)[1].split(',').map(n=>'c'+Number(n));
 assert.equal(base.length,10);
 const rs=routes.filter(r=>r.s==='s'+i);
 const marked=ids=>ids.map(id=>name(id)+(evolved.has(id)?'*':'')).join(', ');
 const localFish=i===1?0:i===6?2:null;
 card(slug,region,'Base wild table · '+marked(base),()=>
 field('identity','Regional identity or theme')+field('wild','Wild slots · 10',names(base),'long')+
 rs.map(r=>field('station/'+r.l,name(r.l)+(r.draw?' · DRAW '+name(r.draw)+' for '+name(r.reward):'')+(r.visitors.some(v=>special[v])?' · replace quest visitor':''),names(r.visitors))).join('')+
 (localFish===null?'':field('fish','Fish candidates · tiers merged, quest species removed',names(fish(localFish)),'long')+field('fossil','Fossil pool · current slots',names(edges.filter(e=>e.a==='f'+(localFish+1)).map(e=>e.b)),'long'))+
 field('collector','Collector team or difficulty notes')+field('club','Local Club award and reward')+note());
}
for(const [k,t,summary,prompt] of [
 ['clubs','06  •  Gatherer’s Clubs','Check records at a town examiner only. No polling. Medicine Run checks three successful chest claims in any order.','How should stamps, badges and payouts differ?'],
 ['gathering','07  •  Gathering and tools','Remove quality tiers. Retain KEEP and DRAW for regular lures. Review renewable sites, tool gates and the Guild finale.','Which unlocks and sources should remain?'],
 ['companions','08  •  Special gathering points','One-use offerings recruit automatically with A. Preserve the lure if storage is full. Remove competing sources for all four companions.','Changes to special sites or hints'],
 ['quests','09  •  Questbook and dependencies','38 quests, two long optional chains. Link the separate prototype to world progress. Last Refrain is in Echo Vault, while the current quest text places it in the Reliquary.','Quest changes or cuts'],
 ['dungeons','10  •  Puzzles and rewards','Retain visible entrances, local resets and harder bonus rooms. Sliding tiles are out. Ice remains deferred.','Room difficulty, placement and rewards'],
 ['world','11  •  Interiors and reactions','Prioritize places worth revisiting, NPC hints, changed dialogue, visible restorations and shortcuts.','Which locations should change first?'],
 ['campaign','12  •  Campaign test','Check all 128 species in one playthrough, starter alternatives, all DRAW links, retroactive clears, failed claims and return visits.','Pacing and completion criteria'],
 ['firmware','13  •  Firmware sizing','Last measured headroom was 310 program bytes. Save growth is acceptable. Measure menu, flags, script and puzzle costs separately.','What should be protected if space is tight?']
]){
 card(k,t,summary,()=>rank()+(k==='quests'?select('carillon','Carillon finale',['Undecided','Hidden Constellation in Reliquary','Last Refrain in Echo Vault']):'')+field('direction',prompt,'','long'));
}
const html=`<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Orchard route review</title>
<style>body{max-width:820px;margin:auto;padding:20px;background:#f5f3e7;color:#173e34;font:16px/1.5 system-ui}section{background:#fffef8;border:1px solid #b9cbbe;border-radius:12px;padding:18px;margin:18px 0}h1,h2{font-family:Georgia,serif;margin:0}h2{font-size:22px}label{font-weight:600}input:not([type=checkbox]),select,textarea{display:block;width:100%;box-sizing:border-box;border:1px solid #9bb4a6;border-radius:6px;padding:8px;font:15px system-ui;color:inherit;background:white}input[type=number]{max-width:9em}a{color:inherit}</style></head><body><main>
<h1>Orchard route · Design review</h1>
<p>Open review.command to save edits in Glisk. Tab moves, Enter edits, a approves, x rejects, c comments, f lists feedback, s saves. A browser is for preview only.</p>
<p>Start with the overlap, then review seven regions and choose priorities. Values describe the baseline or a proposal. Blank fields are open questions.</p>
${blocks.join('\n')}</main></body></html>`;
fs.writeFileSync(__dirname+'/review.html',html);
console.log(blocks.length,'sections',paths.size,'fields');

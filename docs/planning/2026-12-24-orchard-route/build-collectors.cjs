// Study generator. Read-only against the game's map and packed sprite atlas.
const fs=require('fs'),assert=require('assert/strict');
const read=f=>fs.readFileSync(__dirname+'/'+f,'utf8');
const world=JSON.parse(read('../../../maps/world_map.json'));
const {nodes,art}=JSON.parse(read('economy.html').split('const {nodes:N,edges:E,routes:R,art,special}=')[1].split(';\n')[0]);
const masters={
 'bosun-lee':['Saltwind Bridge','Amethistle opens with Earth and Plant. BuoyBud covers Fire with Water.','BuoyBud','Bram saw a drifting light at Shellstone. Ask him about the lighthouse.','Pearl'],
 'scout-nori':['Gull Island','Shieldshoe leads against Water. Watch for MoonVeil to counter Fire.','MoonVeil','Try a Pearl from the jetty. Watch for a shell that blinks.','Quartz'],
 'captain-finn':['Windward Shoals','SporeKeeper opens with Water and Fire. SugarGlass can punish repeated Water attacks.','SugarGlass','Gil found tiny tracks in the sugar. Look for him near the press.','Honeycomb'],
 'warden-bri':['Briar Isle','GustTuft and LilyStar threaten Water. FurnaceBeetle can answer Plant.','LilyStar','Lin knows the cutting that flowers just before dawn. Try Dewcap Grove.','Moonbloom'],
 'keeper-maeve':['Wreck Cove','ShadeMoth leads with three options. CinderCocoon covers Earth and Fire with Water.',null,'A Battery draws strange things from the buried workshop in Market City.','Battery'],
 'scout-paz':['Quartz Cut','GroveKeeper opens with three options. NorthPin can counter Plant with Fire.',null,'Use Quartz on the ancient strata in Crystal Cavern. Bring your brush.','Old Seed'],
 'oracle-fay':['Starfall Crater','OrbitRelic leads with Spirit and Earth. AncientJaw can punish Water or Plant.','Carillon','Climber Ada heard the cliff answer back. Ask her where she stood.','Scale'],
 'crown-sage':['Crown Reef','GeodeGuard pressures Plant. ScrambleSnail can counter both Earth and Fire.',null,'A Tooth at the sheltered inlet draws the smallest hunter.','Tooth']
};
const tutors={
 'scout-wren':['Meadow','See that hedge twitch?','Try GATHER in a wild battle. A Hedge can give you a Dandelion.'],
 'angler-kit':['Shellstone Bay','Ever tried gathering below the waves?','Take my spare rod. Use Sponge at the jetty. Later, try Pearl.'],
 'orchardist-bea':['Orchard Hills','Those carts are empty again.','Restore both cellar presses. Come back for Sap.'],
 'farmhand-pip':['Huskfield Village','I raised this one from a grub.','NibWeevil grows into HuskWeevil at level 16. Check Growth in the book.'],
 'fisher-sol':['River Forks','The reeds hide more than fish.','Try Sap at Reed Pool. JadeBud likes the smell.'],
 'ranger-fern':['Dewcap Grove','See those roots crossing the path?','Try Quartz here. DRAW from GroveKeeper to get Old Seed.'],
 'forester-ash':['High Woods','Listen where the branches creak.','Bring the brush back to the exposed roots in Orchard Hills.'],
 'courier-gale':['Market City','One quick bout before my next delivery?','Pella needs a torn net delivered. Tess can mend it here in town.'],
 'forager-rue':['Moss Hollow','Mind the gates near the spring.','Open the Seed Bank for a Fossil Brush. Bring Acorn to dig under the orchard.'],
 'climber-nell':['Cliff Walk','There is soot between the layers.','At the old ammonite bed, try the Fossil Brush and a Tooth.'],
 'coach-moss':['Training room','Can you read my next move?','Check the Battle page. Masters and captain rematches can surprise you with moves your creatures can’t learn!']
};
const dungeons={
 'Sunken Works':{
  'Route':['intake-kit','pumpkeeper-sol','keeper-mae'],Treasure:['fitter-ada','mate-lin','deckhand-ari','keeper-len'],Puzzle:['plumber-cal','welder-jo'],
  goals:['Intake stairs','Pump controls','Signal Bell approach'],clues:['Follow the pipes from shortest to tallest.','Three pumps before the bell. Check the intake again.']},
 Rootheart:{
  Route:['scout-ivy','warden-ash','keeper-elm'],Treasure:['picker-moss','ranger-gil','forager-nel','ranger-eda'],Puzzle:['guide-rue','guide-oak'],
  goals:['Sprout hall','Root passage','Heartseed approach'],clues:['Stand on a sprout and press A.','The middle seed wakes first. Follow its roots.']},
 Reliquary:{
  Route:['warden-paz','guard-rae','keeper-noa'],Treasure:['scribe-ren','surveyor-bo','monk-teo','curator-lux'],Puzzle:['reader-ori','seeker-uma'],
  goals:['Mirror crypt','Inner arch','Orrery approach'],clues:['Matching rings cross the sealed walls.','Bring all three seals back to the central vault.']}
};
const replacements={'scout-fen':['MoonVeil','SaplingSage'],'diver-jem':['BuoyBud','GlassGill'],'diver-sia':['LilyStar','Garnip'],'diver-cam':['Carillon','skimray']};
const captains=['trail','shellstone','huskfield','dewcap','market','crystal','grotto'];
const specialties=['Meadow gathering','Coastal fishing','Farming and harvest','Woodland gathering','Electricity and industry','Mining and minerals','Ancient discoveries'];
const natural=new Map(require('../../../data/json/creatures.json').map(c=>[c.name,c.moves]));
const focusedMoves={'intake-kit':['Conelet','earth'],'keeper-elm':['Forktwig','earth'],'keeper-noa':['TimeFly','fire']};
const evolution=require('./accepted-families.json').evolutions;
const captainAreas=['Meadow','Shellstone Bay','Huskfield Village','Dewcap Grove','Market City','Crystal Cavern','Fossil Grotto'];
const seal={shellstone:'Signal Bell',dewcap:'Heartseed',grotto:'Orrery'};
const circuit=Object.keys(masters);
const trialsByGate=Object.fromEntries(Object.values(seal).map((gate,i)=>[gate,Object.values(dungeons)[i].Route]));
const expert={difficulty:'Expert',persona:'frequency'};
function profile(r){
 if(r.role==='Master')return expert;
 if(r.role==='Captain')return {difficulty:'Hard',persona:captains.indexOf(r.key)<3?'reader':'frequency'};
 if(['Route','Treasure'].includes(r.role))return {difficulty:'Hard',persona:'frequency'};
 if(r.role==='Guide'&&Math.max(...r.team.map(c=>c[1]))<=8)return {difficulty:'Introductory',persona:'random'};
 return {difficulty:'Moderate',persona:'reader'};
}
const roster=world.trainers.map(t=>{
 const {key,name,x,y}=t;
 const first=t.stages.find(s=>s.key==='first').battle;
 const team=first.team.map(c=>[c.creature,c.level]);
 const re=t.stages.find(s=>s.key==='rematch')?.battle;
 const r={key,name,x,y,original:team.map(c=>c.slice()),team,role:'Explorer',area:'Open Bay',before:first.before.split('|')[1],after:first.revisit.split('|').at(-1),reward:'Battle practice'};
 if(re){
  r.role='Captain';r.area=captainAreas[captains.indexOf(key)];r.reward='Regional stamp eligibility';r.gate=seal[key];if(r.gate)r.guards=trialsByGate[r.gate];
  r.after=first.win.say.replaceAll('|',' ');
  const opening=require('./captain-openings.json')[key];
  r.theme=specialties[captains.indexOf(key)];
  r.playerLevel=9+2*captains.indexOf(key);
  r.originalRematch=re.team.map(c=>[c.creature,c.level]);
  r.team=opening.map(([name,level])=>[name,level]);
  r.kits=opening.map(([,,moves])=>moves.split(' '));
  r.early=r.team.flatMap(([name,level])=>{
   const e=evolution.find(e=>e.target===name&&level<e.level);
   return e?[name+' at '+level+' · '+e.source+' normally evolves at '+e.level]:[];
  });
  const rematch=require('./captain-rematches.json')[key];
  r.rematch=rematch.map(([name,level])=>[name,level]);
  r.rematchKits=rematch.map(([,,moves])=>moves.split(' '));
  r.rematchLine=re.revisit.replaceAll('|',' ');
 }else if(tutors[key]){
  r.role='Guide';[r.area,r.before,r.after]=tutors[key];r.reward=key==='angler-kit'?'Fishing Rod':'Local advice';
 }else if(masters[key]){
  const [area,theme,ace,hint,lure]=masters[key];r.area=area;r.role='Master';r.theme=theme;r.after=hint;r.reward=lure+' lure + master badge eligibility';
  const lineup=require('./master-teams.json')[key];
  r.team=lineup.map(([name,level])=>[name,level]);
  r.kits=lineup.map(([,,moves])=>moves.split(' '));
  if(ace)assert(r.team.some(([name])=>name===ace));
 }else if(y>=105&&(x<90||y<180)){
  r.area=x<52?'Sunken Works':x<90?'Rootheart':'Reliquary';
  const d=dungeons[r.area];
  for(const role of ['Route','Treasure','Puzzle']){
   const i=d[role].indexOf(key);if(i<0)continue;
   r.role=role;
   if(role==='Route'){r.previous=d.Route[i-1];r.reward=d.goals[i];r.after='You can pass. '+r.reward+' is open.'}
   if(role==='Puzzle'){r.reward='Optional puzzle hint';r.after=d.clues[i]}
   if(role==='Treasure')r.reward='Optional cache access';
  }
 }else{
  r.area=y>=180?(x<140?'Tideway':'Quartz Cut'):y>=70?'Saltwind Bridge':x<63?'Wreck Cove':x<85?(y<=46?'Briar Isle':'Windward Shoals'):x<112?(y>=52?'Gull Island':'Crown Reef'):'Starfall Crater';
 }
 const guard=require('./guardians.json')[key];
 if(guard){
  const [slot,partner,level,cache,extra]=guard;
  assert(['Treasure','Route'].includes(r.role));
  if(slot!==null)r.team.splice(slot,0,[partner,level]);
  if(extra)r.team.push(extra);
  if(cache)r.reward='Optional chest · '+cache;
  assert(r.team.length<=3);
 }
 if(replacements[key]){const [old,next]=replacements[key];team.find(c=>c[0]===old)[0]=next}
 r.originalKits=first.team.map(c=>c.custom||natural.get(c.creature));
 if(r.role!=='Master'){
  if(!r.kits)r.kits=r.team.map(([n],i)=>{
   const allowed=natural.get(n);
   if(focusedMoves[key]?.[0]===n)return [focusedMoves[key][1]];
   const originalSlot=r.original.findIndex(([name])=>name===n);
   const keep=originalSlot>=0?r.originalKits[originalSlot].filter(t=>allowed.includes(t)):[];
   return keep.length?keep:allowed;
  });
  r.team.forEach(([n],i)=>assert(r.kits[i].length&&r.kits[i].every(t=>natural.get(n).includes(t)),key+' '+n));
 }
 Object.assign(r,profile(r));
 if(re)r.rematchProfile=expert;
 r.tiles=world.tiles.slice(y-4,y+5).flatMap(row=>row.slice(x-6,x+7));
 return r;
});
assert.equal(roster.length,97);
for(const [area,d] of Object.entries(dungeons)){
 const local=roster.filter(r=>r.area===area);
 assert.equal(local.length,15);
 for(const role of ['Route','Treasure','Puzzle','Explorer'])assert.equal(local.filter(r=>r.role===role).length,d[role]?.length??6);
}
const icons={};
for(const r of roster){
 assert.equal(r.tiles.length,117);
 for(const [n] of [...r.team,...r.original,...r.rematch||[],...r.originalRematch||[]]){
  const pic=Object.values(nodes).find(o=>o.group==='Creatures'&&o.name===n);
  assert(pic&&art[pic.icon],n);icons[n]=art[pic.icon];
 }
 if(r.role==='Master')assert.equal(r.team.length,3)
}
const tiles=fs.readFileSync(__dirname+'/../../../images/tiles.png').toString('base64');
const html=read('collectors-template.html').replace('@DATA@',()=>JSON.stringify({roster,icons,tiles,circuit,captains}));
fs.writeFileSync(__dirname+'/collectors.html',html);
const study=__dirname+'/../../../build/orchard-route/study/';
if(fs.existsSync(study))fs.writeFileSync(study+'collectors.html',html.replace('href="README.md"','href="index.html#walk"'));
console.log('Generated',roster.length,'placements with',Object.keys(icons).length,'portraits');

module.exports=circuit.map(by=>roster.find(r=>r.key===by));

// Compare Expert teams or use --campaign for regular captains and dungeon guards.
const fs=require('fs'),{execFileSync}=require('child_process');
const html=fs.readFileSync(process.argv.slice(3).find(a=>!a.startsWith('--'))||__dirname+'/collectors.html','utf8');
const {roster}=JSON.parse(html.split('const {roster,icons,tiles,circuit,captains}=')[1].split(';\n')[0]);
const creatures=require('../../../data/json/creatures.json');
const trainers=require('../../../maps/world_map.json').trainers;
const types=['spirit','water','earth','fire','plant'];
function type(t){
 const i=types.indexOf(({elder:'spirit',wind:'water',lightning:'fire'})[t]||t);
 if(i<0)throw Error(t);
 return i;
}
function member([name,level],kit){
 const c=creatures.find(c=>c.name===name);
 return [c.id,type(c.type1),type(c.type2==='none'?c.type1:c.type2),c.hp,level,
  (kit||c.moves).reduce((m,t)=>m|1<<type(t),0)].join(' ');
}
const campaign=process.argv.includes('--campaign');
const {evolutions}=require('./accepted-families.json');
function raised(name,level){
 let e;
 while((e=evolutions.find(e=>e.source===name&&e.level<=level)))name=e.target;
 return member([name,level]);
}
const local={
 trail:['bell','cloud'],shellstone:['Conelet','Horseshoe'],huskfield:['NibWeevil','Syrupip'],
 dewcap:['DewBud','Sporeling'],market:['StaticMite','Tuftling'],crystal:['Flintling','CoalGrub'],
 grotto:['ShardWisp','FossilBloom']
};
function samples(r){
 const k=({'Sunken Works':'shellstone',Rootheart:'dewcap',Reliquary:'grotto'})[r.area]||r.key;
 // Keep training assumptions independent of opponent buffs.
 const peak=roster.find(c=>c.key===k).playerLevel-1;
 const starters=['SquibbleSnail','SkitterCrab','squid'];
 const groups=[starters,...starters.map(n=>[n,...local[k]])];
 const levels=r.rematch?[peak,peak+1,peak+2]:[peak-2,peak-1,peak];
 return levels.map(l=>[l,groups.map(g=>g.map(n=>raised(n,l)))]);
}
const parties=[
 ['ScrambleSnail','ShatterCrab','BiggestSquid'],
 ['HoneyPot','SporeKing','GroveKeeper'],
 ['FurnaceBeetle','GeodeGuard','PolePair'],
 ['Reliquary','OrbitRelic','AncientJaw'],
 ['ReefReaper','zap','NectarBloom'],
 ['GustTuft','Shieldshoe','Carillon'],
 ['howl','LilyStar','ShardWisp'],
 ['FossilBloom','MoonVeil','GranaryWeevil']
];
for(const r of roster.filter(r=>campaign?['Captain','Route','Treasure'].includes(r.role):r.role==='Master'||r.rematch)){
 const re=!campaign&&r.rematch;
 const team=re||r.team;
 const kits=re?r.rematchKits:r.kits;
 const original=trainers.find(t=>t.key===r.key).stages.find(s=>s.key===(re?'rematch':'first')).battle.team;
 const enemy=team.map((m,i)=>member(m,kits?.[i]||(original[i]?.creature===m[0]?original[i].custom:null)));
 const ai=({frequency:[2,50],reader:[1,25],random:[0,0]})[(re?r.rematchProfile:r).persona];
 const tests=campaign?samples(r):[[24,parties.map(p=>p.map(n=>member([n,24])))]];
 for(const [level,groups] of tests){
 const input=[0,1].flatMap(policy=>groups.map(p=>[policy,...ai,p.length,...p,enemy.length,...enemy].join(' '))).join('\n')+'\n';
 const rows=execFileSync(process.argv[2],[],{input,encoding:'utf8'}).trim().split('\n').map(l=>l.trim().split(' ').map(Number));
 const total=rows.reduce((s,r)=>s.map((x,i)=>x+r[i]),[0,0,0,0]);
 const pct=n=>(100*n/(200*rows.length)).toFixed(1);
 if(campaign)console.log(r.key,r.role,level,pct(total[1]),total.join('/'),groups.map((_,i)=>((rows[i][1]+rows[i+groups.length][1])/4).toFixed(1)).join('/'));
 else console.log(r.key,r.role+' win %',pct(total[2]),'timeouts/player/opponent/draw',total.join('/'));
 }
}

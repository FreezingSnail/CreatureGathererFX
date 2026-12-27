// Refresh the interactive Orchard prototypes in place. Keep their puzzle logic and
// original comparison maps, but draw the campaign terrain in every current room.
import fs from 'node:fs';
import {createRequire} from 'node:module';
import {resolve} from 'node:path';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';

const dir=resolve('build/orchard-route/study');
const read=name=>fs.readFileSync(resolve(dir,name),'utf8');
const write=(name,text)=>fs.writeFileSync(resolve(dir,name),text);
const load=createRequire(resolve(dir,'index.html'));
const map=load('../../../maps/world_map.json');
const raw=fs.readFileSync('fxdata/generated/raw_map.bin');
const crop=(x,y,w,h)=>map.tiles.slice(y,y+h).map(row=>row.slice(x,x+w));
const archive=resolve(dir,'archive/before-room-sync');
fs.mkdirSync(archive,{recursive:true});
function preserve(name){
  const file=resolve(archive,name);
  if(!fs.existsSync(file))fs.copyFileSync(resolve(dir,name),file);
}
function edit(name,changes){
  preserve(name);
  let text=read(name);
  for(const [before,after] of changes){
    if(!text.includes(after)){
      assert(text.includes(before),'Unexpected study template: '+name+' / '+before);
      text=text.replace(before,after);
    }
  }
  write(name,text);
}

load('./club-rooms.js');
const clubs={};
for(const [i,r] of ClubRooms.entries()){
  const x=16+i*16;
  const captain=map.trainers.find(t=>t.key===r.key&&t.role==='captain');
  const door=map.scripts.find(t=>(t.x<184||t.y>80)&&t.script.includes('warp '+(x+4)+' 10;'));
  const exam=map.scripts.find(t=>t.x===x+6&&t.y===9);
  const row=r.grid.findIndex(line=>line.includes('C'));
  const left=captain.x-r.grid[row].indexOf('C');
  const trial=crop(left,captain.y,r.grid[0].length,r.grid.length);
  assert.equal(trial.at(-1)[r.grid.at(-1).indexOf('E')],114,r.key+' exit');
  clubs[r.key]={lobby:crop(x,8,8,4),trial,door:[door.x,door.y],exam:exam.script.match(/say \{([^|]+)/)[1]};
}
preserve('club-roster.js');
write('club-roster.js','globalThis.ClubData='+JSON.stringify({clubs})+';\n');
edit('club-view.js',[
 ['(x===4&&y===1?203:v)-1','v-1'],
 ['atlas(0,id-1,16,X,Y);',`if(r.trial&&!raised&&!(k==='G'&&L.open(r,s))&&!active&&!role&&!(crystalSwitch||k==='X'))id=r.trial[y][x];
   atlas(0,id-1,16,X,Y);`]
]);
edit('clubs.html',[['id="mono"','id="mono" checked']]);
edit('clubs.js',[
 ["'<p>The examiner on the right checks <b>'+r.exam+'</b>. '",
  "'<p>Heal under the heart or use the next door to change your party. '+(r.key==='grotto'?'Ask about the Hook on the right. ':'The examiner on the right checks <b>'+r.exam+'</b>. ')"],
 ["r.key==='grotto'?'The guide stays on the left. ':''","r.key==='grotto'?'The guide on the left knows about the Fang. ':''"]
]);

preserve('market-snapshot.js');
load('./market-snapshot.js');
const old=MarketSnapshot.old;
execFileSync(process.execPath,['market-snapshot.mjs'],{cwd:dir});
const snapshot=JSON.parse(read('market-snapshot.js').trim().slice('globalThis.MarketSnapshot='.length,-1));
snapshot.old=old;
write('market-snapshot.js','globalThis.MarketSnapshot='+JSON.stringify(snapshot)+';\n');
globalThis.MarketSnapshot=snapshot;
load('./market-plan.js');
load('./crystal-source.js');
load('./crystal-plan.js');
for(const [page,plan] of [['market-city',MarketPlan],['crystal',CrystalPlan]]){
  const rooms={};
  for(const r of Object.values(plan.rooms)){
    if(r.key==='old')continue;
    const [x,y]=r.origin;
    const tiles=crop(x,y,r.w,r.h);
    const open=tiles.map((row,j)=>row.map((id,i)=>{
      const word=raw.readUInt16LE(512*(y+j)+2*(x+i));
      assert.equal(word&1023,id,'Run make gen before refreshing');
      // A-facing interactions reserve their own squares in the prototype.
      return !!(word&1024)&&(!r.actions[[i,j]]||r.open[j][i]);
    }));
    const actions=r.actions;
    for(const a of Object.values(actions)){
      if(a.to||a.exhibit!=null||a.items)continue;
      const source=[...map.scripts,...map.npcs].find(t=>t.x===x+a.x&&t.y===y+a.y);
      const quote=source?.script.match(/^on face; say \{([^}]+)\};$/);
      if(quote)a.text=quote[1].replace(/^- [^|]+ -\|/,'').replaceAll('|',' ');
    }
    rooms[r.key]={tiles,open,actions,art:[]};
  }
  const script=page+'-terrain.js';
  write(script,`for(const [key,room] of Object.entries(${JSON.stringify(rooms)}))Object.assign(${page==='crystal'?'CrystalPlan':'MarketPlan'}.rooms[key],room);\n`);
  const tag='<script src="'+page+'.js"></script>';
  edit(page+'.html',[[tag,'<script src="'+script+'"></script>\n'+tag]]);
}
edit('market-plan.js',[['Market City today','Previous Market City'],['Current location in the campaign.','Location in the original study.']]);
edit('market-city.js',[
 ["current()?'Current game':'Orchard study'","r.key==='old'?'Previous layout':'Campaign map'"],
 ['View proposed ','Return to '],['the current city','the previous city']
]);
edit('crystal-ui-test.cjs',[['/Gather a Bell/', '/Gather a Bell/i']]);
console.log('Updated seven clubs, Market City, museum and Crystal Cavern');

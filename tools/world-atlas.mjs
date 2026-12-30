// Run from the game root after make gen. The standalone pages work over file://.
import fs from 'node:fs';
import path from 'node:path';
import assert from 'node:assert/strict';
import {decodePng,encodePng} from './creature-sprite-export.mjs';

const json = file => JSON.parse(fs.readFileSync(file,'utf8'));
const project = json('cgfx-project.json');
const world = json(project.map_json);
const sheet = decodePng(fs.readFileSync(project.tileset_png));
const raw = fs.readFileSync(path.join(project.output_dir,'raw_map.bin'));
const out = process.argv[2] || 'build/orchard-route/study';
const file = name => path.join(out,name);
fs.mkdirSync(file('journey'),{recursive:true});
const {width,height} = world;
assert.equal(raw.length,width*height*2);
const props = Buffer.alloc(width*height);
const crossings = new Set(), services = [];
for(let y=0;y<height;y++) for(let x=0;x<width;x++){
  const i=y*width+x, word=raw.readUInt16LE(i*2);
  assert.equal(word&1023,world.tiles[y][x],`Map mismatch at ${x},${y}. Run make gen.`);
  if(word&0x2000){
    assert.equal(raw.readUInt16LE((i+width)*2)&0x4400,0x0400,
      `Collection doorway at ${x},${y} needs a safe approach from below`);
    services.push([x,y,'Manage the party from your collection']);
  }
  // Like the other travel previews, show routes after the local victory.
  // Keep the packed-map check above against the original, closed threshold.
  const id=word&1023;
  // The illustrated guide shows solved scenery just like the open roads.
  // Each entry shares its GID and collision contract with ClubDoors.hpp.
  if(id>=625&&id<=628)world.tiles[y][x]=[357,475,475,427][id-625];
  const route=id-652;
  if(route>=0 && route<7){
    crossings.add([x,y].join());
    world.tiles[y][x]=route===0?56:route===6?476:28;
    props[i]=1;
  }else props[i]=word>>10;
}
function render(name,left,top,cols,rows){
  const w=cols*16,h=rows*16,pixels=Buffer.alloc(w*h*4,255);
  for(let y=0;y<rows;y++) for(let x=0;x<cols;x++){
    const frame=world.tiles[top+y][left+x]-1;
    const offset=16*(frame%(sheet.width/16))+16*sheet.width*Math.floor(frame/(sheet.width/16));
    for(let j=0;j<16;j++){
      const dst=((16*y+j)*w+x*16)*4,src=(offset+j*sheet.width)*4;
      if(frame>=0) pixels.set(sheet.pixels.subarray(src,src+64),dst);
      else for(let k=0;k<64;k+=4) pixels.fill(0,dst+k,dst+k+3);
    }
  }
  const png=encodePng({width:w,height:h,pixels});
  fs.writeFileSync(file(name),png);
  return 'data:image/png;base64,'+png.toString('base64');
}
const terrain=render('gameworld.png',0,0,width,height);
if(fs.existsSync(file('journey/overview.png'))&&!fs.existsSync(file('journey/prototype-overview.png')))
  fs.copyFileSync(file('journey/overview.png'),file('journey/prototype-overview.png'));
render('journey/overview.png',16,20,144,70);
render('open-bay.png',8,16,160,72);
const hero='data:image/png;base64,'+fs.readFileSync('images/Playerchibi_16x16.png').toString('base64');
const links=[],sites=[],boxes=[],notes={},quests=json('data/questbook.json');
const unique=new Set();
for(const {x,y,script} of [...world.scripts,...world.npcs]){
  if(!/^on (stand|face);/.test(script))continue;
  for(const [,u,v] of script.matchAll(/\bwarp (\d+) (\d+);/g)){
    // A locked door can push the player one step back. This is not a travel link.
    if(Math.abs(x-u)+Math.abs(y-v)<=1)continue;
    // The A shortcut spans the same ground as an ordinary walk. Keep it
    // out of the doors layer and show the walking direction on approach.
    const dx=Math.sign(u-x),dy=Math.sign(v-y);
    if(crossings.has([x+dx,y+dy].join())){
      notes[[x,y]]='Walk '+(dx?(dx>0?'east':'west'):(dy>0?'south':'north'))+' across the open path.';
      continue;
    }
    const key=[x,y,u,v].join();
    if(unique.has(key))continue;
    unique.add(key);
    links.push([x,y,+u,+v]);
  }
  if(/^on face; heal;/.test(script)&&y===9){
    assert.equal(raw.readUInt16LE((y*width+x+1)*2),783|0x2000);
    services.push([x,y,'Heal the party']);
  }
  const source=script.match(/\b(station|field) (\d+);/);
  if(source?.[1]==='station')boxes[+source[2]]=[x,y];
  if(source)sites.push([x,y,source[1]==='station'?'Lure box':world.tiles[y][x]===119?'Fishing pier':'Fossil bed']);
  const text=script.match(/say \{([^}]+)\}/);
  if(text&&!notes[[x,y]])notes[[x,y]]=text[1].replaceAll('|',' ');
}
const objectives=quests.map(({title,steps,reward})=>[title,reward,steps.map(([flag,...text])=>{
  const targets=new Map();
  for(const {x,y,script} of [...world.scripts,...world.npcs])
    if(script.includes('set '+flag+';')&&(x||y)&&world.tiles[y][x])targets.set([x,y].join(),[x,y]);
  // The shared on-chosen handler lives outside the playable area.
  if(flag==='flag_started')for(const {x,y,script} of world.scripts)
    if(script.includes('picker starter;'))targets.set([x,y].join(),[x,y]);
  // Battle victories (including Angler Kit's rod) write flags through trainer stages.
  for(const {x,y,stages} of world.trainers)
    if(stages.some(stage=>stage.battle?.win?.set?.includes(flag)))targets.set([x,y].join(),[x,y]);
  return [text.join(' '),...targets.values()];
})]);
const trainers=world.trainers.map(t=>[t.x,t.y,t.name]);
const data={regions:json('data/world-regions.json'),width,height,props:props.toString('base64'),terrain,hero,links,sites,boxes,services,notes,trainers,objectives};
const template=fs.readFileSync(new URL('world-atlas.html',import.meta.url),'utf8');
const page=template.replace('/* WORLD_DATA */',()=>JSON.stringify(data).replaceAll('<','\\u003c'));
function preserve(name,archive){
  if(!fs.existsSync(file(name)))return;
  const old=fs.readFileSync(file(name),'utf8');
  if(old.includes('id="game-atlas"'))return;
  if(!fs.existsSync(file(archive)))fs.writeFileSync(file(archive),old.replaceAll('journey/overview.png','journey/prototype-overview.png'));
  else throw new Error('Custom page and archive both exist for '+name);
}
preserve('index.html','orchard-prototype.html');
preserve('gameworld.html','original-gameworld.html');
preserve('world.html','original-world.html');
preserve('world-plan.html','original-plan.html');
for(const [name,view] of Object.entries({'index.html':'walk','world.html':'walk','gameworld.html':'full','world-plan.html':'plan'})){
  fs.writeFileSync(file(name),page.replace('data-start="walk"', 'data-start="'+view+'"'));
}
console.log(width+' × '+height,links.length+' travel links',sites.length+' sites',trainers.length+' collectors');

// Run after make gen. --list prints the regional inventory including guard
// order and landing for each physical door, exit, hatch, stair and tunnel.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const {tiles,scripts,npcs}=JSON.parse(fs.readFileSync('maps/world_map.json'));
const raw=fs.readFileSync('fxdata/generated/raw_map.bin');
const slots=fs.readFileSync('fxdata/generated/scripts.bin');
const props=(x,y)=>raw.readUInt16LE(2*(y*256+x))>>10;
const all=[...scripts,...npcs];
const stand=new Map(all.filter(p=>p.script.startsWith('on stand;')).map(p=>[p.y*256+p.x,p.script]));
const travel=new Set([46,61,114,203,208,351,404,420,421,442,499,503,565,766,907]);
const plate=37;
let storage=0, links=0;
for (const [y,row] of tiles.entries()) for (const [x,t] of row.entries()) {
  const script=stand.get(256*y+x);
  if (t===783) {
    assert.equal(props(x,y),8);
    assert.equal(props(x,y+1)&17,1);
    ++storage;
    if (process.argv.includes('--list')) console.log(x,y,'Collection returns to',x,y+1);
  }
  if (t===504) assert.equal(props(x,y),1,'boarding requires A');
  if (!travel.has(t) && !(t===501 && x===20 && y===9)) continue;
  ++links;
  assert.equal(props(x,y),plate,'plate at '+[x,y]);
  assert.match(script,/warp \d+ \d+;/);
  const start=((y>>2)*32+(x>>3))*128;
  let found=false;
  for(let i=start;slots[i];i+=4+slots[i+3]){
    assert.ok(i+4+slots[i+3]<start+128,'slot overflow '+[x,y]);
    if(slots[i]===1 && slots[i+1]===x && slots[i+2]===y)found=true;
  }
  assert.ok(found,'packed stand '+[x,y]);
  for(const [,u,v] of script.matchAll(/warp (\d+) (\d+);/g)){
    const landing=props(+u,+v);
    assert.ok(landing&1,'blocked exit '+[x,y,u,v]);
    assert.ok(!travel.has(tiles[+v][+u]),'exit onto another door '+[x,y,u,v]);
  }
  if (process.argv.includes('--list')) console.log(x,y,script);
}
assert.equal(storage,13);
// The seven overland shortcuts straddle captain barriers. Triggering one
// on approach would bounce a walker straight back to the previous region.
for (const [x,y] of [[41,74],[39,74],[28,37],[28,35],[62,30],[64,30],
                     [110,28],[112,28],[150,38],[150,40],[137,80],[135,80],
                     [116,74],[114,74]]) assert.equal(props(x,y),1);
assert.equal(links,181);
console.log(links,'automatic travel tiles and',storage,'Collection doors');

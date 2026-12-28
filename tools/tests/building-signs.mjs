import fs from 'node:fs';
import assert from 'node:assert/strict';
const {tiles,scripts} = JSON.parse(fs.readFileSync('maps/world_map.json'));
const at = (x,y,trigger) => scripts.find(p=>p.x===x && p.y===y && p.script.startsWith('on '+trigger+';'))?.script;
const doors = [[44,73],[36,80],[32,25],[69,29],[220,108],[235,150],[117,72]];
for (const [i,[x,y]] of doors.entries()) {
  const lobby = 20+i*16;
  assert.ok(at(x,y,'stand').includes('warp '+lobby+' 10;'));
  assert.ok(at(lobby-1,11,'stand').includes('warp '+x+' '+(y+1)+';'));
  assert.equal(tiles[8][lobby],200);
  assert.match(at(lobby,9,'stand'),/warp (191|219) /);
  assert.match(at(lobby-2,9,'face'),/rest;/);
}
for (const [y,row] of tiles.entries()) for (const [x,tile] of row.entries()) {
  if (tile===200 && y!==8) assert.ok(doors.some(([u,v])=>u===x && v===y+1));
}
assert.equal(tiles[69][47],44);
assert.equal(tiles[33][151],197);
assert.equal(tiles[8][38],34);
assert.match(at(38,9,'face'),/flag_wind_stamp/);

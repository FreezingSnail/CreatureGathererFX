import fs from 'node:fs';
import assert from 'node:assert/strict';

const regions = JSON.parse(fs.readFileSync('data/world-regions.json'));
const load = name => fs.readFileSync('fxdata/generated/' + name + '.bin');
const tracks = load('worldTracks');
assert.equal(tracks.length, 65536);
const index = load('atlasIndex'), pages = load('atlasPages'), map = load('raw_map');
assert.equal(index.length, 3 * 65536);
assert.equal(pages.length, 1024 * regions.length);
for (let i = 0; i < 65534; ++i) {
  const x = i%256, y = i>>8;
  const id = regions.findIndex(([,l,t,w,h])=>x>=l && x<l+w && y>=t && y<t+h);
  if (id < 0) {
    assert.equal(map[2*i+1] & 4, 0, 'walkable tile outside atlas ' + [x,y]);
    assert.equal(tracks[i], 0);
    continue;
  }
  const [,l,t,w,h,,,home] = regions[id];
  const scale = Math.min(Math.floor(60/w), Math.floor(48/h), 5);
  assert.equal(tracks[i], tracks[regions[home][5]+256*regions[home][6]], 'wrong theme at '+[x,y]);
  assert.equal(index[i*3], id, 'wrong region at ' + [x,y]);
  const u = index[i*3+1], v = index[i*3+2];
  assert.equal(u,95+(x-l)*scale+Math.floor(scale/2)-Math.floor(w*scale/2));
  assert.equal(v,32+(y-t)*scale+Math.floor(scale/2)-Math.floor(h*scale/2));
  assert.ok(u>=65 && u<=125 && v>=8 && v<=55);
  assert.ok(pages.subarray(id*1024,id*1024+128).some(Boolean));
}
for (const [x,y,name] of [[72,76,'Starter Town'],[71,76,'Meadow'],[39,76,'Shellstone Bay'],
  [20,10,'Trail Club lobby'],[19,98,'Rest house'],[35,98,'East house'],[227,157,'B3 · Crystal Hall'],
  [124,37,'Market gates'],[99,50,'Crown Reef'],[74,64,'Windward Shoals'],
  [48,47,'Wreck Cove'],[71,44,'Briar Isle'],[99,57,'Gull Island'],[120,60,'Starfall Crater'],
  [10,138,'Saltwind Gate'],[67,98,'Lighthouse'],[100,196,'Tideway'],[149,184,'Quartz Cut'],
  [90,144,'Badge Hall'],[130,143,'Moon Garden'],[81,137,'Field Clinic'],
  [11,177,'Meadow house'],[61,218,'Rootheart · Heartwood']]) {
  assert.equal(regions[index[(y*256+x)*3]][0],name);
}

const pixel=(id,x,y)=>(pages[id*1024+x+128*(y>>3)]>>(y&7))&1;
const overview=id=>Array.from({length:6},(_,i)=>pages.subarray(id*1024+128*(i+1), id*1024+128*(i+1)+64));
const surface=new Set();
for (const [id,[name,,,,,x,y,home]] of regions.entries()) {
  assert.equal(index[(y*256+x)*3],id,'landing for '+name);
  assert.ok(map[(y*256+x)*2+1]&4,'blocked landing for '+name);
  assert.deepEqual(overview(id),overview(home),'parent overview for '+name);
  if(id===home) surface.add(Buffer.concat(overview(id)).toString('hex'));
}
assert.equal(surface.size,20,'each mainland and island location needs a distinct highlight');
for (const [x,y,home,track] of [
  [19,98,0,0],[10,138,0,0],[67,98,2,11],[13,124,2,11],[191,36,2,11],
  [52,10,4,12],[143,213,6,13],[186,114,8,14],[219,20,8,14],
  [187,157,10,15],[235,151,10,15],[111,124,12,16],[151,165,12,16],
  [74,64,13,13],[99,50,14,13],[130,143,72,13],[100,196,15,16]
]) {
  const i=y*256+x;
  assert.equal(regions[index[3*i]][7],home,'home at '+[x,y]);
  assert.equal(tracks[i],track,'music at '+[x,y]);
}
// Compare each ferry to the F in the legend, including the clamped edges.
for (const [x,y] of [[83,80],[124,38],[18,76],[227,158],[52,35],[112,80],
  [37,53],[99,51],[139,62],[74,65],[76,82]]) {
  const offset=(x+256*y)*3;
  const [id,u,v]=index.subarray(offset,offset+3);
  for(let dx=0;dx<5;dx++) for(let dy=0;dy<6;dy++)
    assert.equal(pixel(id,Math.max(67,Math.min(124,u))-2+dx,Math.max(11,Math.min(52,v))-3+dy),
      pixel(id,41+dx,57+dy),'ferry at '+[x,y]);
}

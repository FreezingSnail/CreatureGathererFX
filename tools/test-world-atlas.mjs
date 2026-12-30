import fs from 'node:fs';
import assert from 'node:assert/strict';

const regions = JSON.parse(fs.readFileSync('data/world-regions.json'));
const load = name => fs.readFileSync('fxdata/generated/' + name + '.bin');
const tracks = load('worldTracks');
assert.equal(tracks.length, 65536);
const index = load('atlasIndex'), pages = load('atlasPages'), map = load('raw_map');
const playerDots = new Set();
assert.equal(index.length, 5 * 65536);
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
  const along = (n,steps,span,limit,mid) => {
    const width=Math.min(span,steps*limit);
    return mid-Math.floor(width/2)+Math.round(n*width/Math.max(1,steps));
  };
  assert.equal(tracks[i], tracks[regions[home][5]+256*regions[home][6]], 'wrong theme at '+[x,y]);
  assert.equal(index[i*5], id, 'wrong region at ' + [x,y]);
  const u = index[i*5+1], v = index[i*5+2];
  if (h>33) {
    assert.equal(u,along(x-l,w-1,38,5,103));
    assert.equal(v,along(Math.max(0,y-t-Math.max(0,h-46)),Math.min(46,h)-1,45,4,31));
  } else {
    assert.equal(u,along(x-l,w-1,54,5,95));
    assert.equal(v,along(y-t,h-1,32,4,35));
  }
  assert.ok(u>=68 && u<=122 && v>=9 && v<=54);
  if (map[2*i+1]&4) {
    const key=[id,u,v].join();
    assert.ok(!playerDots.has(key),'ambiguous local position at '+[x,y]);
    playerDots.add(key);
  }
  assert.ok(pages.subarray(id*1024,id*1024+128).some(Boolean));
}
for (const [x,y,name] of [[72,76,'Starter Town'],[71,76,'Meadow'],[39,76,'Shellstone Bay'],
  [20,10,'Trail Club lobby'],[19,98,'Rest house'],[35,98,'East house'],[227,157,'B3 · Crystal Hall'],
  [124,37,'Market gates'],[99,50,'Crown Reef'],[74,64,'Windward Shoals'],
  [48,47,'Wreck Cove'],[71,44,'Briar Isle'],[99,57,'Gull Island'],[120,60,'Starfall Crater'],
  [10,138,'Saltwind Gate'],[67,98,'Lighthouse'],[100,196,'Tideway'],[149,184,'Quartz Cut'],
  [90,144,'Badge Hall'],[130,143,'Moon Garden'],[81,137,'Field Clinic'],
  [11,177,'Meadow house'],[61,218,'Rootheart · Heartwood']]) {
  assert.equal(regions[index[(y*256+x)*5]][0],name);
}

const pixel=(id,x,y)=>(pages[id*1024+x+128*(y>>3)]>>(y&7))&1;
const overview=id=>Array.from({length:6},(_,i)=>pages.subarray(id*1024+128*(i+1), id*1024+128*(i+1)+64));
const surface=new Set();
for (const [id,[name,,,,,x,y,home]] of regions.entries()) {
  assert.equal(index[(y*256+x)*5],id,'landing for '+name);
  assert.ok(map[(y*256+x)*2+1]&4,'blocked landing for '+name);
  assert.deepEqual(overview(id),overview(home),'parent overview for '+name);
  // Highlights now follow the player. The background is shared by all
  // pages and the two positions are part of the live atlas record.
  assert.deepEqual(overview(id),overview(0),'consistent coast for '+name);
  if(id===home) surface.add(index.readUInt16LE(5*(y*256+x)+3));
}
assert.equal(surface.size,20,'each mainland and island location needs a distinct highlight');
for (const [x,y,home,track] of [
  [19,98,0,0],[10,138,0,0],[67,98,2,11],[13,124,2,11],[191,36,2,11],
  [52,10,4,12],[143,213,6,13],[186,114,8,14],[219,20,8,14],
  [187,157,10,15],[235,151,10,15],[111,124,12,16],[151,165,12,16],
  [74,64,13,13],[99,50,14,13],[130,143,72,13],[100,196,15,16]
]) {
  const i=y*256+x;
  assert.equal(regions[index[5*i]][7],home,'home at '+[x,y]);
  assert.equal(tracks[i],track,'music at '+[x,y]);
}
// Compare each ferry to the F in the legend, including stops near the edge.
for (const [x,y] of [[83,80],[124,38],[18,76],[227,158],[52,35],[112,80],
  [37,53],[99,51],[139,62],[74,65],[76,82]]) {
  const offset=(x+256*y)*5;
  const [id,u,v]=index.subarray(offset,offset+3);
  for(let dx=0;dx<5;dx++) for(let dy=0;dy<6;dy++)
    assert.equal(pixel(id,u-2+dx,v-3+dy),
      pixel(id,52+dx,57+dy),'ferry at '+[x,y]);
}

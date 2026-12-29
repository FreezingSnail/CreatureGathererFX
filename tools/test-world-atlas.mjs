import fs from 'node:fs';
import assert from 'node:assert/strict';

const regions = JSON.parse(fs.readFileSync('data/world-regions.json'));
const load = name => fs.readFileSync('fxdata/generated/' + name + '.bin');
const index = load('atlasIndex'), pages = load('atlasPages'), map = load('raw_map');
assert.equal(index.length, 3 * 65536);
assert.equal(pages.length, 1024 * regions.length);
for (let i = 0; i < 65534; ++i) {
  if (!(map[2*i+1] & 4)) continue;
  const x = i%256, y = i>>8;
  const id = regions.findIndex(([,l,t,w,h])=>x>=l && x<l+w && y>=t && y<t+h);
  assert.equal(index[i*3], id, 'wrong region at ' + [x,y]);
  const u = index[i*3+1], v = index[i*3+2];
  assert.ok(u>=65 && u<=125 && v>=8 && v<=55);
  assert.ok(pages.subarray(id*1024,id*1024+128).some(Boolean));
}
for (const [x,y,name] of [[72,76,'Starter Town'],[71,76,'Meadow'],[39,76,'Shellstone Bay'],
  [20,10,'Trail Club lobby'],[19,98,'Rest house'],[35,98,'East house'],[227,157,'B3 · Crystal Hall'],
  [124,37,'Market gates'],[99,50,'Eastern islands'],[74,64,'Western islands'],
  [11,177,'Meadow house'],[61,218,'Rootheart · Heartwood']]) {
  assert.equal(regions[index[(y*256+x)*3]][0],name);
}

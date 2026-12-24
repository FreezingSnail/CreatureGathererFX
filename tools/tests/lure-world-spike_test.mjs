import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {habitatProp} from '../habitat-terrain.mjs';
import {decodePng} from '../creature-sprite-export.mjs';
const root='docs/assets/world-environment-32-spike/lure-world';
const atlas=decodePng(fs.readFileSync('images/LureWorld_16x16.png'));
test('playable lure artwork packs every16px render cell including the western approach',()=>{
 assert.deepEqual([atlas.width,atlas.height],[192,128]);
 const header=fs.readFileSync('src/fxdata.h','utf8');
 const address=parseInt(header.match(/constexpr uint24_t lureWorldTiles = 0x([0-9A-F]+);/)[1],16);
 const packed=fs.readFileSync('dist/fxdata-data.bin');
 assert.deepEqual([...packed.subarray(address,address+4)],[0,16,0,16]);
 for(let frame=0;frame<96;frame++)for(let page=0;page<2;page++)for(let x=0;x<16;x++){
   let expected=0;for(let bit=0;bit<8;bit++){
    const i=(((Math.floor(frame/12)*16+page*8+bit)*192+frame%12*16+x)*4);
    assert.ok(atlas.pixels[i]===0||atlas.pixels[i]===255);assert.equal(atlas.pixels[i+3],255);
    expected|=(atlas.pixels[i]===255?1:0)<<bit;
   }
   assert.equal(packed[address+4+frame*32+page*16+x],expected,`frame${frame},page${page},column${x}`);
 }
});
test('review clearing retains box, plant, exit and native player position',()=>{
 // This opt-in clearing predates the mainland. Its coordinates are local to
 // the archived artwork and no longer identify tiles in the campaign map.
 const manifest=JSON.parse(fs.readFileSync(`${root}/manifest.json`));
 assert.equal(manifest.reviewOnly,true);
 assert.deepEqual(manifest.container,[9,2]);
 assert.deepEqual(manifest.plant,[14,2]);
 const south=manifest.terrain.map.at(-1);
 assert.equal(south.slice(4),'00001000','one southern exit at world x12');
 const fixtures=decodePng(fs.readFileSync('docs/assets/world-environment-32-spike/'+manifest.fixtureSource));
 for(const [id,[tx,ty]] of [[8,manifest.container],[9,manifest.plant]]){
   const fixture=habitatProp(fixtures,id);
   for(let y=0;y<16;y++)for(let x=0;x<16;x++){
     const src=((8+y)*32+8+x)*4;
     const dst=(((ty-manifest.worldOrigin[1])*16+y)*atlas.width+(tx-manifest.worldOrigin[0])*16+x)*4;
     if(fixture.pixels[src+3])assert.equal(atlas.pixels[dst],fixture.pixels[src]);
   }
 }
 assert.deepEqual(manifest.worldOrigin,[4,0]);assert.equal(manifest.frames,96);
 for(const v of manifest.views){const image=decodePng(fs.readFileSync(`${root}/${v.name}.png`));assert.deepEqual([image.width,image.height],[128,64]);assert.deepEqual(v.playerScreen,[56,24]);}
 const scene=decodePng(fs.readFileSync(`${root}/terrain.png`));assert.deepEqual(scene.pixels,atlas.pixels);
});
test('lure interaction fixtures retain quiet highlights and native16px silhouettes',()=>{
 const props=decodePng(fs.readFileSync('docs/assets/world-environment-32-spike/habitats/lure-clarity/atlas32.png'));
 for(const id of [8,9]){
  let black=0,insideWhite=0;
  for(let y=0;y<32;y++)for(let x=0;x<32;x++){
   const value=props.pixels[((Math.floor(id/4)*32+y)*128+id%4*32+x)*4];
   if(value===0){black++;assert.ok(x>=8&&x<24&&y>=8&&y<24,'fixture ink fits one16px interaction cell');}
   else if(x>=8&&x<24&&y>=8&&y<24)insideWhite++;
  }
  assert.ok(black>=20&&black<150,'fixture retains its shape without becoming a solid dark blob');
  assert.ok(insideWhite>100,'fixture has quiet white highlights');
 }
});
test('lure scenery and fixtures share the clear native atlas across the western approach',()=>{
 const manifest=JSON.parse(fs.readFileSync(root+'/manifest.json'));
 assert.equal(manifest.artSource,'habitats/lure-clarity/atlas32.png');
 assert.equal(manifest.fixtureSource,manifest.artSource);
 assert.deepEqual(manifest.sceneryIds,[0,1,2,3]);
});

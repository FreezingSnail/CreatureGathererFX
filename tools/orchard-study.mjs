// Refresh an existing local Orchard study after make gen. Retain the original
// playable prototypes, sprite sheets, and UI tests in build/orchard-route/study.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {execFileSync} from 'node:child_process';
import {createRequire} from 'node:module';
import {resolve} from 'node:path';
import {pathToFileURL} from 'node:url';

const dir=resolve('build/orchard-route/study');
const file=name=>resolve(dir,name);
const read=name=>fs.readFileSync(file(name),'utf8');
const node=(cwd,...args)=>execFileSync(process.execPath,args,{cwd,stdio:'inherit'});
assert(fs.existsSync(file('club-rooms.js')),'This command refreshes the existing Orchard study. Its original room templates are required.');
if(!process.argv.includes('--check')){
  for(const name of ['world-atlas','study-rooms','study-families','study-quests','study-gather','study-catalog','study-collectors','study-tower'])
    node('.', 'tools/'+name+'.mjs');
}

const {JSDOM}=createRequire(import.meta.url)('../../CreatureGathererTools/ui/node_modules/jsdom');
const book=JSON.parse(fs.readFileSync('data/questbook.json','utf8'));
const world=JSON.parse(fs.readFileSync('maps/world_map.json','utf8'));
const pages=['index','world','gameworld','world-plan','market-city','crystal','clubs','rental',
  'families','quests','questbook','quest-graph','quest-flags','visual-guide','collectors','world-review',
  'gather','gathering-routes','economy','collectibles','expansion'];
for(const page of pages){
  const url=pathToFileURL(file(page+'.html'));
  const dom=new JSDOM(read(page+'.html'),{url:url.href,runScripts:'outside-only'});
  const doc=dom.window.document;
  if(pages.indexOf(page)>=pages.indexOf('families')){
    const w=dom.window;
    w.HTMLCanvasElement.prototype.getContext=()=>new Proxy({},{get:()=>()=>({width:12})});
    for(const script of doc.scripts)if(!script.src&&(!script.type||script.type==='text/javascript'))
      w.eval(script.textContent+'\n//# sourceURL='+page+'.html');
    if(page==='collectibles'){
      assert.equal(doc.querySelectorAll('#body tr').length,read('collectibles.csv').split(/^"[^"]+","[^"]+","Game",/gm).length-1);
      assert(!/ · (crude|fine|pure)\b/i.test(doc.querySelector('#body').textContent));
    }
    if(page==='collectors'){
      const group=doc.querySelector('#group');
      assert.match(doc.querySelector('#card').textContent,/CHALLENGE DECLINED/);
      doc.querySelector('#open').click();
      assert.doesNotMatch(doc.querySelector('#card').textContent,/CHALLENGE DECLINED/);
      doc.querySelector('#fresh').click();
      for(const [label,count] of [['Masters',8],['Captains',7],['All collectors',world.trainers.length]]){
        group.value=label;group.onchange();
        assert.equal(doc.querySelectorAll('#list [data-go]').length,count,label);
        assert(!/undefined|NaN/.test(doc.querySelector('#card').textContent),label+' details');
      }
    }
  }
  for(const el of doc.querySelectorAll('a[href],script[src],img[src],link[rel=stylesheet]')){
    const target=new URL(el.getAttribute('href')??el.getAttribute('src'),url);
    if(target.protocol==='file:')assert(fs.existsSync(target),page+' links to missing '+target.pathname);
  }
  for(const script of doc.scripts)
    if(!script.src&&(!script.type||script.type==='text/javascript'))new Function(script.textContent);
  dom.window.close();
}

// Exercise cross-page links from the questbook and gathering pages under file://.
for(const search of ['?quest=0','?quest='+(book.length-1),'?gather=1&x=68&y=75']){
  const dom=new JSDOM(read('index.html'),{url:pathToFileURL(file('index.html')).href+search,runScripts:'outside-only'});
  const w=dom.window,d=w.document;
  w.HTMLCanvasElement.prototype.getContext=()=>({drawImage(){},fillRect(){}});
  w.Image=class{set src(value){this.naturalWidth=1;this.onload()}};
  w.eval(d.scripts[0].textContent+'\nwindow.atlas={data,x,y}');
  const {data,x,y}=w.atlas;
  assert.deepEqual(Array.from(data.objectives,q=>q[0]),book.map(q=>q.title));
  assert.equal(data.trainers.length,world.trainers.length);
  for(const [title,,steps] of data.objectives)
    for(const [text,...points] of steps)assert(points.length,title+' has no target for '+text);
  const id=new URLSearchParams(search).get('quest');
  if(id!==null){
    assert.equal(d.querySelector('#quests').value,id);
    assert(d.querySelector('#steps').textContent.includes(book[id].reward));
  }else{
    assert(d.querySelector('#gather').checked);
    assert.deepEqual([x,y],[68,76]);
  }
  dom.window.close();
}
node(dir,'atlas-check.cjs');
node(dir,'-r','./market-snapshot.js','-r','./market-plan.js','-r','./market-city-terrain.js','market-check.cjs');
node(dir,'-r','./crystal-source.js','-r','./crystal-plan.js','-r','./crystal-terrain.js','crystal-check.cjs');
for(const test of ['market-ui-test','crystal-ui-test','club-paths-test','tower-check'])node(dir,test+'.cjs');
console.log('Checked '+pages.length+' study pages, '+book.length+' quests and '+world.trainers.length+' collector placements.');

// Use the compiled rental hands and rival trios with the local battle simulation.
import fs from 'node:fs';
import assert from 'node:assert/strict';
const dir='build/orchard-route/study/';
const archive=dir+'archive/before-tower-sync/';
fs.mkdirSync(archive,{recursive:true});
function original(file){
  if(!fs.existsSync(archive+file))fs.copyFileSync(dir+file,archive+file);
  return fs.readFileSync(archive+file,'utf8');
}
const data=fs.readFileSync('fxdata/generated/marketTower.txt','utf8');
function rows(key,width){
  const values=data.split(key+'[] = {')[1].split('}')[0].split(',').map(Number);
  return Array.from({length:values.length/width},(_,i)=>values.slice(i*width,i*width+width));
}
const deck=rows('deck',6),teams=rows('trades',3);
assert.equal(deck.length,64);
assert.equal(teams.length,16);
for(const hand of deck)assert.equal(new Set(hand).size,6);
let engine=original('rental-engine.js');
const names=[...engine.split('const shuffle')[0].matchAll(/\['([^']+)',\d+/g)].map(m=>m[1]);
assert.equal(names.length,teams.length);
const rivals=teams.map((team,i)=>[names[i],...team]);
engine=engine.slice(0,engine.indexOf('const regular='))+
  'const regular='+JSON.stringify(rivals.slice(0,12))+',bosses='+JSON.stringify(rivals.slice(12))+',deck='+JSON.stringify(deck)+';\n'+
  engine.slice(engine.indexOf('const shuffle='));
engine=engine.replace(/const offers=.*;/,'const offers=()=>deck[Math.floor(Math.random()*deck.length)].slice();');
fs.writeFileSync(dir+'rental-engine.js',engine);
const ui=original('rental-ui.js')
 .replace("html=title('Registration','Choose three rentals')+",`html=title('Registration',s.own?'Choose your own trio':'Choose three rentals')+
  button('mode',s.own?'Use rental draft':'Bring your own team')+
  '<p>Practice at level 24. '+(s.own?'Choose any three species. No trades between floors.':'Pick from a six-creature hand. Trades are available after each win.')+'</p>'+`)
 .replace('grid(s.options,id=>','grid(s.own?pool.map((_,i)=>i):s.options,id=>')
 .replace("}else if(s.phase==='trade'){",`}else if(s.phase==='trade'&&s.own){
  html=title('Floor '+s.wins+' cleared','Your team is ready')+grid(s.team,id=>card(pool[id],'Party'))+button('keep','Next floor');
 }else if(s.phase==='trade'){`)
 .replace("if(cmd==='again')", "if(cmd==='mode'){s.own=!s.own;s.team=[];return draw()}\n if(cmd==='again')")
 .replace("card(pool[id],'Rental')","card(pool[id],s.own?'Party':'Rental')")
 .replace("game.innerHTML=html;",`game.innerHTML=html;
 if(s.phase==='draft'&&s.own)game.querySelector('.grid').style.cssText='max-height:50vh;overflow:auto';`);
fs.writeFileSync(dir+'rental-ui.js',ui);
// The old test repeatedly used move one and lost every seeded opening with
// the current deck. Use the last move to exercise both trade and defeat.
const test=original('rental-test.cjs')
 .replace("$('.moves button').click()","[...d.querySelectorAll('[data-id^=move]')].at(-1).click()")
 .replace('dom.window.close();',`
click('mode');
assert.equal(d.querySelectorAll('[data-id^=pick]').length,pool.length);
for(const id of [0,1,2])click('pick'+id);
click('begin');
assert.equal($('.duel b').textContent,pool[0].name);
const savedTurn=w.Tower.turn;
w.Tower.turn=state=>{state.wins++;state.phase='trade'};
$('.moves button').click();
assert(!$('[data-id=trade]'));click('keep');
assert($('.duel'));w.Tower.turn=savedTurn;
assert.deepEqual(errors,[]);dom.window.close();`);
fs.writeFileSync(dir+'tower-check.cjs',test);

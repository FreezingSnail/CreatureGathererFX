// Run with the sibling Tools checkout's jsdom dependency installed.
const {JSDOM}=require('../../../../../CreatureGathererTools/ui/node_modules/jsdom');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const data=require('./research.json');
const open=url=>new JSDOM(fs.readFileSync(path.join(__dirname,url.split('?')[0]),'utf8'),{
  runScripts:'dangerously',url:'file:///arena/'+url
}).window;
const w=open('research.html'),d=w.document;
assert.equal(d.querySelectorAll('#list tbody tr').length,78);
assert.equal(d.querySelectorAll('#parties a').length,20);
assert.equal(d.querySelectorAll('#answers a').length,12);
assert.equal(d.querySelectorAll('#survival tbody tr').length,8);
assert.equal(d.getElementById('both').textContent,'2,687');
const only=d.getElementById('only');
only.checked=true;only.oninput();
assert.equal(d.querySelectorAll('#list tbody tr').length,data.proposals.length);
const name=s=>s.split(' / ').map(n=>String(data.validation.find(c=>c.name===n).book));
for(const [i,a] of [...d.querySelectorAll('#answers a')].entries()){
 const r=data.answers[i],browser=open(a.getAttribute('href')),el=id=>browser.document.getElementById(id);
 assert.equal(el('pool').value,r.roster==='trial'?'trial':'draft');
 assert.equal(el('la').value,'24');
 assert.equal(el('lb').value,'24');
 assert.equal(el('chip').value,'half');
 assert.equal(el('curveButtons').children[1].getAttribute('aria-pressed'),'true');
 for(const key of ['trial','draft']){
  el(key+'Test').click();
  assert.equal(el('pool').value,key);
  assert.deepEqual([0,1,2].map(i=>el('a'+i).value),name(r.answer));
  assert.deepEqual([0,1,2].map(i=>el('b'+i).value),name(r.leader));
  assert.equal(el('log').children.length,0);
  el('speed').value='0';
  for(let j=0;j<200&&!el('attacks').children[0].disabled;j++)el('attacks').children[0].click();
  assert.match(el('message').textContent,/Win|Loss|Draw/);
 }
 assert.equal(el('history').querySelectorAll('tbody tr').length,2);
 browser.close();
}
w.close();
console.log('Research filters, 12 counter links and 24 manual rematches passed');

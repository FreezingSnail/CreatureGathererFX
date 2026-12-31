const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/economy.html','utf8'),elements={};
const document={getElementById:id=>elements[id]??={value:id==='mode'?'plan':'',scrollIntoView(){}}};
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0]+`
assert.equal(creatures.length,128);assert.equal(R.length,38);
assert.equal(group('Tools').length,8);
for(const m of ['plan','game']){
 $('mode').value=m;
 for(const tier of ['','Crude','Fine','Pure']){
 $('fish').value=tier;render();assert.equal(missing.length,!tier||tier==='Pure'?0:plan?8:9);assert($('stats').innerHTML.includes((128-missing.length)+'/128'));console.log(m,tier||'all',fishAudit().split('</p>')[0]);
 for(tab of tabs){render();assert(!$('content').innerHTML.includes('undefined'),tab)}
 if(!tier){
 assert.equal(missing.length,0);
 for(const k of available)assert(describe(k).includes(name(k)),k);
 for(const c in special)assert.equal(edges.filter(e=>e.b===c&&e.how.startsWith('Auto')).length,plan?1:0);
 }
 }
}
`,{assert,document,console,location:{hash:''}});

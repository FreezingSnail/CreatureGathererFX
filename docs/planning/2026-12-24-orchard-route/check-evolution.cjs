const fs=require('fs'),vm=require('vm'),assert=require('assert');
const html=fs.readFileSync(__dirname+'/evolution.html','utf8');
const fields={};
const document={getElementById:id=>fields[id]??={
 height:id==='popup'?24:64,options:[],value:'',
 add(o){if(!this.options.length)this.value=o.value;this.options.push(o)},
 replaceChildren(){this.options=[]},
 getContext(){return {fillRect(x,y){assert(x<128&&y<fields[id].height)}}}
}};
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0]+`
assert.equal(data.length,50);
for(const o of $('filter').options){
 $('filter').value=o.value;list();
 for(const item of $('pick').options){
  $('pick').value=item.value;$('pick').onchange();
  const r=data[item.value];assert.equal(atob(r.panel).length,384);
  for(const key of ['growth','portrait'])assert.equal(atob(r[key]).length,1024);
  assert($('title').textContent.includes(r.after[0]));
 }
}
assert.equal(data.filter(r=>r.draw.length).length,6);
assert.equal(data.filter(r=>r.kind==='Raise only').length,25);
$('party').onclick();
for(let j=0;j<3;j++){assert.equal(pos,j);assert.equal(data[queue[j]].level,8);$('next').onclick()}
assert($('next').disabled);assert.equal($('status').textContent,'Back to exploration');
console.log('50 transitions, filters, panel sizes and three-member queue passed');
`,{document,Option:class{constructor(label,value){this.value=String(value)}},assert,atob,console});

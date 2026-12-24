import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {runInNewContext} from 'node:vm'
import {execFileSync} from 'node:child_process'

const html=readFileSync('docs/compendium-mock.html','utf8')
const data=html.split('application/json">')[1].split('</script>')[0]
test('packed art, recruitment data and field notes are current',()=>{
  execFileSync(process.execPath,['tools/balance/build-compendium-mock.mjs','--check'])
})
function demo(){
 const pixels=new Uint8Array(8192)
 const canvas={fillRect(x,y,w,h){
  assert.ok(x>=0&&y>=0&&x+w<=128&&y+h<=64,[x,y,w,h].join(','))
  for(let j=y;j<y+h;j++)pixels.fill(+(this.fillStyle==='#d5eda3'),j*128+x,j*128+x+w)
 }}
 function element(){return {style:{},dataset:{},children:[],getContext:()=>canvas,append(b){this.children.push(b)},
  setAttribute(){},replaceChildren(...els){this.children=els},querySelectorAll(){return this.children}}}
 const elements={cart:{textContent:data}}
 const document={getElementById:id=>elements[id]??=element(),querySelectorAll:()=>[],createElement:element}
 const env={document,window:{addEventListener(){}},Option:function(){},atob,pixels,assert}
 runInNewContext(html.split('<script>')[1].split('</script>')[0]+
  '\nthis.api={input,go,log,known,id,info,render,screen:()=>[view,page,slot],party:()=>party}',env)
 return {...env.api,pixels}
}
test('every entry and details page fits the screen, blank slots hide pictures and names',()=>{
 const d=demo()
 for(const [view,flags] of [[4,d.log],[5,d.known]]){
  d.go(view)
  for(let i=0;i<flags.length;i++){
   d.id[view-4]=i
   for(const stage of [0,1,2]){
    flags[i]=stage;d.render()
    const pages=d.info()
    if(!stage){assert.equal(pages.length,0);assert.equal(d.pixels.slice(1280).some(Boolean),false)}
    else if(view===4&&stage===1){assert.equal(pages.length,1);assert.equal(d.pixels.slice(128*43).some(Boolean),false)}
    else {
     assert.ok(pages.length>1)
     for(let j=1;j<pages.length;j++){
      d.input('a');assert.equal(d.screen()[1],j);assert.ok(pages[j].length<=4)
     }
     d.input('b')
    }
   }
  }
 }
})
test('book navigation remembers cursor, spent lures stay known, swaps and back work',()=>{
 const d=demo()
 d.input('down');d.input('b');assert.equal(d.screen()[0],3)
 d.input('down');d.input('a');assert.equal(d.screen()[0],5)
 d.known[0]=1;assert.ok(d.info().length>1)
 d.log.fill(0);assert.equal(d.info().flat().includes('SquibbleSnail'),false)
 d.input('b');d.input('up');d.input('a');assert.equal(d.id[0],1)
 const m=demo()
 m.go(2);for(const key of ['down','down','down','a','a'])m.input(key)
 assert.equal(m.party()[0],9)
 for(const v of [0,1,2,3,6]){m.go(v);m.input('down');m.input('a');m.input('b')}
})

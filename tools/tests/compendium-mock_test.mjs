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
  assert.ok(['#ffffff','#000000'].includes(this.fillStyle))
  assert.ok(x>=0&&y>=0&&x+w<=128&&y+h<=64,[x,y,w,h].join(','))
  for(let j=y;j<y+h;j++)pixels.fill(+(this.fillStyle==='#ffffff'),j*128+x,j*128+x+w)
 }}
 function element(){return {style:{},dataset:{},children:[],getContext:()=>canvas,append(b){this.children.push(b)},
  setAttribute(){},replaceChildren(...els){this.children=els},querySelectorAll(){return this.children}}}
 const elements={cart:{textContent:data},logo:{getContext:()=>({fillRect(){}})}}
 const document={getElementById:id=>elements[id]??=element(),querySelectorAll:()=>[],createElement:element}
 const env={document,window:{addEventListener(){}},Option:function(){},atob,pixels,assert}
 runInNewContext(html.split('<script>')[1].split('</script>')[0]+
  '\nthis.api={input,go,stock,log,known,id,info,render,screen:()=>[view,page,slot,reading],party:()=>party}',env)
 return {...env.api,pixels,canvas:elements.screen}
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
    const before=d.pixels.slice()
    d.input('a')
    if(!stage||view===4&&stage===1){
     assert.equal(pages.length,stage)
     assert.equal(d.screen()[3],false)
     assert.deepEqual(d.pixels,before)
     if(!stage){
      const row=i===0?0:i===flags.length-1?2:1
      for(let y=12+row*17;y<28+row*17;y++)
       assert.ok(before.subarray(y*128+24,y*128+119).every(Boolean),'blank row after number')
     }
    }else{
     assert.equal(d.screen()[3],true)
     assert.ok(pages.length>1)
     for(let j=1;j<pages.length;j++){
      d.input('a');assert.equal(d.screen()[1],j);assert.ok(pages[j].length<=4)
     }
     d.input('b');d.input('b')
     assert.deepEqual(d.pixels,before)
    }
   }
  }
 }
})
test('book navigation remembers cursor, spent lures stay known, swaps and back work',()=>{
 const d=demo();d.go(4)
 d.input('down');d.input('b');assert.equal(d.screen()[0],3)
 d.input('down');d.input('a');assert.equal(d.screen()[0],5)
 d.known[0]=1;assert.ok(d.info().length>1)
 d.log.fill(0);assert.equal(d.info().flat().includes('SquibbleSnail'),false)
 d.input('b');d.input('up');d.input('a');assert.equal(d.id[0],1)
 const m=demo()
 m.go(7);m.input('a');for(const key of ['down','down','down','a','a'])m.input(key)
 assert.equal(m.party()[0],9)
 for(const v of [0,1,2,3,6]){m.go(v);m.input('down');m.input('a');m.input('b')}
})

test('three slots scroll together and each book remembers its own selection',()=>{
 const d=demo()
 for(const [view,flags] of [[4,d.log],[5,d.known]]){
  d.go(view)
  flags.fill(0)
  const blank=d.pixels.slice()
  d.render()
  assert.notDeepEqual(d.pixels,blank)
  function rows(){
   return [0,1,2].map(r=>d.pixels.slice((12+17*r)*128,(28+17*r)*128))
  }
  const initial=rows()
  flags[3]=2;d.render()
  assert.deepEqual(rows(),initial,'fourth row stays off screen')
  d.input('down');d.input('down')
  assert.notDeepEqual(rows()[2],initial[2])
  d.input('down');d.input('a')
  assert.equal(d.screen()[3],true)
  d.input('b');d.input('b');d.input('a')
  assert.equal(d.screen()[0],view)
  assert.equal(d.id[view-4],3)
  d.input('right')
 }
 assert.equal(d.id[0],13)
 assert.equal(d.id[1],13)
})
test('wheel and scaled screen taps select visible slots without opening blanks',()=>{
 const d=demo();d.go(4)
 const tap=y=>d.canvas.onclick({clientY:100+y*4,currentTarget:{getBoundingClientRect:()=>({top:100,height:256})}})
 tap(54)
 assert.equal(d.id[0],2)
 assert.equal(d.screen()[3],false)
 d.canvas.onwheel({deltaY:1,preventDefault(){}})
 assert.equal(d.id[0],3)
 tap(34)
 assert.equal(d.screen()[3],true)
 d.input('b')
 assert.equal(d.id[0],3)
})
test('only the full habitat page maps the seven regions after the field note',()=>{
 const {atlas}=JSON.parse(data)
 assert.equal(atlas.small,undefined)
 assert.deepEqual([...new Set(atlas.large.flat())].sort(),[0,1,2,3,4,5,6,7])
 const d=demo();d.go(4)
 d.log[0]=1
 assert.equal(d.info().length,1)
 assert.equal(d.info()[0][0],'Habitat')
 d.log[0]=2
 assert.equal(d.info()[1][0],'Habitat')
 d.input('a');d.input('a')
 assert.equal(d.screen()[1],1)
 d.input('right')
 assert.equal(d.screen()[1],2)
})

test('party is read-only and a swap requires entering a marked town building',()=>{
 const d=demo(),keys=(...steps)=>steps.forEach(d.input)
 d.go(2)
 assert.equal(d.screen()[0],2)
 keys('a','down','a','right','b','b')
 assert.equal(d.screen()[0],0)
 assert.equal(d.party()[0],0)
 for(const expected of [2,1,3,6]){
  keys('a');assert.equal(d.screen()[0],expected)
  keys('b','down')
 }
 d.go(7)
 const scenes=new Set()
 for(let i=0;i<7;i++){
  scenes.add(d.pixels.join(''))
  keys('a');assert.equal(d.screen()[0],8)
  keys('b');assert.equal(d.screen()[0],7)
  keys('right')
 }
 assert.equal(scenes.size,7)
 keys('a','down','down','down','a','down','b')
 assert.equal(d.party()[1],3)
 keys('a','down','a','b','b','a')
 assert.equal(d.screen()[0],2)
 assert.equal(d.party()[1],9)
})

test('bag shows supply art and held lures, and inspection preserves stock and cursor',()=>{
 const d=demo()
 d.go(1)
 d.known.fill(0)
 assert.equal(d.stock().length,8)
 d.known.fill(1)
 assert.equal(d.stock().length,8)
 d.known.fill(2)
 const rows=d.stock()
 assert.equal(rows.length,22)
 assert.equal(new Set(rows.map(item=>item.pic)).size,22)
 assert.equal(rows[0].effect,'Heal 16 HP')
 d.render()
 for(const [i,item] of rows.entries()){
  assert.equal(atob(item.pic).length,288)
  assert.ok(item.note.trim().length>0)
  const before=d.pixels.slice()
  d.input('a')
  assert.equal(d.screen()[1],1)
  assert.ok(d.pixels.slice(25*128).some((bit,k)=>bit&&k%128>=52),'visible bag note')
  d.input('right');d.input('left');d.input('b')
  assert.equal(d.screen()[2],i)
  assert.deepEqual(d.pixels,before)
  d.input('down')
 }
 assert.deepEqual(d.stock(),rows)
 d.canvas.onwheel({deltaY:1,preventDefault(){}})
 d.canvas.onclick({clientY:54,currentTarget:{getBoundingClientRect:()=>({top:0,height:64})}})
 assert.equal(d.screen()[2],2)
 assert.equal(d.screen()[1],1)
 d.input('b');d.input('b')
 assert.equal(d.screen()[0],0)
})

test('the initial zoom and first compendium zoom show flavor next to the portrait',()=>{
 const d=demo()
 assert.equal(d.screen()[0],1)
 assert.equal(d.screen()[1],1)
 for(const view of [1,4,5]){
  d.go(view);d.input('a')
  for(const y of [25,33,41])
   assert.ok(d.pixels.slice(y*128,(y+6)*128).some((bit,i)=>bit&&i%128>=52))
 }
})

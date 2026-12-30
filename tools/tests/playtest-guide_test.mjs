// After a map edit, run make gen and then node tools/world-atlas.mjs build/studies/guide-atlas.
// Copy only gameworld.png from that directory into docs/assets/guidebook/.
import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {decodePng} from '../creature-sprite-export.mjs'

const read = path => readFileSync(new URL('../../'+path, import.meta.url))
const html = read('docs/playtest-guide.html').toString()
const section = (start, end) => JSON.parse(html.split(start)[1].split(end)[0])
const pages = section('const bookPages=', ';\nconst optionalWalks=')
const tables = section(',tables=', ',seeds=')
const habitats = section('<script type="application/json" id="habitatData">', '</script>')

test('guide coverage and mapped quest prompts follow all 56 cards', () => {
  const cards = JSON.parse(read('data/questbook.json')).map((q, i) => [
    String(i+1).padStart(2, '0')+' · '+q.title+' / '+q.reward,
    q.steps.map(([,a,b]) => a+' '+b).join(' → '),
    q.done.join(' '),
  ])
  assert.deepEqual([...tables[0][2], ...tables[1][2]], cards)
  const prompts = pages.flatMap(p => p.stops.flatMap(s => s.activities))
    .filter(a => a[0] === 'Questbook').map(a => [a[3], a[4]])
    .sort(([a],[b]) => Number(a.slice(0,2))-Number(b.slice(0,2)))
  assert.deepEqual(prompts, cards.slice(0,40).map(([name,steps,done]) => [name,steps+'\n'+done]))
  assert.match(html, /openbay\.playtest\.20261227\.v1/)
  const version = read('src/save/SaveFile.hpp').toString().match(/SAVE_VERSION = (\d+)/)[1]
  assert.ok(html.includes('Save v'+version))
})

test('Huskfield contacts and renamed trainers keep their old guide note keys', () => {
  const world = JSON.parse(read('maps/world_map.json'))
  const activities = pages.flatMap(p => p.stops.flatMap(s => s.activities))
  const keys = read('data/bag-keys.json').toString()
  const cards = read('data/questbook.json').toString()
  for (const [x,y,name,old] of [
    [85,75,'Parcel for Weaver Gia','Parcel for Weaver May'],
    [21,25,'Weaver Gia','Weaver May'],[27,29,'Lio Penn','Kit Reed'],
    [20,117,'Intake Ned','Intake Kit'],[107,187,'Rigger Bev','Rigger May'],
    [159,189,'Delver Jin','Delver Kit'],
  ]) {
    const item = activities.find(a => a[1]===x && a[2]===y && a[3].startsWith(name))
    assert.ok(item,name)
    assert.equal(item[5],item[3].replace(name,old),name)
    if (x===85) continue
    const trainer = world.trainers.find(t => t.x===x && t.y===y)
    if (trainer) assert.equal(trainer.name,name)
    else {
      assert.ok(world.scripts.some(s => s.x===x && s.y===y && s.script.includes(name)),name)
      assert.ok(keys.includes(name) && cards.includes(name),name)
    }
  }
  assert.deepEqual(pages[13].stops.slice(0,2).map(s => s.title),['Battle May','Battle Reed'])
})

test('guide walks stay on open tiles and distinguish pressure plates from A stops', () => {
  const raw = read('fxdata/generated/raw_map.bin')
  const props = (x,y) => raw.readUInt16LE(2*(x+y*256)) >> 10
  for (const x of [66,67]) assert.ok(props(x,76) & 16, 'grass beside the west station')
  for (const p of pages) for (const s of p.stops) {
    const label = p.name+' / '+s.title
    if (['Walk onto tile','Step on tile'].includes(s.action))
      assert.equal(props(s.x,s.y), 37, label)
    if (s.action === 'Stand on tile + A') assert.notEqual(props(s.x,s.y), 37, label)
    if (!s.turns.length) continue
    let [x,y] = s.turns[0]
    for (const [index,[u,v]] of s.turns.entries()) {
      if (index === s.warpAfter + 1 || s.warpIndices?.includes(index-1)) {
        assert.equal(props(x,y), 37, label)
        assert.ok(props(u,v) & 1, label)
        x = u
        y = v
        continue
      }
      assert.ok(x === u || y === v, label)
      while (x !== u || y !== v) {
        x += Math.sign(u-x)
        y += Math.sign(v-y)
        assert.ok(props(x,y) & 1, label+' at '+x+','+y)
        if (s.title === 'Find Scout Nellie' || s.title === 'Enter Trail Club')
          assert.equal(props(x,y) & 16, 0, 'safe walk through '+label+' at '+x+','+y)
      }
    }
  }
})

test('the first recruit lesson starts empty and returns to the Nellie route', () => {
  const box = pages[0].stops[1], nellie = pages[0].stops[3]
  const frames = decodePng(read('docs/assets/guidebook/first-recruit.png'))
  assert.equal(frames.width,128)
  assert.equal(frames.height,64*box.firstRecruit.length)
  const lesson = box.firstRecruit.map(row => row.join(' ')).join(' ')
  assert.equal(box.firstRecruit.length,8)
  assert.match(lesson,/no lures.*Gather.*SkitterCrab.*replies for 7.*Acorn.*Escape.*KEEP.*ADD HERE.*33\/40.*lead/i)
  assert.deepEqual(box.turns.at(-1),[68,76])
  assert.deepEqual(nellie.turns[0],box.turns.at(-1))
  const door = box.activities.find(a => a[3] === 'Manage your collection')
  assert.deepEqual(door.slice(1,3),[71,73])
  assert.deepEqual(box.walks[door.slice(1,3)],['Meadow box (68,76)','→3 ↑2'])
  const raw = read('fxdata/generated/raw_map.bin')
  for (const [x,y] of [[69,76],[70,76],[71,76],[71,75],[71,74]])
    assert.equal((raw.readUInt16LE(2*(x+256*y)) >> 10) & 17,1,'safe walk at '+[x,y])
})

test('every finder image and feedback link points to its actual map and encounter tiles', () => {
  const {entries,places,cols} = habitats
  const sheet = decodePng(read('docs/assets/guidebook/habitats.png'))
  const world = decodePng(read('docs/assets/guidebook/world-map.png'))
  assert.deepEqual([world.width,world.height],[128,3*64])
  const names = tables.find(([title]) => title==='Species')[2].map(([name])=>name.split(' · ')[1])
  const lures = [...read('data/text/lure-flavor.md').toString().matchAll(/^## \d+ (.+)$/gm)].map(m=>m[1].trim())
  assert.equal(entries.length,142)
  assert.deepEqual(entries.map(e=>e.name),names.concat(lures))
  const index = read('fxdata/generated/atlasIndex.bin')
  const regions = JSON.parse(read('data/world-regions.json'))
  const packed = JSON.parse(read('fxdata/generated/habitatSites.json'))
  const at = (x,y) => index[5*(256*y+x)]
  let images = 0
  for (const [id,{name,sites}] of entries.entries()) {
    assert.ok(sites.length,name)
    assert.deepEqual(sites.map(({image,...site})=>site),packed[id],name)
    for (const {page,tiles,image} of sites) {
      const place = places[page], stop = pages[place.chapter].stops[place.stop]
      assert.equal(at(stop.x,stop.y),page,place.name)
      assert.deepEqual([place.name,...place.bounds],regions[page].slice(0,5))
      assert.equal(image,images++,name)
      const [x,y,w,h] = place.bounds
      assert.ok(tiles.length,name)
      for (const [u,v] of tiles) {
        assert.ok(u>=x && u<x+w && v>=y && v<y+h,name)
        assert.equal(at(u,v),page,name)
      }
    }
  }
  assert.deepEqual([sheet.width,sheet.height],[128*cols,64*Math.ceil(images/cols)])
})

test('station visits show the same box as the lure map and retain old notebook keys', () => {
  const stations = pages.flatMap(p=>p.stops.flatMap(s=>s.activities)).filter(a=>a[0]==='Lure boxes')
  const {regions,boxAreas} = sectionFromAtlas()
  const routes = tables.find(([title])=>title==='Box routes')[2]
  assert.equal(stations.length,7)
  for (const [i,{tiles:[[x,y]]}] of habitats.entries[128].sites.entries()) {
    const activity = stations.find(a=>a[1]===x && a[2]===y)
    const count = routes.filter(([title])=>title.startsWith(boxAreas[i]+' · ')).length
    assert.ok(count>0,boxAreas[i])
    assert.equal(activity[3],boxAreas[i]+' box · '+count+' offers')
    assert.equal(activity[5]||activity[3],regions[i]+' box · '+count+' offers')
  }

  function sectionFromAtlas() {
    return JSON.parse(read('docs/lure-atlas.html').toString().match(/^const D=(.*)$/m)[1])
  }
})

test('each fresh club walk reaches its captain with the shutters, rings and plates in order', () => {
  const world = JSON.parse(read('maps/world_map.json'))
  const raw = read('fxdata/generated/raw_map.bin')
  const trainers = new Map(world.trainers.map(t => [[t.x,t.y].join(), t.key]))
  const scripts = new Map(world.scripts.map(s => [
    [s.x,s.y,s.script.split(';')[0]].join(),s
  ]))
  const directions = {south:[0,1],west:[-1,0],east:[1,0],down:[0,1]}
  // Order includes interactions on the way to each marked stop. The final
  // pressure tile of each room is its gate. Ring arrivals don't retrigger.
  for (const [index,entry,expected] of [
    [3,[191,24],[582,581]],
    [10,[191,40],[589,591,590,588]],
    [13,[191,56],[600,598,601,599,597]],
    [20,[191,72],[609,608,610,607]],
    [23,[219,28],[621,621,619,617,619,621,620,618,620,616]],
    [29,[219,44],[634,631,635,630,634,635,627]],
    [37,[219,60],[648,646,647,648,645]],
  ]) {
    const p = pages[index], doors = Array(6).fill(false), events = []
    const [left,top,width,height] = p.bounds
    let [x,y] = entry
    function interact(id) {
      events.push(id)
      if ([608,609,610].includes(id)) doors[0] = id !== 608
      if ([619,620,621].includes(id)) doors[1] = !doors[1]
      if ([634,635].includes(id)) doors[id-632] = !doors[id-632]
      if ([630,631].includes(id)) doors[id-626] = true
    }
    for (const s of p.stops) {
      const label = p.name+' / '+s.title
      assert.deepEqual(s.turns[0],[x,y],label)
      let landing, reached = false
      for (const [i,[a,b]] of s.turns.entries()) {
        if (landing) {
          assert.ok(s.warpIndices?.includes(i-1),label+' missing ring')
          assert.deepEqual([a,b],landing,label)
          landing = undefined
          x = a
          y = b
        } else {
          assert.ok(!s.warpIndices?.includes(i-1),label+' extra warp')
        }
        while (x !== a || y !== b) {
          assert.ok(!landing,label+' walked past a ring')
          x += Math.sign(a-x)
          y += Math.sign(b-y)
          assert.ok(x>=left && x<left+width && y>=top && y<top+height,label)
          assert.ok(!trainers.has([x,y].join()),label+' walks through a trainer')
          const shutter = (raw.readUInt16LE(2*(x+256*y)) & 1023)-640
          if (shutter>=0 && shutter<12)
            assert.notEqual(doors[shutter>>1],Boolean(shutter&1),label+' closed at '+[x,y])
          if (x===s.x && y===s.y) reached = true
          const pad = scripts.get([x,y,'on stand'].join())
          if (!pad) continue
          const warp = pad.script.match(/^on stand; warp (\d+) (\d+);/)
          if (warp) landing = warp.slice(1).map(Number)
          else interact(pad.id)
        }
        if (s.actions?.[i]) {
          const [,dir] = s.actions[i].match(/^Face (\w+) and press A /)
          const [dx,dy] = directions[dir]
          interact(scripts.get([x+dx,y+dy,'on face'].join()).id)
        }
      }
      assert.ok(!landing,label+' missing landing')
      if (s.action === 'Face target + A') {
        assert.equal(Math.abs(x-s.x)+Math.abs(y-s.y),1,label)
        if (!trainers.has([s.x,s.y].join()))
          interact(scripts.get([s.x,s.y,'on face'].join()).id)
      } else assert.ok(reached,label+' missed the target')
    }
    assert.deepEqual(events,expected,p.name)
  }
})

test('all 39 trial stops show distinct native game screens in route order', () => {
  const frames = decodePng(read('docs/assets/guidebook/trial-stops.png'))
  const stops = pages.filter(p => p.name.includes('· trial ')).flatMap(p => p.stops)
  assert.equal(stops.length,39)
  assert.equal(frames.width,128)
  assert.equal(frames.height,64*stops.length)
  const stride = 128*64*4, seen = new Set()
  for (const [i,s] of stops.entries()) {
    assert.equal(s.screen[0],i,s.title)
    assert.ok(s.screen[1].trim(),s.title)
    const bytes = Buffer.from(frames.pixels.subarray(i*stride,(i+1)*stride))
    assert.ok(bytes.includes(0) && bytes.includes(255),s.title)
    seen.add(bytes.toString('base64'))
  }
  assert.equal(seen.size,stops.length)
})

test('guide terrain follows the atlas with open crossings', () => {
  const project = JSON.parse(read('cgfx-project.json'))
  const world = JSON.parse(read(project.map_json))
  const sheet = decodePng(read(project.tileset_png))
  const map = decodePng(read('docs/assets/guidebook/gameworld.png'))
  assert.equal(map.width, world.width*16)
  assert.equal(map.height, world.height*16)
  const pixels = Buffer.from(map.pixels.buffer, map.pixels.byteOffset, map.pixels.length)
  for (const [y,row] of world.tiles.entries()) for (const [x,tile] of row.entries()) {
    if (!tile) continue
    // The atlas depicts the open routes, lowered plank and restored landmarks.
    const frame = (tile >= 652 && tile <= 658 ? [56,28,28,28,28,28,476][tile-652] :
      tile >= 625 && tile <= 628 ? [357,475,475,427][tile-625] : tile)-1
    const col = frame % (sheet.width/16), line = Math.floor(frame/(sheet.width/16))
    for (let i=0; i<16; ++i) {
      const a = ((y*16+i)*map.width+x*16)*4
      const b = ((line*16+i)*sheet.width+col*16)*4
      if (!pixels.subarray(a,a+64).equals(sheet.pixels.subarray(b,b+64)))
        assert.fail('Refresh the guide atlas at '+x+','+y)
    }
  }
})

test('guide explains the live fork, dials, ferry warnings and Starter sign', () => {
  const world = JSON.parse(read('maps/world_map.json'))
  const script = id => world.scripts.find(s => s.id === id)
  const here = id => [script(id).x,script(id).y]
  const mentions = (body,id) => assert.ok(body.includes('('+here(id).join(',')+')'), 'script '+id)
  const root = pages[18].stops[0]
  for (const id of [906,907,908]) mentions(root.body,id)
  assert.deepEqual(root.turns[root.warpAfter], here(906))
  assert.ok(script(906).script.includes('warp '+root.turns[root.warpAfter+1].join(' ')+';'))
  assert.deepEqual(root.turns.at(-1), here(192))
  const orrery = pages[35].stops[0]
  let last = -1
  for (const id of [909,910,911,236]) {
    const index = orrery.turns.findIndex(point => point.join() === here(id).join())
    assert.ok(index > last, 'dial route at script '+id)
    last = index
  }
  for (const [page,stop,id] of [['25A',1,902],['30A',0,903],['38A',3,904],['38A',3,905]]) {
    const ferry = pages.find(p => p.id === page).stops[stop]
    mentions(ferry.body,id)
    assert.match(ferry.body,/one way/)
    assert.equal(ferry.action,'Stand on tile + A')
  }
  const starter = pages[0].stops
  mentions(starter.flatMap(s => s.activities.map(a => a[4])).join(' '),901)
  assert.deepEqual([starter[2].x,starter[2].y],here(501))
})

test('guide and checkpoint party summaries use the 128 display names in roster order', () => {
  const names = []
  for (const [,id,name] of read('data/text/strings.txt').toString().matchAll(/creature(\d+)\s*=\s*"([^"]+)"/g))
    names[Number(id)] = name
  assert.equal(names.length,128)
  const species = tables.find(([title]) => title === 'Species')[2]
  assert.deepEqual(species.map(([title]) => title.split(' · ')[1]), names)
  const roster = read('tools/playtest-saves.cpp').toString().split('kCreatureNames[128] = {')[1].split('};')[0]
  assert.deepEqual([...roster.matchAll(/"([^"]+)"/g)].map(m => m[1]), names)
  assert.doesNotMatch(html,/\b(cuircuit|item1|item2|suculent)\b/i)
})

test('guide keeps chest feedback keys and explains the new rewards and progress reports', () => {
  const activities = pages.flatMap(p => p.stops.flatMap(s => s.activities))
  for (const [x,y,label,reward] of [[150,124,'Archive chest','Tooth'],[116,50,'Crater cache','Scale']]) {
    const a = activities.find(a => a[0] === 'Treasure' && a[1] === x && a[2] === y)
    assert.equal(a[3],label+' · '+reward)
    assert.equal(a[5],label+' · Crystal')
  }
  assert.match(html,/Use Scale at the Grotto box.*Hook and Rod to Sheltered Inlet/)
  assert.match(html,/Market News at \(51,189\)/)
  assert.match(html,/try tougher foes.*beat the next captain.*train a new friend/i)
})

test('Moon Garden ring instructions match the eight automatic crossings', () => {
  const world = JSON.parse(read('maps/world_map.json'))
  const rings = [[131,141],[134,141],[141,141],[144,141],[149,144],[145,144],[140,144],[135,144]]
  for (const [x,y] of rings) {
    const scripts = world.scripts.filter(s => s.x === x && s.y === y)
    assert.ok(scripts.some(s => /^on stand;.*warp /.test(s.script)), 'ring at '+x+','+y)
  }
  const stops = pages.flatMap(p => p.stops)
  for (const [x,y] of rings.slice(0,5)) {
    const stop = stops.find(s => s.x === x && s.y === y)
    assert.equal(stop.action,'Walk onto tile')
    assert.match(stop.body,/step on/i)
  }
  assert.match(html,/Step on the east, west, east, west rings/)
  assert.doesNotMatch(html,/Use A on east, west|Stand on the Heartseed|stand on the hatch and press A/i)
})

test('completion walkthrough covers early discovery, hints and visible rewards', () => {
  const stops = pages.flatMap(p => p.stops)
  const body = title => stops.find(s => s.title === title).body
  assert.match(body('Become Island Correspondent'),/six islanders or the examiner/)
  assert.match(body('Read the Roll of Honour'),/one missing exhibit and a lead/)
  assert.match(body('Return to Gran Dot'),/six islanders.*Market museum.*duel Lee/)
  assert.match(body('Finish the collection'),/All 128! Thanks! - Guide/)
  assert.match(body('Speak to Una'),/lamp/)
  assert.match(body('Pull the east winch'),/gangway/)
  assert.match(body('Enter the Reliquary'), /pier.*one reflection/)
  assert.match(body('Enter Grotto Club'), /six stars.*125,79/)
  assert.match(body('Grotto Captain'),/six stars.*125,79/)
  assert.doesNotMatch(html,/\(125,75\)/)
})

test('all 19 checkpoint labels, coordinates and goals match the save picker in order', () => {
  const seeds = section(',seeds=', ';\nconst $')
  const picker = read('tools/playtest-saves.cpp').toString()
  const spec = /makeSpec\("([^"]+)",\s*"([^"]+)",\s*"([^"]+)",\s*"[^"]+",\s*"[^"]+",\s*(\d+),\s*(\d+)\)/g
  const specs = [...picker.matchAll(spec)].map(([,id,label,goal,x,y]) => [id,label,+x,+y,goal])
  assert.equal(specs.length,19)
  assert.deepEqual(seeds.map(([id,label,x,y,,goal]) => [id,label,x,y,goal]),specs)
  const goal = id => seeds.find(s => s[0] === id)[5]
  assert.match(goal('collection_release'), /Right.*Cancel.*Up then A.*B/)
  assert.match(goal('pre_final_captain'), /Orrery is aligned.*Grotto Club/)
  assert.match(goal('postgame_bridge'), /east to Saltwind Bridge.*west door to Starter Town/)
})

test('ordered battle and menu guidance matches the current player feedback', () => {
  // Parsing these sections also keeps the embedded, player-facing data valid JSON.
  assert.ok(pages.length > 0)
  assert.ok(tables.length > 0)
  for (const phrase of [
    'Speed is 16 − the species HP seed',
    'priority on odd rounds and the foe priority on even rounds',
    './play.sh --checkpoint region_starter',
    'IF HIT names the incoming ScatterCrab',
    'from 67 to 64 HP before SquableSnail returns at 65/65',
    'An opening knockout cancels the second attack',
    'Gather then disappears for this battle',
    'NO REPLY',
    'MAKE LEAD swaps the chosen partner with slot one',
    'A shows INFO',
    'Creatures, Lures and Quests are all visible selectable rows',
    'A BUY is visible on the selected row',
    'TRADE + START',
    'reviews/2026-12-30-ordered-battle-playtest.html',
  ]) assert.ok(html.includes(phrase), phrase)
  assert.doesNotMatch(html, /Simultaneous last knockouts|both HP values reach zero|odd speed ties|while party order and HP stay the same/)
})

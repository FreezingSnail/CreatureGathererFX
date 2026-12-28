import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'

const map = JSON.parse(readFileSync(new URL('../../maps/world_map.json', import.meta.url), 'utf8'))

function authoredPages(body) {
  const lines = body.split('|')
  const pages = []
  for (let index = 0; index < lines.length; index += 2) pages.push(lines.slice(index, index + 2).join('|'))
  return pages
}

// biug.8 cutover: greetings live on the map-native trainer records;
// dense row = packed save-bit row. Initial battles pack in sorted-key
// order (trainer, stage); `rematch` stages append after them (biug.9).
const battleKeys = map.trainers.flatMap(t => t.stages.filter(s => s.battle).map(s => [t.key, s.key]))
  .sort((a, b) => (a[1] === 'rematch') - (b[1] === 'rematch') || a[0].localeCompare(b[0]) || a[1].localeCompare(b[1]))
const rowOf = new Map(battleKeys.map(([tk, sk], i) => [`${tk}/${sk}`, i]))
const trainers = map.trainers.flatMap(t => t.stages.filter(s => s.battle).map(s => ({
  key: t.key,
  trainerId: rowOf.get(`${t.key}/${s.key}`),
  captain: t.role === 'captain',
  name: t.name,
  pages: authoredPages(s.battle.before ?? ''),
  revisit: authoredPages(s.battle.revisit ?? ''),
})))

test('trainer greetings preserve all fights and provide distinct challenge pages', () => {
  assert.equal(trainers.length, 115)
  assert.equal(new Set(trainers.map(({trainerId}) => trainerId)).size, 115)

  const captains = trainers.filter(({captain}) => captain)
  const regulars = trainers.filter(({captain}) => !captain)
  assert.equal(captains.length, 14) // 7 first fights + 7 rematches (biug.9/.10)
  const members = regulars.filter(t => t.key.startsWith('zz-club-'))
  const others = regulars.filter(t => !t.key.startsWith('zz-club-'))
  assert.equal(others.length, 90)
  assert.equal(members.length, 11)

  const greetings = trainers.map(({captain, pages}) => captain ? pages.at(-1) : pages[0])
  assert.ok(greetings.every(Boolean), 'every fight has a greeting before train')
  assert.equal(new Set(greetings).size, trainers.length, 'each trainer has a distinct greeting')

  for (const page of [...greetings, ...others.map(({pages}) => pages[1]), ...members.flatMap(t => t.revisit)]) {
    assert.equal(authoredPages(page).length, 1)
    for (const line of page.split('|')) assert.ok(line.length <= 18, line)
  }

  for (const {pages,name,revisit} of members) {
    assert.equal(pages.length, 1)
    assert.equal(revisit.length, 1)
    assert.notEqual(pages[0], revisit[0], name + ' offers a clue after defeat')
    for (const page of [pages[0], revisit[0]]) {
      const [speaker,text] = page.split('|')
      assert.equal(speaker, '- ' + name + ' -')
      assert.ok(text?.trim())
    }
  }

  for (const {pages} of others) {
    assert.equal(pages.length, 2, 'regular trainers have a pre-fight and a post-win page')
    assert.ok(pages[0].includes('|'), 'greeting identifies the trainer and states a challenge')
    assert.ok(pages[1].length > 0, 'repeat interaction has a post-win response')
  }

  const captainOrder = ['Trail', 'Shellstone', 'Huskfield', 'Dewcap', 'Market', 'Crystal', 'Grotto']
  for (const {name, pages} of captains) {
    assert.ok(pages.at(-1).startsWith(`${name.split(' ')[0]} Captain|`), name)
    assert.ok(captainOrder.includes(name.split(' ')[0]), name)
    assert.ok(pages.length >= 1, 'captain challenge pages remain authored')
  }
})

test('deduplicated dialogue pages stay within the 1536-page text bank', () => {
  const allPages = new Set()
  const addBody = body => {
    const pages = authoredPages(body)
    pages.forEach((page, i) => allPages.add(JSON.stringify([page, i + 1 < pages.length])))
  }
  for (const {script} of map.scripts) {
    for (const [, body] of script.matchAll(/\bsay\s+\{([^}]*)\}/g)) addBody(body)
  }
  for (const trainer of map.trainers) {
    for (const stage of trainer.stages) {
      if (stage.say) addBody(stage.say)
      if (stage.battle) {
        if (stage.battle.before) addBody(stage.battle.before)
        if (stage.battle.win?.say) addBody(stage.battle.win.say)
        if (stage.battle.revisit) addBody(stage.battle.revisit)
      }
    }
  }
  assert.ok(allPages.size <= 1536, `${allPages.size} unique pages exceed the text bank`)
})

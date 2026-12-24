import test from 'node:test'
import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'

const map = JSON.parse(readFileSync(new URL('../../maps/world_map.json', import.meta.url), 'utf8'))
const trainers = map.scripts
  .map(({id, script}) => ({id, script, match: script.match(/\btrain\s+(\d+)\s*;/)}))
  .filter(entry => entry.match)
  .map(entry => ({...entry, trainerId: Number(entry.match[1]), pages: [...entry.script.matchAll(/\bsay\s+\{([^}]*)\}/g)].map(match => match[1])}))

function authoredPages(body) {
  const lines = body.split('|')
  const pages = []
  for (let index = 0; index < lines.length; index += 2) pages.push(lines.slice(index, index + 2).join('|'))
  return pages
}

test('trainer greetings preserve all fights and provide distinct challenge pages', () => {
  assert.equal(trainers.length, 97)
  assert.equal(new Set(trainers.map(({trainerId}) => trainerId)).size, 97)

  const captains = trainers.filter(({trainerId}) => trainerId >= 24 && trainerId <= 30)
  const regulars = trainers.filter(({trainerId}) => trainerId < 24 || trainerId > 30)
  assert.equal(captains.length, 7)
  assert.equal(regulars.length, 90)

  const greetings = trainers.map(({trainerId, pages}) => trainerId >= 24 && trainerId <= 30 ? pages.at(-1) : pages[0])
  assert.ok(greetings.every(Boolean), 'every fight has a greeting before train')
  assert.equal(new Set(greetings).size, trainers.length, 'each trainer has a distinct greeting')

  for (const page of [...greetings, ...regulars.map(({pages}) => pages[1])]) {
    assert.equal(authoredPages(page).length, 1)
    for (const line of page.split('|')) assert.ok(line.length <= 18, line)
  }

  for (const {pages} of regulars) {
    assert.equal(pages.length, 2, 'regular trainers have a pre-fight and a post-win page')
    assert.ok(pages[0].includes('|'), 'greeting identifies the trainer and states a challenge')
    assert.ok(pages[1].length > 0, 'repeat interaction has a post-win response')
  }

  for (const {trainerId, pages} of captains) {
    assert.ok(pages.at(-1).startsWith(`${['Trail','Shellstone','Huskfield','Dewcap','Market','Crystal','Grotto'][trainerId - 24]} Captain|`))
    assert.ok(pages.length >= 2, 'captain story and challenge pages remain authored')
  }
})

test('deduplicated dialogue pages stay within the 256-page text bank', () => {
  const allPages = new Set()
  for (const {script} of map.scripts) {
    for (const [, body] of script.matchAll(/\bsay\s+\{([^}]*)\}/g)) {
      for (const page of authoredPages(body)) allPages.add(page)
    }
  }
  assert.ok(allPages.size <= 256, `${allPages.size} unique pages exceed the text bank`)
})

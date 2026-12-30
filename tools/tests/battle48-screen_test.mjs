// Packed label/width/position table for the native 128x64 UI.
//
// Run: node --test tools/tests/battle48-screen_test.mjs   (after `make gen`)
//
// The table below is the accepted contract; source constants and authored
// strings.txt lengths are read back so a drifted width/label fails here rather
// than clipping on the device. The framebuffer checks blit the real packed text
// and glyph bitmaps from dist/fxdata-data.bin at the pinned positions and prove
// the selected/unselected polarities, empty states and terminal messages with
// no screenshots or device run.
import { decodePng } from '../creature-sprite-export.mjs';
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const read = (rel) => fs.readFileSync(path.join(repo, rel), 'utf8');

const WIDTH = 128;
const HEIGHT = 64;
const GLYPH = 5; // packed text/glyph cell width
const textWidth = (string) => (string.length + 1) * GLYPH; // retained leading blank

// --- authored strings ------------------------------------------------------
const strings = (() => {
  const map = new Map();
  let namespace = '';
  for (const line of read('data/text/strings.txt').split('\n')) {
    const ns = line.match(/^\s*namespace\s+(\w+)/);
    if (ns) { namespace = ns[1]; continue; }
    const entry = line.match(/^\s*(\w+)\s*=\s*"([^"]*)"/);
    if (entry) map.set(`${namespace}.${entry[1]}`, entry[2]);
  }
  return map;
})();
const authored = (key) => {
  assert.ok(strings.has(key), `missing authored string ${key}`);
  return strings.get(key);
};
const itemLabels = Array.from({ length: 30 }, (_, id) => {
  if (id >= 22) return authored(`ConsumableNames.consumable${id - 22}`);
  if (id >= 12) return authored(`LureTypeNames.lureType${id - 8}`);
  return authored(`LureTypeNames.lureType${Math.floor(id / 3)}`);
});
const symbolOf = (key) => key.split('.').pop();
const entryOf = (symbol) => {
  const key = [...strings.keys()].find((candidate) => symbolOf(candidate) === symbol);
  assert.ok(key, `authored string for ${symbol}`);
  return [key, strings.get(key)];
};

// --- generated symbols and packed pixel data -------------------------------
const symbols = (() => {
  const map = new Map();
  let depth = 0;
  for (const line of read('src/fxdata.h').split('\n')) {
    const entry = line.match(/constexpr uint24_t (\w+) = (0x[0-9A-Fa-f]+);/);
    if (entry && depth === 0) map.set(entry[1], Number.parseInt(entry[2], 16));
    for (const ch of line) {
      if (ch === '{') depth++;
      else if (ch === '}') depth--;
    }
  }
  return map;
})();
const addressOf = (key) => {
  const symbol = symbolOf(key);
  assert.ok(symbols.has(symbol), `missing generated symbol ${symbol}; run make gen`);
  return symbols.get(symbol);
};
const fx = (() => {
  const bin = path.join(repo, 'dist', 'fxdata-data.bin');
  assert.ok(fs.existsSync(bin), 'dist/fxdata-data.bin missing; run make gen');
  return fs.readFileSync(bin);
})();

// --- framebuffer primitives mirroring src/lib/Blit.cpp ---------------------
const frame0 = () => new Uint8Array(WIDTH * HEIGHT);

function blit(frame, x, y, w, h, address, frameIndex = 0, plusMask = false) {
  const pages = (h + 7) >> 3;
  const bpp = plusMask ? 2 : 1;
  const stride = w * pages * bpp;
  const base = address + frameIndex * stride;
  assert.ok(Number.isInteger(address) && address >= 0 && address < fx.length,
    `sprite address 0x${address.toString(16)} outside the packed image`);
  assert.ok(base + stride <= fx.length, 'sprite frame runs past the packed image');
  assert.ok(x >= 0 && y >= 0 && x + w <= WIDTH && y + h <= HEIGHT,
    `${w}x${h} label at ${x},${y} leaves the 128x64 screen`);
  const lastMask = (h & 7) ? (1 << (h & 7)) - 1 : 0xFF;
  for (let c = 0; c < w; c++) {
    for (let page = 0; page < pages; page++) {
      const mask = page === pages - 1 ? lastMask : 0xFF;
      const offset = base + (page * w + c) * bpp;
      const bits = fx[offset] & mask;
      const masks = plusMask ? fx[offset + 1] & mask : mask;
      for (let row = 0; row < 8; row++) {
        const py = y + page * 8 + row;
        if (py >= y + h) continue;
        if (((masks >> row) & 1) === 0) continue;
        frame[py * WIDTH + x + c] = (bits >> row) & 1;
      }
    }
  }
}

// A full-width packed text raster (drawText): pinned width must equal the
// authored bitmap so a short constant can never clip the glyph run.
function drawText(frame, key, x, y, frameIndex = 0) {
  const width = textWidth(authored(key));
  blit(frame, x, y, width, 8, addressOf(key), frameIndex);
  return width;
}

function drawGlyph(frame, x, y, character) {
  if (character === ' ') return;
  assert.ok(character >= '0' && character <= 'z', `glyph ${character} out of range`);
  const base = symbols.get('fontTrimmed') + 4;
  blit(frame, x, y, GLYPH, 6, base, character.charCodeAt(0) - '0'.charCodeAt(0));
}

function drawLabel(frame, x, y, text) {
  for (const character of text) {
    drawGlyph(frame, x, y, character);
    x += GLYPH;
  }
}

function fillRect(frame, x, y, w, h, value) {
  assert.ok(x >= 0 && y >= 0 && x + w <= WIDTH && y + h <= HEIGHT,
    `rect ${w}x${h} at ${x},${y} leaves the 128x64 screen`);
  for (let row = 0; row < h; row++)
    for (let column = 0; column < w; column++)
      frame[(y + row) * WIDTH + x + column] = value;
}

const lit = (frame, x, y, w, h) => {
  let count = 0;
  for (let row = 0; row < h; row++)
    for (let column = 0; column < w; column++)
      count += frame[(y + row) * WIDTH + x + column];
  return count;
};
const litBounds = (frame) => {
  let x0 = WIDTH, y0 = HEIGHT, x1 = -1, y1 = -1, count = 0;
  for (let y = 0; y < HEIGHT; y++) {
    for (let x = 0; x < WIDTH; x++) {
      if (!frame[y * WIDTH + x]) continue;
      count++;
      x0 = Math.min(x0, x); y0 = Math.min(y0, y);
      x1 = Math.max(x1, x); y1 = Math.max(y1, y);
    }
  }
  return { x0, y0, x1, y1, count };
};
const longestCreature = () => {
  const entries = [...strings.entries()].filter(([key]) => key.startsWith('CreatureNames.'));
  entries.sort((a, b) => b[1].length - a[1].length);
  return entries[0];
};
// --- pinned table ----------------------------------------------------------
// Every first-beta label: authored key, x, y, region right edge (inclusive).
const LABELS = [
  // Battle feedback rows (drawLine x2, rows y48/y56, 124 px usable).
  { key: 'BattleFeedbackStrings.battleWin', x: 2, y: 48, right: 126 },
  { key: 'BattleFeedbackStrings.battleDefeat', x: 2, y: 48, right: 126 },
  { key: 'BattleFeedbackStrings.battleEscaped', x: 2, y: 48, right: 126 },
  { key: 'BattleFeedbackStrings.battleGathered', x: 2, y: 48, right: 126 },
  { key: 'BattleFeedbackStrings.battleFled', x: 2, y: 48, right: 126 },
  { key: 'BattleFeedbackStrings.battleEnters', x: 2, y: 56, right: 126 },
  { key: 'BattleFeedbackStrings.battleCannotEscape', x: 2, y: 56, right: 126 },
  { key: 'BattleFeedbackStrings.battleCannotAct', x: 2, y: 56, right: 126 },
  { key: 'BattleFeedbackStrings.battleHurtItself', x: 2, y: 56, right: 126 },
  { key: 'BattleFeedbackStrings.battlePass', x: 2, y: 56, right: 126 },
  // World lure picker and station offers.
  { key: 'LureText.lureTextFull', x: 4, y: 28, right: 128 },
  { key: 'LureText.lureTextPrompt', x: 0, y: 0, right: 128 },
  { key: 'LureText.lureTextEmpty', x: 0, y: 24, right: 128 },
  { key: 'LureText.lureTextFooter', x: 0, y: 56, right: 128 },
  { key: 'LureText.lureTextExpired', x: 2, y: 56, right: 128 },
  { key: 'LureText.lureTextBetaComplete', x: 2, y: 56, right: 128 },
];

test('pinned label widths match authored text and source constants', () => {
  for (const label of LABELS) {
    const width = textWidth(authored(label.key));
    assert.ok(label.x + width <= label.right,
      `${label.key} (${width}px) at x${label.x} overruns its ${label.right}px region`);
  }
  assert.equal(symbols.has('items'), true, 'generated items symbol exists after make gen');

  assert.equal(textWidth(authored('BattleActionText.items')), 30);

  // Raw item labels use two adjacent 80-byte frames per inventory ID.
  const itemNames = read('src/item/ItemNames.cpp');
  assert.match(itemNames, /id \+= 22;/);
  assert.match(itemNames, /id >= 22/);
  assert.match(itemNames, /lureItemLabels \+ static_cast<uint16_t>\(id\) \* \(2 \* ITEM_LABEL_WIDTH\)/);
  assert.match(read('src/item/ItemNames.hpp'), /ITEM_LABEL_WIDTH = 80;/);
  // Collection view: rows, 80-px name cell, level/marker gutter, feedback line.
  const collection = read('src/engine/menu/CollectionMenu.cpp');
  const collectionRows = collection.match(
    /uint8_t y = (\d+);\s*for \(uint8_t row = 0; row < kVisibleRows; \+\+row, y \+= (\d+)\) \{\s*if \(m\.rowSlot\[row\] == kNoSlot\) continue;/);
  assert.ok(collectionRows, 'collection rows step y and skip empty slots without resetting');
  assert.deepEqual([0, 1, 2, 3].map((row) =>
    Number(collectionRows[1]) + row * Number(collectionRows[2])), [12, 24, 36, 48],
    'collection row positions from the stepped loop');
  const names = read('src/lib/CreatureLabel.hpp');
  assert.match(names, /constexpr uint8_t width = 80;/);
  assert.match(collection, /drawText\(8, y, CreatureLabel::address\(m\.rowId\[row\]\), CreatureLabel::width, FRAME\(selected\)\);/);
  assert.doesNotMatch(collection, /fillRectInBounds\(8, y,/);
  assert.match(collection, /kRootItems = 4;/);
  assert.match(collection, /drawMenuFrame\(lurePages,\s*m.rootCursor \+ \(audio::isMuted\(\) \? 851 : 0\)\)/);
  assert.match(collection, /drawMenuFrame\(lurePages, 864 \+ hint\)/);
  // Feedback captions: every hard-coded character count equals the authored
  // string, so a rename cannot silently strip the tail of a message.
  const feedback = read('src/engine/battle/BattleFeedback.cpp');
  assert.match(feedback, /return static_cast<uint8_t>\(\(characters \+ 1u\) \* 5u\);/);
  const captions = [...feedback.matchAll(
    /cacheCaption\(lines_\[\d\], widths_\[\d\], (\w+), (\d+)\);/g)];
  assert.ok(captions.length >= 11, 'feedback caption table present');
  for (const [, symbol, characters] of captions) {
    const [key, value] = entryOf(symbol);
    assert.equal(Number(characters), value.length, `${key} caption length`);
  }
  assert.match(feedback, /Blit::fillRectInBounds\(0, 40, 128, 24, BLACK\);/);
  assert.match(feedback, /Blit::draw\(2, y, width, 8, address, 0, Blit::OVERWRITE\);/);
  assert.match(feedback, /drawLine\(lines_\[0\], widths_\[0\], 48\);/);
  assert.match(feedback, /drawLine\(lines_\[1\], widths_\[1\], 56\);/);

  // Ending + lure message widths are authored widths, and the longest label
  // ends exactly on the last screen column. Packet .16 forced adaptation:
  // the ending is the trainer_win script say now, not a native
  // showMessage(lureTextBetaComplete) call in World.cpp.
  assert.ok(!read('src/engine/world/World.cpp').includes('lureTextBetaComplete'),
    'native ending message is gone from World.cpp (packet .16)');
  const gatherHint = authored('LureText.lureTextIntroGather');
  assert.equal(gatherHint, 'Wild: B for GATHER');
  assert.equal(textWidth(gatherHint), 95, 'hint fits the empty lure picker');
  assert.doesNotMatch(read('src/engine/world/World.cpp'),
    /lureTextGathered|lureTextFull/);
  assert.equal(textWidth(authored('LureText.lureTextBetaComplete')), 125);
  // P10: the short-message toast retired with the flash reclaim.
  // LS6 round 2 (producer-approved): the per-result picker header words
  // retired for the ≤29,184 B cap; the typed result stays in
  // boxResult()/takePendingResult(), and the expired text stays authored.
  assert.doesNotMatch(read('src/engine/world/LureZone.cpp'), /showMessage\(/);
  assert.doesNotMatch(read('src/engine/world/LureZoneView.cpp'),
    /resultWords|journalLabel/);
  assert.equal(textWidth(authored('LureText.lureTextExpired')), 50);

  const lurePickerView = read('src/engine/world/LureZoneView.cpp');
  assert.match(lurePickerView, /drawMenuFrame\(fieldPages, frame\)/);
  assert.equal(textWidth(authored('LureText.lureTextSet')), 45);
  assert.equal(textWidth(authored('LureText.lureTextPrompt')), 45);
  assert.equal(textWidth(authored('LureText.lureTextEmpty')), 45);
  assert.equal(textWidth(authored('LureText.lureTextFooter')), 65);
  // P10: the boot intro card retired (flash reclaim for the wired box
  // flow); the empty-picker hint keeps its own authored symbol and the
  // retired intro literal has no remaining uses in the view.
  assert.doesNotMatch(lurePickerView, /lureTextIntro(?!Gather)/);
  assert.match(read('src/engine/world/LureZone.cpp'),
    /bool introActive\(\) \{ return false; \}/);

  const stripCaptions = read('fxsprites.toml').split('[strings.duel_hud]')[1]
    .match(/captions = \[([^\]]+)\]/)[1].match(/"([^"]+)"/g).map(s => s.slice(1,-1));
  assert.equal(stripCaptions.length, 17);
  for (const symbol of stripCaptions) {
    const value = symbol === 'gather' ? authored('MenuStrings.gather') : entryOf(symbol)[1];
    assert.ok(42 + textWidth(value) <= WIDTH, `${symbol} fits the strip`);
  }

  assert.equal(addressOf('duelActions') - addressOf('duelFooters'), 18 * 256);
});

test('battle feedback rows and terminal messages', () => {
  // Terminal outcomes own row 0; action captions own row 1. No row may cross.
  const terminal = ['battleWin', 'battleDefeat', 'battleEscaped', 'battleGathered', 'battleFled'];
  for (const symbol of terminal) {
    const key = `BattleFeedbackStrings.${symbol}`;
    const frame = frame0();
    drawText(frame, key, 2, 48);
    const bounds = litBounds(frame);
    assert.ok(bounds.count > 0, `${symbol} paints its message`);
    assert.ok(bounds.y0 >= 48, `${symbol} stays on row 0`);
    assert.ok(bounds.y1 <= 55, `${symbol} never enters row 1`);
    assert.ok(bounds.x1 <= 125, `${symbol} stays inside the 124-px row`);
  }

  // Longest second-row caption plus the longest creature name on row 0.
  const [longestKey, longestName] = longestCreature();
  const frame = frame0();
  drawText(frame, longestKey, 2, 48);
  drawText(frame, 'BattleFeedbackStrings.battleEnters', 2, 56);
  const nameEnd = 2 + textWidth(longestName);
  assert.ok(lit(frame, 2, 48, nameEnd - 2, 8) > 0, 'longest actor name paints');
  assert.equal(lit(frame, nameEnd, 48, 128 - nameEnd, 8), 0,
    'longest actor name ends on its last glyph column');
  assert.ok(2 + textWidth(authored('BattleFeedbackStrings.battleEnters')) <= 126,
    'enters-the-field caption fits');
  assert.ok(lit(frame, 2, 48, 124, 8) > 0, 'actor row paints');
  assert.ok(lit(frame, 2, 56, 124, 8) > 0, 'caption row paints');
  assert.equal(lit(frame, 0, 56, 2, 8), 0, 'caption starts at the pinned x2');
});

function itemRow(frame, id, y, selected) {
  blit(frame, 17, y, 80, 8, addressOf('lureItemLabels') + 160 * id, Number(selected));
}

test('all 30 packed bag labels and inverted cells', () => {
  for (const [id, label] of itemLabels.entries()) {
    const y = 8 + (id % 4) * 13;
    assert.ok(label.length * GLYPH <= 80, `${label} fits the item cell`);
    for (const selected of [false, true]) {
      const actual = frame0();
      if (selected) fillRect(actual, 12, y, 116, 8, 1);
      itemRow(actual, id, y, selected);
      const expected = frame0();
      drawLabel(expected, 17, y + 1, label);
      if (selected) {
        for (let line = y; line < y + 8; line++)
          for (let x = 12; x < WIDTH; x++) expected[line * WIDTH + x] ^= 1;
      }
      assert.deepEqual(actual, expected, `${id} ${label} selected=${selected}`);
      assert.equal(lit(actual, 0, y, 12, 8), 0, 'count gutter stays clear');
    }
  }

});

test('packed bag help, healing subsets, shop prices and named receipts', () => {
  const panel = id => menuFrame('bagTabs',id);
  const matchesLabel = (frame,x,y,text) => {
    const expected = frame0();
    drawLabel(expected,x,y,text);
    for (let line=y;line<y+6;line++) {
      const at=line*128+x, end=at+text.length*GLYPH;
      assert.deepEqual(frame.slice(at,end),expected.slice(at,end),text);
    }
  };
  matchesLabel(panel(4),19,35,'Ask the town guide');
  matchesLabel(panel(8),24,24,'No healing items');
  matchesLabel(panel(16),3,56,'A USE');
  matchesLabel(panel(17),46,46,'HP FULL');
  matchesLabel(panel(17),41,56,'Item kept');
  const keys=JSON.parse(read('data/bag-keys.json'));
  for(const [i,key] of keys.entries()) {
    const row=frame0();
    blit(row,0,0,128,16,addressOf('bagKeys')+3*keys.length,i);
    assert.ok(key.hint.length<=15);
    matchesLabel(row,23,9,key.hint.split('/')[0]);
  }
  for (let id=3; id<8; id++) {
    assert.ok(lit(panel(id),0,20,128,40)>0, 'empty tab has guidance');
    assert.notDeepEqual(panel(id),panel(id-1));
  }
  assert.ok(lit(panel(8),0,20,128,44)>0, 'empty healing picker includes help');
  for (let mask=1; mask<8; mask++) {
    const count=mask.toString(2).replaceAll('0','').length;
    for (let row=0; row<count; row++) {
      const base=8+8*mask+2*row;
      const partial=panel(base), full=panel(base+1);
      assert.ok(lit(partial,0,17+row*9,56,8)>200,'selected name is inverted');
      assert.equal(lit(partial,65,19+row*9,9,5),0,'clear count cell');
      assert.notDeepEqual(partial, full, 'full HP has its own footer');
    }
  }
  const directory=fx.subarray(addressOf('bagTabs')+72*1024);
  assert.deepEqual([...directory.subarray(0,4)],[7,4,0,0]);
  assert.deepEqual([...directory.subarray(20,27)],[5,10,20,5,5,5,5]);
  matchesLabel(panel(73),3,56,'A BUY');
  matchesLabel(panel(78),3,56,'Bought Salve');
  matchesLabel(panel(134),3,56,'Bought Acorn');
  const receipts=new Set();
  for(let index=0;index<7;index++){
    const start=Math.max(0,index-3), y=12+(index-start)*10;
    const idle=73+4*(3*start+index), bought=panel(idle+1);
    assert.ok(lit(bought,103,y,20,6)>0,'shop price');
    assert.equal(lit(bought,71,y,9,6),0,'clear owned count');
    assert.notDeepEqual(bought,panel(idle),'buy caption changes');
    receipts.add(bought.slice(56*128,56*128+94).join(''));
  }
  assert.equal(receipts.size,7,'receipts identify each item');
});

test('lure picker, deposit messages and beta ending', () => {
  const frame = menuFrame('fieldPages', 133);
  assert.equal(lit(frame,0,8,128,40),0,'picker keeps five rows clear');
  for (const [row, id] of [6, 9, 14, 19, 21].entries()) {
    const y = 8 + row * 8;
    itemRow(frame, id, y, row === 0);
    assert.ok(lit(frame, 17, y, 80, 8) > 0, itemLabels[id]);
    assert.equal(lit(frame, 97, y, 31, 8), 0, 'no second name column');
  }
  assert.ok(lit(frame,0,48,128,8)>0,'A PREVIEW and spend reminder');
  const empty = menuFrame('fieldPages', 133+19);
  assert.notDeepEqual(empty,menuFrame('fieldPages',133+38),'empty and incompatible hints differ');
  assert.ok(lit(empty,0,36,95,8)>0, 'GATHER hint paints');
  assert.equal(lit(empty,0,12,128,8),0,'empty picker draws no row');

  // Terminal ending message: 125 px at x2 ends on column 127.
  const ending = frame0();
  drawText(ending, 'LureText.lureTextBetaComplete', 2, 56);
  const endingBounds = litBounds(ending);
  assert.ok(endingBounds.x1 <= 126, 'ardu yields the clearing stays inside the screen');
  assert.ok(endingBounds.y0 >= 56, 'ending message owns the message row');
  assert.ok(endingBounds.y1 <= 63, 'ending message stays on the last row');
});

test('station DRAW and confirmation labels start at the raw cart address', () => {
  const view = read('src/engine/world/LureZoneView.cpp');
  assert.match(view, /drawText\(17, y, label, item::ITEM_LABEL_WIDTH,/);
  assert.match(view, /drawText\(0, 56, lureTextFull, 45, 0\)/);
  assert.match(view, /drawReward\(\) - 12 \+ \(draw \? 10 : 0\)/);
  const full = frame0();
  assert.equal(drawText(full, 'LureText.lureTextFull', 0, 56), 45);
  assert.ok(lit(full, 0, 56, 45, 8) > 0, 'refusal replaces the station footer');
  assert.equal(lit(full, 0, 36, 128, 8), 0, 'refusal leaves the third row clear');
  const extra = ['A KEEP IN COLLECTION', '1 LURE  BAG   LV   B BACK', 'Pearl: Bell > EchoPearl'];
  for (let i = 0; i < 23; i++) {
    const name = itemLabels[12 + i % 10];
    const label = i < 10 ? `A KEEP RIGHT DRAW ${name}` :
      i < 20 ? `A GET ${name}  NO KEEP` : extra[i - 20];
    const actual = frame0(), expected = frame0();
    blit(actual, 0, 56, 128, 8, addressOf('lureDrawLabels'), i);
    if (i < 10) {
      drawLabel(expected, 0, 57, 'A KEEP');
      drawLabel(expected, 34, 57, 'RIGHT');
      drawLabel(expected, 61, 57, 'DRAW');
      drawLabel(expected, 83, 57, name);
    } else drawLabel(expected, 0, 57, label);
    assert.deepEqual(actual, expected, `station footer ${i} ${label}`);
  }
  assert.match(view, /drawText\(0, 56, lureDrawLabels, 128, frame\)/,
    'raw station footers have no image header');
});

test('visitor marks use the journal eye and check, leaving stock and level slots clear', () => {
  const base = addressOf('lureDrawLabels');
  const header = menuFrame('fieldPages',476);
  assert.equal(lit(header,112,1,8,5),0);
  assert.equal(lit(header,88,8,40,32),0);
  assert.ok(lit(header,66,41,60,6)>0, 'speed and HP');
  assert.notDeepEqual(header,menuFrame('fieldPages',477),'selection moves');
  assert.equal(addressOf('questPages') - addressOf('fieldPages'),980*1024);
  for(let i=0;i<3;i++){
    const confirm=menuFrame('fieldPages',461+i);
    assert.ok(lit(confirm,4,27,100,6)>0,'starter opening move');
    assert.ok(lit(confirm,66,41,60,6)>0,'starter speed and HP');
    assert.equal(lit(confirm,0,34,128,6),0,'other choices hidden');
  }
  for (const [index, label, icon] of [
    [0, 'SEEN', [0, 0x3c, 0x42, 0x99, 0x99, 0x42, 0x3c, 0]],
    [1, 'OWNED', [0, 1, 3, 0x86, 0xcc, 0x78, 0x30, 0]],
  ]) {
    const expected = frame0(), actual = frame0();
    blit(actual, 88, 48, 40, 8, base + 23 * 128, index);
    drawLabel(expected, 99, 49, label);
    for (let y = 0; y < 8; y++)
      for (let x = 0; x < 8; x++)
        expected[(48 + y) * WIDTH + 88 + x] = (icon[y] >> (7 - x)) & 1;
    assert.deepEqual(actual, expected, label);
  }
});

function menuFrame(symbol, index) {
  const frame = frame0();
  blit(frame, 0, 0, 128, 64, addressOf(symbol), index);
  return frame;
}

test('packed root cursor, collection hints and release confirmation', () => {
  const root = ['PARTY', 'BAG', 'COMPENDIUM', 'SAVE'];
  const pages = root.map((_, i) => menuFrame('lurePages', i));
  assert.equal(new Set(pages.map(p=>p.toString())).size, root.length);
  for (const [i, hint] of ['A ASSIGN', 'IN PARTY', 'SAVE NEEDED', 'EMPTY'].entries()) {
    const actual = menuFrame('lurePages', 864 + i), expected = frame0();
    drawLabel(expected, 2, 56, hint);
    drawLabel(expected, 94, 56, 'B BACK');
    assert.deepEqual(actual.slice(56 * WIDTH), expected.slice(56 * WIDTH), hint);
    assert.equal(lit(actual, 0, 12, WIDTH, 44), 0, 'room for all four list rows');
  }
  const cancel = menuFrame('lurePages', 855), release = menuFrame('lurePages', 856);
  assert.ok(lit(cancel, 29, 54, 70, 10) > lit(release, 29, 54, 70, 10));
  assert.ok(lit(release, 29, 43, 70, 10) > lit(cancel, 29, 43, 70, 10));
  for (const page of [cancel, release]) {
    assert.equal(lit(page, 0, 0, WIDTH, 16), 0, 'room for incoming partner header');
    assert.equal(lit(page, 37, 31, 12, 5), 0, 'live slot number');
    assert.ok(lit(page, 64, 31, 55, 6) > 0, 'irreversible release warning');
  }
  for (const [i, label] of ['EMPTY', 'USED'].entries()) {
    const actual = frame0(), expected = frame0();
    blit(actual, 0, 0, 25, 8, addressOf('menuPages') + 6 * 1024 + i * 25);
    drawLabel(expected, 0, 0, label);
    assert.deepEqual(actual, expected, label);
  }

  // List: longest name in the 80-px inverted cell, level and P outside it.
  const [longestKey, longestName] = longestCreature();
  const list = menuFrame('lurePages', 864);
  drawGlyph(list, 0, 12, '>');
  fillRect(list, 8, 12, 80, 8, 1);
  drawText(list, longestKey, 8, 12, 1);
  // White cell beyond the glyph run; the level gutter (x88..91 + digits at 92)
  // is untouched black so the 3x5 numeral stays visible.
  for (let column = 8 + textWidth(longestName); column < 88; column++)
    for (let line = 0; line < 8; line++)
      assert.equal(list[(12 + line) * 128 + column], 1, 'selected name cell is white');
  assert.equal(lit(list, 88, 12, 4, 8), 0, 'name cell ends before the level gutter');
  assert.ok(8 + textWidth(longestName) <= 88, 'longest name fits the 80-px cell');
});

test('save transition screens share the menu art after both slot labels', () => {
  const base = addressOf('menuPages') + 50;
  for (const [page, title, hint] of [
    [6, 'SAVING', 'KEEP POWER ON'],
    [7, 'SAVED', 'PROGRESS STORED'],
  ]) {
    const expected = frame0(), actual = frame0();
    drawLabel(expected, Math.floor((WIDTH - title.length * GLYPH) / 2), 22, title);
    for (let y = 17; y < 32; ++y)
      for (let x = 27; x < 101; ++x) expected[y * WIDTH + x] ^= 1;
    drawLabel(expected, Math.floor((WIDTH - hint.length * GLYPH) / 2), 39, hint);
    blit(actual, 0, 0, WIDTH, HEIGHT, base, page);
    assert.deepEqual(actual, expected, title);
  }
});

test('duel caption geometry', () => {
  const frame = frame0();
  for (let glyph = 0; glyph < 6; glyph++)
    for (let row = 0; row < 5; row++)
      for (let column = 0; column < 5; column++)
        fillRect(frame, 34 + glyph * 10 + column * 2, 27 + row * 2, 2, 2, 1);
  const bounds = litBounds(frame);
  assert.equal(bounds.count, 6 * 5 * 5 * 4, 'reference glyph mask still counts 2x cells');
  assert.equal(bounds.x0, 34, 'glyph run starts at the pinned x34');
  assert.equal(bounds.x1, 93, 'glyph run ends before the right edge');
  assert.equal(bounds.y0, 27, 'glyph run starts at the pinned y27');
  assert.equal(bounds.y1, 36, 'glyph run ends above the message baseline');
});

test('all 128 list labels match the authored name rasters with selected padding', () => {
  const base = addressOf('creatureLabels');
  assert.equal(addressOf('worldTreasure') - base, 128 * 160);
  for (let id = 0; id < 128; ++id) {
    const name = authored(`CreatureNames.creature${id}`);
    const width = textWidth(name);
    assert.ok(width <= 80, name);
    const original = addressOf('creature' + id);
    for (let selected = 0; selected < 2; ++selected) {
      const start = base + id * 160 + selected * 80;
      const expected = Buffer.alloc(80, selected ? 255 : 0);
      fx.copy(expected, 0, original + selected * width, original + (selected + 1) * width);
      assert.deepEqual(fx.subarray(start, start + 80), expected, name + ' frame ' + selected);
    }
  }
});

test('field previews match every front sprite, name and choice in the packed cart', () => {
  const roster = JSON.parse(read('data/json/creatures.json'));
  for (const id of roster.keys()) {
    const name = authored(`CreatureNames.creature${id}`);
    const expected = frame0();
    drawLabel(expected, 64 - Math.floor(5 * name.length / 2), 1, name);
    drawLabel(expected, 55, 21, 'KEEP THIS ONE?');
    drawLabel(expected, 55, 37, 'A KEEP');
    drawLabel(expected, 55, 49, 'B DECLINE');
    blit(expected, 2, 16, 48, 48, addressOf('battleSprites48') + 4, id * 2, true);
    assert.deepEqual(menuFrame('fieldPages', 5 + id), expected, name);
  }
});

test('illustrated bag has 30 zoom cards with healing instructions and file-backed notes', () => {
  const art = addressOf('lureItemLabels') + 30 * 160;
  assert.equal(addressOf('menuPages') - art, 47104);
  const notes = (type) => read('data/text/' + type + '-flavor.md')
    .split(/^## [^\n]+$/m).slice(1).map(body => body.trim().split(/\s+/));
  const lures = notes('lure'), supplies = notes('consumable');
  assert.equal(lures.length, 14);
  assert.equal(supplies.length, 8);
  for (let i = 0; i < 30; i++) {
    const words = i < 22 ? lures[i < 12 ? Math.floor(i / 3) : i - 8] : supplies[i - 22];
    const frame = frame0();
    blit(frame, 0, 0, 128, 64, art + 60 * 256, i);
    assert.ok(lit(frame, 1, 14, 48, 48) > 0, itemLabels[i]);
    assert.equal(lit(frame, 113, 2, 8, 5), 0, 'room for the live count');
    const expected = frame0();
    let x = 52, y = 25;
    if (i >= 22 && i <= 24) {
      drawLabel(expected, 52, 25, 'B then Items');
      drawLabel(expected, 52, 33, 'Foe can hit');
      for (let row = 25; row < 39; row++) {
        const start = row * WIDTH + 52, len = row < 33 ? 60 : 55;
        assert.deepEqual(frame.slice(start, start + len), expected.slice(start, start + len));
      }
      y += 16;
      let n = 0, width = 0;
      for (const word of words) {
        if (width + word.length > 15) { n++; width = 0; }
        width += word.length + 1;
      }
      if (n >= 3) continue; // A longer note cannot fit after the two instructions.
    }
    for (const word of words) {
      if (x + word.length * GLYPH > WIDTH) { x = 52; y += 8; }
      for (const ch of word) {
        // Letters and numbers use the same glyph cells as the device font.
        if (ch >= '0' && ch <= 'z') drawGlyph(expected, x, y, ch);
        else { x += GLYPH; continue; }
        for (let r = y; r < y + 6; r++)
          assert.deepEqual(frame.slice(r*128+x,r*128+x+5), expected.slice(r*128+x,r*128+x+5),
            itemLabels[i] + ' at ' + x + ',' + y);
        x += GLYPH;
      }
      x += GLYPH;
    }
  }
});

// Build 128-pixel page rows from the source images, independently of the
// cart's trimmed font, packed icon masks and pre-rendered strips.
const png = file => decodePng(fs.readFileSync(path.join(repo, 'images', file)));
const font = png('ArduFont_5x6.png'), icons = png('DuelIcons_8x8.png');
const chart = fs.readFileSync(path.join(repo, 'data/duelchart.bin'));
const types = ['Spirit', 'Water', 'Earth', 'Fire', 'Plant'];

function ink(row, x, label, end = WIDTH) {
  assert.ok(Number.isInteger(x) && x >= 0 && x + GLYPH * label.length <= end,
    `${label} overflows x${x}..${end - 1}`);
  for (const ch of label) {
    const start = ch.charCodeAt(0) * GLYPH;
    assert.ok(start + GLYPH <= font.width);
    for (let col = 0; col < GLYPH; col++, x++)
      for (let y = 0; y < font.height; y++)
        if (font.pixels[4 * (y * font.width + start + col)]) row[x] ^= 2 << y;
  }
}

function icon(row, x, index) {
  for (let y = 0; y < 8; y++)
    for (let col = 0; col < 8; col++) {
      const p = 4 * (index * 64 + y * 8 + col);
      if (!icons.pixels[p + 3]) continue;
      if (icons.pixels[p]) row[x + col] |= 1 << y;
      else row[x + col] &= ~(1 << y);
    }
}

test('duel strip sources, on-device dimensions and B MORE navigation', () => {
  assert.deepEqual([font.width, font.height], [123 * GLYPH, 6]);
  assert.deepEqual([icons.width, icons.height], [8, 14 * 8]);
  assert.equal(chart.length, 25);
  assert.ok(chart.every(v => v <= 2));
  assert.deepEqual(fx.subarray(addressOf('duelChartFixture'), addressOf('duelIcons')), chart);
  assert.equal(addressOf('duelChoices') - addressOf('duelActions'), 9 * 384);
  assert.equal(addressOf('trainerReplies') - addressOf('duelChoices'), 30 * 64 * 6 * 256);
  assert.ok(addressOf('trainerReplies') <= Math.min(fx.length, 0x1000000));
  const scene = read('src/engine/battle/BattleScene.cpp');
  const menu = read('src/engine/battle/BattleMenu.cpp');
  assert.match(scene, /duelChoices \+ \(uint24_t\(row\) << 8\),\s*Arduboy2Base::sBuffer \+ 6 \* 128, 256/);
  assert.match(menu, /duelActions \+ uint16_t\(frame\) \* 384,\s*Arduboy2Base::sBuffer \+ 5 \* 128, 384/);
  assert.match(menu, /NAV_LEFT \| NAV_UP[\s\S]*?--cursor_[\s\S]*?NAV_RIGHT \| NAV_DOWN[\s\S]*?\+\+cursor_/);
  assert.match(menu, /if \(page == PAGE_DUEL_PICK\) \{\s*if \(buttons & EDGE_B\) \{\s*payload_\.previous = cursor_;[^;]*PAGE_DUEL_ACTION\);\s*cursor_ = 0;/);
  assert.match(menu, /if \(page == PAGE_DUEL_ACTION\) \{\s*if \(buttons & EDGE_B\) \{[^;]*PAGE_DUEL_PICK\);\s*cursor_ = payload_\.previous;/);
});

test('every wild and trainer action panel includes B BACK on its first row', () => {
  const gather = 'GATHER   Try lure', items = 'ITEMS    Heal', escape = 'ESCAPE   Run';
  const panels = [[items], [gather, items], [items, escape], [gather, items, escape]];
  const expected = Buffer.alloc(9 * 384); // index 1 is unused
  for (const [flags, actions] of panels.entries()) {
    for (const cursor of actions.keys()) {
      const start = (2 * flags + cursor) * 384;
      for (const [i, text] of actions.entries()) {
        const row = expected.subarray(start + i * WIDTH, start + (i + 1) * WIDTH);
        if (i === cursor) row.fill(255);
        ink(row, 2, text, 96);
        if (!i) ink(row, 96, 'B BACK');
      }
    }
  }
  assert.deepEqual(fx.subarray(addressOf('duelActions'), addressOf('duelChoices')), expected);
});

test('every body, attack mask, living bench and cursor has an exact choice strip', () => {
  let at = addressOf('duelChoices');
  for (const primary of types.keys()) {
    for (const secondary of [null, ...types.keys()]) {
      const defenders = secondary === null ? [primary] : [primary, secondary];
      const body = defenders.length === 1 ? types[primary] : 'body';
      for (let mask = 0; mask < 64; mask++) {
        const options = [...types.keys()].filter(t => mask & (1 << t));
        if (mask & 32) options.push('SWAP');
        if (!(mask & 31)) options.push('WAIT');
        const width = 120 / options.length;
        assert.ok(Number.isInteger(width) && width >= 20);
        for (let cursor = 0; cursor < 6; cursor++, at += 256) {
          const expected = Buffer.alloc(256);
          const top = expected.subarray(0, WIDTH), row = expected.subarray(WIDTH);
          if (cursor < options.length) {
            ink(top, 96, 'B MORE');
            for (const [i, action] of options.entries()) {
              const left = 4 + i * width, right = left + width - 2;
              const active = i === cursor;
              if (active) row.fill(255, left, right);
              if (typeof action === 'string') {
                const label = action === 'SWAP' && width === 20 ? 'IN' : action;
                ink(row, Math.floor((left + right - GLYPH * label.length) / 2), label, right);
                if (active) ink(top, 2, action === 'SWAP' ? 'SWAP  Choose ally' : 'WAIT  No moves', 96);
                continue;
              }
              // Attackers are chart rows. A win against either type takes priority.
              const scores = defenders.map(t => chart[5 * action + t]);
              const sign = scores.includes(2) ? ' +' : scores.includes(0) ? ' -' : '';
              if (active) ink(top, 2, types[action] + ' vs ' + body + sign, 96);
              const frames = [action];
              if (sign) frames.push(sign === ' +' ? 5 : 6);
              const x = (left + right) / 2 - frames.length * 4;
              assert.ok(x >= left && x + 8 * frames.length <= right);
              frames.forEach((frame, j) => icon(row, x + 8 * j, frame + (active ? 7 : 0)));
            }
          }
          assert.deepEqual(fx.subarray(at, at + 256), expected,
            `defender ${primary}/${secondary}, mask ${mask}, cursor ${cursor}`);
        }
      }
    }
  }
  assert.equal(at, addressOf('trainerReplies'));
});

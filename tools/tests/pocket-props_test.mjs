// Permanent source-art check for the first-beta pocket props (jp8.11.33).
// The native packer derives 1bpp + the 4-byte header from this opaque 2-colour PNG.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {decodePng} from '../creature-sprite-export.mjs';

const SOURCE = 'images/pocketProps_16x16.png';
const CELL = 16;
const image = decodePng(fs.readFileSync(SOURCE));
const frames = image.width / CELL;

function value(frame, x, y) {
  const i = ((y * image.width) + frame * CELL + x) * 4;
  return image.pixels[i];
}

function ink(frame, y0 = 0, y1 = CELL) {
  let total = 0;
  for (let y = y0; y < y1; y++) for (let x = 0; x < CELL; x++) if (value(frame, x, y) === 0) total++;
  return total;
}

function inkBounds(frame) {
  let minX = CELL, maxX = -1, minY = CELL, maxY = -1;
  for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) {
    if (value(frame, x, y) !== 0) continue;
    if (x < minX) minX = x;
    if (x > maxX) maxX = x;
    if (y < minY) minY = y;
    if (y > maxY) maxY = y;
  }
  return {minX, maxX, minY, maxY};
}

// Frozen frame order: 0..3 plant stages, 4 lure box / station empty state,
// 5 visible lure, 6 tracks, 7 peeking visitor, 8 reveal cue, 9 joining cue.
// Existing frames 0..4 keep their order and pixels (LS4 station four-frame base 4).
test('pocket props source is the frozen 160x16 ten-frame strip', () => {
  assert.deepEqual([image.width, image.height], [160, 16]);
  assert.equal(frames, 10);
});

test('every pixel is opaque and strictly black or white', () => {
  for (let i = 0; i < image.pixels.length; i += 4) {
    const [r, g, b, a] = image.pixels.subarray(i, i + 4);
    assert.equal(a, 255, `alpha at pixel ${i / 4}`);
    assert.equal(r, g, b, `gray pixel ${i / 4}`);
    assert.ok(r === 0 || r === 255, `non-binary pixel ${i / 4} = ${r}`);
  }
});

test('plot stages 0..3 are distinct and accumulate ink in growth order', () => {
  const counts = [0, 1, 2, 3].map(f => ink(f));
  for (let f = 1; f < 4; f++) {
    assert.ok(counts[f] > counts[f - 1], `frame ${f} ink ${counts[f]} must exceed frame ${f - 1} ink ${counts[f - 1]}`);
  }
  for (let a = 0; a < 4; a++) for (let b = a + 1; b < 4; b++) {
    let differing = 0;
    for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(a, x, y) !== value(b, x, y)) differing++;
    assert.ok(differing >= 8, `frames ${a} and ${b} differ in only ${differing} pixels`);
  }
});

test('stage 0 is an empty plot and stage 3 carries harvest heads', () => {
  // The tilled bed starts at row 8; stage 0 has nothing above it.
  assert.equal(ink(0, 0, 8), 0, 'empty plot must not draw growth above the bed');
  // Ripe heads occupy the top of the mature frame; the growing frame has none there.
  assert.ok(ink(3, 0, 4) >= 12, 'mature crop needs headed growth in its top rows');
  assert.equal(ink(2, 0, 2), 0, 'growing crop must not already show ripe heads');
  const stage3 = inkBounds(3);
  assert.ok(stage3.minY <= 2, 'mature crop should reach its top rows');
});

test('lure box frame 4 is distinct from every plot stage', () => {
  for (let f = 0; f < 4; f++) {
    let differing = 0;
    for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(f, x, y) !== value(4, x, y)) differing++;
    assert.ok(differing >= 32, `box differs from frame ${f} in only ${differing} pixels`);
  }
  // A lidded box is taller than the low plot bed and carries no stalk heads.
  assert.ok(inkBounds(4).minY <= 6, 'box lid should start above the plot bed row');
  assert.equal(ink(4, 0, 5), 0, 'box frame has no stalk growth');
  assert.ok(ink(4) >= 30, 'box reads as a filled container, not a sparse outline');
});

test('station frames 4..7 keep the frame-4 box body and differ only in the 5 state rows above it', () => {
  for (let f = 5; f <= 7; f++) {
    for (let y = 5; y < CELL; y++) for (let x = 0; x < CELL; x++) {
      assert.equal(value(f, x, y), value(4, x, y), `frame ${f} changed box pixel (${x},${y})`);
    }
  }
  for (let f = 5; f <= 7; f++) {
    let differing = 0;
    for (let y = 0; y < 5; y++) for (let x = 0; x < CELL; x++) if (value(f, x, y) !== value(4, x, y)) differing++;
    assert.ok(differing >= 12, `station frame ${f} differs from empty in only ${differing} pixels`);
    assert.ok(ink(f, 0, 5) >= 8, `station frame ${f} needs a readable state cue above the box`);
  }
  for (let a = 4; a <= 7; a++) for (let b = a + 1; b <= 7; b++) {
    let differing = 0;
    for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(a, x, y) !== value(b, x, y)) differing++;
    assert.ok(differing >= 12, `station frames ${a} and ${b} differ in only ${differing} pixels`);
  }
  // Peeking visitor carries white 2x2 eye holes inside the dark head.
  let whiteEyes = 0;
  for (let y = 3; y <= 4; y++) for (let x = 5; x <= 10; x++) if (value(7, x, y) === 255) whiteEyes++;
  assert.equal(whiteEyes, 8, 'visitor frame needs two 2x2 white eyes');
});

test('cue frames 8..9 are distinct white-on-black 16x16 marks', () => {
  const white = (f) => {
    let total = 0;
    for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(f, x, y) === 255) total++;
    return total;
  };
  for (const f of [8, 9]) {
    assert.equal(value(f, 0, 0), 0, `cue frame ${f} has a black background corner`);
    assert.ok(white(f) >= 60 && white(f) <= 180, `cue frame ${f} white ink ${white(f)}`);
  }
  for (let f = 0; f <= 7; f++) {
    let differing = 0;
    for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(f, x, y) !== value(8, x, y)) differing++;
    assert.ok(differing >= 64, `reveal cue differs from frame ${f} in only ${differing} pixels`);
  }
  let cueDiff = 0;
  for (let y = 0; y < CELL; y++) for (let x = 0; x < CELL; x++) if (value(8, x, y) !== value(9, x, y)) cueDiff++;
  assert.ok(cueDiff >= 32, `reveal and joining cues differ in only ${cueDiff} pixels`);
});

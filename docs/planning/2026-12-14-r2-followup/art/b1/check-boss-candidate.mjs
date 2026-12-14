#!/usr/bin/env node
// Repeatable host-only asset check for the ygud.2 B1 boss-trainer candidate.
// Uses the repository PNG decoder (tools/creature-sprite-export.mjs); never writes.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { decodePng } from '../../../../../tools/creature-sprite-export.mjs';
import { authorSheet, enlarge, renderLineup, renderRouteBoss } from './render-candidate.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../../../..');
const HERE = path.dirname(fileURLToPath(import.meta.url));
const GUIDE_SHA256 = 'c89893b53595c12166b9fbb911c3463fd357b869e18e285b1cc9a6481156fb43';
const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex');
const read = (file) => fs.readFileSync(path.join(HERE, file));

// Production inputs remain untouched and one-frame.
const productionBytes = fs.readFileSync(path.join(ROOT, 'images/npc_16x16.png'));
assert.equal(sha256(productionBytes), GUIDE_SHA256, 'production npc_16x16.png changed');
const production = decodePng(productionBytes);
assert.deepEqual([production.width, production.height], [16, 16], 'production guide must remain one 16x16 frame');

// Candidate sheet dimensions and binary palette/mask.
const candidateBytes = read('npc_16x16.png');
const candidate = decodePng(candidateBytes);
assert.deepEqual([candidate.width, candidate.height], [32, 16], 'candidate sheet must be 32x16');
let partialAlpha = 0, grays = 0, opaque = 0, transparent = 0;
for (let i = 0; i < candidate.pixels.length; i += 4) {
  const [r, g, b, a] = candidate.pixels.subarray(i, i + 4);
  if (a !== 0 && a !== 255) partialAlpha += 1;
  if (r !== g || g !== b || (r !== 0 && r !== 255)) grays += 1;
  if (a === 255) opaque += 1;
  else if (a === 0) transparent += 1;
}
assert.equal(partialAlpha, 0, 'partial alpha introduced');
assert.equal(grays, 0, 'intermediate gray introduced');
assert.ok(opaque > 0 && transparent > 0, 'candidate must carry opaque and transparent pixels');

function frameStats(sheet, frame, width = 16, height = 16) {
  const cols = sheet.width / width;
  const ox = (frame % cols) * width, oy = Math.floor(frame / cols) * height;
  let opaqueCount = 0, transparentCount = 0, white = 0, black = 0;
  for (let y = 0; y < height; y += 1) for (let x = 0; x < width; x += 1) {
    const i = ((oy + y) * sheet.width + ox + x) * 4;
    const [r, g, b, a] = sheet.pixels.subarray(i, i + 4);
    assert.ok((a === 0 || a === 255) && r === g && g === b && (r === 0 || r === 255), `non-binary pixel frame ${frame} at (${x},${y})`);
    if (a === 255) { opaqueCount += 1; if (r === 255) white += 1; else black += 1; }
    else { transparentCount += 1; assert.equal(r | g | b, 0, `transparent pixel has ink frame ${frame} at (${x},${y})`); }
  }
  assert.ok(opaqueCount > 0 && transparentCount > 0, `frame ${frame} needs opaque and transparent pixels`);
  return { opaque: opaqueCount, transparent: transparentCount, white, black };
}

const guide = frameStats(candidate, 0);
const boss = frameStats(candidate, 1);
assert.ok(guide.white > 0 && guide.black > 0, 'guide frame keeps black and white pixels');
assert.ok(boss.white > 0 && boss.black > 0, 'boss frame is binary black/white');

// Frame 0 matches the production guide byte-for-byte after RGBA decode.
const frame0 = new Uint8Array(16 * 16 * 4);
for (let y = 0; y < 16; y += 1) frame0.set(candidate.pixels.subarray((y * 32) * 4, (y * 32 + 16) * 4), y * 16 * 4);
assert.deepEqual(Buffer.from(frame0), Buffer.from(production.pixels), 'guide frame differs from production');
// Frame 1 is a distinct sprite.
const frame1 = new Uint8Array(16 * 16 * 4);
for (let y = 0; y < 16; y += 1) frame1.set(candidate.pixels.subarray((y * 32 + 16) * 4, (y * 32 + 32) * 4), y * 16 * 4);
assert.notDeepEqual(Buffer.from(frame1), Buffer.from(production.pixels), 'boss frame must differ from guide');

// Candidate artifact is reproducible from the saved source grid.
assert.deepEqual(candidate.pixels, authorSheet().pixels, 'candidate PNG differs from boss-trainer.source.txt + guide');
const bossPng = decodePng(read('boss_16x16.png'));
assert.deepEqual([bossPng.width, bossPng.height], [16, 16], 'boss frame dimensions');
assert.deepEqual(Buffer.from(bossPng.pixels), Buffer.from(frame1), 'boss_16x16.png must equal frame 1');

// Review views are the decoded candidate over the actual route viewport.
const routeView = decodePng(read('route-boss.png'));
assert.deepEqual([routeView.width, routeView.height], [128, 64], 'route-boss.png dimensions');
assert.deepEqual(routeView.pixels, renderRouteBoss({ sheet: candidate, bossFrame: 1, drawBoss: true }).pixels, 'route-boss.png mismatch');
for (const [file, factor] of [['route-boss-x4.png', 4], ['route-boss-x8.png', 8]]) {
  const view = decodePng(read(file));
  assert.deepEqual([view.width, view.height], [128 * factor, 64 * factor], `${file} dimensions`);
  assert.deepEqual(view.pixels, enlarge(routeView, factor).pixels, `${file} must be nearest-neighbor unfiltered`);
}
const terrainOnly = decodePng(read('route-boss-terrain-only.png'));
assert.deepEqual([terrainOnly.width, terrainOnly.height], [128, 64], 'terrain-only dimensions');
assert.deepEqual(terrainOnly.pixels, renderRouteBoss({ sheet: candidate, bossFrame: 1, drawBoss: false }).pixels, 'terrain-only mismatch');
const terrainX4 = decodePng(read('route-boss-terrain-only-x4.png'));
assert.deepEqual(terrainX4.pixels, enlarge(terrainOnly, 4).pixels, 'terrain-only x4 mismatch');
const lineup = decodePng(read('lineup.png'));
assert.deepEqual([lineup.width, lineup.height], [64, 16], 'lineup dimensions');
assert.deepEqual(lineup.pixels, renderLineup(candidate).pixels, 'lineup mismatch');
const lineupX8 = decodePng(read('lineup-x8.png'));
assert.deepEqual(lineupX8.pixels, enlarge(lineup, 8).pixels, 'lineup x8 mismatch');
const sheetX8 = decodePng(read('npc_16x16-x8.png'));
assert.deepEqual([sheetX8.width, sheetX8.height], [256, 128], 'sheet x8 dimensions');
assert.deepEqual(sheetX8.pixels, enlarge(candidate, 8).pixels, 'sheet x8 mismatch');

const report = {
  candidate: { file: 'npc_16x16.png', width: candidate.width, height: candidate.height, sha256: sha256(candidateBytes) },
  frames: {
    frame0Guide: { ...guide, matchesProductionRGBA: true },
    frame1Boss: { ...boss, distinctFromGuide: true },
  },
  palette: { partialAlpha, intermediateGrays: grays },
  source: 'boss-trainer.source.txt',
  productionGuide: { file: 'images/npc_16x16.png', width: production.width, height: production.height, sha256: sha256(productionBytes), unchanged: true },
  views: Object.fromEntries(['route-boss.png', 'route-boss-x4.png', 'route-boss-x8.png', 'route-boss-terrain-only.png', 'route-boss-terrain-only-x4.png', 'lineup.png', 'lineup-x8.png', 'npc_16x16-x8.png', 'boss_16x16.png'].map((file) => [file, sha256(read(file))])),
};
console.log('PASS: ygud.2 B1 boss trainer candidate asset check');
console.log(JSON.stringify(report, null, 2));

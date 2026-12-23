#!/usr/bin/env node
// Export the native front/back pairs; packing remains make gen.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodePng, encodePng, validateSprite } from './creature-sprite-export.mjs';

// Each native board holds eight species, two per row, front then back.
// Copy exact pixels, including the hand-tuned detail and transparency.
function tileAt(board, x, y) {
  const pixels = new Uint8Array(48 * 48 * 4);
  for (let row = 0; row < 48; row++) {
    const start = ((y + row) * board.width + x) * 4;
    pixels.set(board.pixels.subarray(start, start + 48 * 4), row * 48 * 4);
  }
  return { width: 48, height: 48, pixels };
}

function paste(to, from, x, y, scale = 1) {
  for (let yy = 0; yy < from.height * scale; yy++) for (let xx = 0; xx < from.width * scale; xx++) {
    const src = (Math.floor(yy / scale) * from.width + Math.floor(xx / scale)) * 4;
    to.pixels.set(from.pixels.subarray(src, src + 4), ((y + yy) * to.width + x + xx) * 4);
  }
}

export function exportBattle48() {
  const creatures = JSON.parse(fs.readFileSync('data/json/creatures.json'));
  const orientations = JSON.parse(fs.readFileSync('data/json/battle_sprite_orientation.json')).fronts;
  if (Object.keys(orientations).length !== creatures.length) throw Error('Orientation roster must cover every creature');
  const root = 'docs/assets/battle-sprites48';
  fs.mkdirSync(`${root}/48x48`, { recursive: true });
  const sheet = { width: 96, height: 48 * creatures.length, pixels: new Uint8Array(96 * 48 * creatures.length * 4) };
  const manifest = { size: 48, method: 'native 48px pairs, oriented for battle without resampling', sprites: [] };
  for (let group = 0; group < creatures.length / 8; group++) {
    const contact = { width: 192, height: 192, pixels: new Uint8Array(192 * 192 * 4) };
    const source = `docs/assets/creature-roster/native48/pair-${group + 1}.png`;
    const board = decodePng(fs.readFileSync(source));
    if (board.width !== 192 || board.height !== 192) throw Error(`Expected a 192×192 board in ${source}`);
    for (let offset = 0; offset < 8; offset++) {
      const creature = creatures[group * 8 + offset];
      for (let view = 0; view < 2; view++) {
        const pose = view ? 'back' : 'front';
        const name = `${creature.id}-${creature.name.toLowerCase()}-${pose}_48x48.png`;
        const slot = offset * 2 + view;
        const x = (slot % 4) * 48, y = Math.floor(slot / 4) * 48;
        let sprite = tileAt(board, x, y);
        const sourceFacing = orientations[creature.name];
        if (!['left', 'right', 'front'].includes(sourceFacing)) throw Error(`Missing orientation for ${creature.name}`);
        const mirrored = !view && sourceFacing === 'left';
        if (mirrored) sprite = mirrorHorizontal(sprite);
        const stats = validateSprite(sprite, 48);
        fs.writeFileSync(`${root}/48x48/${name}`, encodePng(sprite));
        paste(sheet, sprite, view * 48, creature.id * 48);
        paste(contact, sprite, x, y);
        manifest.sprites.push({
          id: creature.id, name: creature.name, view: pose, file: `48x48/${name}`, source,
          ...(view ? {} : { sourceFacing, facing: sourceFacing === 'front' ? 'front' : 'right' }),
          mirrored, sourceCell: { x, y, width: 48, height: 48 }, ...stats
        });
      }
    }
    fs.writeFileSync(`${root}/contact-${group + 1}.png`, encodePng(contact));
    const preview = { width: 768, height: 768, pixels: new Uint8Array(768 * 768 * 4) };
    paste(preview, contact, 0, 0, 4);
    fs.writeFileSync(`${root}/contact-${group + 1}-4x.png`, encodePng(preview));
  }
  fs.writeFileSync(`${root}/manifest.json`, JSON.stringify(manifest, null, 2) + '\n');
  fs.writeFileSync('images/Battlecreatures_48x48.png', encodePng(sheet));
  // Four native 128x16 option-menu frames, using the established 5x6 glyphs.
  const font = decodePng(fs.readFileSync('images/ArduFontTrimmed_5x6.png'));
  const menu = { width: 128, height: 64, pixels: new Uint8Array(128 * 64 * 4).fill(255) };
  const labels = ['move', 'gather', 'change', 'escape'];
  for (let frame = 0; frame < 4; frame++) for (let slot = 0; slot < 4; slot++) {
    const x = (slot % 2) * 64, y = frame * 16 + Math.floor(slot / 2) * 8;
    if (slot === frame) for (let yy = 0; yy < 8; yy++) for (let xx = 0; xx < 64; xx++) menu.pixels.set([0, 0, 0, 255], ((y + yy) * 128 + x + xx) * 4);
    for (let letter = 0; letter < labels[slot].length; letter++) for (let yy = 0; yy < 6; yy++) for (let xx = 0; xx < 5; xx++) {
      const src = (yy * font.width + (labels[slot].charCodeAt(letter) - 48) * 5 + xx) * 4;
      if (font.pixels[src] < 128) continue;
      const value = slot === frame ? 255 : 0;
      menu.pixels.set([value, value, value, 255], ((y + 1 + yy) * 128 + x + 5 + letter * 6 + xx) * 4);
    }
  }
  fs.writeFileSync('images/Battleoptions48_128x16.png', encodePng(menu));
  console.log('PASS: 256 validated native48 views, paired 96x6144 source and compact menu exported');
  return manifest;
}

export function mirrorHorizontal(sprite) {
  const pixels = new Uint8Array(sprite.pixels.length);
  for (let y = 0; y < sprite.height; y++) for (let x = 0; x < sprite.width; x++) {
    const source = (y * sprite.width + sprite.width - 1 - x) * 4;
    pixels.set(sprite.pixels.subarray(source, source + 4), (y * sprite.width + x) * 4);
  }
  return { ...sprite, pixels };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) exportBattle48();

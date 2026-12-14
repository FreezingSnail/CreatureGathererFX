// Review-only candidate renderer. Does not modify shipping images.
// Composes actual shipping tiles + draw.h overlays at native 128x64 and
// unfiltered nearest-neighbor enlargements. Blit::PLUSMASK clears transparent
// pixels (alpha < 128) and writes both black (0) and white (255) opaque pixels.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodePng, encodePng } from '../../../../../tools/creature-sprite-export.mjs';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../../../..');
const HERE = path.dirname(fileURLToPath(import.meta.url));

export function blitFrame(dst, dx, dy, src, sx0, sy0, w, h, plusMask = false) {
  for (let y = 0; y < h; y += 1) {
    for (let x = 0; x < w; x += 1) {
      const tx = dx + x, ty = dy + y;
      if (tx < 0 || ty < 0 || tx >= dst.width || ty >= dst.height) continue;
      const si = ((sy0 + y) * src.width + sx0 + x) * 4;
      if (plusMask && src.pixels[si + 3] < 128) continue;
      const di = (ty * dst.width + tx) * 4;
      const v = src.pixels[si] < 128 ? 0 : 255;
      dst.pixels[di] = dst.pixels[di + 1] = dst.pixels[di + 2] = v;
      dst.pixels[di + 3] = 255;
    }
  }
}

export function frameView(dst, sheet, frame, dx, dy) {
  const col = frame % (sheet.width / 16), row = Math.floor(frame / (sheet.width / 16));
  blitFrame(dst, dx, dy, sheet, col * 16, row * 16, 16, 16, true);
}

export function enlarge(im, factor) {
  const out = { width: im.width * factor, height: im.height * factor, pixels: new Uint8Array(im.width * im.height * factor * factor * 4) };
  for (let y = 0; y < out.height; y += 1) {
    for (let x = 0; x < out.width; x += 1) {
      const si = (Math.floor(y / factor) * im.width + Math.floor(x / factor)) * 4;
      out.pixels.set(im.pixels.subarray(si, si + 4), (y * out.width + x) * 4);
    }
  }
  return out;
}

export function renderRouteBoss({ sheet, bossFrame = 1, drawBoss = true }) {
  const tiles = decodePng(fs.readFileSync(path.join(ROOT, 'images/tiles.png')));
  const map = JSON.parse(fs.readFileSync(path.join(ROOT, 'maps/world_map.json'), 'utf8'));
  const pocket = decodePng(fs.readFileSync(path.join(ROOT, 'images/pocketProps_16x16.png')));
  const player = decodePng(fs.readFileSync(path.join(ROOT, 'images/Playerchibi_16x16.png')));
  const dst = { width: 128, height: 64, pixels: new Uint8Array(128 * 64 * 4) };
  // OLED buffer starts cleared to black (FX::display(CLEAR_BUFFER)); void cells stay black.
  for (let i = 0; i < dst.pixels.length; i += 4) dst.pixels[i + 3] = 255;
  const px = 20, py = 9; // west approach; viewport start (17,7); boss GID 631 at (21,9) -> screen (64,32)
  const x0 = px - 3, y0 = py - 2;
  for (let j = 0; j < 8; j += 1) {
    for (let i = 0; i < 4; i += 1) {
      const mx = x0 + j, my = y0 + i;
      if (mx < 0 || my < 0 || mx >= 256 || my >= 256) continue;
      const gid = map.tiles[my][mx];
      if (!gid) continue;
      if (gid === 551) blitFrame(dst, j * 16, i * 16, pocket, 0, 0, 16, 16, false);
      else if (gid === 545) blitFrame(dst, j * 16, i * 16, pocket, 4 * 16, 0, 16, 16, false);
      else {
        const idx = gid - 1;
        blitFrame(dst, j * 16, i * 16, tiles, (idx % 16) * 16, Math.floor(idx / 16) * 16, 16, 16, false);
      }
      if (mx === 16 && my === 4) frameView(dst, sheet, 0, j * 16, i * 16);
      if (drawBoss && mx === 21 && my === 9) frameView(dst, sheet, bossFrame, j * 16, i * 16);
    }
  }
  // draw.h draws the masked player after terrain; Direction::RIGHT idle = frame 3.
  blitFrame(dst, 3 * 16, 2 * 16, player, (3 % 6) * 16, Math.floor(3 / 6) * 16, 16, 16, true);
  return dst;
}

export function renderLineup(sheet) {
  // 64x16 strip: existing guide (frame 0), hero RIGHT idle (frame 3), boss (frame 1), on opaque white cells.
  const player = decodePng(fs.readFileSync(path.join(ROOT, 'images/Playerchibi_16x16.png')));
  const dst = { width: 64, height: 16, pixels: new Uint8Array(64 * 16 * 4).fill(255) };
  frameView(dst, sheet, 0, 0, 0);
  blitFrame(dst, 16, 0, player, (3 % 6) * 16, Math.floor(3 / 6) * 16, 16, 16, true);
  frameView(dst, sheet, 1, 32, 0);
  return dst;
}

export function authorSheet() {
  const rawRows = fs.readFileSync(path.join(HERE, 'boss-trainer.source.txt'), 'utf8').trim().split(/\r?\n/);
  if (rawRows.length !== 16 || rawRows.some((r) => r.length !== 16 || /[^.#o]/.test(r))) {
    throw Error('boss-trainer.source.txt must be 16x16 of . # o');
  }
  const production = decodePng(fs.readFileSync(path.join(ROOT, 'images/npc_16x16.png')));
  if (production.width !== 16 || production.height !== 16) throw Error('production guide must be 16x16');
  const sheet = { width: 32, height: 16, pixels: new Uint8Array(32 * 16 * 4) };
  for (let y = 0; y < 16; y += 1) {
    sheet.pixels.set(production.pixels.subarray(y * 16 * 4, (y + 1) * 16 * 4), y * 32 * 4);
    for (let x = 0; x < 16; x += 1) {
      const ch = rawRows[y][x];
      const di = (y * 32 + 16 + x) * 4;
      if (ch === '.') { // transparent
        sheet.pixels[di] = sheet.pixels[di + 1] = sheet.pixels[di + 2] = sheet.pixels[di + 3] = 0;
      } else {
        const v = ch === '#' ? 0 : 255;
        sheet.pixels[di] = sheet.pixels[di + 1] = sheet.pixels[di + 2] = v;
        sheet.pixels[di + 3] = 255;
      }
    }
  }
  return sheet;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  fs.mkdirSync(HERE, { recursive: true });
  const sheet = authorSheet();
  fs.writeFileSync(path.join(HERE, 'npc_16x16.png'), encodePng(sheet));
  const boss = { width: 16, height: 16, pixels: new Uint8Array(16 * 16 * 4) };
  for (let y = 0; y < 16; y += 1) boss.pixels.set(sheet.pixels.subarray((y * 32 + 16) * 4, (y * 32 + 32) * 4), y * 16 * 4);
  fs.writeFileSync(path.join(HERE, 'boss_16x16.png'), encodePng(boss));
  const view = renderRouteBoss({ sheet, bossFrame: 1, drawBoss: true });
  const terrainOnly = renderRouteBoss({ sheet, bossFrame: 1, drawBoss: false });
  const lineup = renderLineup(sheet);
  const png = (name, im) => fs.writeFileSync(path.join(HERE, name), encodePng(im));
  png('route-boss.png', view);
  png('route-boss-x4.png', enlarge(view, 4));
  png('route-boss-x8.png', enlarge(view, 8));
  png('route-boss-terrain-only.png', terrainOnly);
  png('route-boss-terrain-only-x4.png', enlarge(terrainOnly, 4));
  png('lineup.png', lineup);
  png('lineup-x8.png', enlarge(lineup, 8));
  png('npc_16x16-x8.png', enlarge(sheet, 8));
  console.log('wrote candidate sheet, frames, views under', HERE);
}

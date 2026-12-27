// Cross-check the live editor catalog, blocks and tile properties.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import { decodePng } from '../creature-sprite-export.mjs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const readText = (rel) => fs.readFileSync(path.join(ROOT, rel), 'utf8');
const readJson = (rel) => JSON.parse(readText(rel));
const authoring = readJson('data/world-authoring.json');
const catalog = readJson('data/world-assets.json');
const project = readJson('cgfx-project.json');
const map = readJson(project.map_json);
const tsx = readText('maps/tiles.tsx');
const blocks = readJson('blocks.json');
const tsxHeader = tsx.match(/<tileset[^>]*tilecount="(\d+)"[^>]*columns="(\d+)"[^>]*>/);
assert.ok(tsxHeader, 'TSX tileset header');
const tilecount = Number(tsxHeader[1]);
const columns = Number(tsxHeader[2]);
const imageTag = tsx.match(/<image[^>]*source="([^"]+)"[^>]*width="(\d+)"[^>]*height="(\d+)"/);
assert.ok(imageTag, 'TSX image tag');
const tsxImage = { source: imageTag[1], width: Number(imageTag[2]), height: Number(imageTag[3]) };

const tsxTiles = new Map();
for (const match of tsx.matchAll(/<tile id="(\d+)">([\s\S]*?)<\/tile>/g)) {
  const localId = Number(match[1]);
  const props = {};
  for (const prop of match[2].matchAll(/<property name="([^"]+)" type="bool" value="(true|false)"/g)) {
    props[prop[1]] = prop[2] === 'true';
  }
  tsxTiles.set(localId, props);
}
assert.equal(map.tilesets[0].firstgid, 1, 'TSX firstgid maps GID N to local tile id N-1');
test('authoring config and catalog reference only existing TSX frames and blocks', () => {
  assert.deepEqual(Object.keys(authoring).sort(), [
    'catalog', 'encounters_source', 'gate_scenarios', 'locked_landmarks',
    'mutable_region', 'profile', 'schema_version', 'script_profile',
  ]);
  assert.equal(authoring.schema_version, 1);
  assert.equal(authoring.profile, 'first-beta');
  assert.equal(authoring.catalog, 'world-assets.json');
  assert.equal(path.resolve(ROOT, 'data', authoring.encounters_source), path.join(ROOT, 'fxdata/data/encounters.txt'));
  assert.ok(fs.existsSync(path.join(ROOT, 'fxdata/data/encounters.txt')));
  assert.equal(authoring.script_profile, 'compact_warp');
  assert.equal(authoring.mutable_region, 'beta');
  assert.deepEqual(authoring.locked_landmarks, ['start', 'box', 'rest', 'boss']);
  assert.deepEqual(authoring.gate_scenarios, []);
  assert.deepEqual(project.beta_area, 'data/beta-area.toml');

  assert.equal(catalog.schema_version, 1);
  const keys = new Set();
  for (const asset of catalog.assets) {
    assert.ok(asset.key.startsWith('beta.') || asset.key.startsWith('habitat.'), `asset key prefix ${asset.key}`);
    assert.ok(!keys.has(asset.key), `duplicate key ${asset.key}`);
    keys.add(asset.key);
    assert.ok(asset.label.trim().length > 0, `label ${asset.key}`);
    assert.ok(Array.isArray(asset.tags) && asset.tags.length > 0, `tags ${asset.key}`);
    assert.equal(new Set(asset.tags).size, asset.tags.length, `unique tags ${asset.key}`);
    if (asset.source.kind === 'tile') {
      const { gid } = asset.source;
      assert.ok(Number.isInteger(gid) && gid > 0 && gid <= 1023, `${asset.key} GID ${gid}`);
      assert.ok(gid <= tilecount, `${asset.key} GID ${gid} within TSX tilecount ${tilecount}`);
      assert.ok(tsxTiles.has(gid - 1), `${asset.key} GID ${gid} has an explicit TSX property entry`);
      assert.ok(fs.existsSync(path.join(ROOT, tsxImage.source.replace(/^\.\.\//, ''))), 'TSX image exists');
    } else if (asset.source.kind === 'block') {
      const block = blocks.blocks.find((entry) => entry.id === asset.source.id);
      assert.ok(block, `${asset.key} block ${asset.source.id} exists`);
      const cells = block.tiles.split(',').flatMap((token) => {
        const match = token.match(/^(\d+)(?:x(\d+))?$/);
        assert.ok(match, `block RLE token ${token}`);
        return Array(Number(match[2] ?? 1)).fill(Number(match[1]));
      });
      assert.equal(cells.length, block.w * block.h, 'block RLE decodes to full rectangle');
      for (const gid of cells) {
        if (gid === 0) continue;
        assert.ok(gid > 0 && gid <= tilecount, `block GID ${gid} within TSX frames`);
      }
    } else {
      assert.fail(`unknown catalog source ${JSON.stringify(asset.source)}`);
    }
  }
});

test('curated catalog covers beta categories with truthful TSX/block properties', () => {
  const byKey = new Map(catalog.assets.map((asset) => [asset.key, asset]));
  const required = [
    ['ground', 'walkable'],
    ['ground', 'walkable', 'encounter'],
    ['ground', 'walkable', 'encounter', 'wild'],
    ['boundary', 'scenery', 'blocking'],
    ['plot', 'prop', 'plantable'],
    ['deposit', 'prop', 'spare'],
    ['doorway'],
    ['interior', 'floor'],
    ['block', 'motif'],
  ];
  for (const tags of required) {
    assert.ok(
      catalog.assets.some((asset) => tags.every((tag) => asset.tags.includes(tag))),
      `catalog covers tags ${tags.join('+')}`,
    );
  }
  assert.equal(byKey.get('beta.ground.plaza_pavers').source.gid, 275);
  assert.equal(byKey.get('beta.plot.plant_plot').source.gid, 551);
  assert.equal(byKey.get('beta.deposit.lure_box').source.gid, 545);
  assert.equal(byKey.get('beta.ground.grove').source.gid, 611);
  assert.equal(byKey.get('beta.ground.sand_route').source.gid, 625);
  assert.equal(byKey.get('beta.ground.grove_cap').source.gid, 622);
  assert.equal(byKey.get('beta.ground.route_tracks').source.gid, 630);
  assert.equal(byKey.get('beta.door.husk_house').source.gid, 609);
  assert.equal(byKey.get('beta.door.sprout_shop').source.gid, 613);
  assert.equal(byKey.get('beta.floor.west_room').source.gid, 8);
  assert.equal(byKey.get('beta.motif.rock_wall').source.id, 1);
  assert.equal(byKey.get('beta.ground.grove_cap').tags.includes('wild'), true);
  assert.equal(byKey.get('beta.ground.route_tracks').tags.includes('wild'), true);
  for (const key of ['beta.ground.plaza_pavers', 'beta.ground.grove',
    'beta.ground.sand_route', 'beta.ground.village_trail',
    'beta.ground.trail_tuft', 'beta.ground.crop_sprouts']) {
    assert.equal(byKey.get(key).tags.includes('encounter'), false, `${key} is safe ground`);
    assert.equal(byKey.get(key).tags.includes('wild'), false, `${key} is not wild`);
  }

  for (const asset of catalog.assets) {
    if (asset.source.kind !== 'tile') continue;
    const props = tsxTiles.get(asset.source.gid - 1);
    if (asset.tags.includes('ground')) {
      assert.ok(props.walkable, `${asset.key} ground is walkable`);
      const taggedWild = asset.tags.includes('wild');
      assert.equal(asset.tags.includes('encounter'), taggedWild,
        `${asset.key} wild and encounter tags agree`);
      if (taggedWild) assert.ok(props.encounter, `${asset.key} wild ground is encounter`);
      else assert.equal(Boolean(props.encounter), false, `${asset.key} safe ground is not encounter`);
    }
    if (asset.tags.includes('blocking')) {
      assert.equal(Boolean(props.walkable), false, `${asset.key} blocking is not walkable`);
    }
    if (asset.tags.includes('plot')) {
      assert.ok(props.plantable, `${asset.key} plot is plantable`);
      assert.equal(Boolean(props.walkable), false, `${asset.key} plot is not walkable`);
    }
    if (asset.tags.includes('deposit')) {
      assert.ok(props.spare, `${asset.key} deposit is spare`);
      assert.equal(Boolean(props.walkable), false, `${asset.key} deposit is not walkable`);
    }
    if (asset.tags.includes('floor') && asset.key === 'beta.floor.west_room') {
      // Existing interior-floor art outside beta is intentionally non-walkable
      // in the TSX; tags must not override it.
      assert.equal(Boolean(props.walkable), false, 'west-room floor art follows TSX non-walkable');
      assert.ok(!Object.values(props).some(Boolean));
    }
  }
});

test('habitat library catalog covers all 80 appended frames with explicit role properties', () => {
  const libraryAssets = catalog.assets.filter((asset) => asset.key.startsWith('habitat.'));
  assert.equal(libraryAssets.length, 80);
  assert.deepEqual(
    libraryAssets.map((asset) => asset.source.gid).sort((a, b) => a - b),
    Array.from({ length: 80 }, (_, index) => 769 + index),
    'one catalog entry per appended library GID 769..848',
  );
  for (const asset of libraryAssets) {
    assert.equal(asset.source.kind, 'tile');
    assert.ok(tsxTiles.has(asset.source.gid - 1), `${asset.key} has explicit TSX entry`);
    const props = tsxTiles.get(asset.source.gid - 1);
    for (const name of ['walkable', 'water', 'plantable', 'lureBox', 'encounter', 'spare']) {
      assert.equal(typeof props[name], 'boolean', `${asset.key} states ${name} explicitly`);
    }
    assert.equal(props.plantable, false, `${asset.key} is not a plot`);
    assert.equal(props.lureBox, asset.source.gid === 783, `${asset.key} reserves bit 3 for the collection door`);
    assert.equal(props.spare, false, `${asset.key} carries no spare prop`);
    if (asset.tags.includes('shore')) {
      assert.equal(props.walkable, false, `${asset.key} solid shore is blocked`);
      assert.equal(props.water, false, `${asset.key} solid shore is not open water`);
    }
  }
  const byKey = new Map(libraryAssets.map((asset) => [asset.key, asset]));
  assert.equal(byKey.get('habitat.jetty').source.gid, 803);
  assert.equal(byKey.get('habitat.pool').source.gid, 848);
  assert.ok(byKey.get('habitat.jetty').tags.includes('route'));
  assert.ok(byKey.get('habitat.jetty').tags.includes('dry'));
  assert.ok(byKey.get('habitat.pool').tags.includes('encounter'));
  assert.ok(byKey.get('habitat.pool').tags.includes('wild'));
  assert.ok(byKey.get('habitat.sea').tags.includes('water'));
  assert.ok(byKey.get('habitat.bank').tags.includes('shore'));
});

test('Open Bay editor and firmware use the same monochrome tiles', () => {
  const image = name => decodePng(fs.readFileSync(path.join(ROOT, name)));
  const sheet = image(project.tileset_png);
  const editor = image(project.map_tileset_png);
  const packed = image('images/tiles_16x16.png');
  const atlas = image('docs/assets/habitat-tiles/atlas.png');
  const dimensions = ({width, height}) => [width, height];
  const tile = 16;
  assert.deepEqual(dimensions(sheet), [tsxImage.width, tsxImage.height]);
  assert.deepEqual(dimensions(packed), dimensions(sheet));
  assert.deepEqual(dimensions(editor), [sheet.width, sheet.height + tile]);
  assert.deepEqual(dimensions(atlas), [sheet.width, 5 * tile]);
  assert.equal(sheet.width, columns * tile);
  assert.equal(sheet.width * sheet.height, tilecount * tile * tile);
  // Compare bytes without asking the assertion reporter to diff whole images.
  const bytes = Buffer.from(sheet.pixels.buffer, sheet.pixels.byteOffset, sheet.pixels.byteLength);
  assert.ok(bytes.equals(packed.pixels), 'packed source differs from the map sheet');
  assert.ok(bytes.subarray(768 * tile * tile * 4, 848 * tile * tile * 4).equals(atlas.pixels), 'habitat atlas differs');
  for (let i = 0; i < bytes.length; i += 4) {
    const pixel = bytes.readUInt32BE(i);
    if (pixel !== 0x000000ff && pixel !== 0xffffffff) assert.fail('non-monochrome pixel ' + i / 4);
  }

  const editorBytes = Buffer.from(editor.pixels.buffer, editor.pixels.byteOffset, editor.pixels.byteLength);
  const row = (pixels, frame, y) => {
    const x = (frame % columns) * tile;
    const start = ((Math.floor(frame / columns) * tile + y) * sheet.width + x) * 4;
    return pixels.subarray(start, start + tile * 4);
  };
  const blank = Buffer.alloc(tile * 4, 255);
  for (let y = 0; y < tile; y++) {
    assert.ok(row(editorBytes, 0, y).equals(blank), 'editor frame zero must be blank');
    for (let gid = 1; gid <= tilecount; gid++) {
      if (!row(editorBytes, gid, y).equals(row(bytes, gid - 1, y))) {
        assert.fail('editor mismatch at GID ' + gid + ', row ' + y);
      }
    }
  }
});

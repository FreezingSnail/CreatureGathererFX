// Feed ATMlib2FX's original offline player from current FX scores.
// ATMLIB_VIEWER_ROOT points at the c3d5e7c snapshot (viewer/ and library_player/).
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../', import.meta.url));
const lib = resolve(process.env.ATMLIB2FX_ROOT || join(homedir(), 'code/arduboy/ATMlib2FX'));
const out = join(root, 'build/combat-preview');
const viewer = resolve(process.env.ATMLIB_VIEWER_ROOT || join(out, 'ATMlib2FX-c3d5e7c'));
const asset = name => readFileSync(join(viewer, 'tools/music_authoring', name), 'utf8');
const digest = bytes => createHash('sha256').update(bytes).digest('hex');
const embed = value => JSON.stringify(value).replaceAll('<', '\\u003c');
const reviewTemplate = asset('viewer/template.html')
  .replace('__ATMLIB_CSS__', () => asset('viewer/viewer.css'))
  .replace('__ATMLIB_JS__', () => ['piezo', 'loop', 'effects', 'viewer']
    .map(name => asset('viewer/' + name + '.js')).join('\n'));

// The historical viewer needs a mono PCM clip. Mix one pass of the game's D2
// register writes in memory at the Timer3 rate, without modeling the PWM carrier.
// See src/audio/atm/osc.c for the phase comparisons and noise feedback taps.
function mix(stream, review) {
  const divisor = Math.floor(2000 / review.clock.tick_rate);
  const count = review.total_ticks * divisor * 8;
  const clip = Buffer.alloc(44 + count * 2);
  clip.write('RIFF');
  clip.writeUInt32LE(clip.length - 8, 4);
  clip.write('WAVEfmt ', 8);
  clip.writeUInt32LE(16, 16);
  clip.writeUInt16LE(1, 20);
  clip.writeUInt16LE(1, 22);
  clip.writeUInt32LE(16000, 24);
  clip.writeUInt32LE(32000, 28);
  clip.writeUInt16LE(2, 32);
  clip.writeUInt16LE(16, 34);
  clip.write('data', 36);
  clip.writeUInt32LE(count * 2, 40);

  const regs = Buffer.alloc(16);
  const phase = new Uint16Array(3);
  regs[14] = 1;
  let sample = 0;
  const loop = stream.readUIntLE(1, 3);
  for (let pos = 4; pos < loop; pos += stream[pos]) {
    const end = pos + stream[pos];
    for (let p = pos + 2; p < end; p += 2) {
      const reg = stream[p], value = stream[p + 1];
      if (reg !== 255) regs[reg] = value;
      else if (value !== review.clock.tick_rate) throw Error('Expected a fixed tempo');
    }
    const until = sample + stream[pos + 1] * divisor * 8;
    let noise = regs.readUInt16LE(14);
    for (; sample < until; ++sample) {
      noise = (noise << 1) & 65535;
      noise ^= ((noise >> 15) ^ (noise >> 14)) & 1;
      const high = noise >> 8;
      let sum = high > 0 && high <= 128 ? -regs[13] : regs[13];
      for (let ch = 0; ch < 3; ++ch) {
        const off = 4 * ch;
        phase[ch] += regs.readUInt16LE(off + 2);
        sum += (phase[ch] >> 8) < regs[off] ? regs[off + 1] : -regs[off + 1];
      }
      clip.writeInt16LE(sum * 64, 44 + sample * 2);
    }
    regs.writeUInt16LE(noise, 14);
  }
  if (sample !== count) throw Error('Audio length differs from score');
  return {
    available: true, format: 'pcm-s16le-mono', sample_rate: 16000, sample_count: count,
    channels: 1, bit_depth: 16, tick_divisor: divisor, effective_tick_rate: 2000 / divisor,
    total_ticks: review.total_ticks, rendered_ticks: review.total_ticks, truncated: false,
    // The first record is applied at sample zero. There is no device startup in this mix.
    first_music_callback_sample: 0, first_music_callback_seconds: 0, first_music_callback_measured: true,
    song_seconds: count / 16000, wav_sha256: digest(clip), wav_bytes: clip.length,
    wav_base64: clip.toString('base64'), matched_source_sha256: review.source.sha256,
    matched_event_digest_hex: review.event_digest.hex
  };
}

function track(id, name, context, source, category = 'Combat') {
  const dir = join(out, 'songs', id);
  const build = JSON.parse(execFileSync(process.env.PYTHON || 'python3', [
    'tools/atm-music', 'build', source, '--backend', 'fx', '--ring', '64',
    '--streaming-loops', '--out', dir, '--json'
  ], { cwd: lib, env: { ...process.env, PYTHONDONTWRITEBYTECODE: '1' } }));
  if (!build.report.stream.loop_streaming) throw Error('Expected a streaming loop');
  const input = join(dir, 'stream.bin');
  if (id === 'combat' && !readFileSync(input).equals(readFileSync(join(root, 'data/music/source/combat.bin'))))
    throw Error('Library reference differs from the archived Clash of Gatherers stream');
  const output = join(dir, 'stream.d2.bin');
  execFileSync(join(out, 'tools/convert-music'), [input, output]);
  const review = JSON.parse(readFileSync(join(dir, 'review.json')));
  const audio = mix(readFileSync(output), review);
  const identity = { score_id: JSON.parse(readFileSync(source)).id,
    source_sha256: review.source.sha256, event_digest_hex: review.event_digest.hex };
  const data = { payload: 'atmlib-inspect', payload_version: 1, ...identity, review, audio,
    audio_diagnostics: [], capabilities: { inspect: { available: true }, render: { available: true } } };
  const html = reviewTemplate.replace('__ATMLIB_DATA__', () => embed(data));
  return { id, name, context, folder: category, category, ...identity,
    song_seconds: audio.song_seconds, total_ticks: review.total_ticks, effective_bpm: review.clock.effective_bpm,
    wav_sha256: audio.wav_sha256, wav_bytes: audio.wav_bytes, sample_count: audio.sample_count, html };
}

execFileSync('make', ['BUILD_DIR=build/combat-preview', 'build/combat-preview/tools/convert-music'],
  { cwd: root, stdio: 'inherit' });
// W2–W8 in travel order. These auditions are independent of the cart's song IDs.
const areas = [
  ['shellstone_bay', 'Shellstone Bay · Paired Tracks',
    'A2 · A whistle rocks with the tide under the jetty. D major · 6/8'],
  ['huskfield_village', 'Huskfield Village · Granary Waltz',
    'A3 · A reed and plucked strings trade phrases at the granary door. G major · 3/4'],
  ['dewcap_grove', 'Dewcap Grove · Under the Spotted Cap',
    'A4 · Little drops answer the pipe across the pond. A Dorian · 4/4'],
  ['market_city', 'Market City · Two for a Sprout',
    'A5 · Short street calls bounce between the awning and glass tower. C major · 4/4'],
  ['crystal_cavern', 'Crystal Cavern · Split Light',
    'A6 · A lantern passes a split geode. Listen for the echo on beats four and five. B minor · 5/4'],
  ['fossil_grotto', 'Fossil Grotto · The Shell Remembers',
    'A7 · The jetty whistle returns in minor beside the giant ammonite. D minor · 4/4'],
  ['reliquary_steps', 'Reliquary Steps · Orbit of Stone',
    'A8 study · The combat call slows to a climbing march on the terrace. E minor · 4/4']
];
const entries = [
  ...areas.map(([id, name, context]) => track(id, name, context,
    join(root, 'examples/music_authoring', id, 'song.json'), 'Areas')),
  track('feint_and_pounce', 'Feint & Pounce', 'Battle theme · E minor · 167 BPM · 24 bars',
    join(root, 'examples/music_authoring/feint_and_pounce/song.json')),
  track('combat', 'Clash of Gatherers', 'Previous theme · D minor · 176 BPM · 16 bars',
    join(lib, 'examples/music_authoring/creature_gatherer/combat/song.json'))
];
const bundle = { payload: 'atmlib-library-player', payload_version: 1, entries };
const player = asset('library_player/template.html')
  .replace('__ATMLIB_PLAYER_CSS__', () => asset('library_player/shell.css'))
  .replace('__ATMLIB_LIBRARY__', () => embed(bundle))
  .replace('__ATMLIB_PLAYER_JS__', () => asset('library_player/shell.js'))
  .replace('</head>', () => '<!--\n' + readFileSync(join(viewer, 'LICENSE'), 'utf8') + '\n-->\n</head>');
writeFileSync(join(out, 'player.html'), player);
console.log(join(out, 'player.html'));

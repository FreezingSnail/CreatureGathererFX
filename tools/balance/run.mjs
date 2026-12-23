import fs from 'node:fs';
import path from 'node:path';
import {fileURLToPath} from 'node:url';
import {execFileSync} from 'node:child_process';
import {parseArgs} from 'node:util';
import {loadMock, buildDuel} from '../battle-duel-spike.mjs';
import {sweep} from './sweep.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(here, '../..');
const draft = path.join(root,'docs/planning/2026-12-22-lure-collections/balance.csv');
const matrix = loadMock().MATRIX_DATA.matrices.find(m => m.id === '5');
const order = matrix.order;
const map = fn => order.map((_,i) => fn(i));

// Resolve all 15 possible defenses × 25 attack pairs once per chart using the
// parity-tested mock. Only the synchronous lookup build sees fixture overrides.
export function charts() {
  const {state, mock} = buildDuel({teamSize:1});
  const creatures = mock.DATA.creatures, original = matrix.chart;
  const fixtures = [creatures[0], creatures[1]];
  const ds = state.duelState;
  ds.partyIndex = [[0],[1]];
  ds.partyTypes = null;
  ds.activeSlot = [0,0];
  ds.picks = [0,0];
  try {
    return [[], [[1,0],[2,3]], [[1,3],[2,0]]].map(flips => {
      const chart = matrix.chart = original.map(row => row.slice());
      for (const [x,y] of flips) {
        if (chart[x][y] !== 2) throw Error('Recheck alternatives against the new chart');
        chart[x][y] = 0.5;
        chart[y][x] = 2;
      }
      const hits = {};
      for (let mask=1; mask<32; mask++) {
        const types = order.filter((_,i) => mask & (1<<i));
        if (types.length > 2) continue;
        hits[mask] = map(x => map(y => {
          creatures[0] = {types, moves:[order[x]]};
          creatures[1] = {types, moves:[order[y]]};
          ds.hp = [[100],[100]];
          mock.duelResolve(state);
          return 100 - ds.hp[1][0];
        }));
      }
      return {chart, hits, changes:flips.map(([x,y]) => order[y]+' beats '+order[x]).join(', ') || 'Current chart'};
    });
  } finally {
    matrix.chart = original;
    [creatures[0],creatures[1]] = fixtures;
  }
}

export function roster(file) {
  const base = JSON.parse(fs.readFileSync(path.join(root,'data/json/creatures.json')));
  const evolved = [...fs.readFileSync(path.join(root,'data/growth.toml'),'utf8').matchAll(/^from_id\s*=\s*(\d+)/gm)].map(m => +m[1]);
  const rows = file ? JSON.parse(execFileSync('python3',['-c',
    'import csv,json,sys; print(json.dumps(list(csv.DictReader(sys.stdin))))'],
    {input:fs.readFileSync(file)})) : base.map(a => ({
      book:a.id+1,name:a.name,seed:a.hp,defense:[a.type1,a.type2].filter(t=>t!=='none').join('/'),
      moves:a.moves.join('/'),final:String(a.evolves_to == null && !evolved.includes(a.id))
    }));
  const ids = new Set();
  function types(value) {
    const result = [...new Set(value.toLowerCase().split('/').map(t=>order.indexOf(matrix.map[t.trim()])))].sort();
    if (result.includes(-1)) throw Error('Unknown type in '+value);
    return result;
  }
  return rows.map(r => {
    const book = Number(r.book), seed = Number(r.seed), defense = types(r.defense);
    if (!Number.isInteger(book) || book<1 || ids.has(book) || !r.name || !String(r.seed).trim() ||
        !Number.isInteger(seed) || seed<0 || seed>16 || defense.length>2 || !/^(true|false)$/i.test(r.final))
      throw Error('Invalid or duplicate row for book '+r.book);
    ids.add(book);
    return {book,name:r.name,seed,moves:types(r.moves),mask:defense.reduce((m,i)=>m|(1<<i),0),
      final:r.final.toLowerCase()==='true'};
  });
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const {values:v} = parseArgs({options:{grid:{type:'boolean'},...Object.fromEntries(
    ['input','out','level','trials','seed','policy','scope'].map(k=>[k,{type:'string'}]))}});
  const file = v.input === 'authored' ? null : v.input ?? (fs.existsSync(draft) ? draft : null);
  const settings = {level:Number(v.level??16),trials:Number(v.trials??32),seed:Number(v.seed??42),policy:v.policy??'reader'};
  const scope = v.scope??'final';
  for (const [k,min,max] of [['level',1,31],['trials',1,512],['seed',0,4294967295]]) {
    if (!Number.isInteger(settings[k]) || settings[k]<min || settings[k]>max) throw Error('Invalid '+k);
  }
  if (!['reader','uniform','tier'].includes(settings.policy) || !['final','all'].includes(scope)) throw Error('Invalid policy or scope');
  const data = {source:file ? path.basename(path.dirname(path.resolve(file)))+'/'+path.basename(file) : 'Authored defaults',
    order, rules:charts(), roster:roster(file), settings, scope};
  const pool = data.roster.filter(a=>scope==='all'||a.final);
  if (pool.length<2) throw Error('Select at least two creatures');
  const out = path.resolve(v.out??path.join(root,'build/studies/balance'));
  fs.mkdirSync(out,{recursive:true});
  const reports = data.rules.map(rule=>sweep(pool,rule,settings));
  console.log(data.source, pool.length, 'creatures',settings);
  console.table(reports.map(({spread,draws,rounds,games},i)=>({chart:data.rules[i].changes,games,
    spread:spread.toFixed(2),drawPct:draws.toFixed(2),rounds:rounds.toFixed(2)})));
  fs.writeFileSync(path.join(out,'results.json'),JSON.stringify({...data,reports}));
  if (v.grid) {
    const lines = ['level,policy,chart,seed,trials,games,spread,draw_pct,mean_rounds,highest_book,highest_score,lowest_book,lowest_score'];
    for (const level of [8,16,24,31]) {
      for (const policy of ['uniform','tier','reader']) {
        for (const [i,rule] of data.rules.entries()) {
          const result = sweep(pool,rule,{...settings,level,policy});
          const sorted = result.rows.sort((a,b)=>b.score-a.score);
          const top = sorted[0], bottom = sorted.at(-1);
          lines.push([level,policy,['current','A','B'][i],settings.seed,settings.trials,result.games,
            result.spread,result.draws,result.rounds,top.book,top.score,bottom.book,bottom.score].join(','));
        }
      }
    }
    fs.writeFileSync(path.join(out,'grid.csv'),lines.join('\n')+'\n');
  }
  const read = name=>fs.readFileSync(path.join(here,name),'utf8');
  const html = read('report.html').replace('/*ENGINE*/',()=>read('sweep.mjs').replaceAll('export function','function'))
    .replace('/*INPUT*/',()=>JSON.stringify(data).replaceAll('<','\\u003c'));
  fs.writeFileSync(path.join(out,'index.html'),html);
  console.log(path.join(out,'index.html'));
}

// Shared by Node and the offline report. Each unordered pair has an independent
// random stream so filtering or changing a different pair cannot perturb it.
export function hp(seed, level) {
  const start = fullHP(seed, Math.min(8, level));
  return start + Math.ceil((fullHP(seed, Math.min(24, level)) - start) / 2);
}

export function fullHP(seed, level) {
  return 30 + 2 * level + seed * Math.floor(level / 3);
}

function strategy(a, b, rules) {
  const best = Math.max(...a.moves.map(x => rules.hits[b.mask][x][x]));
  const tier = a.moves.filter(x => rules.hits[b.mask][x][x] === best);
  const counters = rules.chart.map((_, y) => a.moves.filter(x => rules.chart[x][y] === 2));
  return {all: a.moves, tier, counters};
}

function pick(plan, policy, last, random) {
  const counter = last >= 0 && plan.counters[last];
  const choices = policy === 'uniform' ? plan.all :
    policy === 'reader' && counter.length && random() < 0.5 ? counter : plan.tier;
  return choices[Math.floor(random() * choices.length)];
}

// Speed is 16 - species HP seed. Compare seeds directly, before swaps.
export function leads(a, b, round) {
  return a.seed === b.seed ? round % 2 === 1 : a.seed < b.seed;
}

export function cancelReply(timing, hp, hit, chart, first, second) {
  return timing !== 'stock' && (hit >= hp || (timing === 'fastWin' && chart[first][second] === 2));
}

export function matchup(a, b, rules, {level, opponentLevel=level, trials, seed, policy, timing = rules.timing, alternateTies = false}) {
  let state = (seed ^ Math.imul(a.book, 0x9e3779b1) ^ Math.imul(b.book, 0x85ebca6b)) >>> 0 || 1;
  function random() {
    state ^= state << 13;
    state ^= state >>> 17;
    state ^= state << 5;
    return (state >>> 0) / 4294967296;
  }
  const left = strategy(a, b, rules), right = strategy(b, a, rules);
  const hitA = rules.hits[a.mask], hitB = rules.hits[b.mask];
  let wins = 0, losses = 0, rounds = 0;
  for (let trial = 0; trial < trials; trial++) {
    let round = 0, ha = hp(a.seed, level), hb = hp(b.seed, opponentLevel), x = -1, y = -1;
    while (ha > 0 && hb > 0) {
      const nextX = pick(left, policy, y, random);
      y = pick(right, policy, x, random);
      x = nextX;
      const da = hitA[y][x], db = hitB[x][y];
      if (leads(a, b, ++round + (alternateTies ? trial % 2 : 0))) {
        if (!cancelReply(timing, hb, db, rules.chart, x, y)) ha -= da;
        hb -= db;
      } else {
        if (!cancelReply(timing, ha, da, rules.chart, y, x)) hb -= db;
        ha -= da;
      }
      rounds++;
    }
    if (ha > 0) wins++;
    if (hb > 0) losses++;
  }
  return {wins, losses, draws: trials - wins - losses, rounds};
}

export function sweep(roster, rules, settings) {
  const rows = [...roster].sort((a,b) => a.book - b.book).map(a =>
    ({...a, wins: 0, losses: 0, draws: 0, rounds: 0, pairs: {}}));
  // A symmetric pair has no fixed player. Rotate the odd-round tie leader
  // between trials without changing the pair RNG or campaign matchups.
  const pairSettings = {...settings, alternateTies: true};
  const games = (rows.length - 1) * settings.trials;
  const add = (a, b, result) => {
    a.pairs[b.book] = result;
    for (const k of ['wins','losses','draws','rounds']) a[k] += result[k];
  };
  for (let i = 0; i < rows.length; i++) {
    for (let j = i+1; j < rows.length; j++) {
      const a = rows[i], b = rows[j];
      const game = matchup(a, b, rules, pairSettings);
      add(a, b, game);
      add(b, a, {...game, wins:game.losses, losses:game.wins});
    }
  }
  for (const a of rows) a.score = 100 * (a.wins + a.draws / 2) / games;
  const sum = fn => rows.reduce((n,a) => n + fn(a), 0);
  return {rows, games:games * rows.length / 2,
    spread: Math.sqrt(sum(a => (a.score - 50) ** 2) / rows.length),
    draws: 100 * sum(a => a.draws) / (games * rows.length),
    rounds: sum(a => a.rounds) / (games * rows.length)};
}

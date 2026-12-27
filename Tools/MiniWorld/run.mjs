// Runs the measures of Docs/VIES_ET_APPRENTISSAGE.md in the mini-world (model.mjs) and prints their tables. No dependency.
//   node Tools/MiniWorld/run.mjs balance    herd, hunger, walking, sickness, cold: today, lives x5 alone, lives x5 rebalanced
//   node Tools/MiniWorld/run.mjs hunters    do hunters that starve and breed last with their prey?
//   node Tools/MiniWorld/run.mjs learning   twins, a poison nobody announced, the worth of learning; at both paces
//   node Tools/MiniWorld/run.mjs limits     what learning does not do: a dangerous valley, a taboo that outlives its cause
// Then, if wanted: other seeds than those of the document, and another length of the lives than 5 (same settings as at 5).
//   node Tools/MiniWorld/run.mjs balance 500        node Tools/MiniWorld/run.mjs balance 0 10
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { availableParallelism } from 'node:os';
import { World, NS, LIGHT, STRONG } from './model.mjs';

const mean = (a) => (a.length ? a.reduce((s, x) => s + x, 0) / a.length : NaN);
const K = +process.argv[4] || 5, LONG = `x${K} rebalanced`;
const PACES = { today: {}, [`x${K} alone`]: { pace: K }, [LONG]: { pace: K, rebalanced: true } };
const HUNTED = { hBurn: 1.6 }; // Hunters in fixed number eat for those that are missing.

// ---- One run each. Durations are written in seconds of today's game and stretched with the lives.
const TESTS = {
  // A herd that only its food limits. cold: half of the map freezes for a while.
  herd({ cold, ...o }, seed) {
    const w = new World({ ...HUNTED, W: 40, H: 34, founders: 260, maxAnimals: 4000, rich: 0.35, hunters: 14, ...o, seed }), k = w.P.pace;
    w.run(210 * k);
    const before = { ...w.stats.deaths }, from = w.stats.lives.length, fevers = w.stats.fevers, walked = w.stats.walking, lived = w.stats.alive, pops = [];
    if (cold) w.P.cold = { ...cold, from: w.time };
    for (let t = 0; t < (cold ? 24 : 40); t++) { w.run(17.5 * k); pops.push(w.animals.length); }
    const lives = w.stats.lives.slice(from), old = lives.filter((l) => l.cause === 'age'), part = (c) => (100 * (w.stats.deaths[c] - before[c])) / lives.length;
    return { herd: mean(pops), hunger: part('hunger'), hunter: part('hunter'), cold: part('cold'), walking: (100 * (w.stats.walking - walked)) / (w.stats.alive - lived),
      cells: mean(old.map((l) => l.crossed)), away: mean(old.map((l) => l.away)), fevers: (w.stats.fevers - fevers) / lives.length };
  },
  // Hunters released in a settled herd: are both still there nine lives of a herbivore later?
  pair(o, seed) {
    const w = new World({ W: 48, H: 42, founders: 200, maxAnimals: 320, hunters: 0, hunterLives: true, ...o, seed }), k = w.P.pace;
    w.run(150 * k); for (let i = 0; i < 6; i++) w.addHunter(w.rng.int(w.N));
    let lives = 0; while (lives < 9 && (lives === 0 || (w.hunters.length && w.animals.length))) { w.run(70 * k); lives++; }
    return { both: w.hunters.length && w.animals.length ? 1 : 0, lives, prey: w.animals.length, hunters: w.hunters.length, escapes: w.stats.escapes / Math.max(1, w.stats.lives.length) };
  },
  // Same genes for all: how often do two of them choose differently in the same situation?
  twins(o, seed) {
    const w = new World({ ...HUNTED, ...o, seed }), k = w.P.pace; w.run(900 * k);
    const adults = w.animals.filter((a) => a.age > 25 * k), tests = Array.from({ length: 300 }, () => ({ cell: w.rng.int(w.N), hunger: w.rng() * 0.7 }));
    const answers = adults.map((a) => tests.map((t) => w.choose({ ...a, cell: t.cell, target: -1 }, t.hunger, false).cell));
    return { differ: 100 * mean(answers.map((x, i) => { const y = answers[(i + 1 + w.rng.int(answers.length - 1)) % answers.length]; return mean(x.map((c, q) => (c !== y[q] ? 1 : 0))); })) };
  },
  // The red berries make ill and the rule is not told.
  poison(o, seed) {
    const w = new World({ ...HUNTED, toxic: 1, ...o, seed }), k = w.P.pace; w.run(300 * k);
    const before = { ...w.stats.deaths }, from = w.stats.lives.length; w.run(900 * k); const n = w.stats.lives.length - from;
    return { poisoned: (100 * (w.stats.deaths.poison - before.poison)) / n, hunger: (100 * (w.stats.deaths.hunger - before.hunger)) / n };
  },
  // Half of the founders learn, at a price: whose descendants spread? Selection per generation on the odds.
  duel(o, seed) {
    const w = new World({ ...HUNTED, duel: true, founders: 200, maxAnimals: 3000, rich: 0.35, hunters: 8, ...o, seed }); w.run(300 * w.P.pace);
    if (!w.animals.length) return { worth: NaN };
    const share = Math.min(0.996, Math.max(0.004, w.animals.filter((a) => a.learns).length / w.animals.length));
    return { worth: (100 * Math.log(share / (1 - share))) / (mean(w.animals.map((a) => a.generation)) - 1) };
  },
  // A rich valley with hunters in it: how much less is it used than before they came?
  valley(o, seed) {
    const w = new World({ ...HUNTED, hunters: 0, ...o, seed }), k = w.P.pace; let centre = 0, top = -1;
    for (let c = 0; c < w.N; c++) { const v = mean(w.seen[3][c].map((s) => w.cap[0][s.cell] + 2 * w.cap[1][s.cell] + 2 * w.cap[2][s.cell])); if (v > top) { top = v; centre = c; } }
    const zone = new Set(w.seen[3][centre].map((s) => s.cell)), use = () => { let n = 0; for (const a of w.animals) n += zone.has(a.cell); return n / zone.size / ((w.animals.length - n) / (w.N - zone.size)); };
    w.run(300 * k); let calm = 0, hunted = 0; for (let i = 0; i < 300; i++) { w.run(k); calm += use(); }
    w.P.zone = zone; for (let i = 0; i < 4; i++) w.addHunter([...zone][w.rng.int(zone.size)]);
    w.run(600 * k); for (let i = 0; i < 300; i++) { w.run(k); hunted += use(); }
    return { used: (100 * hunted) / calm };
  },
  // The berries stop being toxic: once all those who knew the poison are dead (a life and a quarter), what is left of the taboo?
  taboo(o, seed) {
    const w = new World({ ...HUNTED, toxic: 1, ...o, seed }), k = w.P.pace, share = (seconds) => { const r = w.stats.bites[1], b = w.stats.bites[2]; w.run(seconds * k); return (100 * (w.stats.bites[1] - r)) / (w.stats.bites[1] - r + w.stats.bites[2] - b); };
    w.run(600 * k); const ill = share(300); w.P.toxic = -1; w.run(85 * k); const after = share(60); w.run(300 * k); return { ill, after, usual: share(300) };
  },
};

const strengths = { none: {}, light: LIGHT, strong: STRONG };
const grid = (test, rows, seeds, first) => Object.entries(rows).flatMap(([label, o]) => Array.from({ length: seeds }, (_, i) => ({ test, label, o, seed: first + i })));
const cross = (a, b) => Object.fromEntries(Object.entries(a).flatMap(([x, o]) => Object.entries(b).map(([y, p]) => [`${x}, ${y}`, { ...o, ...p }])));
const LEARNT = cross({ today: {}, [LONG]: PACES[LONG] }, strengths);
const PLANS = {
  balance: (s) => [...grid('herd', PACES, 4, s + 41), ...grid('herd', cross(PACES, { fever: { fever: true } }), 4, s + 41),
    ...grid('herd', { 'today, cold 6 min': { cold: { last: 360, stress: 8 } }, [`x${K} alone, cold 6 min`]: { pace: K, cold: { last: 360, stress: 8 } }, [`${LONG}, cold ${6 * K} min`]: { ...PACES[LONG], cold: { last: 360 * K, stress: 8 } } }, 4, s + 41)],
  hunters: (s) => grid('pair', PACES, 12, s + 101),
  learning: (s) => [...grid('twins', LEARNT, 4, s + 7001), ...grid('poison', LEARNT, 4, s + 7001),
    ...grid('duel', cross({ today: {}, [LONG]: PACES[LONG] }, cross({ quiet: {}, poisoned: { toxic: 1 }, changing: { toxic: 1, flip: 150 } }, { light: LIGHT, strong: STRONG })), 12, s + 7001)],
  limits: (s) => [...grid('valley', LEARNT, 4, s + 1), ...grid('taboo', LEARNT, 4, s + 1)],
};

if (!isMainThread) {
  parentPort.on('message', ({ i, test, o, seed }) => parentPort.postMessage({ i, out: TESTS[test](o, seed) }));
} else {
  const plan = PLANS[process.argv[2]];
  if (!plan) { console.log(`Usage: node Tools/MiniWorld/run.mjs ${Object.keys(PLANS).join('|')} [seed offset] [length of the lives]`); process.exit(1); }
  const jobs = plan(+process.argv[3] || 0), order = jobs.map((_, i) => i).sort((a, b) => (jobs[b].o.pace || 1) - (jobs[a].o.pace || 1)), started = Date.now();
  let left = jobs.length;
  const finish = () => {
    let test = '';
    for (const key of new Set(jobs.map((j) => `${j.test}|${j.label}`))) {
      const group = jobs.filter((j) => `${j.test}|${j.label}` === key), [name, label] = key.split('|');
      if (name !== test) { test = name; console.log(`\n${test}`); }
      const cells = Object.keys(group[0].out).map((m) => { const v = group.map((j) => j.out[m]).filter(Number.isFinite), at = mean(v); const spread = name === 'duel' ? ` [${(at - (1.96 * Math.sqrt(mean(v.map((x) => (x - at) ** 2)))) / Math.sqrt(v.length - 1)).toFixed(0)} .. ${(at + (1.96 * Math.sqrt(mean(v.map((x) => (x - at) ** 2)))) / Math.sqrt(v.length - 1)).toFixed(0)}]` : ''; return m === 'both' ? `both ${v.reduce((s, x) => s + x, 0)}/${v.length}` : `${m} ${at.toFixed(at < 10 && name !== 'duel' ? 1 : 0)}${spread}`; });
      console.log(`  ${label.padEnd(36)} ${cells.join(' | ')}`);
    }
    console.log(`\n${jobs.length} runs in ${((Date.now() - started) / 1000).toFixed(0)} s`); process.exit(0);
  };
  for (let n = Math.min(availableParallelism(), jobs.length); n > 0; n--) {
    const worker = new Worker(new URL(import.meta.url)), next = () => { const i = order.shift(); if (i !== undefined) worker.postMessage({ i, ...jobs[i] }); };
    worker.on('message', ({ i, out }) => { jobs[i].out = out; if (--left === 0) finish(); else next(); });
    worker.on('error', (error) => { console.error(error); process.exit(1); }); next();
  }
}

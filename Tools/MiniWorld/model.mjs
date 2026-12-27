// Mini-world: a small test bed for ideas about the animals, outside the game (Docs/VIES_ET_APPRENTISSAGE.md). NOT the game: a flat hex
// torus, three foods, one kind of prey, simple hunters. What it shares with the game are the decision formula
// (UEvoSimulationSubsystem::ChooseDestination) and the constants (FEvoCreatureTuning, the founders' genes through ComputePhenotype,
// FEvoAffliction, FEvoCalendarSettings, UEvoTemperatureFactor, DA_Archetype_Carnivore). It says which way a rule pushes, never by how much.
// Run it with: node Tools/MiniWorld/run.mjs balance|hunters|learning|limits

export function makeRng(seed) {
  let a = (seed >>> 0) || 1;
  const next = () => {
    a = (a + 0x6D2B79F5) | 0;
    let t = Math.imul(a ^ (a >>> 15), 1 | a);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
  next.range = (lo, hi) => lo + (hi - lo) * next();
  next.int = (n) => Math.floor(next() * n);
  next.gauss = () => Math.sqrt(-2 * Math.log(1 - next())) * Math.cos(6.283185307 * next());
  return next;
}

// What an animal can perceive of a place. The learning rule never knows what any of them means.
export const SIGNALS = ['grass', 'red', 'blue', 'hunters', 'kin', 'crowd', 'trees', 'shore', 'blood'];
export const NS = SIGNALS.length;
const [GRASS, RED, BLUE, HUNTERS, KIN, CROWD, TREES, SHORE, BLOOD] = SIGNALS.map((_, i) => i);
export const SLOTS = 6;

export const DEFAULTS = {
  seed: 1, W: 26, H: 22, founders: 60, maxAnimals: 220, rich: 1, zone: null, island: false,
  // Herbivore founders, then the carnivore (values of the game).
  dt: 0.1, lifespan: 70.6, lifeJitter: 0.15, maturity: 14.1, reproCooldown: 8.7, reproEnergy: 0.7, birthFraction: 0.45, reproEfficiency: 0.8,
  mass: 1.23, energyPerMass: 60, baseBurn: 1.34, moveBurn: 0.66, speed: 0.47, eatRate: 4.92, plantValue: 1.15, minGraze: 2, regen: 0.05,
  think: 0.8, wander: 0.15, crowdPenalty: 6, distancePenalty: 3, herd: 1.65, sociability: 0.5, caution: 0.5, aggression: 0.5, fear: 16, maxPerCell: 5, rings: 2,
  worth: [1, 2, 2],
  hunters: 12, hMass: 1.6, hEnergy: 120, hBurn: 0.67, hMove: 0.76, hSpeed: 0.68, hWander: 0.2, huntInterval: 1.5, huntSuccess: 0.5, hungerAt: 0.65, feedTime: 4,
  preyAttraction: 14, hRings: 3, meat: 70, hCrowd: 8,
  // false: a fixed number of hunters that never die, to test the prey alone. true: they starve, grow old and breed.
  hunterLives: false, hunterLife: 150, hunterMaturity: 24, hunterCooldown: 26,

  // ---- Length of the lives. 1: today's game. k: everything slow in the body and the plants takes k times longer; steps, sight and reflexes unchanged.
  pace: 1,
  // The settings where two clocks meet. false: left to themselves; true: the rebalancing of the document (section 5).
  rebalanced: false, huntShare: 0.35,

  // ---- Off by default
  toxic: -1, poisonRate: 0.07, poisonTime: 5, flip: 0,
  fever: false, resistance: 0.26,
  swing: 0, year: 1800,
  cold: null,

  // ---- Learning. learn: share of a surprise kept at once (0: today's game).
  learn: 0, trace: 0.8, gamma: 0.9, exchange: 250, forget: 0.004, background: 0.3, placeSalience: 1, reach: [1, 0.5, 0.2, 0],
  // A fright goes to the place and what stands there, a sickness to what was eaten: one weight per signal, in data.
  outer: [0.15, 0.15, 0.15, 1, 1, 1, 1, 1, 1],
  // From others: share of what a witness keeps, share per second a young takes from its mother, pull of the mother, how much of a change is noticed.
  watch: 0, teach: 0, attach: 0, surprise: 0.08,
  // Half of the founders learn, half do not, no mutation (as evo.TestAdvantage); the price of learning is a share of the basal burn.
  duel: false, brainCost: 0.2,
  // Calculated but never acted on: the control of a duel, and the instinct of an animal that learns.
  silent: false,
};

/** The two strengths of learning measured in the document. */
export const LIGHT = { learn: 0.5, watch: 0.4, teach: 0.15 };
export const STRONG = { learn: 0.8, watch: 0.8, teach: 0.5, attach: 40, placeSalience: 0.3 };

export class World {
  constructor(options = {}) {
    const P = this.P = { ...DEFAULTS, ...options };
    this.slow = 1; this.keep = SIGNALS.map(() => P.trace);
    this.animals = []; this.hunters = [];
    this.setPace(P.pace);
    this.rng = makeRng(P.seed * 7919 + 13);
    this.N = P.W * P.H;
    this.time = 0; this.stepCount = 0; this.nextId = 1;
    this.buildGrid();
    const N = this.N;
    this.food = [new Float32Array(N), new Float32Array(N), new Float32Array(N)];
    this.cap = [new Float32Array(N), new Float32Array(N), new Float32Array(N)];
    this.trees = this.noise(4); this.shore = this.noise(4); this.blood = new Float32Array(N);
    const g = this.noise(3), r = this.noise(3), b = this.noise(3);
    for (let c = 0; c < N; c++) {
      this.cap[0][c] = P.rich * (25 + 65 * g[c]);
      this.cap[1][c] = r[c] > 0.6 ? 45 * P.rich : 0;
      this.cap[2][c] = b[c] > 0.6 ? 45 * P.rich : 0;
      for (let f = 0; f < 3; f++) { if (!this.open[c]) this.cap[f][c] = 0; this.food[f][c] = this.cap[f][c] * 0.8; }
    }
    this.preyAt = Array.from({ length: N }, () => []);
    this.huntersAt = new Int16Array(N);
    this.stats = { born: 0, deaths: { hunger: 0, age: 0, hunter: 0, poison: 0, fever: 0, cold: 0 }, fevers: 0, hunterDeaths: 0, hunterBirths: 0, walking: 0, alive: 0, attacks: 0, escapes: 0, lives: [], bites: [0, 0, 0] };
    for (let i = 0; i < P.founders; i++) {
      const a = this.addAnimal(this.land[this.rng.int(this.land.length)], null, 0.7);
      a.age = this.rng.range(0, P.lifespan * 0.6);
    }
    for (let i = 0; i < P.hunters; i++) this.addHunter(this.land[this.rng.int(this.land.length)]);
    this.onEvent = null;
  }

  buildGrid() {
    const { W, H } = this.P;
    const id = (q, r) => ((r % H + H) % H) * W + ((q % W + W) % W);
    this.around = [];
    // Odd-r offset coordinates on a torus (H even). Rings by breadth first, with the first step (GetRings).
    const near = (c) => {
      const r = Math.floor(c / W), q = c % W, o = r & 1;
      return [id(q + 1, r), id(q - 1, r), id(q + o, r - 1), id(q + o - 1, r - 1), id(q + o, r + 1), id(q + o - 1, r + 1)];
    };
    this.near = Array.from({ length: this.N }, (_, c) => near(c));
    // An island for the page (the measures were made on a torus): the sea is closed to everybody.
    this.open = new Uint8Array(this.N).fill(1);
    if (this.P.island) {
      const bump = this.noise(3);
      for (let c = 0; c < this.N; c++) {
        const r = Math.floor(c / W), x = ((c % W) + (r & 1) * 0.5 - (W - 0.5) / 2) / (W / 2), y = (r - (H - 1) / 2) / (H / 2);
        this.open[c] = Math.hypot(x, y) + 0.45 * (bump[c] - 0.5) < 0.86 ? 1 : 0;
      }
      // One land: what the coast cut off goes back to the sea.
      const middle = Math.floor(H / 2) * W + Math.floor(W / 2), land = new Set([middle]); this.open[middle] = 1;
      for (const c of land) for (const n of this.near[c]) if (this.open[n]) land.add(n);
      for (let c = 0; c < this.N; c++) this.open[c] = land.has(c) ? 1 : 0;
      this.near = this.near.map((l) => l.filter((n) => this.open[n]));
    }
    this.land = Array.from({ length: this.N }, (_, c) => c).filter((c) => this.open[c]);
    this.seen = [];
    for (let R = 0; R <= 3; R++) {
      this.seen[R] = Array.from({ length: this.N }, (_, c) => {
        const out = [{ cell: c, ring: 0, first: c }], done = new Set([c]);
        for (let k = 0; k < out.length; k++) {
          if (out[k].ring >= R) break;
          for (const n of this.near[out[k].cell]) if (!done.has(n)) { done.add(n); out.push({ cell: n, ring: out[k].ring + 1, first: out[k].ring === 0 ? n : out[k].first }); }
        }
        return out;
      });
    }
    // Distance up to 2 rings, for the places it remembers.
    this.close = Array.from({ length: this.N }, (_, c) => new Map(this.seen[3][c].map((s) => [s.cell, s.ring])));
  }

  // Rings between two cells of the torus.
  apart(a, b) {
    const { W, H } = this.P, cube = (c, dq, dr) => { const r = Math.floor(c / W) + dr * H, q = (c % W) + dq * W; return [q - (r - (r & 1)) / 2, r]; };
    const [x, z] = cube(a, 0, 0); let best = 1e9;
    for (const i of [-1, 0, 1]) for (const j of [-1, 0, 1]) { const [u, v] = cube(b, i, j); best = Math.min(best, (Math.abs(x - u) + Math.abs(z - v) + Math.abs(x + z - u - v)) / 2); }
    return best;
  }

  noise(rounds) {
    let v = Float32Array.from({ length: this.N }, () => this.rng());
    for (let k = 0; k < rounds; k++) v = v.map((x, c) => (x * 2 + this.near[c].reduce((s, n) => s + v[n], 0)) / (2 + this.near[c].length));
    let lo = Infinity, hi = -Infinity; for (const x of v) { lo = Math.min(lo, x); hi = Math.max(hi, x); }
    return v.map((x) => (x - lo) / (hi - lo));
  }

  addAnimal(cell, mother, energy) {
    const P = this.P, rng = this.rng;
    const a = {
      id: this.nextId++, cell, target: -1, progress: 0, energy: energy * P.mass * P.energyPerMass, health: 1, age: 0, life: P.lifespan * rng.range(1 - P.lifeJitter, 1 + P.lifeJitter),
      cooldown: 0, timer: rng.range(0, P.think), alive: true, eating: -1, poison: 0, mother: mother ? mother.id : -1, generation: mother ? mother.generation + 1 : 1,
      learns: mother ? mother.learns : P.duel ? this.nextId % 2 : 1,
      // What life changes: one number per signal, a few places, and what it expects.
      mind: new Float32Array(NS), traces: new Float32Array(NS), last: new Float32Array(NS), lastCell: cell, slots: [], felt: 0, feltAt: this.time, usual: 0, mood: 0,
      attacked: 0, witnessed: 0, ills: 0, thoughts: 0, crossed: 0, bornIn: cell, build: 0, fever: 0, immune: 0, bites: [0, 0, 0], late: [0, 0, 0], early: [0, 0, 0],
    };
    a.felt = this.wellbeing(a);
    this.animals.push(a); this.preyAt[cell].push(a);
    return a;
  }

  addHunter(cell) {
    const h = { cell, target: -1, progress: 0, energy: this.P.hEnergy * 0.7, timer: this.rng(), hunt: this.rng(), feed: 0 };
    if (this.P.hunterLives) Object.assign(h, { age: this.P.hunterMaturity, life: this.P.hunterLife * this.rng.range(0.85, 1.15), cooldown: this.P.hunterCooldown * this.rng() });
    this.hunters.push(h); this.huntersAt[cell]++; return h;
  }

  // Stretches every slow clock. In a world already living, each animal keeps its place in its life.
  setPace(k) {
    const P = this.P, f = k / this.slow; if (f === 1) return;
    for (const n of ['lifespan', 'maturity', 'reproCooldown', 'poisonTime', 'feedTime', 'hunterLife', 'hunterMaturity', 'hunterCooldown']) P[n] *= f;
    for (const n of ['baseBurn', 'eatRate', 'regen', 'poisonRate', 'hBurn', 'forget', 'teach']) P[n] /= f;
    // Where two clocks meet. A step keeps its price, a small gain is no longer worth a walk, chance walks and hunts follow the body, fewer hunts succeed (huntShare).
    if (P.rebalanced) { P.wander /= f; P.hWander /= f; P.huntInterval *= f; P.distancePenalty *= f > 1 ? 2.5 : 0.4; P.huntSuccess *= f > 1 ? P.huntShare : 1 / P.huntShare; }
    else { P.moveBurn /= f; P.hMove /= f; }
    P.gamma = P.gamma ** (1 / f); P.pace = this.slow = k; this.keep = SIGNALS.map((_, i) => (i < 3 ? P.trace ** (1 / k) : P.trace));
    for (const a of this.animals) { a.age *= f; a.life *= f; a.cooldown *= f; a.poison *= f; a.usual /= f; }
    for (const h of this.hunters) h.feed *= f;
  }

  // How far from death: the only thing an animal feels. Zero is death, whatever the cause.
  wellbeing(a) { return a.health * Math.sqrt(Math.max(0, a.energy) / (this.P.mass * this.P.energyPerMass)); }

  // What it perceives of a cell (the same list to judge a place and to learn from it).
  perceive(a, cell, out) {
    const prey = this.preyAt[cell], self = cell === a.cell ? 1 : 0, others = prey.length - self;
    out[GRASS] = this.food[0][cell] / 100; out[RED] = this.food[1][cell] / 50; out[BLUE] = this.food[2][cell] / 50;
    out[HUNTERS] = Math.min(2, this.huntersAt[cell]) / 2;
    out[KIN] = others > 0 ? 1 : 0; out[CROWD] = Math.min(5, others) / 5;
    out[TREES] = this.trees[cell]; out[SHORE] = this.shore[cell]; out[BLOOD] = this.blood[cell];
  }

  // Where it stands: what surrounds it is felt less than what it does (the food in its mouth) or what falls on it.
  experience(a, out) {
    this.perceive(a, a.cell, out);
    const k = this.P.background;
    for (let i = 0; i < NS; i++) out[i] *= k;
    for (let f = 0; f < 3; f++) if (a.eating === f) out[f] = 1;
    let near = this.huntersAt[a.cell];
    if (!near) for (const n of this.near[a.cell]) near += this.huntersAt[n];
    if (near) out[HUNTERS] = 1;
  }

  placeValue(a, cell) {
    let v = 0;
    for (const s of a.slots) { const d = this.close[cell].get(s.cell); if (d !== undefined) v += s.value * this.P.reach[d]; }
    return v;
  }

  // ---- THE RULE. "Better or worse than expected?" goes to whatever it was perceiving. Nothing here names a signal.
  learnFrom(a, x, surprise, share) {
    const P = this.P, rate = P.learn * a.learns * share;
    if (rate <= 0) return;
    let size = P.placeSalience; for (let i = 0; i < NS; i++) size += x[i] * x[i];
    const gain = rate * surprise / size;
    for (let i = 0; i < NS; i++) a.mind[i] += gain * x[i];
    if (Math.abs(surprise) >= P.surprise) {
      let slot = a.slots.find((s) => s.cell === a.cell);
      if (!slot) {
        slot = { cell: a.cell, value: 0, when: this.time };
        if (a.slots.length < SLOTS) a.slots.push(slot);
        else { let w = 0; for (let k = 1; k < a.slots.length; k++) if (Math.abs(a.slots[k].value) < Math.abs(a.slots[w].value)) w = k; a.slots[w] = slot; }
      }
      slot.value += gain * P.placeSalience; slot.when = this.time;
    }
  }

  // What it expects of a moment, with what it knows now.
  expect(a, x, cell) { let v = this.placeValue(a, cell); for (let i = 0; i < NS; i++) v += a.mind[i] * x[i]; return v; }

  // Called when it is about to decide, and when something falls on it (shock: the danger it just went through).
  feel(a, shock) {
    const P = this.P, now = this.wellbeing(a), span = Math.max(0.1, this.time - a.feltAt);
    const change = now - a.felt, x = this.X;
    this.experience(a, x);
    // A fright goes to the place and what stands there, a sickness to what was eaten (Garcia): one weight per signal, in data.
    if (shock) for (let i = 0; i < NS; i++) { x[i] *= P.outer[i]; a.traces[i] = Math.max(a.traces[i] * this.keep[i] * P.outer[i], x[i]); }
    // Lived by the body, then what that moment lets it hope or fear (an expectation is never told to others: rumours would feed themselves).
    const lived = change - a.usual * span + shock;
    const surprise = lived + P.gamma * this.expect(a, x, a.cell) - this.expect(a, a.last, a.lastCell);
    this.learnFrom(a, a.traces, surprise, 1);
    a.usual += (change / span - a.usual) * Math.min(1, 0.05 * span / this.slow);
    a.mood += (lived - a.mood) * Math.min(1, 0.15 * span);
    const keep = Math.exp(-P.forget * span);
    for (let i = 0; i < NS; i++) { a.mind[i] *= keep; a.traces[i] = Math.max(a.traces[i] * this.keep[i], x[i]); a.last[i] = x[i]; }
    for (const s of a.slots) s.value *= keep;
    a.lastCell = a.cell; a.felt = now; a.feltAt = this.time;
    // Others notice how much it has changed lately, however slowly: a sickness that settles shows as well as a wound.
    const shown = a.build = shock ? lived : a.build * Math.exp(-span / (12 * this.slow)) + lived;
    if (shock || Math.abs(shown) >= P.surprise) {
      if (this.onEvent) this.onEvent({ kind: shock ? 'fright' : 'surprise', animal: a, surprise: shown });
      if (P.watch > 0) this.shareWith(a, x, shown);
      a.build = 0;
    }
    return surprise;
  }

  // Those who see it learn a little of the same thing, by the same rule. A death teaches too: its well-being falls to zero.
  shareWith(a, x, surprise) {
    const tell = (o) => { if (o !== a && o.alive) { o.witnessed++; if (this.onEvent) this.onEvent({ kind: 'told', animal: o, surprise }); const home = o.cell; o.cell = a.cell; this.learnFrom(o, x, surprise, this.P.watch); o.cell = home; } };
    for (const o of this.preyAt[a.cell]) tell(o);
    for (const n of this.near[a.cell]) for (const o of this.preyAt[n]) tell(o);
  }

  chilled(cell) { const c = this.P.cold; return this.time >= c.from && this.time < c.from + c.last && (cell % this.P.W) < this.P.W / 2; }

  // Contacts, once per second of the body (UpdateEcology): a sickness that lasts longer is not caught more often.
  spreadFever() {
    const P = this.P, caught = [];
    for (const a of this.animals) {
      if (!a.alive || a.fever > 0 || a.immune > 0) continue;
      const here = this.preyAt[a.cell]; let sick = 0; for (const o of here) if (o !== a && o.fever > 0) sick++;
      const chance = (1 - P.resistance) * (sick ? 0.22 * sick : here.length >= 4 ? 0.0007 : 0);
      if (chance > 0 && this.rng() < chance) caught.push(a);
    }
    for (const a of caught) { a.fever = 24 * (1 - 0.4 * P.resistance); this.stats.fevers++; }
  }

  // Innate score of ChooseDestination, plus what life taught: exchange x (mind . signals).
  score(a, option, hunger, noise) {
    const P = this.P, cell = option.cell, x = this.Y;
    this.perceive(a, cell, x);
    const self = cell === a.cell ? 1 : 0, others = this.preyAt[cell].length - self;
    const food = this.food[0][cell] * P.worth[0] + this.food[1][cell] * P.worth[1] + this.food[2][cell] * P.worth[2];
    let s = food * (0.8 + 0.5 * hunger) + (others > 0 ? P.herd * P.sociability * P.crowdPenalty : 0) - P.distancePenalty * option.ring
      - P.fear * (0.75 + P.caution - 0.5 * P.aggression) * this.huntersAt[cell] - P.crowdPenalty * others + noise - (P.cold && this.chilled(cell) ? 2.5 * P.cold.stress : 0);
    if (P.attach > 0 && a.age < P.maturity && a.mother >= 0 && this.preyAt[cell].some((o) => o.id === a.mother)) s += P.attach;
    if (P.learn > 0 && !P.silent) {
      let learned = this.placeValue(a, cell);
      for (let i = 0; i < NS; i++) learned += a.mind[i] * x[i];
      s += P.exchange * learned;
    }
    return s;
  }

  choose(a, hunger, noisy) {
    let best = null, top = -Infinity;
    for (const o of this.seen[this.P.rings][a.cell]) {
      const s = this.score(a, o, hunger, noisy ? this.rng() * 2 : 0);
      if (s > top) { top = s; best = o; }
    }
    return best;
  }

  pickMeal(a) {
    const P = this.P; let best = -1, top = 0;
    for (let f = 0; f < 3; f++) {
      if (this.food[f][a.cell] <= P.minGraze) continue;
      // The game's rule (best worth), plus what it learned of that food; a food it dreads is left alone.
      const v = 40 * P.worth[f] + (P.learn > 0 && !P.silent ? P.exchange * a.mind[f] : 0);
      if (v > top) { top = v; best = f; }
    }
    return best;
  }

  move(a, cell) { const l = this.preyAt[a.cell]; l.splice(l.indexOf(a), 1); a.cell = cell; this.preyAt[cell].push(a); }

  kill(a, cause) {
    if (!a.alive) return;
    if (this.P.watch > 0 && cause !== 'age') { const x = this.X; this.experience(a, x); if (cause === 'hunter') for (let i = 0; i < NS; i++) x[i] *= this.P.outer[i]; this.shareWith(a, x, -Math.max(0.3, a.felt)); }
    a.alive = false; const l = this.preyAt[a.cell]; l.splice(l.indexOf(a), 1);
    this.stats.deaths[cause]++;
    if (cause === 'hunter') this.blood[a.cell] = 1;
    this.stats.lives.push({ age: a.age, cause, attacked: a.attacked, witnessed: a.witnessed, mind: Float32Array.from(a.mind), early: a.early, late: a.late, generation: a.generation, at: this.time, thoughts: a.thoughts, crossed: a.crossed, away: this.apart(a.bornIn, a.cell) });
    if (this.onEvent) this.onEvent({ kind: 'death', cause, animal: a });
  }

  stepAnimal(a) {
    const P = this.P, dt = P.dt, max = P.mass * P.energyPerMass;
    a.age += dt; a.cooldown -= dt;
    if (a.poison > 0) { a.poison -= dt; a.health -= P.poisonRate * dt; if (a.health <= 0) return this.kill(a, 'poison'); }
    else if (!(a.fever > 0) && !(P.cold && this.chilled(a.cell))) a.health = Math.min(1, a.health + P.regen * dt);
    let burn = P.baseBurn * (1 + (P.duel ? P.brainCost * a.learns : 0));
    this.stats.alive += dt; if (a.target >= 0) this.stats.walking += dt;
    if (P.cold && this.chilled(a.cell)) { burn += 0.12 * P.cold.stress / this.slow; a.health -= 0.006 * P.cold.stress * dt / this.slow; if (a.health <= 0) return this.kill(a, 'cold'); }
    if (P.fever) {
      a.immune -= dt / this.slow;
      if (a.fever > 0) { a.fever -= dt / this.slow; a.health -= 0.053 * (1 - P.resistance) * dt / this.slow; if (a.health <= 0) return this.kill(a, 'fever'); if (a.fever <= 0) a.immune = 45; }
    }
    if (a.target >= 0) {
      burn += P.moveBurn; a.progress += P.speed * dt; a.eating = -1;
      if (a.progress >= 1) { this.move(a, a.target); a.crossed++; a.target = -1; a.progress = 0; a.timer = 0; }
    } else {
      a.eating = -1;
      if (a.energy < max * 0.98) {
        const f = this.pickMeal(a);
        if (f >= 0) {
          const share = Math.max(1, this.preyAt[a.cell].length), stock = this.food[f];
          const eaten = Math.min(stock[a.cell] - P.minGraze * 0.5, P.eatRate * dt * (share > 1 ? 0.95 : 1));
          stock[a.cell] -= eaten; a.energy += eaten * P.plantValue * P.worth[f]; a.eating = f;
          a.bites[f] += eaten; this.stats.bites[f] += eaten; (a.age < 25 * P.pace ? a.early : a.late)[f] += eaten;
          if (f === P.toxic) { if (a.poison <= 0) a.ills++; a.poison = P.poisonTime; }
        }
      }
      if (a.age >= P.maturity && a.cooldown <= 0 && a.energy >= max * P.reproEnergy && this.preyAt[a.cell].length < P.maxPerCell && this.animals.length < P.maxAnimals) {
        const budget = P.energyPerMass * Math.sqrt(P.mass) * P.birthFraction, cost = budget / P.reproEfficiency;
        if (a.energy - cost >= max * 0.15) {
          a.energy -= cost; a.cooldown = P.reproCooldown; a.felt = this.wellbeing(a);
          this.newborn.push([a, budget / max]);
        }
      }
      a.timer -= dt;
      if (a.timer <= 0) {
        a.timer = P.think * this.rng.range(0.6, 1.4); a.thoughts++;
        if (P.learn > 0 && a.learns > 0) this.feel(a, 0);
        const hunger = 1 - a.energy / max;
        const satisfied = a.eating >= 0 && a.energy < max * 0.9 && this.huntersAt[a.cell] === 0;
        if (!satisfied) {
          if (this.rng() < P.wander * (1.5 - P.caution) && this.huntersAt[a.cell] === 0) { a.target = this.near[a.cell][this.rng.int(this.near[a.cell].length)]; a.progress = 0; }
          else { const o = this.choose(a, hunger, true); if (o.cell !== a.cell) { a.target = o.first; a.progress = 0; } }
        }
      }
    }
    // A young beside its mother takes after her (not in the genes: only while they are together).
    if (P.teach > 0 && a.learns > 0 && a.mother >= 0 && a.age < P.maturity) {
      const m = this.preyAt[a.cell].find((o) => o.id === a.mother);
      if (m) {
        const k = Math.min(1, P.teach * dt);
        for (let i = 0; i < NS; i++) a.mind[i] += (m.mind[i] - a.mind[i]) * k;
        for (const s of m.slots) {
          let mine = a.slots.find((t) => t.cell === s.cell);
          if (!mine && a.slots.length < SLOTS) { mine = { cell: s.cell, value: 0, when: this.time }; a.slots.push(mine); }
          if (mine) mine.value += (s.value - mine.value) * k;
        }
      }
    }
    a.energy = Math.min(max, a.energy - burn * dt);
    if (a.energy <= 0) this.kill(a, 'hunger'); else if (a.age >= a.life) this.kill(a, 'age');
  }

  stepHunter(h) {
    const P = this.P, dt = P.dt;
    h.hunt -= dt; h.feed -= dt;
    if (P.hunterLives) {
      h.age += dt; h.cooldown -= dt; h.energy -= (P.hBurn + (h.target >= 0 ? P.hMove : 0)) * dt;
      if (h.energy <= 0 || h.age >= h.life) { h.gone = true; this.huntersAt[h.cell]--; this.stats.hunterDeaths++; return; }
      if (h.target < 0 && h.feed <= 0 && h.age >= P.hunterMaturity && h.cooldown <= 0 && h.energy >= P.hEnergy * 0.7 && this.huntersAt[h.cell] < 3) {
        h.energy -= 47; h.cooldown = P.hunterCooldown; const y = this.addHunter(h.cell); y.age = 0; y.energy = 38; y.cooldown = 0; this.stats.hunterBirths++;
      }
    } else h.energy = Math.max(P.hEnergy * 0.3, h.energy - P.hBurn * dt);
    if (h.target >= 0) {
      h.progress += P.hSpeed * dt;
      if (h.progress >= 1) { this.huntersAt[h.cell]--; h.cell = h.target; this.huntersAt[h.cell]++; h.target = -1; h.progress = 0; h.timer = 0; }
      return;
    }
    if (h.feed > 0) return;
    const hungry = h.energy < P.hEnergy * P.hungerAt;
    if (hungry && h.hunt <= 0) {
      h.hunt = P.huntInterval * this.rng.range(0.8, 1.2);
      let list = this.preyAt[h.cell], pounce = false;
      if (!list.length) { list = this.near[h.cell].flatMap((n) => this.preyAt[n]); pounce = true; }
      if (list.length) {
        const prey = list[this.rng.int(list.length)];
        const adv = (x, y) => (x - y) / (0.25 + x + y);
        const guard = this.preyAt[prey.cell].length > 1;
        const chance = P.huntSuccess * (1 + adv(P.hSpeed, P.speed)) * (1 + 0.65 * adv(P.hMass, P.mass)) * (1 + 0.5 * adv(0.5, 0.4)) * (1 - 0.8 * 0.1 / 0.75)
          * (guard ? 1 - 0.38 * P.caution : 1) * (prey.target >= 0 ? 0.85 : prey.eating >= 0 ? 1.25 : 1) * (pounce ? 0.85 : 1);
        this.stats.attacks++;
        if (this.rng() < chance) { h.energy = Math.min(P.hEnergy, h.energy + P.mass * P.meat * (P.hunterLives ? Math.min(1, Math.max(0.35, prey.age / P.maturity)) : 1)); h.feed = P.feedTime; this.kill(prey, 'hunter'); return; }
        this.stats.escapes++; prey.attacked++; if (P.hunterLives) h.energy -= 0.5 * P.hMove;
        // The body of a prey that escapes does not change in the game: what it feels is the risk it ran, which the game already computes.
        if (P.learn > 0) this.feel(prey, -chance * this.wellbeing(prey));
        if (prey.target < 0) {
          let best = -1, top = -Infinity;
          for (const n of this.near[prey.cell]) { if (n === h.cell) continue; const s = -10 * this.huntersAt[n] - this.preyAt[n].length + this.rng(); if (s > top) { top = s; best = n; } }
          prey.target = best; prey.progress = 0;
        }
      }
    }
    h.timer -= dt;
    if (h.timer > 0) return;
    h.timer = P.think * this.rng.range(0.6, 1.4);
    if (!hungry && this.rng() < 0.85) return;
    const allowed = (c) => !P.zone || P.zone.has(c);
    if (this.rng() < P.hWander) { const c = this.near[h.cell][this.rng.int(this.near[h.cell].length)]; if (allowed(c)) { h.target = c; h.progress = 0; } return; }
    let best = null, top = -Infinity;
    for (const o of this.seen[P.hRings][h.cell]) {
      if (!allowed(o.cell)) continue;
      const s = (hungry ? P.preyAttraction * Math.min(3, this.preyAt[o.cell].length) : 0) - P.distancePenalty * o.ring - P.hCrowd * (this.huntersAt[o.cell] - (o.cell === h.cell ? 1 : 0)) + this.rng() * 2;
      if (s > top) { top = s; best = o; }
    }
    if (best && best.cell !== h.cell && allowed(best.first)) { h.target = best.first; h.progress = 0; }
  }

  growPlants(real) {
    const season = Math.sin(6.283185307 * this.time / this.P.year), dt = real / this.slow, grass = 1 + this.P.swing * season, fruit = 1 + 1.5 * this.P.swing * season;
    const N = this.N, g = this.food[0], cap = this.cap[0];
    for (let c = 0; c < N; c++) {
      let b = g[c]; const k = cap[c];
      if (b < k) { b += 0.04 * grass * b * (1 - b / k) * dt; if (b < k * 0.15) b += 0.015 * grass * k * dt; g[c] = Math.min(b, k); }
      for (let f = 1; f < 3; f++) { const s = this.food[f], q = this.cap[f][c]; if (s[c] < q) s[c] += (q - s[c]) * 0.03 * fruit * dt; }
      this.blood[c] *= 0.987;
    }
  }

  step() {
    this.X ??= new Float32Array(NS); this.Y ??= new Float32Array(NS);
    const P = this.P; this.newborn = [];
    if (P.flip > 0 && this.stepCount > 0 && this.stepCount % Math.round(P.flip / P.dt) === 0) P.toxic = P.toxic === RED ? BLUE : RED;
    if (this.stepCount % 2 === 0) this.growPlants(P.dt * 2);
    for (const h of [...this.hunters]) this.stepHunter(h);
    if (P.hunterLives) this.hunters = this.hunters.filter((h) => !h.gone);
    if (P.fever && this.stepCount % (P.rebalanced ? 10 * this.slow : 10) === 0) this.spreadFever();
    for (const a of this.animals) if (a.alive) this.stepAnimal(a);
    for (const [m, e] of this.newborn) if (m.alive) { this.addAnimal(m.cell, m, e); this.stats.born++; }
    this.animals = this.animals.filter((a) => a.alive);
    this.stepCount++; this.time = this.stepCount * P.dt;
  }

  run(seconds) { const n = Math.round(seconds / this.P.dt); for (let i = 0; i < n; i++) this.step(); return this; }
}

/**
 * Les patterns du MM-RYTM (2026-10-05, Mika : "pour la RYTM on peut placer
 * des patterns, et d'ailleurs on peut rajouter des sequences comme le fait
 * la Elektron Digitakt") : seize emplacements, A01 a A16, chacun un motif
 * entier (les dix voix, leurs velocites) ; le motif qui joue (audio/
 * pattern.ts) est celui de l'emplacement courant, et chaque changement y
 * est garde. Une CHAINE : des patterns joues l'un apres l'autre, une mesure
 * chacun, en boucle, comme le chain mode d'une Digitakt.
 * - EDIT (sur la machine, les seize steps sont les emplacements) : taper un
 *   pattern le choisit ; a l'arret tout de suite, en lecture a la fin de la
 *   mesure (NEXT). Taper d'autres patterns dans les deux secondes les
 *   ajoute a la suite : la chaine (A01 > A03 > A02...). Tenir un
 *   emplacement vide y copie le pattern courant.
 * - L'horloge (audio/clock.ts onBar) previent avant de programmer le
 *   premier pas de chaque mesure : le pattern suivant de la chaine (ou
 *   celui qui attend) est pose a ce moment, ses coups partent a l'heure.
 * Retenu sous mm.v4.patterns.1 (les emplacements, le courant, la chaine).
 * Les verrous (2026-10-08, l'etape R2, audio/locks.ts) : chaque emplacement
 * garde aussi ceux de ses pas (locks, a cote des slots ; une sauvegarde
 * d'avant n'en a pas : aucun) ; changer de pattern pose les siens, la copie
 * d'un emplacement les copie.
 * Les banques A a H (V.5.2, 2026-10-30, docs/v4/digitakt-d3a-spec.md section 1) : 128 emplacements, 8 banques de 16, A01 a
 * H16 ; la grille montre les 16 de la banque affichee (bank, jamais retenue : au chargement celle du pattern courant). Une
 * sauvegarde d'avant (16 emplacements) se relit en banque A, B a H vides : meme cle, tableaux de 128.
 */

import { clock } from '../audio/clock';
import { anyLocks, cleanLocks, sameLocks, type Locks } from '../audio/locks';
import { INSTRUMENTS, STEP_COUNT, cleanPmutes, extraRows, pattern, type PagesMore, type Steps } from '../audio/pattern';
import { TRACK_KEYS } from '../audio/tracks';
import { anyTrigs, cleanTrigs, sameTrigs, type TrigSet } from '../audio/trig';
import { DT2_FACE, DT_FACE, type Inst } from '../theme';
import { NO_SCENES, anyScenes, cleanScenes, sameScenes, toStored, type SceneSet } from '../rytm/sceneData';

export const PATTERN_SLOTS = 128;
/** Les banques (V.5.2) : 8 de 16 patterns, A a H. */
export const BANKS = 8;
export const BANK_SIZE = 16;
/** La chaine : 64 patterns au plus, de banques differentes s'il le faut. */
export const CHAIN_MAX = 64;
/** Taper un autre pattern dans ce delai l'ajoute a la chaine. */
export const CHAIN_MS = 2000;
const KEY = 'mm.v4.patterns.1';
const SAVE_MS = 400;
const STEPS_RE = /^[0-9]{16}$/;

export interface PatternsState {
  /** les seize emplacements ; null : vide (jamais ecrit) */
  slots: readonly (Steps | null)[];
  /** les verrous de chaque emplacement (2026-10-08) ; null : aucun */
  locks: readonly (Readonly<Locks> | null)[];
  /** les scenes A et B de chaque emplacement (2026-10-27, la phase 2) ; null : aucune */
  scenes: readonly (SceneSet | null)[];
  /** le mute de chaque pattern (V.5.0, 2026-10-29, FUNC + TRK deux fois) ; null : aucune voix coupee */
  pmutes: readonly (readonly Inst[] | null)[];
  /** les reglages de trig par defaut de chaque pattern (V.5.1, 2026-10-29, la page TRIG sans pas tenu) ; null : tous au depart */
  trigs: readonly (Readonly<TrigSet> | null)[];
  /** l'emplacement qui joue (et qu'on edite) */
  cur: number;
  /** la chaine : au moins un pattern (le courant seul : pas de chaine) */
  chain: readonly number[];
  /** sa position (la mesure en cours) */
  pos: number;
  /** le pattern qui attend la fin de la mesure (lecture), -1 aucun */
  next: number;
  /** la banque affichee (V.5.2), 0 a 7 ; jamais retenue */
  bank: number;
}

/** La banque d'un emplacement (0 : A). */
export const bankOf = (i: number): number => Math.max(0, Math.min(BANKS - 1, Math.floor(i / BANK_SIZE)));
/** Le nom d'une banque : A a H. */
export const bankName = (b: number): string => 'ABCDEFGH'[Math.max(0, Math.min(BANKS - 1, b))];
/** Le nom d'un emplacement : A01 a H16. */
export const slotName = (i: number): string => `${bankName(bankOf(i))}${String((i % BANK_SIZE) + 1).padStart(2, '0')}`;

const emptySteps = (): Steps => Object.fromEntries(INSTRUMENTS.map((k) => [k, '0'.repeat(STEP_COUNT)])) as Steps;
// Les 16 pistes (V.5.9) : une rangee 9 a 16 absente est vide
const isEmpty = (s: Steps): boolean => TRACK_KEYS.every((k) => /^0*$/.test(s[k] ?? ''));
const sameSteps = (a: Steps, b: Steps): boolean => TRACK_KEYS.every((k) => (a[k] ?? '') === (b[k] ?? ''));

function validSteps(x: unknown): Steps | null {
  if (!x || typeof x !== 'object') return null;
  const o = x as Record<string, unknown>;
  const out = {} as Steps;
  for (const k of INSTRUMENTS) {
    const v = o[k];
    out[k] = typeof v === 'string' && STEPS_RE.test(v) ? v : '0'.repeat(STEP_COUNT);
  }
  // Les rangees des pistes 9 a 16 (V.5.9) : celles qui servent ; une sauvegarde d'avant n'en a pas
  return Object.assign(out, extraRows(o));
}

/**
 * Les champs d'une sauvegarde que cette version ne connait pas (V.5.9, cahier 4.5 : ceux de V.6.1 et V.6.2, les pas 17 a
 * 128 de chaque emplacement par exemple) : recopies tels quels a chaque ecriture, pour qu'un retour arriere ne perde rien.
 */
const KNOWN_KEYS = new Set(['slots', 'locks', 'scenes', 'pmutes', 'trigs', 'cur', 'chain', 'more']);
/**
 * Les pages 2 a 4 de chaque emplacement (2026-12-06, PAGE du plugin) : sa longueur et ses pas 17 a 64 (audio/pattern.ts
 * PagesMore) ; null : 16 pas. A cote de l'etat (qui garde les 16 premiers pas de chaque emplacement).
 */
let slotMore: (PagesMore | null)[] = [];
const cleanMore = (v: unknown): PagesMore | null => {
  if (!v || typeof v !== 'object') return null;
  const o = v as { len?: unknown; pages?: unknown };
  if (typeof o.len !== 'number' || !Number.isInteger(o.len) || o.len <= STEP_COUNT || o.len > 64) return null;
  const pages: Record<string, string> = {};
  if (o.pages && typeof o.pages === 'object') for (const [k, r] of Object.entries(o.pages as Record<string, unknown>)) if (typeof r === 'string' && /^[0-9]{16,48}$/.test(r)) pages[k] = r;
  return Object.keys(pages).length > 0 ? { len: o.len, pages } : { len: o.len };
};
const sameMore = (a: PagesMore | null | undefined, b: PagesMore | null | undefined): boolean => JSON.stringify(a ?? null) === JSON.stringify(b ?? null);
let unknownKeys: Record<string, unknown> = {};

/** Les verrous a garder dans un emplacement : null sans verrou (le JSON reste court). */
// Au moins un verrou (anyLocks : la forme v des verrous de R3 seule n'en est pas un)
const keepLocks = (l: Readonly<Locks> | null | undefined): Readonly<Locks> | null => (l && anyLocks(l) ? l : null);
/** Les scenes a garder dans un emplacement : null sans scene. */
const keepScenes = (s: SceneSet | null | undefined): SceneSet | null => (s && anyScenes(s) ? s : null);
const sameKept = (a: SceneSet | null, b: SceneSet | null): boolean => a === b || (!!a && !!b && sameScenes(a, b));
/** Le mute d'un pattern a garder : null sans voix coupee. */
const keepPmutes = (m: readonly Inst[] | null | undefined): readonly Inst[] | null => (m && m.length > 0 ? [...m] : null);
const samePm = (a: readonly Inst[] | null, b: readonly Inst[] | null): boolean => (a ?? []).join() === (b ?? []).join();
/** Les reglages de trig d'un pattern a garder : null s'ils sont tous au depart. */
const keepTrigs = (t: Readonly<TrigSet> | null | undefined): Readonly<TrigSet> | null => (t && anyTrigs(t) ? t : null);

function load(): PatternsState {
  const slots: (Steps | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
  const locks: (Readonly<Locks> | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
  const scenes: (SceneSet | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
  const pmutes: (readonly Inst[] | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
  const trigs: (Readonly<TrigSet> | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
  let cur = 0;
  let chain: number[] = [0];
  slotMore = Array.from({ length: PATTERN_SLOTS }, () => null);
  try {
    const raw = JSON.parse(window.localStorage.getItem(KEY) ?? 'null') as { slots?: unknown[]; locks?: unknown[]; scenes?: unknown[]; pmutes?: unknown[]; trigs?: unknown[]; cur?: unknown; chain?: unknown[]; more?: unknown[] } | null;
    if (raw && Array.isArray(raw.slots)) {
      unknownKeys = Object.fromEntries(Object.entries(raw).filter(([k]) => !KNOWN_KEYS.has(k)));
      for (let i = 0; i < PATTERN_SLOTS; i += 1) slots[i] = raw.slots[i] ? validSteps(raw.slots[i]) : null;
      // Une sauvegarde d'avant les verrous (2026-10-08) : aucun
      if (Array.isArray(raw.locks)) for (let i = 0; i < PATTERN_SLOTS; i += 1) locks[i] = cleanLocks(raw.locks[i]);
      // Les scenes (2026-10-27) : une sauvegarde d'avant n'en a pas ; une illisible part, jamais une exception
      if (Array.isArray(raw.scenes)) for (let i = 0; i < PATTERN_SLOTS; i += 1) scenes[i] = keepScenes(cleanScenes(raw.scenes[i]));
      // Le mute de chaque pattern (V.5.0) : une sauvegarde d'avant n'en a pas
      if (Array.isArray(raw.pmutes)) for (let i = 0; i < PATTERN_SLOTS; i += 1) pmutes[i] = keepPmutes(cleanPmutes(raw.pmutes[i]));
      // Les reglages de trig de chaque pattern (V.5.1) : une sauvegarde d'avant n'en a pas
      if (Array.isArray(raw.trigs)) for (let i = 0; i < PATTERN_SLOTS; i += 1) trigs[i] = keepTrigs(cleanTrigs(raw.trigs[i]));
      // Les pages 2 a 4 (2026-12-06)
      if (Array.isArray(raw.more)) for (let i = 0; i < PATTERN_SLOTS; i += 1) slotMore[i] = cleanMore(raw.more[i]);
      if (Number.isInteger(raw.cur) && (raw.cur as number) >= 0 && (raw.cur as number) < PATTERN_SLOTS) cur = raw.cur as number;
      if (Array.isArray(raw.chain)) {
        const c = raw.chain.filter((v): v is number => Number.isInteger(v) && (v as number) >= 0 && (v as number) < PATTERN_SLOTS).slice(0, CHAIN_MAX);
        if (c.length > 0) chain = c;
      }
    }
  } catch {
    /* rien de retenu */
  }
  // Le motif du moment (retenu par audio/pattern.ts) est celui de l'emplacement courant, ses verrous aussi
  slots[cur] = { ...pattern.page0Steps() };
  slotMore[cur] = pattern.pagesMore();
  locks[cur] = keepLocks(pattern.get().locks);
  scenes[cur] = keepScenes(pattern.scenes.get());
  pmutes[cur] = keepPmutes(pattern.get().pmutes);
  trigs[cur] = keepTrigs(pattern.get().trigs);
  if (!chain.includes(cur)) chain = [cur];
  return { slots, locks, scenes, pmutes, trigs, cur, chain, pos: Math.max(0, chain.indexOf(cur)), next: -1, bank: bankOf(cur) };
}

let state: PatternsState = typeof window === 'undefined' ? { slots: [], locks: [], scenes: [], pmutes: [], trigs: [], cur: 0, chain: [0], pos: 0, next: -1, bank: 0 } : load();
const listeners = new Set<() => void>();
let saveTimer = 0;
/** le motif pose par nous (un changement de pattern) : pas une edition a garder */
let loading = false;
let lastTap = -Infinity;

function save(): void {
  window.clearTimeout(saveTimer);
  saveTimer = window.setTimeout(() => {
    try {
      // Les verrous seulement s'il y en a (une sauvegarde sans verrou reste celle d'avant)
      const locks = state.locks.some((l) => l !== null) ? state.locks : undefined;
      // Les scenes de meme (2026-10-27) : une sauvegarde sans scene reste octet pour octet celle d'avant
      const scenes = state.scenes.some((s) => s !== null) ? state.scenes.map((s) => (s ? (toStored(s) ?? null) : null)) : undefined;
      // Les mutes des patterns de meme (V.5.0)
      const pmutes = state.pmutes.some((m) => m !== null) ? state.pmutes : undefined;
      // Les reglages de trig de meme (V.5.1)
      const trigs = state.trigs.some((t) => t !== null) ? state.trigs : undefined;
      const more = slotMore.some((m) => m !== null) ? slotMore : undefined;
      window.localStorage.setItem(KEY, JSON.stringify({ slots: state.slots, ...(locks ? { locks } : {}), ...(scenes ? { scenes } : {}), ...(pmutes ? { pmutes } : {}), ...(trigs ? { trigs } : {}), ...(more ? { more } : {}), cur: state.cur, chain: state.chain, ...unknownKeys }));
    } catch {
      /* stockage indisponible : les patterns vivent pour la visite */
    }
  }, SAVE_MS);
}

function setState(next: PatternsState, keep = true): void {
  state = next;
  if (keep) save();
  listeners.forEach((fn) => fn());
}

/** Pose le pattern i dans le motif qui joue (ses coups et leurs verrous, rien d'autre : tempo, effets et kit restent). */
function apply(i: number): void {
  const steps = state.slots[i] ?? emptySteps();
  loading = true;
  pattern.replace(steps, state.locks[i] ?? {});
  // Ses pages 2 a 4 (2026-12-06)
  pattern.loadPages(slotMore[i] ?? null);
  // Son mute (V.5.0, 2026-10-29) : celui du pattern pose
  pattern.setPmutes(state.pmutes[i] ?? []);
  // Ses reglages de trig (V.5.1) : ceux du pattern pose
  pattern.setTrigs(state.trigs[i]);
  // Ses scenes (2026-10-27), a l'heure de la mesure qui commence (le bus tombe sur le temps fort) ; a l'arret tout de suite
  pattern.scenes.replace(state.scenes[i] ?? NO_SCENES, clock.barAt());
  loading = false;
}

// Chaque edition du motif (ses pas, ses verrous) est gardee dans l'emplacement courant
if (typeof window !== 'undefined') {
  pattern.subscribe(() => {
    if (loading) return;
    const { locks, pmutes, trigs } = pattern.get();
    // Les 16 premiers pas, quelle que soit la page editee ; les pages 2 a 4 a cote (2026-12-06)
    const steps = pattern.page0Steps();
    const pm = pattern.pagesMore();
    if (!sameMore(slotMore[state.cur], pm)) {
      slotMore[state.cur] = pm;
      save();
    }
    const had = state.slots[state.cur];
    const sameL = sameLocks(state.locks[state.cur], keepLocks(locks));
    // Le mute du pattern (V.5.0) : garde dans l'emplacement courant, comme ses verrous
    let sameM = samePm(state.pmutes[state.cur] ?? null, keepPmutes(pmutes));
    if (!sameM) {
      const pm = state.pmutes.slice();
      pm[state.cur] = keepPmutes(pmutes);
      state = { ...state, pmutes: pm };
    }
    // Ses reglages de trig (V.5.1) : de meme
    if (!sameTrigs(state.trigs[state.cur] ?? null, keepTrigs(trigs))) {
      const tr = state.trigs.slice();
      tr[state.cur] = keepTrigs(trigs);
      state = { ...state, trigs: tr };
      sameM = false;
    }
    if (had && sameSteps(had, steps) && sameL) {
      if (!sameM) setState({ ...state });
      return;
    }
    if (!had && isEmpty(steps) && sameL) {
      if (!sameM) setState({ ...state });
      return;
    }
    const slots = state.slots.slice();
    slots[state.cur] = isEmpty(steps) && !had && !keepLocks(locks) ? null : { ...steps };
    const ls = state.locks.slice();
    ls[state.cur] = keepLocks(locks);
    setState({ ...state, slots, locks: ls });
  });
  // Ses scenes aussi (2026-10-27) : leurs propres ecouteurs, pas ceux du motif
  pattern.scenes.subscribe(() => {
    if (loading) return;
    const s = keepScenes(pattern.scenes.get());
    if (sameKept(state.scenes[state.cur] ?? null, s)) return;
    const sc = state.scenes.slice();
    sc[state.cur] = s;
    setState({ ...state, scenes: sc });
  });
}

/**
 * Ce qu'etait la chaine avant le dernier debut de mesure (V.5.0, la revue de D1, G3) : une pause avant que cette mesure ne
 * s'entende y revient (unbar) ; null : rien a rendre.
 */
let beforeBar: { cur: number; pos: number; next: number } | null = null;

/** Passe au pattern i tout de suite (a l'arret, ou au debut d'une mesure). */
function switchTo(i: number, pos: number): void {
  if (i !== state.cur) {
    apply(i);
    // Le compteur de passages repart a 1 (V.5.1, les conditions A:B et 1ST : un changement de pattern est un lancement)
    clock.resetPass();
  }
  setState({ ...state, cur: i, pos, next: -1 });
}

export const patterns = {
  get: (): PatternsState => state,
  subscribe(fn: () => void): () => void {
    listeners.add(fn);
    return () => {
      listeners.delete(fn);
    };
  },
  /** Un emplacement a-t-il des coups. */
  filled(i: number): boolean {
    const s = state.slots[i];
    return !!s && !isEmpty(s);
  },
  /**
   * EDIT, un emplacement touche : il devient le pattern (a l'arret tout de
   * suite, en lecture a la fin de la mesure) ; dans les CHAIN_MS du
   * precedent, il s'ajoute a la chaine. Renvoie ce qui s'est passe.
   */
  tap(i: number, running: boolean, now = performance.now()): 'chain' | 'next' | 'now' {
    if (i < 0 || i >= PATTERN_SLOTS) return 'now';
    const chaining = now - lastTap < CHAIN_MS && state.chain.length < CHAIN_MAX;
    lastTap = now;
    const bank = bankOf(i);
    if (chaining) {
      setState({ ...state, chain: [...state.chain, i], bank });
      return 'chain';
    }
    if (running) {
      setState({ ...state, chain: [i], next: i === state.cur ? -1 : i, bank });
      return 'next';
    }
    if (i !== state.cur) apply(i);
    setState({ ...state, cur: i, chain: [i], pos: 0, next: -1, bank });
    return 'now';
  },
  /** La banque affichee (V.5.2, FUNC + PTN, rytm:bank:<b>) : la grille montre ses 16 patterns. */
  setBank(b: number): void {
    const n = Math.max(0, Math.min(BANKS - 1, Math.round(b)));
    if (n !== state.bank) setState({ ...state, bank: n }, false);
  },
  /** La banque que montre la grille : l'affichee au desktop, celle du pattern courant au telephone (il n'a pas de BANK). */
  shown: (): number => (DT_FACE ? state.bank : bankOf(state.cur)),
  /** L'emplacement du pas k (0 a 15) de la grille : celui de la banque montree. */
  slotAt: (k: number): number => patterns.shown() * BANK_SIZE + Math.max(0, Math.min(BANK_SIZE - 1, Math.round(k))),
  /** Une banque a-t-elle au moins un pattern plein (la vue BANK). */
  bankFilled(b: number): boolean {
    for (let i = b * BANK_SIZE; i < (b + 1) * BANK_SIZE; i += 1) if (patterns.filled(i)) return true;
    return false;
  },
  /**
   * UNDO (state/undo.ts, 2026-10-11) : l'emplacement d'une etape devient tout de suite le courant (meme en lecture),
   * seul dans sa chaine, pour que l'etape s'y pose au lieu de ne rien changer a celui qu'on regarde.
   */
  select(i: number): void {
    if (i < 0 || i >= PATTERN_SLOTS || (i === state.cur && state.chain.length === 1 && state.next < 0)) return;
    if (i !== state.cur) apply(i);
    setState({ ...state, cur: i, chain: [i], pos: 0, next: -1, bank: bankOf(i) });
  },
  /** Tenir un emplacement vide : il recoit une copie du pattern courant ; false s'il est plein (ou le courant vide). */
  copyTo(i: number): boolean {
    if (i < 0 || i >= PATTERN_SLOTS || patterns.filled(i) || isEmpty(pattern.page0Steps())) return false;
    const slots = state.slots.slice();
    slots[i] = { ...pattern.page0Steps() };
    slotMore[i] = pattern.pagesMore();
    // Ses verrous aussi (2026-10-08)
    const locks = state.locks.slice();
    locks[i] = keepLocks(pattern.get().locks);
    // Ses scenes aussi (2026-10-27)
    const scenes = state.scenes.slice();
    scenes[i] = keepScenes(pattern.scenes.get());
    // Son mute aussi (V.5.0)
    const pmutes = state.pmutes.slice();
    pmutes[i] = keepPmutes(pattern.get().pmutes);
    // Ses reglages de trig aussi (V.5.1)
    const trigs = state.trigs.slice();
    trigs[i] = keepTrigs(pattern.get().trigs);
    setState({ ...state, slots, locks, scenes, pmutes, trigs });
    return true;
  },
  /** La chaine redevient le pattern courant seul. */
  /**
   * Le plugin (2026-11-08) : son moteur joue les patterns (le changement a la fin du pattern, un program change d'Ableton) ;
   * la face suit celui qu'il joue, comme au debut d'une mesure (ses pas, ses verrous, ses scenes posees), sans rien
   * programmer.
   */
  follow(i: number): void {
    if (i < 0 || i >= PATTERN_SLOTS || (i === state.cur && state.next < 0)) return;
    const c = state.chain;
    switchTo(i, Math.max(0, c.indexOf(i)));
  },
  unchain(): void {
    if (state.chain.length === 1 && state.chain[0] === state.cur) return;
    setState({ ...state, chain: [state.cur], pos: 0, next: -1 });
  },
  /**
   * Le debut d'une mesure (audio/clock.ts, avant d'en programmer le premier
   * pas) : le pattern qui attend, ou le suivant de la chaine. first : le
   * premier pas d'une lecture (la chaine repart de son debut).
   */
  bar(first: boolean): void {
    const c = state.chain;
    beforeBar = { cur: state.cur, pos: state.pos, next: state.next };
    if (first) {
      if (c.length > 1 && state.cur !== c[0]) switchTo(c[0], 0);
      else if (state.next >= 0) switchTo(state.next, 0);
      return;
    }
    if (state.next >= 0) {
      switchTo(state.next, Math.max(0, c.indexOf(state.next)));
      return;
    }
    if (c.length > 1) {
      const pos = (state.pos + 1) % c.length;
      switchTo(c[pos], pos);
    }
  },
  /** La pause avant que la mesure annoncee ne s'entende (audio/clock.ts onUnbar) : la chaine revient a ce qu'elle etait. */
  unbar(): void {
    const b = beforeBar;
    beforeBar = null;
    if (!b) return;
    if (b.cur !== state.cur) apply(b.cur);
    setState({ ...state, cur: b.cur, pos: b.pos, next: b.next });
  },
  /** Les pas et les verrous retenus d'un emplacement (V.5.3, LIVE REC : un emplacement qui n'est pas le courant). */
  stepsOf: (i: number): Steps => state.slots[i] ?? emptySteps(),
  /** La longueur et les pages 2 a 4 de l'emplacement i (null : 16 pas). */
  moreOf: (i: number): PagesMore | null => slotMore[i] ?? null,
  locksOf: (i: number): Readonly<Locks> => state.locks[i] ?? {},
  /**
   * LIVE REC (V.5.3, la revue de D3b R9) : un emplacement qui n'est pas le courant recoit une frappe, un verrou ou un
   * effacement (la fin de la mesure qu'on entend, quand la chaine a deja pose le pattern suivant) ; le courant passe par
   * le motif (audio/pattern.ts), jamais par ici.
   */
  writeSlot(i: number, steps: Steps, locks: Readonly<Locks>): void {
    if (i < 0 || i >= PATTERN_SLOTS || i === state.cur) return;
    const had = state.slots[i];
    const l = keepLocks(locks);
    if (sameLocks(state.locks[i], l) && (had ? sameSteps(had, steps) : isEmpty(steps))) return;
    const slots = state.slots.slice();
    slots[i] = isEmpty(steps) && !had && !l ? null : { ...steps };
    const ls = state.locks.slice();
    ls[i] = l;
    setState({ ...state, slots, locks: ls });
  },
  /**
   * UNDO dans une chaine (V.5.3, la revue de D3b R12) : la part d'un emplacement de la chaine qui n'est pas le courant (ses
   * pas, ses verrous, ses scenes, son mute, ses reglages de trig) est rendue sans en changer ; la chaine continue.
   */
  restoreSlot(i: number, part: { steps?: unknown; locks?: unknown; scenes?: unknown; pmutes?: unknown; trigs?: unknown }): void {
    if (i < 0 || i >= PATTERN_SLOTS || i === state.cur) return;
    const steps = validSteps(part.steps) ?? emptySteps();
    const l = keepLocks(cleanLocks(part.locks));
    const slots = state.slots.slice();
    slots[i] = isEmpty(steps) && !l ? null : steps;
    const locks = state.locks.slice();
    locks[i] = l;
    const scenes = state.scenes.slice();
    scenes[i] = keepScenes(cleanScenes(part.scenes));
    const pmutes = state.pmutes.slice();
    pmutes[i] = keepPmutes(cleanPmutes(part.pmutes));
    const trigs = state.trigs.slice();
    trigs[i] = keepTrigs(cleanTrigs(part.trigs));
    setState({ ...state, slots, locks, scenes, pmutes, trigs });
  },
  /** Tests : tout vide, A01 courant (le motif du moment). */
  reset(): void {
    window.clearTimeout(saveTimer);
    lastTap = -Infinity;
    const slots: (Steps | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
    slots[0] = { ...pattern.page0Steps() };
    slotMore = Array.from({ length: PATTERN_SLOTS }, () => null);
    slotMore[0] = pattern.pagesMore();
    const locks: (Readonly<Locks> | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
    locks[0] = keepLocks(pattern.get().locks);
    const scenes: (SceneSet | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
    scenes[0] = keepScenes(pattern.scenes.get());
    const pmutes: (readonly Inst[] | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
    pmutes[0] = keepPmutes(pattern.get().pmutes);
    const trigs: (Readonly<TrigSet> | null)[] = Array.from({ length: PATTERN_SLOTS }, () => null);
    trigs[0] = keepTrigs(pattern.get().trigs);
    setState({ slots, locks, scenes, pmutes, trigs, cur: 0, chain: [0], pos: 0, next: -1, bank: 0 });
  },
};

/**
 * La grille d'une banque (V.5.2) : ses 16 patterns en indices de la grille (0 a 15) ; le courant et celui qui attend, -1
 * s'ils sont dans une autre banque ; la chaine garde sa longueur (-1 a la place d'un pattern d'une autre banque).
 */
export function bankGrid(b: number, s: PatternsState = state): { cur: number; next: number; chain: number[]; filled: boolean[] } {
  const local = (i: number): number => (i >= 0 && bankOf(i) === b ? i % BANK_SIZE : -1);
  return { cur: local(s.cur), next: local(s.next), chain: s.chain.map(local), filled: Array.from({ length: BANK_SIZE }, (_, k) => patterns.filled(b * BANK_SIZE + k)) };
}

/**
 * La vue BANK (V.5.2, FUNC + PTN) sur les memes 16 pas : les pas 1 a 8 sont les banques ; cur : celle du pattern qui joue,
 * next : la banque affichee si ce n'est pas elle (elle clignote), filled : celles qui ont des patterns.
 */
export function banksGrid(s: PatternsState = state): { cur: number; next: number; chain: number[]; filled: boolean[] } {
  const cur = bankOf(s.cur);
  // La face DT2 (V.6.0, la lane B4, cahier dt2 3.3) : les banques A a H sont sur les TRIG 9 a 16
  if (DT2_FACE) return { cur: cur + 8, next: s.bank !== cur ? s.bank + 8 : -1, chain: [], filled: Array.from({ length: BANK_SIZE }, (_, k) => k >= 8 && k - 8 < BANKS && patterns.bankFilled(k - 8)) };
  return { cur, next: s.bank !== cur ? s.bank : -1, chain: [], filled: Array.from({ length: BANK_SIZE }, (_, k) => k < BANKS && patterns.bankFilled(k)) };
}

// La chaine avance avec l'horloge du MM-RYTM
clock.onBar((first) => patterns.bar(first));
clock.onUnbar(() => patterns.unbar());
// La condition LST (V.5.1) : un changement de pattern est prevu a la fin de cette mesure (un pattern qui attend, une chaine) ;
// quand cela change en cours de mesure (un pattern tape en lecture), les pas a venir l'entendent tout de suite
const lastNow = (): boolean => (state.next >= 0 && state.next !== state.cur) || state.chain.length > 1;
clock.lastPass(lastNow);
// Chaque pas programme retient l'emplacement de sa mesure (V.5.3, la revue de D3b R9 : LIVE REC ecrit dans celui qu'on entend)
clock.slotOf(() => state.cur);
let lastWas = lastNow();
listeners.add(() => {
  const l = lastNow();
  if (l === lastWas) return;
  lastWas = l;
  clock.refresh();
});

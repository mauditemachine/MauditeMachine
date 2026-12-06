/**
 * La selection des pas (2026-12-06, Mika : "quand on clic shift + une touche on peut selectionner et copier ce que nous
 * voulons") : Maj + clic sur un pas l'ajoute a la selection (ou l'en retire) ; Cmd/Ctrl + C ou la touche COPY copie les pas
 * choisis de la piste active (leur velocite, leurs P-LOCK et leurs conditions) ; Cmd/Ctrl + V ou PASTE les colle sur la piste
 * active, a partir du premier pas choisi (sans choix : aux memes places) ; Suppr efface les pas choisis ; Echap vide le choix.
 * Une etape d'UNDO par collage ou effacement. Sur la page de pas affichee (PAGE).
 */

import { pattern } from '../../audio/pattern';
import type { Locks } from '../../audio/locks';
import { TRACK_KEYS, TRACK_NAMES, type TrackKey } from '../../audio/tracks';
import { lcdMessage } from '../../state/lcdMessage';
import { activeTrack } from '../../state/trk';
import { undo } from '../../state/undo';
import { stepClip } from '../../actions/internal/keys60';

interface Cell {
  off: number;
  vel: number;
  lock: unknown;
}
let sel: number[] = [];
let selKey = '';
let clip: { cells: Cell[]; from: TrackKey; base: number } | null = null;
const listeners = new Set<() => void>();
const emit = (): void => listeners.forEach((fn) => fn());
const keyNow = (): string => `${activeTrack.get() ?? ''}:${pattern.editPage()}`;
const name = (k: TrackKey): string => TRACK_NAMES[TRACK_KEYS.indexOf(k)] ?? k;

export const stepSel = {
  subscribe(fn: () => void): () => void {
    listeners.add(fn);
    return () => {
      listeners.delete(fn);
    };
  },
  /** les pas choisis (0 a 15 de la page affichee) ; une autre piste ou une autre page : aucun */
  get: (): readonly number[] => (selKey === keyNow() ? sel : []),
  has: (i: number): boolean => selKey === keyNow() && sel.includes(i),
  toggle(i: number): void {
    if (selKey !== keyNow()) {
      sel = [];
      selKey = keyNow();
    }
    sel = sel.includes(i) ? sel.filter((x) => x !== i) : [...sel, i].sort((a, b) => a - b);
    lcdMessage.show(sel.length ? `${sel.length} STEP${sel.length > 1 ? 'S' : ''} SELECTED · CMD+C : COPY` : 'NO STEP SELECTED', 1400);
    emit();
  },
  clear(): void {
    if (!sel.length) return;
    sel = [];
    emit();
  },
  /** true : la selection a ete copiee (sinon la COPY de la machine suit son chemin) */
  copy(): boolean {
    const k = activeTrack.get();
    const s = stepSel.get();
    if (!k || !s.length) return false;
    const p = pattern.get();
    const row = p.steps[k] ?? '';
    const base = s[0];
    clip = {
      from: k,
      base,
      cells: s.map((i) => {
        const c = row.charCodeAt(i) - 48;
        const l = p.locks[k]?.[String(i)];
        return { off: i - base, vel: c >= 0 && c <= 9 ? c : 0, lock: l ? JSON.parse(JSON.stringify(l)) : undefined };
      }),
    };
    lcdMessage.show(`${s.length} STEP${s.length > 1 ? 'S' : ''} OF ${name(k)} COPIED · CMD+V : PASTE`, 1600);
    return true;
  },
  hasClip: (): boolean => clip !== null,
  drop(): void {
    clip = null;
  },
  /** true : des pas ont ete colles */
  paste(): boolean {
    const k = activeTrack.get();
    if (!k || !clip) return false;
    const s = stepSel.get();
    const p = pattern.get();
    const row = (p.steps[k] ?? '0'.repeat(16)).split('');
    const locks = JSON.parse(JSON.stringify(p.locks)) as Record<string, Record<string, unknown>>;
    const mine: Record<string, unknown> = { ...(locks[k] ?? {}) };
    // Sans choix : aux memes places que la copie (une autre piste, la meme mesure)
    const first = s.length ? s[0] : clip.base;
    let n = 0;
    for (const c of clip.cells) {
      const at = first + c.off;
      if (at < 0 || at >= row.length) continue;
      row[at] = String(c.vel);
      if (c.lock) mine[String(at)] = c.lock;
      else delete mine[String(at)];
      n += 1;
    }
    if (!n) return false;
    undo.boundary('mm808', 'step');
    if (Object.keys(mine).length) locks[k] = mine;
    else delete locks[k];
    pattern.replace({ ...p.steps, [k]: row.join('') } as typeof p.steps, locks as unknown as Locks, { keepMore: true });
    lcdMessage.show(`${n} STEP${n > 1 ? 'S' : ''} PASTED ON ${name(k)}`, 1600);
    return true;
  },
  /** Suppr : les pas choisis effaces (true : il y en avait) */
  erase(): boolean {
    const k = activeTrack.get();
    const s = stepSel.get();
    if (!k || !s.length) return false;
    const p = pattern.get();
    const row = (p.steps[k] ?? '0'.repeat(16)).split('');
    const locks = JSON.parse(JSON.stringify(p.locks)) as Record<string, Record<string, unknown>>;
    const mine: Record<string, unknown> = { ...(locks[k] ?? {}) };
    for (const i of s) {
      row[i] = '0';
      delete mine[String(i)];
    }
    undo.boundary('mm808', 'step');
    if (Object.keys(mine).length) locks[k] = mine;
    else delete locks[k];
    pattern.replace({ ...p.steps, [k]: row.join('') } as typeof p.steps, locks as unknown as Locks, { keepMore: true });
    lcdMessage.show(`${s.length} STEP${s.length > 1 ? 'S' : ''} CLEARED`, 1400);
    sel = [];
    emit();
    return true;
  },
};

// La touche COPY / PASTE de la face (FUNC + REC / STOP) passe d'abord par les pas choisis
stepClip.hook = stepSel;

// Le clavier (la face DT2 comme la face v3) : Cmd/Ctrl + C, Cmd/Ctrl + V, Suppr, Echap, avant les touches de la machine
if (typeof window !== 'undefined') {
  window.addEventListener(
    'keydown',
    (e) => {
      const t = e.target as HTMLElement | null;
      if (t && (t.tagName === 'INPUT' || t.tagName === 'TEXTAREA' || t.isContentEditable)) return;
      const k = e.key.toLowerCase();
      const cmd = (e.metaKey || e.ctrlKey) && !e.altKey;
      const done =
        (cmd && k === 'c' && stepSel.copy()) ||
        (cmd && k === 'v' && stepSel.paste()) ||
        (!cmd && (e.key === 'Delete' || e.key === 'Backspace') && stepSel.erase()) ||
        (e.key === 'Escape' && stepSel.get().length > 0 && (stepSel.clear(), true));
      if (done) {
        e.preventDefault();
        e.stopImmediatePropagation();
      }
    },
    true
  );
}

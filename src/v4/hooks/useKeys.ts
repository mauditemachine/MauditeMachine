/**
 * Clavier global (spec 7.2, 13 et 20.6.2), sur le modele de
 * src/v3/hooks/useKeys.ts. A S D F frappent BD SD CH OH, Z X C V frappent
 * CP TOM HT CY (les huit voix depuis le 2026-10-05 ; depuis le 2026-10-27
 * theme.ts VOICE_KEYS et audio/pattern.ts INSTRUMENTS, la face V.4.0 du
 * desktop n'a plus de pads ; le son part a la touche). Sur le MM-RYTM
 * (2026-10-08, state/rytmPage.ts), hors EDIT et du mode presets : H passe
 * de la vue PAGE de l'ecran (par defaut) a HOME et retour, [ et ] passent a
 * la page d'avant ou d'apres (comme les touches de page), L met le pas choisi
 * en LOCK (les parameter locks, 2026-10-08 ; L encore, ou Echap, en sort). 1 a 5 ouvrent les pages (TRACKS, MIXTAPES,
 * SHOWS, PRESS, CONTACT ; la page deja ouverte se ferme), 6 et O ouvrent ou
 * referment la machine (le pad OPEN), Espace lance ou arrete le
 * sequenceur (RUN/STOP du MM-VOYAGER quand on l'utilise), R ramene la vue par defaut, Echap ferme
 * la section ouverte (sinon referme la vue eclatee, sinon deselectionne
 * l'instrument). E ouvre ou ferme l'editeur (EDIT) du MM-ARP ou du
 * MM-RYTM (2026-10-04). I allume ou eteint les INFOS du MM-ARP
 * (2026-10-08, la touche i de son grand ecran), et celles du MM-RYTM quand
 * on l'utilise (l'etape R4, la touche i de son ecran). Gauche et droite passent
 * d'une machine a l'autre (2026-10-05), sauf sur un controle qui s'en sert
 * (encodeur, onglets).
 * M (2026-10-09) : MUTE du MM-RYTM, Maj + M : SOLO, au lacher, comme la
 * touche ; tenue MODE_HOLD_MS, toutes les voix reviennent. MUTE n'arme plus
 * de mode depuis le 2026-10-10 (actions.ts muteToggle) : il rend les voix
 * coupees, une voix se coupe a son pad (clic droit, double tape, la touche
 * menu sur son jumeau) ; SOLO garde sa machine a etats (une tape, le mode
 * suivant). La face V.4.0 du desktop (2026-10-27, sans pads) : MUTE y arme
 * de nouveau la machine a etats, la voix vient a sa touche (A a V).
 * UNDO et REDO (2026-10-11, state/undo.ts) : Cmd+Z (Ctrl+Z hors Mac) defait,
 * Maj+Cmd+Z (Maj+Ctrl+Z) ou Ctrl+Y refait, sur toutes les machines ; un champ
 * qu'on tape (le nom d'un preset) garde les siens.
 * P (2026-10-27) : les presets de la machine qu'on utilise s'ouvrent ou se
 * ferment ; ouverts, les quatre fleches deplacent le curseur de la liste et
 * Entree charge le preset du curseur (ou garde le nom en cours).
 * Rien d'autre ne part avec Alt, Ctrl ou Meta, dans un champ editable, ni sur une
 * repetition de touche. Espace est laisse au controle qui l'utilise deja
 * (bouton, lien, jumeau bouton ou lien) : il l'active, comme partout. Un
 * encodeur (role slider) n'a rien a faire d'Espace : il reste RUN/STOP.
 * Sans WebGL (page de repli, pas de machine) seul Echap reste.
 * V.5.0 (2026-10-29, la face facon Digitakt du desktop, docs/v4/digitakt-d1-spec.md) : sur le MM-RYTM, Espace = PLAY (la
 * pause, la reprise), Maj + Espace = STOP, Alt (Option) tenu = FUNC (avec un clic sur une touche : sa fonction orange), W =
 * REC (R reste RESET VIEW), Entree = YES, Echap = NO (la chaine d'Echap de toujours, une page tapee juste avant : rechargee).
 * Les autres raccourcis ne changent pas. Le telephone non plus.
 */

import { useEffect, useRef } from 'react';
import { trk } from '../state/trk';
import { func } from '../state/func';
import { MODE_HOLD_MS, editGridToggle, editToggle, escape, faceKeyDown, faceKeyTap, faceKeyUp, funcDown, funcUp, liveEraseAll, liveEraseDown, liveEraseUp, liveOn, modeHold, muteToggle, noDown, noKey, noUp, openToggle, padHit, page, playKey, presetEnter, presetKey, recDown, recKey, recUp, resetView, runToggle, rytmHome, rytmLockToggle, rytmShowPage, soloToggle, soundBrowserRemove, soundBrowserStep, soundBrowserView, stepMachine, stepToggle, stopKey, voyPad, voyRun, yesDown, yesKey, yesUp } from '../actions';
import type { Dt2ButtonId } from '../rytm/dtFaceIds';
import { TRACK_KEYS } from '../audio/tracks';
import { dtFace } from '../state/dtFace';
import { gesture as gestureLayer } from '../state/gesture';
import { rytmLock } from '../state/rytmLock';
import { lcdSamples } from '../state/lcdSamples';
import { presetMode } from '../state/presetMode';
import type { Stage } from '../scene/renderer';
import { editor } from '../state/editor';
import { focus } from '../state/focus';
import { rytmPage } from '../state/rytmPage';
import { section } from '../state/section';
import { voyInfos } from '../state/voyInfos';
import { rytmInfos } from '../state/rytmInfos';
import { undo } from '../state/undo';
import { INSTRUMENTS } from '../audio/pattern';
import { DT2_FACE, DT_FACE, EDIT_KEY, OPEN_KEY, PAGES, REC_KEY, SCREEN_TOUCH, VOICE_KEYS, type PageId, PLUGIN, PLUGIN_RYTM, PLUGIN_ARP } from '../theme';

/*
 * La face DT2 (V.6.0, 2026-11-01, ?face=dt2, la lane B4 ; cahier dt2 2.7), devant le MM-RYTM : A S D F Z X C V = TRIG 1 a 8,
 * Maj + les memes = TRIG 9 a 16 ; T = TRK tenue, G = PAGE tenue, N = SONG, K = KEYBOARD, Y = TEMPO, U = SOUNDS, virgule =
 * SETTINGS (tenues comme sur la machine) ; E = PTN, Maj + E = EDIT GRID ; P = PRESET/KIT ; H = la page TRIG (plus HOME) ;
 * Alt tenu = FUNC, avec ces lettres (leurs codes physiques) aussi. Les fleches changent de machine comme avant, sauf quand un
 * menu est ouvert ou qu'un modificateur est tenu (un TRIG, PTN, PAGE, KEYBOARD, TRK) : alors les fleches de la DT2 ; Maj +
 * fleches : toujours celles de la DT2. Sans le drapeau, le clavier de la V.5.3 ne change pas.
 */
/** Les lettres des touches de la face DT2 tenues au clavier (code physique : Option change la lettre sur un Mac). */
const DT2_HELD_KEYS: Readonly<Record<string, Dt2ButtonId>> = { KeyT: 'trk', KeyG: 'ptnpage', KeyK: 'kbd', KeyY: 'tempo', KeyU: 'sounds', Comma: 'settings' };
/** Les TRIG 1 a 8 au clavier (code physique) ; Maj : 9 a 16. */
const DT2_TRIG_CODES = ['KeyA', 'KeyS', 'KeyD', 'KeyF', 'KeyZ', 'KeyX', 'KeyC', 'KeyV'];
const DT2_ARROWS: Readonly<Record<string, Dt2ButtonId>> = { ArrowUp: 'up', ArrowDown: 'down', ArrowLeft: 'left', ArrowRight: 'right' };
/** Un modificateur de la face DT2 est-il tenu (les fleches deviennent celles de la DT2, cahier 1.4) ? */
const dt2ArrowMode = (shift: boolean): boolean =>
  shift || dtFace.menu() !== null || rytmLock.get().step >= 0 || dtFace.bank() || editor.get() === 'mm808' || gestureLayer.on('ptnpage') || gestureLayer.on('kbd') || trk.engaged();

/** MM-VOYAGER (2026-10-03) : A S D F G H J K jouent les huit accords quand on l'utilise. */
const CHORD_KEYS = ['a', 's', 'd', 'f', 'g', 'h', 'j', 'k'];

const isEditable = (t: EventTarget | null): boolean => {
  if (!(t instanceof HTMLElement)) return false;
  const tag = t.tagName;
  return tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT' || t.isContentEditable;
};

/** Un controle qui fait deja quelque chose d'Espace (pas les encodeurs : fleches seulement). */
const ownsSpace = (t: EventTarget | null): boolean => {
  if (!(t instanceof Element)) return false;
  return t.closest('button, a[href], [role="button"], summary, input, textarea, select, [contenteditable="true"]') !== null;
};

/** Un controle qui se sert des fleches (encodeur, onglets, liste, champ) : elles lui restent. */
const ownsArrows = (t: EventTarget | null): boolean => {
  if (!(t instanceof Element)) return false;
  return t.closest('[role="slider"], [role="tab"], [role="tablist"], [role="radio"], [role="menuitem"], [role="option"], [role="listbox"], input, textarea, select') !== null;
};

/**
 * Le plugin MM-ARP (v43) : une touche pour la liste des presets du grand ecran, si elle est ouverte (rien d'autre : le
 * clavier reste a Ableton, son clavier MIDI d'ordinateur). Haut et bas deplacent le curseur (arrete aux bouts, la touche
 * tenue repete), Entree charge le preset du curseur (OK sur le nom ; tenue, une fois). true : la touche est prise.
 */
function arpPresetKey(e: KeyboardEvent): boolean {
  if (!presetMode.on('voy') || e.metaKey || e.ctrlKey || e.altKey || isEditable(e.target)) return false;
  const stage = presetMode.get().stage;
  if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
    // Un reglage qui a le focus (un potard d'OPEN, une liste) garde ses fleches
    if (stage !== 'browse' || ownsArrows(e.target)) return false;
    presetMode.nudge('voy', e.key === 'ArrowDown' ? 1 : -1);
    return true;
  }
  if (e.key === 'Enter' || e.key === 'NumpadEnter') {
    if (stage !== 'browse' && stage !== 'name') return false;
    if (!e.repeat) presetEnter('voy');
    return true;
  }
  return false;
}

/** 'a' -> BD ... 'z' -> CP ... ; les majuscules (verrou) comptent aussi. */
const PAD_KEYS = new Map(INSTRUMENTS.map((i) => [VOICE_KEYS[i].toLowerCase(), i] as const));
/** Les pages (1 a 5, sur la carte depuis le 2026-10-03) et OPEN (6) : leur chiffre. */
const DIGIT_KEYS: readonly { key: string; page: PageId | null }[] = [
  ...PAGES.map((p) => ({ key: p.key, page: p.id })),
  { key: OPEN_KEY, page: null },
];

export function useKeys(getStage: () => Stage | null, machine: boolean): void {
  // Le gestionnaire ne change pas : il lit l'etat courant ici
  const on = useRef(machine);
  on.current = machine;
  // M tenu (2026-10-09) : son mode (MUTE, Maj : SOLO), sa minuterie, et si la tenue a deja tout rendu
  const mKey = useRef<{ kind: 'mute' | 'solo'; timer: number; fired: boolean } | null>(null);
  /** Echap tenue en LIVE REC (V.5.3) : NO tenue, son action au lacher */
  const escHeld = useRef(false);
  /** La face DT2 (V.6.0) : les touches de la face tenues au clavier (code physique -> touche), lachees au keyup ou au blur */
  const dt2Held = useRef(new Map<string, Dt2ButtonId>());

  useEffect(() => {
    const onKey = (e: KeyboardEvent): void => {
      if (e.defaultPrevented) return;
      // V.5.0 (le desktop, devant le MM-RYTM) : Echap est NO (la chaine d'Echap ; une page tapee juste avant : rechargee)
      const dt = DT_FACE && on.current && focus.get() === 'mm808';
      if (e.key === 'Escape') {
        // LIVE REC (V.5.3) : Echap tenue est NO tenue (NO + un pad efface la voix) ; son action part au lacher, s'il n'a pas efface
        if (dt && liveOn()) {
          e.preventDefault();
          if (!e.repeat) {
            noDown('key');
            escHeld.current = true;
          }
          return;
        }
        if (dt ? noKey(getStage(), true) : escape()) e.preventDefault();
        return;
      }
      // v38 (le plugin MM-ARP, Mika : "je joue avec le clavier MIDI de l'ordi dans Ableton, E bloque") : plus aucune lettre
      // ni chiffre ne fait rien ; seule Echap (au-dessus) ferme les pages et les menus. v43 (Mika : "les presets je veux
      // pouvoir les selectionner a la souris et avec la touche entree je valide le preset !") : la liste des presets du
      // grand ecran ouverte, et elle seulement, haut et bas y deplacent le curseur, Entree charge (OK sur le nom) ; Echap la
      // ferme (escape, au-dessus). Liste fermee, aucune touche n'est prise.
      if (PLUGIN_ARP) {
        if (arpPresetKey(e)) e.preventDefault();
        return;
      }
      if (!on.current) return;
      // Maj tenue = FUNC (le plugin, 2026-11-20, Mika : "quand j'appuie sur Shift, que Function soit activee tout le long
      // que je maintiens Shift") : un clic sur une touche pendant la tenue fait sa fonction (jaune), un pas sa fonction ;
      // relachee sans rien, rien n'est garde. Pas dans un champ (le nom d'un preset : Maj y fait les majuscules)
      if (PLUGIN_RYTM && dt && e.key === 'Shift') {
        if (!e.repeat && !isEditable(e.target)) funcDown('shift', e.timeStamp || performance.now());
        return;
      }
      // Une autre touche du clavier pendant Maj : Maj y garde son sens d'avant (Maj + Espace = STOP, Maj + Cmd + Z, Maj + un
      // chiffre...), la FUNC de Maj s'en va d'abord (sinon Maj + Espace ferait FUNC + STOP, PASTE)
      if (PLUGIN_RYTM && func.get().holders.includes('shift')) funcUp('shift', -1);
      // Alt (Option) tenu = FUNC (V.5.0) : un clic sur une touche pendant la tenue fait sa fonction orange
      if (dt && e.key === 'Alt') {
        e.preventDefault();
        if (!e.repeat) funcDown('key', e.timeStamp || performance.now());
        return;
      }
      // UNDO et REDO (2026-10-11) : Cmd+Z, Maj+Cmd+Z, Ctrl+Y ; la touche tenue ne repete pas (chaque etape recalcule les sons)
      if ((e.metaKey || e.ctrlKey) && !e.altKey && !isEditable(e.target)) {
        const k = e.key.toLowerCase();
        if (k === 'z' || (k === 'y' && e.ctrlKey && !e.metaKey && !e.shiftKey)) {
          e.preventDefault();
          if (e.repeat) return;
          if (k === 'z' && !e.shiftKey) undo.undo();
          else undo.redo();
          return;
        }
      }
      // Alt tenu = FUNC (V.5.0, la revue de D1, G5) : Alt + Espace, Maj + Espace, Entree, W ou E font FUNC + la touche (les
      // codes physiques : Option change la lettre sur un Mac) ; rien d'autre ne part avec Alt
      if (dt && e.altKey && !e.ctrlKey && !e.metaKey && !e.repeat && !isEditable(e.target)) {
        const c = e.code;
        if (c === 'Space' || c === 'Enter' || c === 'NumpadEnter' || c === `Key${REC_KEY}` || c === 'KeyE') {
          e.preventDefault();
          if (c === 'Space') {
            if (e.shiftKey) stopKey(getStage());
            else playKey(getStage());
          } else if (c === 'Enter' || c === 'NumpadEnter') yesKey(getStage());
          else if (c === 'KeyE') {
            // La face DT2 : FUNC + PTN, la vue BANK (TRIG 9 a 16)
            if (DT2_FACE) faceKeyTap('ptn', getStage(), 'key');
            else editToggle('mm808', getStage());
          }
          else recKey(getStage());
          return;
        }
        // La face DT2 (V.6.0) : Alt + les lettres de la face (FUNC + la touche) et Alt + les fleches (FUNC + fleche)
        if (DT2_FACE) {
          const ti = DT2_TRIG_CODES.indexOf(c);
          const key = c === 'KeyP' ? 'preset' : DT2_HELD_KEYS[c] ?? DT2_ARROWS[e.key];
          if (ti >= 0 || key) {
            e.preventDefault();
            if (ti >= 0) stepToggle(ti + (e.shiftKey ? 8 : 0), getStage());
            else if (key) faceKeyTap(key, getStage(), 'key');
            return;
          }
        }
      }
      if (e.altKey || e.ctrlKey || e.metaKey || e.repeat || isEditable(e.target)) return;
      // Le nom d'un preset en cours (2026-10-27) : les touches sont au dialogue (ui/PresetNameDialog.tsx, une lettre tapee
      // hors de lui y revient) ; Entree garde le nom, Echap (plus haut) annule
      const naming = presetMode.get().stage === 'name' ? presetMode.get().machine : null;
      if (naming) {
        if (e.key === 'Enter') {
          e.preventDefault();
          presetEnter(naming);
        }
        return;
      }
      // La face DT2 (V.6.0, cahier 2.7), devant le MM-RYTM : ses lettres, puis le clavier d'avant
      if (DT2_FACE && dt) {
        const st = getStage();
        const ts = e.timeStamp || performance.now();
        if (e.code === 'KeyP') {
          e.preventDefault();
          faceKeyTap('preset', st, 'key');
          return;
        }
        const held = DT2_HELD_KEYS[e.code];
        if (held) {
          e.preventDefault();
          if (!dt2Held.current.has(e.code)) {
            dt2Held.current.set(e.code, held);
            faceKeyDown(held, 'key', st, ts);
          }
          return;
        }
        const ti = DT2_TRIG_CODES.indexOf(e.code);
        if (ti >= 0) {
          e.preventDefault();
          const n = ti + (e.shiftKey ? 8 : 0);
          // LIVE REC : Echap tenue + la touche d'un TRIG efface sa piste au fil de la tete, tant qu'on tient
          if (liveEraseDown(TRACK_KEYS[n])) return;
          stepToggle(n, st);
          // TRK gardee : une piste est choisie, la garde s'en va (tenue, la main la lachera)
          const tk = trk.get().mode;
          if (tk === 'latched' || tk === 'closing') trk.cancel();
          return;
        }
        const ar = DT2_ARROWS[e.key];
        if (ar && !ownsArrows(e.target) && dt2ArrowMode(e.shiftKey)) {
          e.preventDefault();
          if (!dt2Held.current.has(e.key)) {
            dt2Held.current.set(e.key, ar);
            faceKeyDown(ar, 'key', st, ts);
          }
          return;
        }
        if (e.code === 'KeyE') {
          e.preventDefault();
          if (e.shiftKey) editGridToggle(st);
          else faceKeyTap('ptn', st, 'key');
          return;
        }
        // H : la page TRIG (HOME a quitte la navigation, cahier 1.3)
        if (e.code === 'KeyH' && editor.get() !== 'mm808') {
          e.preventDefault();
          rytmShowPage('trig');
          return;
        }
      }
      // P (2026-10-27) : les presets de la machine qu'on utilise (MM-RYTM, MM-ARP, MM-BASS) s'ouvrent, ou se ferment
      const fm = focus.get();
      if ((e.code === 'KeyP' || e.key.toLowerCase() === 'p') && (fm === 'mm808' || fm === 'voy' || fm === 'bass')) {
        e.preventDefault();
        presetKey(fm, presetMode.on(fm) ? 'close' : 'open');
        return;
      }
      // Mode presets (2026-10-04) : gauche et droite (haut et bas aussi depuis le 2026-10-27) deplacent le curseur de la
      // liste, Entree charge le preset du curseur (ou garde le nom en cours)
      const pm = presetMode.get().machine;
      if (pm && pm === focus.get() && (e.key === 'ArrowLeft' || e.key === 'ArrowRight' || e.key === 'ArrowUp' || e.key === 'ArrowDown')) {
        e.preventDefault();
        presetKey(pm, e.key === 'ArrowLeft' || e.key === 'ArrowUp' ? 'prev' : 'next');
        return;
      }
      if (pm && pm === focus.get() && e.key === 'Enter' && !ownsSpace(e.target)) {
        e.preventDefault();
        presetEnter(pm);
        return;
      }
      // Le mode presets vient de se fermer seul (2026-10-21, audit : 60 s sans geste, la fleche suivante changeait de
      // machine en pleine ecoute) : la fleche le rouvre, sur le preset qui joue
      const pmBack = !pm && (e.key === 'ArrowLeft' || e.key === 'ArrowRight') && section.get() === null ? presetMode.resumable(focus.get(), e.timeStamp > 0 ? e.timeStamp : performance.now()) : null;
      if (pmBack && !ownsArrows(e.target)) {
        e.preventDefault();
        presetKey(pmBack, 'open');
        return;
      }
      // Gauche et droite (2026-10-05) : la machine d'a cote (pas avec une page ouverte par-dessus)
      if ((e.key === 'ArrowLeft' || e.key === 'ArrowRight') && !ownsArrows(e.target) && section.get() === null) {
        e.preventDefault();
        stepMachine(e.key === 'ArrowLeft' ? -1 : 1);
        return;
      }
      // La liste des sons ouverte au desktop (V.4.2, 2026-10-27 : l'ecran ne se touche plus, theme.ts SCREEN_TOUCH) : haut et
      // bas, le son d'avant ou d'apres (comme PREV et NEXT, ou le potard SOUND) ; Suppr ou Retour arriere, le son a soi
      // montre part (deux fois : REMOVE? DELETE AGAIN) ; la liste elle-meme (son jumeau) garde ses touches
      if (!SCREEN_TOUCH && focus.get() === 'mm808' && lcdSamples.isOpen() && !ownsArrows(e.target)) {
        if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
          e.preventDefault();
          soundBrowserStep(e.key === 'ArrowUp' ? -1 : 1);
          return;
        }
        if (e.key === 'Delete' || e.key === 'Backspace') {
          const v = soundBrowserView();
          e.preventDefault();
          if (v) soundBrowserRemove(v.arm >= 0 ? v.arm : v.cur, 'DELETE');
          return;
        }
      }
      // I (2026-10-08) : INFOS du MM-ARP, l'aide au survol (la touche i de son grand ecran)
      if (focus.get() === 'voy' && (e.code === 'KeyI' || e.key.toLowerCase() === 'i')) {
        e.preventDefault();
        voyInfos.toggle();
        return;
      }
      // I (R4, 2026-10-08) : INFOS du MM-RYTM (la touche i de son ecran), partout ou on l'utilise (EDIT, presets compris)
      if (focus.get() === 'mm808' && (e.code === 'KeyI' || e.key.toLowerCase() === 'i')) {
        e.preventDefault();
        rytmInfos.toggle();
        return;
      }
      const chord = focus.get() === 'voy' ? CHORD_KEYS.indexOf(e.key.toLowerCase()) : -1;
      if (chord >= 0) {
        e.preventDefault();
        voyPad(chord, getStage());
        return;
      }
      const inst = focus.get() === 'voy' || focus.get() === 'dj' || focus.get() === 'bass' ? undefined : PAD_KEYS.get(e.key.toLowerCase());
      if (inst) {
        e.preventDefault();
        // LIVE REC (V.5.3) : Echap tenue + la touche de la voix l'efface au fil de la tete, tant qu'on tient
        if (DT_FACE && liveEraseDown(inst)) return;
        padHit(inst, getStage());
        // TRK gardee (2026-10-27) : une voix est choisie, la garde s'en va (tenue, la main la lachera)
        const tk = trk.get().mode;
        if (tk === 'latched' || tk === 'closing') trk.cancel();
        return;
      }
      // Les pages du MM-RYTM (2026-10-08, Mika : "8 encodeurs assignables a condition de presser les bonnes
      // touches ; l'ecran divise en 8 blocs") : H bascule HOME et la vue PAGE, [ et ] changent de page ;
      // pas dans EDIT ni en mode presets (leurs ecrans passent avant)
      if (focus.get() === 'mm808' && editor.get() !== 'mm808' && presetMode.get().machine !== 'mm808') {
        const k = e.key.toLowerCase();
        if (e.code === 'KeyH' || k === 'h') {
          e.preventDefault();
          // rytm:home (actions.ts) : en LOCK, il le dit et ne change pas la vue (revue de R2)
          rytmHome();
          return;
        }
        if (e.code === 'BracketLeft' || e.code === 'BracketRight' || k === '[' || k === ']') {
          e.preventDefault();
          // La face DT2 (relecture de la V.6.0, la lane ecran) : la page d'a cote ferme le menu ouvert, comme une touche de page
          if (DT2_FACE && dtFace.menu()) dtFace.setMenu(null);
          rytmPage.step(e.code === 'BracketLeft' || k === '[' ? -1 : 1);
          return;
        }
        // L (2026-10-08) : le LOCK sur le pas choisi (le dernier touche), ou hors LOCK
        if (e.code === 'KeyL' || k === 'l') {
          e.preventDefault();
          rytmLockToggle();
          return;
        }
      }
      // M (2026-10-09) : MUTE, Maj + M : SOLO, comme la touche de la face (la tape agit au lacher ; tenue, toutes les voix reviennent)
      if (focus.get() === 'mm808' && editor.get() !== 'mm808' && (e.code === 'KeyM' || e.key.toLowerCase() === 'm')) {
        e.preventDefault();
        if (mKey.current) return;
        const kind = e.shiftKey ? 'solo' : 'mute';
        const held = { kind, timer: 0, fired: false } as { kind: 'mute' | 'solo'; timer: number; fired: boolean };
        held.timer = window.setTimeout(() => {
          held.fired = true;
          getStage()?.pressButton(kind);
          modeHold(kind);
        }, MODE_HOLD_MS);
        mKey.current = held;
        return;
      }
      if (e.key === ' ' || e.code === 'Space') {
        if (ownsSpace(e.target)) return;
        // Pas de defilement : la page ne defile jamais
        e.preventDefault();
        // V.5.0 au desktop : Espace = PLAY (la pause, la reprise), Maj + Espace = STOP
        if (dt) {
          if (e.shiftKey) stopKey(getStage());
          else playKey(getStage());
          return;
        }
        // Sur le MM-VOYAGER, son RUN/STOP (l'arpege) ; sur le MM-DECKS, rien encore
        if (focus.get() === 'voy') voyRun(getStage());
        else if (focus.get() !== 'dj' && focus.get() !== 'bass') runToggle(getStage());
        return;
      }
      // V.5.0 au desktop : W = REC (le mode ecriture des pas), Entree = YES
      if (dt && (e.code === `Key${REC_KEY}` || e.key.toUpperCase() === REC_KEY)) {
        e.preventDefault();
        recKey(getStage());
        // W tenue (V.5.3) : W + Espace entre en LIVE REC, comme ● tenue + ▶
        recDown('key');
        return;
      }
      // Entree tenue (V.5.1) : comme YES a la souris, une tape au lacher, FILL tenue plus de 250 ms
      if (dt && e.key === 'Enter' && !ownsSpace(e.target)) {
        e.preventDefault();
        yesDown('key', getStage());
        return;
      }
      // Touche physique aussi : sur un clavier AZERTY les chiffres sont en Maj
      const digit = DIGIT_KEYS.find((p) => p.key === e.key || e.code === `Digit${p.key}` || e.code === `Numpad${p.key}`);
      // Le plugin (2026-11-08) : ni sections du site, ni capot, ni vue a remettre (la camera y est fixe)
      // (le plugin MM-ARP garde O : OPEN y ouvre le capot, comme au site)
      if (PLUGIN && (digit || (!PLUGIN_ARP && (e.key === 'o' || e.key === 'O')) || e.key === 'r' || e.key === 'R')) return;
      if (digit) {
        e.preventDefault();
        if (digit.page) page(digit.page, getStage());
        else if (focus.get() !== 'dj' && focus.get() !== 'bass') openToggle(getStage());
        return;
      }
      // O : OPEN de la machine qu'on utilise (le MM-DECKS n'a pas de capot ; le MM-BASS a le sien depuis le 2026-10-08)
      if ((e.key === 'o' || e.key === 'O') && focus.get() !== 'dj') {
        e.preventDefault();
        openToggle(getStage());
        return;
      }
      // E (2026-10-04) : EDIT de la machine qu'on utilise (la suite du MM-ARP, le motif du MM-RYTM)
      if (e.key.toUpperCase() === EDIT_KEY && (focus.get() === 'voy' || focus.get() === 'mm808')) {
        e.preventDefault();
        editToggle(focus.get() === 'voy' ? 'voy' : 'mm808', getStage());
        return;
      }
      if (e.key === 'r' || e.key === 'R') {
        e.preventDefault();
        resetView(getStage());
      }
    };
    const onUp = (e: KeyboardEvent): void => {
      // V.5.3 : W lachee ; Echap lachee en LIVE REC (NO, s'il n'a pas efface) ; la touche d'une voix lachee (l'effacement s'arrete)
      if (e.code === `Key${REC_KEY}` || e.key.toUpperCase() === REC_KEY) recUp('key');
      if (e.key === 'Escape' && escHeld.current) {
        escHeld.current = false;
        if (!noUp('key')) noKey(getStage(), true);
      }
      const ui = PAD_KEYS.get(e.key.toLowerCase());
      if (ui) liveEraseUp(ui);
      // La face DT2 (V.6.0) : une touche de la face tenue au clavier lachee (TRK, PAGE, TEMPO, les fleches...) ; un TRIG lache
      // (l'effacement de LIVE REC s'arrete)
      if (DT2_FACE) {
        const k = dt2Held.current.has(e.code) ? e.code : dt2Held.current.has(e.key) ? e.key : null;
        const id = k ? dt2Held.current.get(k) : undefined;
        if (k && id) {
          dt2Held.current.delete(k);
          faceKeyUp(id, 'key', getStage(), e.timeStamp || performance.now(), true);
        }
        const ti = DT2_TRIG_CODES.indexOf(e.code);
        if (ti >= 0) {
          liveEraseUp(TRACK_KEYS[ti]);
          liveEraseUp(TRACK_KEYS[ti + 8]);
        }
      }
      // Maj lachee (le plugin, 2026-11-20) : FUNC lachee, sans garde
      if (e.key === 'Shift') funcUp('shift', -1);
      // Alt lache (V.5.0) : FUNC lachee, sans garde (une tape d'Alt ne garde pas FUNC)
      if (e.key === 'Alt') {
        funcUp('key', -1);
        if (DT_FACE) e.preventDefault();
      }
      // Entree lachee (V.5.1) : la tape de YES, ou la fin de FILL
      if (e.key === 'Enter') yesUp('key', getStage(), true);
      const held = mKey.current;
      if (!held || !(e.code === 'KeyM' || e.key.toLowerCase() === 'm')) return;
      mKey.current = null;
      window.clearTimeout(held.timer);
      if (held.fired) return;
      if (held.kind === 'mute') muteToggle(getStage());
      else soloToggle(getStage());
    };
    // La fenetre perd le clavier pendant la tenue : rien ne part
    const onBlur = (): void => {
      // V.5.3 : les mains sont parties, W et Echap laches sans rien faire ; l'effacement s'arrete (la revue de D3b R8 R15 : le
      // lacher de la touche d'une voix ne reviendra pas)
      recUp('key');
      if (escHeld.current) {
        escHeld.current = false;
        noUp('key');
      }
      liveEraseAll();
      // La face DT2 : les touches tenues au clavier lachees sans tape
      for (const id of dt2Held.current.values()) faceKeyUp(id, 'key', getStage(), -1, false);
      dt2Held.current.clear();
      if (mKey.current) window.clearTimeout(mKey.current.timer);
      mKey.current = null;
      // Entree tenue quand la fenetre perd le clavier (V.5.1) : FILL finit, aucune tape ne part
      yesUp('key', null, false);
      // Maj tenue quand la fenetre perd le clavier (le plugin, 2026-11-20) : son keyup ne viendra pas, FUNC lachee
      funcUp('shift', -1);
    };
    window.addEventListener('keydown', onKey);
    window.addEventListener('keyup', onUp);
    window.addEventListener('blur', onBlur);
    return () => {
      window.removeEventListener('keydown', onKey);
      window.removeEventListener('keyup', onUp);
      window.removeEventListener('blur', onBlur);
      onBlur();
    };
  }, [getStage]);
}

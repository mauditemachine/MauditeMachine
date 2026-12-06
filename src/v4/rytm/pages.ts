/**
 * Les pages du MM-RYTM facon Digitakt (2026-10-08, etape 1, Mika : "8
 * encodeurs assignables a condition de presser les bonnes touches ; l'ecran
 * divise en 8 blocs ; j'adore l'ecran, je veux le meme ecran mais plus
 * utilise ; allons-y petit a petit"). Un bloc ne fait que montrer un reglage
 * qui existe (un DialId, la velocite du pas, le son de la voix, son melange) :
 * - label vide : un bloc vide (rien de dessine) ;
 * - scope 'all' : toute la machine (les FX globaux, SWING, STRETCH), jamais
 *   verrouille ; 'track' : la voix choisie (pattern.instrument) ;
 * - noBd : un effet global que le kick ne recoit pas (il a son propre chemin
 *   depuis le 2026-10-08, audio/drums.ts kickBus) : l'ecran le dit (NO BD) ;
 * - lock : ce qu'il verrouille sur le pas en P-LOCK (vel : la velocite du pas
 *   elle-meme) ; locks : tous les verrous qu'il ecrit (le son et le melange en
 *   posent plusieurs) ;
 * - layer, both, level : la couche qu'il regle (SYNTH, SAMPLE, les deux) ; ses
 *   blocs en retrait quand elle ne joue pas, sauf ceux qui la rallument.
 *
 * L'etape 2 (2026-10-09, Mika : "Je ne comprends pas TRIG, ca doit etre le
 * parametre de la Voice ici.. donc on doit voir c'est quoi le sample.. je veux
 * merge SRC SMPL et TRIG ! ya la place pour mettre tous les parametres dans un
 * seul bouton donc dans l'ecran ! Ensuite on doit avoir un bouton ENV donc
 * AMP doit s'appeler ENV et doit etre plus complet ; on doit ensuite avoir les
 * FX du Voice selectionne mais aussi les FX Globaux, je sais pas comment tu
 * peux les separer") : quatre pages, VOICE FLTR ENV FX (theme.ts
 * RYTM_PAGE_KEYS), et leurs ecrans :
 * - VOICE : ce que joue la voix, en grand (SOUND : OFF, 909, 808, MM, les
 *   samples de sa famille, en une seule liste ; BLUEPRINT + 909 quand les deux
 *   couches jouent), son volume (VOL ; en P-LOCK celui du pas, Mika : "le
 *   volume du voice ou du step selectionne doit se retrouver dans Voice" ; sur
 *   deux cases depuis le 2026-10-10, VEL fusionne dedans, Mika : "velocite et
 *   volume pour moi c'est la meme chose donc on merge !"), PITCH et FINE (une
 *   seule hauteur, toute la voix), LEN et REV (le sample). Un second onglet,
 *   SYNTH (BD et SD : la machine de la couche SYNTH, MIX pour la poser sous le
 *   sample, ses potards ; ils ne tiennent pas dans les huit blocs d'un ecran
 *   lisible au telephone). Les voix sans sample (CH OH CP TOM HT CY) ne
 *   montrent pas de blocs de sample vides ;
 * - FLTR : un vrai filtre par coup (FREQ RESO TYPE, son enveloppe ATK DEC ENV,
 *   audio/voicefx.ts), TONE (la bascule de la voix), et sa courbe ;
 * - ENV (l'ancien AMP) : ATK HOLD DEC (l'enveloppe du coup), START, PAN, et son
 *   dessin AHD sur trois blocs ;
 * - FX : deux onglets, VOICE FX (DIST CHORUS DELAY REVERB de la voix, tous
 *   verrouillables, en quatre grands blocs) et GLOBAL FX (les huit FX de la
 *   machine, ceux des encodeurs du desktop, dans le meme ordre).
 * Un ecran (RytmScreenId) est une page ou l'un de ses onglets ; ses blocs se
 * posent dans la grille de 4 x 2, dans l'ordre, chacun sur w colonnes et h
 * rangees (SOUND : 2 x 1, le dessin de ENV : 3 x 1, les FX de la voix : 1 x
 * 2). Le bloc k d'un ecran est le potard k (rytm:knob:k+1, le MIDI et le
 * Roto ; lcd-blk-k au doigt et a la souris). Au desktop depuis le 2026-10-27
 * (Mika : "les knobs de droite doivent se refleter", comme la Digitakt) le
 * bloc k se pose aussi dans la case k (colonne k % 4, rangee k >> 2), au-dessus
 * du potard k de la face : faceCellsOf, cellsOf, faceBlockOf (la loi de la face).
 * Une table pure : elle n'importe que des types, familyOf et la liste des
 * touches (theme.ts).
 *
 * Les pages des FX globaux (2026-10-10, FX_DETAILS) : DIST, CHORUS, DELAY,
 * REVERB, BIT et COMP ont chacun la leur, sous GLOBAL FX (sa quantite en grand,
 * ses reglages a cote : DELAY TIME FEEDBACK TONE, REVERB SIZE TONE PRE...).
 *
 * GLOBAL ou VOICE sur ces pages (2026-10-10, Mika : "Quand je suis la page
 * delay je veux avoir le choix entre GLOBAL ou VOICE et a ce moment la je
 * rentre dans les parametres de l'un ou de l'autre") : DIST, CHORUS, DELAY et
 * REVERB existent aussi par voix (VOICE FX) ; leur page a deux onglets dans
 * l'en-tete, GLOBAL (la quantite de la machine, la page d'avant) et la voix (BD ;
 * VOICE sans voix choisie). Sous la voix, l'ecran FX_VOICE_DETAILS : le grand
 * bloc est l'envoi de la voix (vdelay, verrouillable, la voix en etiquette,
 * celui de VOICE FX), les reglages restent ceux de la machine (ALL, jamais
 * verrouilles). BIT et COMP n'existent qu'en global : pas d'onglets.
 */

import type { DialId } from '../actions';
import type { LockKey } from '../audio/locks';
import { familyOf, type KitFamily } from '../audio/kit';
import { samplesOf } from '../audio/samples';
import type { ShotId } from '../audio/shotsdsp';
import { TYPED_TRACKS, normTrackKey, tracks } from '../audio/tracks';
import { IN_PLUGIN } from '../pluginMode';
import { activeTrack } from '../state/trk';
import { DT2_FACE, DT_PAGE_KEYS, PORTRAIT, RYTM_PAGE_KEYS, type Inst } from '../theme';
import { PAD_FACE } from '../theme/base';

/**
 * V.5.0 (2026-10-29, la face facon Digitakt du desktop) : les pages de FUNC + une touche de page, TEMPO (FUNC + TRIG),
 * SEND FX (FUNC + FX, la page GLOBAL FX d'avant) et MIXER (FUNC + MOD). Le telephone ne les a pas.
 */
export const DT_FUNC_PAGES = [
  { id: 'tempo', label: 'TEMPO' },
  { id: 'sendfx', label: 'SEND FX' },
  { id: 'mixer', label: 'MIXER' },
] as const;

/**
 * Une page : les quatre du telephone (VOICE FLTR ENV FX), et au desktop depuis V.5.0 TRIG, MOD et les pages de FUNC. voice
 * et env gardent leur id (le stockage, le MIDI rytm:page:voice) : leur touche dit SRC et AMP au desktop.
 */
export type RytmPageId = (typeof RYTM_PAGE_KEYS)[number]['id'] | (typeof DT_PAGE_KEYS)[number]['id'] | (typeof DT_FUNC_PAGES)[number]['id'];

/**
 * La page d'un FX global (2026-10-10, Mika : "quand je touche a un FX, par
 * exemple DELAY, dans l'ecran, ca doit afficher les configurations que je peux
 * avoir pour DELAY ; pareil pour tous les autres") : un ecran de la page FX,
 * sous GLOBAL FX, hors du tour de la touche FX (PAGE_TABS) ; une tape sur le
 * bloc du FX (ou son encodeur du desktop) l'ouvre, GLOBAL dans l'en-tete, la
 * touche FX ou Echap ramenent GLOBAL FX (state/rytmPage.ts detail). STRETCH et
 * SWING n'en ont pas.
 */
export const FX_DETAILS = ['fxdist', 'fxchorus', 'fxdelay', 'fxreverb', 'fxbit', 'fxcomp'] as const;
export type FxDetailId = (typeof FX_DETAILS)[number];
export const isFxDetail = (v: unknown): v is FxDetailId => typeof v === 'string' && (FX_DETAILS as readonly string[]).includes(v);

/**
 * La page d'un FX sous la voix choisie (2026-10-10, l'onglet VOICE des pages
 * DIST CHORUS DELAY REVERB) : l'envoi de la voix en grand, les reglages de la
 * machine a cote. Un ecran a part (le bloc k reste le potard k, rytm:knob:k+1).
 */
export const FX_VOICE_DETAILS = ['fxvdist', 'fxvchorus', 'fxvdelay', 'fxvreverb'] as const;
export type FxVoiceDetailId = (typeof FX_VOICE_DETAILS)[number];
export const isFxVoiceDetail = (v: unknown): v is FxVoiceDetailId => typeof v === 'string' && (FX_VOICE_DETAILS as readonly string[]).includes(v);
/** Une page de FX, sous GLOBAL ou sous la voix. */
export type FxPageId = FxDetailId | FxVoiceDetailId;
export const isFxPage = (v: unknown): v is FxPageId => isFxDetail(v) || isFxVoiceDetail(v);

/** Les FX qui existent aussi par voix (VOICE FX) : leur page a GLOBAL et VOICE ; leur page sous la voix. */
const FX_VOICE_OF: Readonly<Partial<Record<FxDetailId, FxVoiceDetailId>>> = { fxdist: 'fxvdist', fxchorus: 'fxvchorus', fxdelay: 'fxvdelay', fxreverb: 'fxvreverb' };
const FX_GLOBAL_OF: Readonly<Record<FxVoiceDetailId, FxDetailId>> = { fxvdist: 'fxdist', fxvchorus: 'fxchorus', fxvdelay: 'fxdelay', fxvreverb: 'fxreverb' };
/** La page sous la voix d'un FX (fxdelay : fxvdelay) ; null : BIT et COMP, globaux seulement. */
export const fxVoicePageOf = (d: FxDetailId): FxVoiceDetailId | null => FX_VOICE_OF[d] ?? null;
/** Le FX d'une page de FX, GLOBAL ou VOICE (fxvdelay : fxdelay, celui que retient la page, state/rytmPage.ts detail). */
export const fxDetailBase = (p: FxPageId): FxDetailId => (isFxVoiceDetail(p) ? FX_GLOBAL_OF[p] : p);
/** Les deux onglets d'une page de FX (GLOBAL puis la voix) ; null : une page sans onglets (BIT, COMP) ou pas une page de FX. */
export function fxScopeTabs(s: RytmScreenId): { global: FxDetailId; voice: FxVoiceDetailId } | null {
  if (!isFxPage(s)) return null;
  const g = fxDetailBase(s);
  const v = fxVoicePageOf(g);
  return v ? { global: g, voice: v } : null;
}

/** Les ecrans : une page, ou l'un de ses onglets (VOICE et SYNTH ; VOICE FX et GLOBAL FX), ou la page d'un FX (GLOBAL ou VOICE). */
export type RytmScreenId = 'voice' | 'synth' | 'fltr' | 'env' | 'fxv' | 'fxg' | FxDetailId | FxVoiceDetailId | 'fxm' | 'trig' | 'mod' | 'tempo' | 'mixer' | 'trig2' | 'mod2' | 'mod3';
// fxm a la fin (V.4.2, 2026-10-27) : les ids MIDI d'avant (rytm:screen:<ecran>) gardent leur ordre, le sien s'ajoute ; ceux de
// V.5.0 (TRIG, MOD, TEMPO, MIXER LEVELS) apres lui, de meme ; V.5.1 (2026-10-29) : TRIG 2/2 et MOD 2/2 au bout (leurs cibles
// MIDI s'ajoutent a la fin de la liste, midi/targets.ts)
// Le plugin (2026-11-12) : MOD 3/3 (VAR) au bout ; le site ne l'a pas (ni page, ni cible MIDI de plus)
export const RYTM_SCREENS: readonly RytmScreenId[] = ['voice', 'synth', 'fltr', 'env', 'fxv', 'fxg', ...FX_DETAILS, ...FX_VOICE_DETAILS, 'fxm', 'trig', 'mod', 'tempo', 'mixer', 'trig2', 'mod2', ...(TYPED_TRACKS ? ['mod3' as const] : [])];
/** Les ecrans de V.5.1 (TRIG 2/2, MOD 2/2) : leurs cibles MIDI rytm:screen:<ecran> viennent apres toutes celles d'avant. */
export const D2_SCREENS: readonly RytmScreenId[] = ['trig2', 'mod2'];
export const isRytmScreen = (v: unknown): v is RytmScreenId => typeof v === 'string' && (RYTM_SCREENS as readonly string[]).includes(v);

/**
 * Les pages (les touches de page ; les listes des verrous les parcourent dans cet ordre). Au desktop depuis V.5.0 : SRC FLTR
 * AMP FX d'abord (les verrous se lisent comme avant), puis TRIG, MOD et les pages de FUNC.
 */
/**
 * Les noms des touches de la face (2026-11-10, la V.7.0 du site) : le telephone et les faces a pads du desktop (V.1.0 a
 * V.3.0, V.7.0) ont VOICE, ENV et GLOBAL FX sur leurs touches, l'ecran dit les memes mots (il disait SRC, AMP et SEND FX,
 * ceux de la face facon Digitakt) ; les pages, leurs onglets et leurs ids ne changent pas.
 */
const KEY_NAMES: boolean = PORTRAIT || PAD_FACE;
const PAD_LABEL: Readonly<Partial<Record<RytmPageId, string>>> = { voice: 'VOICE', env: 'ENV' };
const DT_PAGES: readonly { id: RytmPageId; label: string }[] = [
  ...DT_PAGE_KEYS.filter((p) => p.id !== 'trig' && p.id !== 'mod').map((p) => ({ id: p.id, label: PAD_FACE ? (PAD_LABEL[p.id] ?? p.label) : p.label })),
  { id: 'trig', label: 'TRIG' },
  // le plugin (2026-11-19, Mika : "appelle le LFO sur la machine, pas MOD") : LFO
  { id: 'mod', label: IN_PLUGIN ? 'LFO' : 'MOD' },
  ...DT_FUNC_PAGES,
];
export const RYTM_PAGES: readonly { id: RytmPageId; label: string }[] = PORTRAIT ? RYTM_PAGE_KEYS : DT_PAGES;
/** Le tour de [ et ] : les quatre pages au telephone, les six touches de la rangee au desktop (TRIG SRC FLTR AMP FX MOD). */
const PAGE_CYCLE: readonly { id: RytmPageId }[] = PORTRAIT ? RYTM_PAGE_KEYS : DT_PAGE_KEYS;

/**
 * Le menu de la voix sous HOME (2026-10-18, Mika : "j'aime bien cet affichage par defaut quand je selectionne un Voice ..
 * et je veux voir le menu dans l'ecran pour modifier le voice") : SOUND (la liste des sons de la voix) puis les quatre
 * pages ; une tape y va (scene/screen.ts paintHomeMenu, scene/renderer.ts lcd-menu-<id>, actions.ts rytmMenu).
 */
export const HOME_MENU = ['sound', 'voice', 'fltr', 'env', 'fx'] as const;
export type HomeMenuId = (typeof HOME_MENU)[number];
// Les noms de la face V.5.0 au desktop (SRC, AMP) ; le telephone garde les siens
export const HOME_MENU_LABEL: Readonly<Record<HomeMenuId, string>> = KEY_NAMES ? { sound: 'SOUND', voice: 'VOICE', fltr: 'FLTR', env: 'ENV', fx: 'FX' } : { sound: 'SOUND', voice: 'SRC', fltr: 'FLTR', env: 'AMP', fx: 'FX' };

/** Les onglets de chaque page, dans l'ordre (la touche de la page allumee pressee encore passe au suivant). */
// FX au desktop (2026-10-27, decision P2-05, a revenir seule) : GLOBAL FX d'abord, le jeu des huit potards de la face
// V.4.0 phase 1 (Mika : "the FX page keeps today's global FX set"), VOICE FX en page 2/2 ; le telephone garde VOICE FX d'abord
// MASTER (V.4.2, 2026-10-27, l'ecran ne se touche plus au desktop, theme.ts SCREEN_TOUCH) : la troisieme page de FX au desktop,
// MASTER et TEMPO sur les potards A et B (ils n'avaient que leur cadran dans l'ecran, au doigt et a la souris) ; le
// telephone, qui touche son ecran, ne l'a pas
// V.5.0 (2026-10-29, la face facon Digitakt) : au desktop FX ne garde que VOICE FX ; GLOBAL FX devient SEND FX (FUNC + FX),
// MASTER la deuxieme page du MIXER (FUNC + MOD) ; TRIG, MOD et TEMPO ont la leur. Le telephone ne voit que ses quatre pages
// (RYTM_PAGES) : les autres sont la pour les types, jamais montrees
export const PAGE_TABS: Readonly<Record<RytmPageId, readonly RytmScreenId[]>> = {
  voice: ['voice', 'synth'],
  fltr: ['fltr'],
  env: ['env'],
  fx: PORTRAIT ? ['fxv', 'fxg'] : ['fxg', 'fxv'],
  // V.5.1 (2026-10-29, l'etape D2) : TRIG 1/2 et 2/2, MOD 1/2 (LFO 1) et 2/2 (LFO 2) ; la touche rappuyee passe a l'onglet suivant
  trig: ['trig', 'trig2'],
  // Le plugin (2026-11-12, Mika : "MOD est vraiment trop complexe") : MOD 1/2 les deux LFO en quatre potards chacun, MOD 2/2
  // VAR (la variation de chaque coup) ; LFO 2 n'a plus sa page a lui
  mod: TYPED_TRACKS ? ['mod', 'mod3'] : ['mod', 'mod2'],
  tempo: ['tempo'],
  sendfx: ['fxg'],
  mixer: ['mixer', 'fxm'],
};
/** Au desktop (V.5.0), GLOBAL FX et ses pages sont sous SEND FX, MASTER sous le MIXER ; le telephone garde FX. */
const SEND: RytmPageId = PORTRAIT ? 'fx' : 'sendfx';
/** La page d'un ecran (les pages des FX globaux, 2026-10-10 : FX). */
export const SCREEN_PAGE: Readonly<Record<RytmScreenId, RytmPageId>> = {
  voice: 'voice',
  synth: 'voice',
  fltr: 'fltr',
  env: 'env',
  fxv: 'fx',
  fxg: SEND,
  fxdist: SEND,
  fxchorus: SEND,
  fxdelay: SEND,
  fxreverb: SEND,
  fxbit: SEND,
  fxcomp: SEND,
  fxvdist: 'fx',
  fxvchorus: 'fx',
  fxvdelay: 'fx',
  fxvreverb: 'fx',
  fxm: PORTRAIT ? 'fx' : 'mixer',
  trig: 'trig',
  mod: 'mod',
  tempo: 'tempo',
  mixer: 'mixer',
  trig2: 'trig',
  mod2: 'mod',
  mod3: 'mod',
};
/** Le nom d'un onglet (l'en-tete, ses pastilles) ; celui d'une page sans onglet est le sien ; la page d'un FX, son nom. */
export const SCREEN_LABEL: Readonly<Record<RytmScreenId, string>> = {
  voice: 'MAIN',
  synth: 'SYNTH',
  fltr: 'FLTR',
  env: 'ENV',
  fxv: 'VOICE',
  fxg: 'GLOBAL',
  fxdist: 'DIST',
  fxchorus: 'CHORUS',
  fxdelay: 'DELAY',
  fxreverb: 'REVERB',
  fxbit: 'BIT',
  fxcomp: 'COMP',
  fxvdist: 'DIST',
  fxvchorus: 'CHORUS',
  fxvdelay: 'DELAY',
  fxvreverb: 'REVERB',
  fxm: 'MASTER',
  // V.5.1 : TRIG 1/2 (le coup) et 2/2 (le retrig) a la Digitakt, MOD 1/2 et 2/2 (un LFO chacun) ; un nom qui est deja un
  // rang (1/2) se dit par son titre dans les messages (actions.ts pageKeyBody)
  trig: '1/2',
  mod: TYPED_TRACKS ? 'LFO' : 'LFO 1',
  tempo: 'TEMPO',
  mixer: 'LEVELS',
  trig2: '2/2',
  mod2: 'LFO 2',
  mod3: 'VAR',
};
/** Le titre d'un ecran, en toutes lettres (le pied, l'en-tete du P-LOCK, l'ecran du MIDI) : VOICE, VOICE SYNTH, GLOBAL FX, GLOBAL FX · DELAY, VOICE FX · DELAY. */
// V.5.0 (2026-10-29) : au desktop les noms de la face facon Digitakt (SRC, AMP, SEND FX, MIXER) ; le telephone garde les siens
const GFX = KEY_NAMES ? 'GLOBAL FX' : 'SEND FX';
export const SCREEN_TITLE: Readonly<Record<RytmScreenId, string>> = {
  voice: KEY_NAMES ? 'VOICE' : 'SRC',
  synth: KEY_NAMES ? 'VOICE SYNTH' : TYPED_TRACKS ? 'SRC SAMPLE' : 'SRC SYNTH',
  fltr: 'FLTR',
  env: KEY_NAMES ? 'ENV' : 'AMP',
  fxv: 'VOICE FX',
  fxg: GFX,
  fxdist: `${GFX} · DIST`,
  fxchorus: `${GFX} · CHORUS`,
  fxdelay: `${GFX} · DELAY`,
  fxreverb: `${GFX} · REVERB`,
  fxbit: `${GFX} · BIT`,
  fxcomp: `${GFX} · COMP`,
  fxvdist: 'VOICE FX · DIST',
  fxvchorus: 'VOICE FX · CHORUS',
  fxvdelay: 'VOICE FX · DELAY',
  fxvreverb: 'VOICE FX · REVERB',
  fxm: PORTRAIT ? 'MASTER' : 'MIXER MASTER',
  trig: 'TRIG 1/2',
  mod: IN_PLUGIN ? 'LFO 1/2' : 'MOD 1/2',
  tempo: 'TEMPO',
  mixer: 'MIXER LEVELS',
  trig2: 'TRIG 2/2',
  mod2: 'MOD 2/2',
  mod3: IN_PLUGIN ? 'LFO 2/2 VAR' : 'MOD 2/2',
};

/**
 * Un onglet dans une phrase (revue du 2026-10-09, le pied et les messages des
 * touches de page : SYNTH · VOICE AGAIN: MAIN) : MAIN, SYNTH, BD FX, GLOBAL FX ;
 * une page sans onglet, son nom ; la page d'un FX global (2026-10-10), GLOBAL
 * DELAY ; sous la voix, BD DELAY (VOICE DELAY sans voix choisie).
 */
export const tabWord = (t: RytmScreenId, inst: string | null): string =>
  t === 'fxv'
    ? inst
      ? `${inst} FX`
      : 'VOICE FX'
    : t === 'fxg'
      ? GFX
      : isFxDetail(t)
        ? `${KEY_NAMES ? 'GLOBAL' : 'SEND'} ${SCREEN_LABEL[t]}`
        : isFxVoiceDetail(t)
          ? `${inst ?? 'VOICE'} ${SCREEN_LABEL[t]}`
          : SCREEN_LABEL[t];

/** Le nom de l'onglet VOICE d'une page de FX (2026-10-10) : la voix choisie (BD), VOICE sans voix. */
export const fxVoiceTabLabel = (inst: string | null): string => inst ?? 'VOICE';

/**
 * Les anciens noms de page (TRIG SRC SMPL FLTR AMP FX jusqu'au 2026-10-09) :
 * une page retenue, le MIDI rytm:page:<ancien>, l'INFOS d'avant. TRIG, SRC et
 * SMPL ouvrent VOICE, AMP ouvre ENV.
 */
// V.5.0 (2026-10-29) : au desktop TRIG est de nouveau une page (rytm:page:trig ouvre la vraie page TRIG), MOD et les pages de
// FUNC aussi ; le telephone garde TRIG sur VOICE
export const PAGE_ALIAS: Readonly<Record<string, RytmPageId>> = PORTRAIT
  ? { trig: 'voice', src: 'voice', smpl: 'voice', amp: 'env', voice: 'voice', fltr: 'fltr', env: 'env', fx: 'fx' }
  : { trig: 'trig', src: 'voice', smpl: 'voice', amp: 'env', voice: 'voice', fltr: 'fltr', env: 'env', fx: 'fx', mod: 'mod', tempo: 'tempo', sendfx: 'sendfx', mixer: 'mixer' };
/** Une page, d'un nom d'aujourd'hui ou d'avant ; null : aucune. */
export const pageOfAlias = (v: unknown): RytmPageId | null => (typeof v === 'string' && Object.prototype.hasOwnProperty.call(PAGE_ALIAS, v) ? PAGE_ALIAS[v] : null);

/**
 * Les reglages a venir a l'ecran (2026-10-08, revue de l'etape R1) : non, ils
 * ne se dessinent pas, leur bloc est vide comme un emplacement libre.
 */
export const SHOW_SOON = false;

/** La page de depart (2026-10-09) : VOICE, ce que la voix joue. */
export const DEFAULT_PAGE: RytmPageId = 'voice';

/**
 * La page ne suit plus le reglage touche (2026-10-08, les touches de page
 * existent) : un potard absolu (TWEAKS sous le capot, MIDI rytm:enc:...)
 * n'allume son bloc que sur l'ecran affiche.
 */
export const FOLLOW_TOUCH = false;

/**
 * Ce que montre un bloc : un potard (DialId), la velocite (step:vel : celle du
 * pas en P-LOCK, sinon celle des nouveaux pas de la voix), le son de la voix
 * (voice:sound, la liste unique de VOICE), le melange de ses deux couches
 * (voice:mix), l'echantillon de la couche SAMPLE (smpl:sample, l'ancien SMPL
 * SAMPLE : le MIDI et l'INFOS le connaissent encore). step:vel n'est plus sur
 * aucun ecran depuis le 2026-10-10 (VEL fusionne dans VOL) : la cible reste
 * pour actions.ts et la carte INFOS d'avant.
 */
export type SlotTarget = DialId | 'step:vel' | 'smpl:sample' | 'voice:sound' | 'voice:mix';

/** La couche d'un bloc (R3) : ses blocs se mettent en retrait quand elle ne joue pas. */
export type SlotLayer = 'synth' | 'sample';

/**
 * Le dessin d'un bloc : les images des cartes de l'ecran (level, tone,
 * decay, swing, stretch), des crans (notch), un petit potard (bar), un
 * petit potard depuis le centre (barc) ; depuis le 2026-10-09 le son (sound,
 * le grand bloc de VOICE), le melange (mix), l'attaque et la tenue (atk,
 * hold), le filtre (cut, reso, ftype), le temps du delay (time) ; depuis le
 * 2026-10-18 le COMP de sa page (gr : son potard et l'aiguille de sa reduction).
 */
export type SlotDraw =
  | 'level'
  | 'tone'
  | 'decay'
  | 'swing'
  | 'stretch'
  | 'notch'
  | 'bar'
  | 'barc'
  | 'start'
  | 'sound'
  | 'mix'
  | 'atk'
  | 'hold'
  | 'cut'
  | 'reso'
  | 'ftype'
  | 'time'
  | 'gr'
  | 'cond'
  | 'rate'
  | 'vfad'
  | 'wave';

/** Un dessin qui n'est pas un reglage (2026-10-09) : l'enveloppe AHD de ENV, la courbe du filtre de FLTR. */
export type SlotGraph = 'ahd' | 'filter';

export interface PageSlot {
  /** '' : bloc vide */
  label: string;
  /** null : vide, a venir, ou un dessin (graph) */
  target: SlotTarget | null;
  scope: 'track' | 'all';
  draw: SlotDraw;
  /** effet global que le kick ne recoit pas */
  noBd?: boolean;
  /** la voix choisie en etiquette (les FX de la voix, 2026-10-08) */
  voiceTag?: boolean;
  /** ce qu'il verrouille sur le pas en P-LOCK ; absent : pas verrouillable */
  lock?: LockKey | 'vel';
  /** tous les verrous qu'il ecrit (le son, le melange : plusieurs) ; absent : lock seul */
  locks?: readonly LockKey[];
  /** la couche qu'il regle (R3) ; both : les deux (ATTACK et DRIVE du kick, SNAPPY de la caisse claire) */
  layer?: SlotLayer;
  both?: boolean;
  /** le LEVEL de sa couche (R3) : jamais en retrait, il la rallume */
  level?: boolean;
  /** sa place dans la grille de 4 x 2 : w colonnes, h rangees (1 et 1 par defaut) */
  w?: number;
  h?: number;
  /** un dessin, pas un reglage : aucune zone, aucun potard */
  graph?: SlotGraph;
  /** un potard de la machine de synthese (VOICE SYNTH, le GATE du clap) : l'etiquette MACHINE */
  machine?: boolean;
  /** le nom court de son verrou dans les listes (F.ATK sur FLTR, S.LEN) ; absent : son nom */
  lockName?: string;
  /**
   * son etiquette (ALL) dans le bloc meme au telephone, l'en-tete ne la dit pas
   * (2026-10-10 : les reglages de la machine sur la page d'un FX sous la voix,
   * l'onglet allume y est la voix)
   */
  tagAlways?: boolean;
}

export const isRytmPage = (v: unknown): v is RytmPageId => RYTM_PAGES.some((p) => p.id === v);
export const pageLabel = (p: RytmPageId | RytmScreenId): string => (isRytmPage(p) ? (RYTM_PAGES.find((x) => x.id === p)?.label ?? p.toUpperCase()) : SCREEN_TITLE[p]);

const EMPTY: PageSlot = { label: '', target: null, scope: 'track', draw: 'bar' };
const live = (label: string, target: SlotTarget, draw: SlotDraw, scope: PageSlot['scope'] = 'track', noBd = false): PageSlot => ({
  label,
  target,
  scope,
  draw,
  ...(noBd ? { noBd } : {}),
});
/** Un reglage de voix verrouillable pas par pas. */
const lockable = (label: string, target: SlotTarget, draw: SlotDraw, lock: LockKey | 'vel', extra: Partial<PageSlot> = {}): PageSlot => ({ ...live(label, target, draw), lock, ...extra });
/** Un reglage d'une couche (R3), verrouillable. */
const layered = (label: string, target: SlotTarget, draw: SlotDraw, lock: LockKey, layer: SlotLayer, extra: Partial<PageSlot> = {}): PageSlot => ({ ...lockable(label, target, draw, lock), layer, ...extra });
/** Un potard de la machine de synthese (VOICE SYNTH). */
const synth = (label: string, target: SlotTarget, draw: SlotDraw, lock: LockKey, both = false): PageSlot => layered(label, target, draw, lock, 'synth', { machine: true, ...(both ? { both } : {}) });

/* ---------------- VOICE (2026-10-09) ---------------- */

/** SOUND : le grand bloc de VOICE, ce que la voix joue (une liste : OFF, 909, 808, MM, ses samples). */
const SOUND: PageSlot = { ...lockable('SOUND', 'voice:sound', 'sound', 'snd', { locks: ['snd', 'mach', 'syn', 'slev'], level: true }), w: 2 };
// VOL sur deux cases (2026-10-10, Mika : "velocite et volume pour moi c'est la meme chose donc on merge !") : plus de bloc
// VEL ; les nouveaux pas gardent la velocite de la voix (HIGH au depart), un pas tenu puis glisse change encore la sienne
// (la rangee VEL de EDIT aussi), et en P-LOCK VOL verrouille le volume du pas
const VOL: PageSlot = { ...lockable('VOL', 'vol', 'level', 'level'), w: 2 };
// PITCH et FINE (et START de ENV) reglent toute la voix : sans l'etiquette BOTH (la revue du 2026-10-09 : au telephone
// elle coupait ROOT et FROM TOP), elle reste aux potards de machine qui touchent aussi le sample (ATTACK, DRIVE, SNAPPY)
const PITCH: PageSlot = lockable('PITCH', 'vtune', 'barc', 'tune');
const FINE: PageSlot = lockable('FINE', 'vfine', 'barc', 'fine');
const LEN = layered('LEN', 'l:len', 'decay', 'slen', 'sample', { lockName: 'S.LEN' });
const REV = layered('REV', 'l:rev', 'notch', 'srev', 'sample', { lockName: 'S.REV' });
// MIX sur deux cases (revue du 2026-10-09 : sur une seule, au telephone, SYN 0 SMP 127 se coupait et les mots SYN et
// SMP du curseur se chevauchaient) ; SYNTH remplit ainsi ses huit cases (MACHINE, MIX, TUNE puis les quatre potards)
const MIX: PageSlot = { ...lockable('MIX', 'voice:mix', 'mix', 'syn', { locks: ['syn', 'slev'], level: true }), w: 2 };
// Sans l'etiquette MACHINE : le bloc est la machine elle-meme (la revue du 2026-10-09 : MACHINE et ses crans se chevauchaient)
const MACHINE: PageSlot = { ...lockable('MACHINE', 'l:mach', 'notch', 'mach'), layer: 'synth' };

/**
 * Une famille qui a des samples (le dossier du site, ou ceux de Mika dans ce
 * navigateur, audio/samples.ts ; BD et SD d'origine) : LEN, REV et l'onglet
 * SYNTH. Lu a chaque fois : la liste bouge avec les samples de Mika.
 */
const hasSamples = (f: KitFamily | null): boolean => !!f && samplesOf(f).length > 0;

/** VOICE, l'onglet principal, selon la famille de la voix (smp : elle a des samples). */
function voiceMain(f: KitFamily | null, smp: boolean): readonly PageSlot[] {
  if (f && smp) return [SOUND, VOL, PITCH, FINE, LEN, REV];
  // Le clap garde GATE (la piece de son 909 et de son MM), sa seule touche de machine
  if (f === 'cp') return [SOUND, VOL, PITCH, FINE, synth('GATE', 'r:gate', 'notch', 'gate')];
  return [SOUND, VOL, PITCH, FINE];
}

/** VOICE SYNTH (BD, SD) : la machine de la couche SYNTH, MIX (la synthese sous le sample), ses potards. */
function voiceSynth(f: KitFamily | null): readonly PageSlot[] {
  if (f === 'bd')
    return [
      MACHINE,
      MIX,
      synth('TUNE', 'r:tune', 'barc', 'ktune'),
      synth('ATTACK', 'r:attack', 'bar', 'kattack', true),
      synth('SWEEP', 'r:sweep', 'bar', 'ksweep'),
      synth('DECAY', 'r:decay', 'decay', 'kdecay'),
      synth('DRIVE', 'r:drive', 'bar', 'kdrive', true),
    ];
  if (f === 'sd')
    return [
      MACHINE,
      MIX,
      synth('TUNE', 'r:sdtune', 'barc', 'sdtune'),
      synth('SNAPPY', 'r:snappy', 'bar', 'snappy', true),
      synth('TONE', 'r:sdtone', 'barc', 'sdtone'),
      synth('DECAY', 'r:sddecay', 'decay', 'sddecay'),
      synth('GATE', 'r:gate', 'notch', 'gate', true),
    ];
  // Les autres familles (une par voix depuis le 2026-10-18) : la machine et MIX, pour poser la synthese sous un sample
  // (revue du 2026-10-18 : l'onglet SYNTH s'ouvrait vide) ; le clap y garde GATE, que VOICE ne montre plus
  if (f === 'cp') return [MACHINE, MIX, synth('GATE', 'r:gate', 'notch', 'gate', true)];
  if (f) return [MACHINE, MIX];
  return [];
}

/* ---------------- FLTR, ENV, FX (2026-10-09) ---------------- */

const FLTR: readonly PageSlot[] = [
  lockable('FREQ', 'vfcut', 'cut', 'fcut'),
  lockable('RESO', 'vfreso', 'reso', 'freso'),
  lockable('TYPE', 'vftype', 'ftype', 'ftype'),
  lockable('TONE', 'tone', 'tone', 'tone'),
  lockable('ATK', 'vfatk', 'atk', 'fatk', { lockName: 'F.ATK' }),
  lockable('DEC', 'vfdec', 'decay', 'fdec', { lockName: 'F.DEC' }),
  lockable('ENV', 'vfenv', 'barc', 'fenv', { lockName: 'F.ENV' }),
  { label: 'FILTER', target: null, scope: 'track', draw: 'bar', graph: 'filter' },
];

/** ENV (l'ancien AMP) : l'enveloppe du coup, d'ou il part, sa place ; VOL est passe dans VOICE. */
const ENV: readonly PageSlot[] = [
  lockable('ATK', 'vatk', 'atk', 'atk'),
  lockable('HOLD', 'vhold', 'hold', 'hold'),
  lockable('DEC', 'vdecay', 'decay', 'decay'),
  lockable('START', 'vstart', 'start', 'start'),
  lockable('PAN', 'vpan', 'barc', 'pan'),
  { label: 'AMP ENV', target: null, scope: 'track', draw: 'bar', graph: 'ahd', w: 3 },
];

/** Un FX de la voix (VOICE FX) : un bloc normal sur la face DT2 (Mika : pas de bande etroite compressee), deux rangees ailleurs. */
const voiceFx = (label: string, target: SlotTarget, lock: LockKey): PageSlot => ({ ...lockable(label, target, 'bar', lock), voiceTag: true, h: DT2_FACE ? 1 : 2 });
// HELL (2026-11-13, le plugin) : l'envoi de la piste vers HELL, apres REVERB (ses reglages : OPEN, onglet FX)
const FXV: readonly PageSlot[] = [
  voiceFx('DIST', 'vdist', 'dist'),
  voiceFx('CHORUS', 'vchorus', 'chorus'),
  voiceFx('DELAY', 'vdelay', 'delay'),
  voiceFx('REVERB', 'vreverb', 'reverb'),
  ...(IN_PLUGIN ? [voiceFx('HELL', 'vhell', 'hell')] : []),
];

/** GLOBAL FX : les huit encodeurs du desktop, dans le meme ordre (theme.ts GLOBAL_ENCODERS) ; jamais verrouilles. */
const FXG: readonly PageSlot[] = [
  // DIST touche aussi le kick depuis le 2026-10-18 (Mika : "le dist global doit fonctionner aussi pour le kick") : sans NO BD
  live('DIST', 'dist', 'bar', 'all'),
  live('CHORUS', 'chorus', 'bar', 'all', true),
  live('DELAY', 'delay', 'bar', 'all', true),
  live('REVERB', 'reverb', 'bar', 'all', true),
  // Le plugin (2026-12-06, Mika : "faut qu'on puisse modif le Hell") : HELL a la place de STRETCH (STRETCH reste dans OPEN > MASTER)
  IN_PLUGIN ? live('HELL', 'z:hell' as SlotTarget, 'bar', 'all') : live('STRETCH', 'stretch', 'stretch', 'all'),
  live('SWING', 'swing', 'swing', 'all'),
  // BIT et COMP (2026-10-10, a la place de DLY TIME et DLY FB) : toute la sortie, kick compris
  live('BIT', 'bits', 'bar', 'all'),
  live('COMP', 'comp', 'bar', 'all'),
];

/**
 * MASTER (V.4.2, 2026-10-27) : le volume de sortie et le tempo de la machine, sur les potards A et B (MASTER et TEMPO de
 * l'en-tete de l'ecran, qui ne se touche plus au desktop) ; jamais verrouilles, ni dans une scene (rytm/sceneParams.ts :
 * passthrough). Le reste de la page est vide.
 */
const FXM: readonly PageSlot[] = [live('MASTER', 'level', 'level', 'all'), live('TEMPO', 'tempo', 'bar', 'all')];

/* ---------------- TRIG, MOD, TEMPO, MIXER (V.5.0, 2026-10-29, la face facon Digitakt du desktop) ---------------- */

/**
 * TRIG 1/2 : A NOTE (le TUNE de la voix, au demi-ton, verrouillable), B VEL (la velocite des nouveaux pas ; en P-LOCK celle du
 * pas). V.5.1 (2026-10-29, l'etape D2, audio/trig.ts) : C LEN, D PROB, E COND, F uTIME, G LFO.T, H vide ; TRIG 2/2 : A RTRG,
 * B RATE, C VFAD, D RLEN. Les reglages de trig de la voix (q:<reglage>) : sans pas tenu le defaut de la voix dans le pattern,
 * avec un pas tenu (REC) le verrou du pas, comme les autres pages.
 */
const trigSlot = (label: string, p: string, draw: SlotDraw, lockName?: string): PageSlot => lockable(label, `q:${p}` as SlotTarget, draw, p as LockKey, lockName ? { lockName } : {});
const TRIG: readonly PageSlot[] = [
  lockable('NOTE', 'vtune', 'barc', 'tune'),
  lockable('VEL', 'step:vel', 'level', 'vel'),
  trigSlot('LEN', 'len', 'decay'),
  trigSlot('PROB', 'prob', 'level'),
  trigSlot('COND', 'cond', 'cond'),
  trigSlot('μTIME', 'utime', 'barc', 'μTIME'),
  trigSlot('LFO.T', 'lfot', 'notch'),
];
/**
 * TRIG 2/2, et dans le plugin (2026-11-08) E TLEN : la longueur de la piste (PTN = celle du pattern, 1 a 64 pas = la sienne,
 * la polymetrie de la Digitakt II), un reglage de la piste dans le pattern, jamais verrouille.
 */
const TRIG2: readonly PageSlot[] = [
  trigSlot('RTRG', 'rtrg', 'notch'),
  trigSlot('RATE', 'rate', 'rate'),
  trigSlot('VFAD', 'vfad', 'vfad'),
  trigSlot('RLEN', 'rlen', 'decay'),
  ...(TYPED_TRACKS ? [live('TLEN', 'q:tlen' as SlotTarget, 'bar')] : []),
];
/**
 * MOD 1/2 et 2/2 (V.5.1, audio/lfo.ts) : les deux LFO de la voix, A SPD, B MULT, C FADE, D DEST, E WAVE, F PHAS, G MODE, H
 * DEP ; des reglages de la voix (presets, UNDO), verrouillables, hors des scenes en D2.
 */
const lfoSlots = (n: 1 | 2): readonly PageSlot[] => {
  const s = (label: string, k: string, draw: SlotDraw): PageSlot => trigSlot(label, `l${n}${k}`, draw, `L${n} ${label}`);
  return [s('SPD', 'spd', 'barc'), s('MULT', 'mul', 'notch'), s('FADE', 'fad', 'barc'), s('DEST', 'dst', 'notch'), s('WAVE', 'wav', 'wave'), s('PHAS', 'phs', 'bar'), s('MODE', 'mod', 'notch'), s('DEP', 'dep', 'barc')];
};
/**
 * MOD 1/2 du plugin (2026-11-12, Mika : "MOD est vraiment trop complexe") : les deux LFO, quatre potards chacun : DEST (ce
 * qu'il fait bouger), RATE (sa vitesse en valeurs musicales, actions/lfoRate.ts), DEPTH, WAVE. MULT, FADE, PHAS et MODE
 * gardent ce qu'ils avaient. DEST, DEPTH et WAVE se verrouillent comme avant ; RATE non.
 */
const lfoSimple = (n: 1 | 2): PageSlot[] => [
  trigSlot(`L${n} DEST`, `l${n}dst`, 'notch', `L${n} DEST`),
  live(`L${n} RATE`, `z:l${n}rate` as SlotTarget, 'notch'),
  trigSlot(`L${n} DEPTH`, `l${n}dep`, 'barc', `L${n} DEP`),
  trigSlot(`L${n} WAVE`, `l${n}wav`, 'wave', `L${n} WAVE`),
];
// Un seul LFO dans le plugin (2026-11-25, Mika : "j'en vois pas l'utilite d'en avoir deux et aussi complexes") : A DEST, B RATE,
// C DEPTH, D WAVE ; le LFO 2 d'un pattern d'avant joue encore (son OFF : la sous-page LFO d'OPEN)
const MOD: readonly PageSlot[] = TYPED_TRACKS ? lfoSimple(1) : lfoSlots(1);
const MOD2: readonly PageSlot[] = lfoSlots(2);
/**
 * MOD 2/2, VAR (le plugin, 2026-11-12, Mika : "quelque chose qui fait varier le son") : chaque coup de la piste tire au sort
 * un ecart (audio/trig.ts VarParam) ; A TUNE, B FREQ, C LEV, D PAN, E DEC, F START, G CHNC, H SEED. Des reglages de la piste
 * dans le pattern, comme TLEN : jamais verrouilles.
 */
const VAR_SLOTS: readonly PageSlot[] = [
  live('TUNE', 'q:vtun' as SlotTarget, 'bar'),
  live('FREQ', 'q:vflt' as SlotTarget, 'bar'),
  live('LEV', 'q:vlev' as SlotTarget, 'bar'),
  live('PAN', 'q:vpan' as SlotTarget, 'bar'),
  live('DEC', 'q:vdec' as SlotTarget, 'bar'),
  live('START', 'q:vsta' as SlotTarget, 'bar'),
  live('CHNC', 'q:vchn' as SlotTarget, 'level'),
  live('SEED', 'q:vsed' as SlotTarget, 'notch'),
];
/** TEMPO (FUNC + TRIG) : A BPM (le TEMPO de toujours, le SYNC du MIXER compris), B SWING ; jamais verrouilles. */
const TEMPO: readonly PageSlot[] = [live('BPM', 'tempo', 'bar', 'all'), live('SWING', 'swing', 'swing', 'all')];
/** MIXER 1/2 LEVELS (FUNC + MOD) : A a H, le VOL de BD SD CH OH CP TOM HT CY (m:<voix>, rytm:voice:<voix>:level). */
const MIXER_VOICES: readonly Inst[] = ['BD', 'SD', 'CH', 'OH', 'CP', 'TOM', 'HT', 'CY'];
const MIXER: readonly PageSlot[] = MIXER_VOICES.map((v) => live(v, `m:${v}` as SlotTarget, 'level', 'all'));

/*
 * Les pages des FX globaux (2026-10-10) : toujours la meme grille, la quantite
 * du FX en grand carre a gauche (2 x 2, son bloc de GLOBAL FX), ses reglages
 * dans la moitie droite (un seul : 2 x 2 ; deux : deux hauts ; trois : un large
 * dessus, deux dessous). Toute la machine (ALL), jamais verrouilles (GLOBAL en
 * P-LOCK) ; le bloc k reste le potard k (rytm:knob:k+1).
 */
const fxAmount = (label: string, target: SlotTarget, noBd: boolean): PageSlot => ({ ...live(label, target, 'bar', 'all', noBd), w: 2, h: 2 });
const fxSet = (label: string, target: SlotTarget, draw: SlotDraw, w: number, h: number): PageSlot => ({ ...live(label, target, draw, 'all'), w, h });
const FX_DETAIL_SLOTS: Readonly<Record<FxDetailId, readonly PageSlot[]>> = {
  // DIST : la saturation, puis son passe-bas (TONE, 16 kHz : ouvert)
  fxdist: [fxAmount('DIST', 'dist', false), fxSet('TONE', 'xtone', 'cut', 2, 2)],
  // CHORUS : la vitesse et la profondeur de ses LFO
  fxchorus: [fxAmount('CHORUS', 'chorus', true), fxSet('RATE', 'crate', 'bar', 1, 2), fxSet('DEPTH', 'cdepth', 'bar', 1, 2)],
  // DELAY : son temps en divisions (large : ses six crans), ses repetitions, le passe-bas des echos
  fxdelay: [fxAmount('DELAY', 'delay', true), fxSet('TIME', 'dtime', 'time', 2, 1), fxSet('FEEDBACK', 'dfb', 'decay', 1, 1), fxSet('TONE', 'dtone', 'cut', 1, 1)],
  // REVERB : la longueur de sa queue (large), ses aigus, son pre-delay
  // Le plugin (2026-11-16, Mika : "je veux un parametre gated reverb dans les fx") : le GATE en E, apres PRE (SIZE, TONE et
  // PRE gardent leurs potards B, C, D) ; SIZE cede la moitie de sa case
  fxreverb: IN_PLUGIN
    ? [fxAmount('REVERB', 'reverb', true), fxSet('SIZE', 'rsize', 'decay', 1, 1), fxSet('TONE', 'rtone', 'cut', 1, 1), fxSet('PRE', 'rpre', 'start', 1, 1), fxSet('GATE', 'rgate', 'bar', 1, 1)]
    : [fxAmount('REVERB', 'reverb', true), fxSet('SIZE', 'rsize', 'decay', 2, 1), fxSet('TONE', 'rtone', 'cut', 1, 1), fxSet('PRE', 'rpre', 'start', 1, 1)],
  // BIT : la profondeur, puis l'echantillonnage divise (RATE)
  fxbit: [fxAmount('BIT', 'bits', false), fxSet('RATE', 'brate', 'bar', 2, 2)],
  // COMP (refait le 2026-10-18, Mika : "donne-moi le choix avec du ratio et threshold !") : COMP, son MIX (0 : le son
  // tel quel), en haut a gauche sur deux rangees avec l'aiguille de sa reduction ; THRESH et RATIO juste a cote, en haut ;
  // ATTACK ; dessous RELEASE (AUTO tout en haut), MAKEUP (AUTO tout en bas) et le HPF de sa chaine laterale (OFF, 60,
  // 120 Hz). KNEE (6 dB au depart) : au desktop depuis le 2026-10-27 la case H, la seule libre une fois les blocs a la
  // place de leurs potards (decision P2-05) ; au telephone pas de case (la grille est pleine) : MIDI rytm:enc:cknee
  fxcomp: [
    { ...fxAmount('COMP', 'comp', false), w: 1, h: 2, draw: 'gr' },
    fxSet('THRESH', 'cthr', 'bar', 1, 1),
    fxSet('RATIO', 'cratio', 'notch', 1, 1),
    fxSet('ATTACK', 'catk', 'atk', 1, 1),
    fxSet('RELEASE', 'crel', 'decay', 1, 1),
    fxSet('MAKEUP', 'cmake', 'bar', 1, 1),
    fxSet('HPF', 'chpf', 'notch', 1, 1),
    ...(PORTRAIT ? [] : [fxSet('KNEE', 'cknee', 'bar', 1, 1)]),
  ],
};

/*
 * Les pages des FX sous la voix (2026-10-10, l'onglet VOICE) : la meme grille,
 * le grand carre est l'envoi de la voix (son bloc de VOICE FX : vdelay, son
 * verrou, la voix en etiquette), les reglages ceux de la page GLOBAL (toute la
 * machine, ALL dans le bloc meme au telephone, GLOBAL en P-LOCK, jamais
 * verrouilles). Les memes objets que la page GLOBAL : leur cible, leur INFOS.
 */
const voiceAmount = (label: string, target: SlotTarget, lock: LockKey): PageSlot => ({ ...lockable(label, target, 'bar', lock), voiceTag: true, w: 2, h: 2 });
const voiceSide = (d: FxDetailId): readonly PageSlot[] => FX_DETAIL_SLOTS[d].slice(1).map((s) => ({ ...s, tagAlways: true }));
const FX_VOICE_SLOTS: Readonly<Record<FxVoiceDetailId, readonly PageSlot[]>> = {
  fxvdist: [voiceAmount('DIST', 'vdist', 'dist'), ...voiceSide('fxdist')],
  fxvchorus: [voiceAmount('CHORUS', 'vchorus', 'chorus'), ...voiceSide('fxchorus')],
  fxvdelay: [voiceAmount('DELAY', 'vdelay', 'delay'), ...voiceSide('fxdelay')],
  fxvreverb: [voiceAmount('REVERB', 'vreverb', 'reverb'), ...voiceSide('fxreverb')],
};

/**
 * La page du FX global d'un reglage (2026-10-10) : sa quantite (dist) ou l'un
 * de ses reglages (xtone, dtime) ; null : aucune (STRETCH, SWING, un reglage de voix).
 */
export function fxDetailOf(t: SlotTarget | string): FxDetailId | null {
  for (const d of FX_DETAILS) if (FX_DETAIL_SLOTS[d].some((s) => s.target === t)) return d;
  return null;
}

/** La page sous la voix d'un FX de la voix (2026-10-10, une tape sur DELAY de VOICE FX : fxvdelay) ; null : aucune. */
export function fxVoiceDetailOf(t: SlotTarget | string): FxVoiceDetailId | null {
  for (const d of FX_VOICE_DETAILS) if (FX_VOICE_SLOTS[d][0].target === t) return d;
  return null;
}

/* ---------------- SRC par machine (V.6.0, lane B5, 2026-11-01, la face DT2) ---------------- */

/*
 * Cahier dt2 3.2 et 4.2 : la page SRC montre la machine de la piste active, a la Digitakt. Constante sur toutes les
 * machines : A TUNE, B PLAY (FWD / REV), C vide, D le sample (SAMP en ONESHOT, SND la couche sample d'une synthese), H LEV.
 * ONESHOT : E STRT, F LEN, G LOOP (V.6.1), H LEV (le niveau du sample) ; 2/2 : FINE. Une machine de synthese : E F G ses
 * trois premiers potards, H LEV (la synthese) ; 2/2 : le reste (ses autres potards, MODL 909 / 808 / MM, SMP le niveau de
 * la couche sample, FINE, STRT, LEN). Les cibles t:<reglage> lisent et ecrivent la piste active dans le store des 16
 * pistes (actions/internal/kit.ts) : la piste 9 a les memes pages que la piste 1. Le verrou de chaque bloc est le meme id
 * que son reglage (cahier 4.1 : l'espace des reglages = l'espace des verrous).
 */
const tk = (label: string, d: string, draw: SlotDraw, lock?: LockKey): PageSlot => ({ label, target: `t:${d}` as SlotTarget, scope: 'track', draw, ...(lock ? { lock } : {}) });
const SRC_TUNE = tk('TUNE', 'tune', 'barc', 'tune');
const SRC_PLAY = tk('PLAY', 'srev', 'notch', 'srev');
const SRC_MACH = tk('MACH', 'mach', 'notch');
const SRC_SAMP = tk('SAMP', 'snd', 'sound', 'snd');
const SRC_SND = tk('SND', 'snd', 'sound', 'snd');
const SRC_STRT = tk('STRT', 'sstart', 'start', 'sstart');
const SRC_LEN = tk('LEN', 'slen', 'decay', 'slen');
const SRC_SLEV = tk('LEV', 'slev', 'level', 'slev');
const SRC_SMP = tk('SMP', 'slev', 'level', 'slev');
// Le plugin (2026-11-10) : H LEV regle le niveau de la piste (t:vol, son VOL : les scenes A et B le gardent, le crossfader le
// mene ; son verrou : celui de VOL) ; le niveau du sample d'avant y est passe (audio/tracks.ts typedKit)
const SRC_VOL = tk('LEV', 'vol', 'level', 'level');
// Le plugin (2026-11-10, Mika, sur SRC 2/2 : "je ne sais pas comment modifier le start ou le end") : la 2/2 est la page du
// sample en grand, A STRT et E END (la fin : le meme reglage que LEN) a gauche du dessin, S et E se tirent a la souris
// (plugin/ScreenMouse.tsx) ; FINE passe sur la 1/2 (C, la case de MACH)
const SRC_END = tk('END', 'slen', 'decay', 'slen');
const SRC_SYN = tk('LEV', 'syn', 'level', 'syn');
const SRC_FINE = tk('FINE', 'fine', 'barc', 'fine');
const SRC_MODL = tk('MODL', 'model', 'notch', 'mach');
/** LOOP (G de ONESHOT) : FWD LOOP et REV LOOP arrivent en V.6.1 (cahier 3.2) ; le bloc le dit (SOON). */
const SRC_LOOP: PageSlot = { label: 'LOOP', target: null, scope: 'track', draw: 'bar' };
/** Les potards d'une machine de synthese (ses reglages de piste), dans l'ordre ou ils prennent E F G puis la 2/2. */
const MACHINE_KNOBS: Readonly<Partial<Record<string, readonly PageSlot[]>>> = {
  bd: [tk('DEC', 'kdecay', 'decay', 'kdecay'), tk('SWP', 'ksweep', 'bar', 'ksweep'), tk('DRV', 'kdrive', 'bar', 'kdrive'), tk('PTCH', 'ktune', 'barc', 'ktune'), tk('ATK', 'kattack', 'bar', 'kattack')],
  sd: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('SNAP', 'snappy', 'bar', 'snappy'), tk('TONE', 'sdtone', 'barc', 'sdtone'), tk('PTCH', 'sdtune', 'barc', 'sdtune'), tk('GATE', 'gate', 'notch', 'gate')],
  ch: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('TONE', 'sdtone', 'barc', 'sdtone'), tk('PTCH', 'sdtune', 'barc', 'sdtune')],
  oh: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('TONE', 'sdtone', 'barc', 'sdtone'), tk('PTCH', 'sdtune', 'barc', 'sdtune')],
  cp: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('TONE', 'sdtone', 'barc', 'sdtone'), tk('GATE', 'gate', 'notch', 'gate')],
  tom: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('SWP', 'ksweep', 'bar', 'ksweep'), tk('PTCH', 'sdtune', 'barc', 'sdtune'), tk('TONE', 'sdtone', 'barc', 'sdtone')],
  ht: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('SWP', 'ksweep', 'bar', 'ksweep'), tk('PTCH', 'sdtune', 'barc', 'sdtune'), tk('TONE', 'sdtone', 'barc', 'sdtone')],
  cy: [tk('DEC', 'sddecay', 'decay', 'sddecay'), tk('TONE', 'sdtone', 'barc', 'sdtone'), tk('PTCH', 'sdtune', 'barc', 'sdtune')],
};
const NONE: PageSlot = EMPTY;
const DT2_SRC_CACHE = new Map<string, readonly PageSlot[]>();

/** Les deux sous-pages SRC d'une machine (cahier 4.2 : oneshot, bd, sd, ch, oh, cp, tom, ht, cy), sub 0 ou 1. */
export function dt2SrcPage(mach: string, sub: 0 | 1): readonly PageSlot[] {
  const key = `${mach}|${sub}`;
  const hit = DT2_SRC_CACHE.get(key);
  if (hit) return hit;
  let out: readonly PageSlot[];
  // Le plugin : la machine ne se change pas (une piste a son type, des samples seulement : audio/tracks.ts TYPED_TRACKS) ;
  // LOOP (pas encore joue) n'y est pas
  if (mach === 'oneshot' && TYPED_TRACKS) out = sub === 0 ? [SRC_TUNE, SRC_PLAY, SRC_FINE, SRC_SAMP, SRC_STRT, SRC_LEN, NONE, SRC_VOL] : [SRC_STRT, NONE, NONE, NONE, SRC_END];
  else if (mach === 'oneshot') out = sub === 0 ? [SRC_TUNE, SRC_PLAY, SRC_MACH, SRC_SAMP, SRC_STRT, SRC_LEN, SRC_LOOP, SRC_SLEV] : [SRC_FINE];
  else {
    const kn = MACHINE_KNOBS[mach] ?? [];
    // E F G : ses potards ; une machine qui en a moins y met la couche sample (STRT, LEN, SMP)
    const efg = [...kn.slice(0, 3), SRC_STRT, SRC_LEN, SRC_SMP].slice(0, 3);
    const used = new Set(efg.map((s) => s.target));
    const rest = [...kn.slice(3), NONE, NONE].slice(0, 2);
    const tail = [SRC_SMP, SRC_FINE, SRC_STRT, SRC_LEN].map((s) => (used.has(s.target) ? NONE : s));
    out = sub === 0 ? [SRC_TUNE, SRC_PLAY, SRC_MACH, SRC_SND, ...efg, SRC_SYN] : [...rest, NONE, SRC_MODL, ...tail];
  }
  DT2_SRC_CACHE.set(key, out);
  return out;
}

/**
 * La machine SRC de la piste d'une voix (V.6.0) : celle du store des 16 pistes ; null : aucune piste. La face DT2 (l'integration
 * de la V.6.0) : la piste active de la saisie (state/trk.ts activeTrack), T9 a T16 compris (le motif n'a alors plus de voix).
 */
function machineOf(inst: Inst | null): string | null {
  const t = DT2_FACE ? activeTrack.get() : normTrackKey(inst as string | null);
  return t ? tracks.of(t).mach : null;
}

const CACHE = new Map<string, readonly PageSlot[]>();

/** Les blocs d'un ecran pour la voix choisie (null : aucune), tels que l'ecran, le Dock et le MIDI les voient. */
export function pageSlots(screen: RytmScreenId, inst: Inst | null): readonly PageSlot[] {
  // La face DT2 (V.6.0) : SRC 1/2 et 2/2 suivent la machine de la piste active (sans piste : celles de ONESHOT, a peine)
  if (DT2_FACE && (screen === 'voice' || screen === 'synth')) return dt2SrcPage(machineOf(inst) ?? 'oneshot', screen === 'voice' ? 0 : 1);
  const f = inst ? familyOf(inst as ShotId) : null;
  const smp = hasSamples(f);
  const key = `${screen}|${f ?? (inst ? 'own' : 'none')}|${smp ? 1 : 0}`;
  let out = CACHE.get(key);
  if (out) return out;
  switch (screen) {
    case 'voice':
      out = voiceMain(f, smp);
      break;
    case 'synth':
      out = voiceSynth(f);
      break;
    case 'fltr':
      out = FLTR;
      break;
    case 'env':
      out = ENV;
      break;
    case 'fxv':
      out = FXV;
      break;
    case 'fxg':
      out = FXG;
      break;
    case 'fxm':
      out = FXM;
      break;
    case 'trig':
      out = TRIG;
      break;
    case 'mod':
      out = MOD;
      break;
    case 'trig2':
      out = TRIG2;
      break;
    case 'mod2':
      out = MOD2;
      break;
    case 'mod3':
      out = VAR_SLOTS;
      break;
    case 'tempo':
      out = TEMPO;
      break;
    case 'mixer':
      out = MIXER;
      break;
    default:
      out = isFxVoiceDetail(screen) ? FX_VOICE_SLOTS[screen] : FX_DETAIL_SLOTS[screen];
  }
  CACHE.set(key, out);
  return out;
}

/** Les onglets d'une page pour cette voix (VOICE SYNTH : les familles qui ont des samples, BD et SD d'origine). */
export function screensOf(page: RytmPageId, inst: Inst | null): readonly RytmScreenId[] {
  if (page !== 'voice') return PAGE_TABS[page];
  // La face DT2 (V.6.0) : SRC a toujours ses deux sous-pages (la machine, puis le reste)
  if (DT2_FACE) return PAGE_TABS.voice;
  const f = inst ? familyOf(inst as ShotId) : null;
  return hasSamples(f) ? PAGE_TABS.voice : ['voice'];
}

/** L'ecran d'une page a l'onglet tab (un onglet qui n'existe pas pour cette voix : le premier). */
export function screenOf(page: RytmPageId, tab: number, inst: Inst | null): RytmScreenId {
  const list = screensOf(page, inst);
  return list[Math.max(0, Math.min(list.length - 1, Math.round(tab)))] ?? list[0];
}

/** Les ecrans de toutes les pages pour cette voix, dans l'ordre (les listes des verrous). */
export function allScreens(inst: Inst | null): readonly RytmScreenId[] {
  return RYTM_PAGES.flatMap((p) => screensOf(p.id, inst));
}

/* ---------------- la grille (2026-10-09) ---------------- */

/** La place d'un bloc dans la grille de 4 x 2 : sa colonne, sa rangee, sa largeur et sa hauteur en cases. */
export interface SlotCell {
  c: number;
  r: number;
  w: number;
  h: number;
}

const GRID_COLS = 4;
const GRID_ROWS = 2;
const CELLS = new WeakMap<readonly PageSlot[], readonly SlotCell[]>();

/**
 * Les cases des blocs d'un ecran : chacun a la premiere place libre (de
 * gauche a droite, de haut en bas) ou il tient sur ses w x h cases. Le bloc
 * k garde son rang (le potard k, le MIDI rytm:knob:k+1).
 */
export function slotCells(slots: readonly PageSlot[]): readonly SlotCell[] {
  let out = CELLS.get(slots);
  if (out) return out;
  const used: boolean[] = new Array(GRID_COLS * GRID_ROWS).fill(false);
  const fits = (c: number, r: number, w: number, h: number): boolean => {
    if (c + w > GRID_COLS || r + h > GRID_ROWS) return false;
    for (let y = r; y < r + h; y += 1) for (let x = c; x < c + w; x += 1) if (used[y * GRID_COLS + x]) return false;
    return true;
  };
  out = slots.map((s) => {
    const w = s.w ?? 1;
    const h = s.h ?? 1;
    for (let i = 0; i < GRID_COLS * GRID_ROWS; i += 1) {
      const c = i % GRID_COLS;
      const r = Math.floor(i / GRID_COLS);
      if (!fits(c, r, w, h)) continue;
      for (let y = r; y < r + h; y += 1) for (let x = c; x < c + w; x += 1) used[y * GRID_COLS + x] = true;
      return { c, r, w, h };
    }
    return { c: 0, r: 0, w: 0, h: 0 };
  });
  CELLS.set(slots, out);
  return out;
}

/* ---------------- la loi de la face (2026-10-27) ---------------- */

/**
 * 2026-10-27 (Mika : "les knobs de droite doivent se refleter") : au desktop, la loi de la face. mirror : le bloc k pose
 * dans la case k (colonne k % 4, rangee k >> 2), la place du potard k ; cell : l'ecran d'avant, le potard k tourne le bloc
 * pose sur sa case (le repli, une ligne).
 */
export type FaceLaw = 'mirror' | 'cell';
export const FACE_LAW: FaceLaw = 'mirror';
/** Les ecrans de la face (le desktop) ; le telephone garde son rangement (phase 5). */
export const FACE_PAGES: boolean = !PORTRAIT;

const MIRROR_CELLS = new WeakMap<readonly PageSlot[], readonly SlotCell[]>();

/**
 * Les cases d'un ecran sous la loi mirror (2026-10-27) : chaque bloc k (les huit premiers) dans sa case k, une case de
 * large ; un bloc de la premiere rangee que sa table veut haut garde ses deux rangees quand la case k + 4 n'a pas de bloc
 * a elle ; un dessin (l'enveloppe, le filtre) garde sa largeur sur les cases suivantes de sa rangee qui n'ont pas de bloc
 * a elles ; SOUND, VOL, MIX et les quantites des FX perdent leurs colonnes de plus.
 */
function mirrorCells(slots: readonly PageSlot[]): readonly SlotCell[] {
  let out = MIRROR_CELLS.get(slots);
  if (out) return out;
  const n = Math.min(GRID_COLS * GRID_ROWS, slots.length);
  const cells: SlotCell[] = slots.map((_, k) => (k < n ? { c: k % GRID_COLS, r: Math.floor(k / GRID_COLS), w: 1, h: 1 } : { c: 0, r: 0, w: 0, h: 0 }));
  // une case prise par un bloc qui n'est pas le sien (une rangee de plus, une colonne de plus)
  const taken: boolean[] = new Array(GRID_COLS * GRID_ROWS).fill(false);
  const own = (j: number): boolean => j < n;
  for (let k = 0; k < Math.min(n, GRID_COLS); k += 1) {
    if ((slots[k].h ?? 1) > 1 && !own(k + GRID_COLS)) {
      cells[k].h = 2;
      taken[k + GRID_COLS] = true;
    }
  }
  for (let k = 0; k < n; k += 1) {
    const s = slots[k];
    if (!s.graph) continue;
    const want = s.w ?? 1;
    const c0 = cells[k].c;
    const r0 = cells[k].r;
    let w = 1;
    while (w < want && c0 + w < GRID_COLS) {
      const j = r0 * GRID_COLS + c0 + w;
      const below = cells[k].h > 1 ? j + GRID_COLS : -1;
      if (own(j) || taken[j] || (below >= 0 && (own(below) || taken[below]))) break;
      taken[j] = true;
      if (below >= 0) taken[below] = true;
      w += 1;
    }
    cells[k].w = w;
  }
  out = cells;
  MIRROR_CELLS.set(slots, out);
  return out;
}

/** Les cases d'un ecran selon une loi (pure, en cache par ecran) ; cell : slotCells. */
export function faceCellsOf(slots: readonly PageSlot[], law: FaceLaw): readonly SlotCell[] {
  return law === 'cell' ? slotCells(slots) : mirrorCells(slots);
}

/** Les cases d'un ecran : celles de la face au desktop, le rangement d'aujourd'hui au telephone. */
export const cellsOf = (slots: readonly PageSlot[]): readonly SlotCell[] => (FACE_PAGES ? faceCellsOf(slots, FACE_LAW) : slotCells(slots));

/**
 * Le bloc que tourne le potard j (sa case) : mirror, j s'il existe, sinon le bloc dont la case couvre j (un bloc haut, un
 * dessin) ; cell, le bloc pose sur la case j ; null : rien. Un dessin est rendu (pageDial dit IS A PICTURE).
 */
export function faceBlockOf(slots: readonly PageSlot[], j: number, law: FaceLaw = FACE_LAW): number | null {
  if (j < 0 || j >= GRID_COLS * GRID_ROWS) return null;
  if (law === 'mirror' && j < Math.min(GRID_COLS * GRID_ROWS, slots.length)) return j;
  const cells = faceCellsOf(slots, law);
  const c = j % GRID_COLS;
  const r = Math.floor(j / GRID_COLS);
  for (let k = 0; k < cells.length; k += 1) {
    const x = cells[k];
    if (x.w > 0 && c >= x.c && c < x.c + x.w && r >= x.r && r < x.r + x.h) return k;
  }
  return null;
}

/** Les cases que l'ecran laisse libres (ni bloc ni dessin) : colonne, rangee (celles de la face au desktop, 2026-10-27). */
export function freeCells(slots: readonly PageSlot[]): { c: number; r: number }[] {
  const cells = cellsOf(slots);
  const out: { c: number; r: number }[] = [];
  for (let r = 0; r < GRID_ROWS; r += 1)
    for (let c = 0; c < GRID_COLS; c += 1) if (!cells.some((x, k) => slots[k].label && c >= x.c && c < x.c + x.w && r >= x.r && r < x.r + x.h)) out.push({ c, r });
  return out;
}

/**
 * L'ecran et le bloc d'un reglage pour cette voix, null s'il n'est sur aucun
 * ecran (MASTER, TEMPO, le MM-ARP) : un choix de son r:<famille> est SOUND
 * quand c'est la famille de la voix ; SOUND, SAMPLE (l'ancien) et le raccourci
 * vsound sont le meme reglage. screen : celui qu'on regarde, d'abord.
 */
export function slotOf(t: SlotTarget, inst: Inst | null, screen?: RytmScreenId): { page: RytmScreenId; k: number } | null {
  const f = inst ? familyOf(inst as ShotId) : null;
  const sound = (x: SlotTarget): boolean => x === 'vsound' || x === 'smpl:sample' || x === 'voice:sound' || (x.startsWith('r:') && f !== null && x.slice(2) === f);
  const same = (s: PageSlot): boolean => s.target !== null && (s.target === t || (sound(t) && sound(s.target)) || ((t === 'l:syn' || t === 'l:lev') && s.target === 'voice:mix'));
  // Les pages des FX globaux (2026-10-10) apres les onglets : DELAY est d'abord sur GLOBAL FX, DLY TONE sur la sienne
  const all = [...allScreens(inst), ...FX_DETAILS];
  const order = screen ? [screen, ...all.filter((id) => id !== screen)] : all;
  for (const id of order) {
    const k = pageSlots(id, inst).findIndex(same);
    if (k >= 0) return { page: id, k };
  }
  return null;
}

/** La page d'a cote (dir -1 : la precedente), en boucle. */
export function pageStep(p: RytmPageId, dir: -1 | 1): RytmPageId {
  const n = PAGE_CYCLE.length;
  const i = PAGE_CYCLE.findIndex((x) => x.id === p);
  return PAGE_CYCLE[(((i < 0 ? 0 : i) + dir) % n + n) % n].id;
}

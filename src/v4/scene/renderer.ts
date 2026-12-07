/**
 * /v4 MM-808 : le Stage. Un WebGLRenderer sur son propre canvas, la camera
 * orthographique qui ORBITE autour de la machine (scene/orbit.ts : glisser,
 * molette, pincement ; vue par defaut azimut 45, elevation 38), les
 * lumieres fixes dans le monde (cle, ciel, lisere jaune en PointLight,
 * contre-jour sur la face arriere), l'intro (spec 7.4), le sol a l'encre
 * (halo, ombres, brouillard : scene/floor.ts) et la machine de la revision
 * 2 (spec 20.3) : le chassis en coin et le panneau anodise incline, la
 * serigraphie, l'ecran OLED, les six encodeurs, RUN/STOP et CLEAR, les 12
 * pads retroeclaires, les 16 touches trig et leurs LED, le PCB et la vue
 * eclatee (explode.ts), le picking (hit.ts), le cadrage quand une section
 * s'ouvre et quand la machine s'eclate (spec 20.2.5). Boucle A LA
 * DEMANDE : une frame seulement si quelque chose a change (invalidate,
 * orbite, animateur ou tween vivant), zero frame au repos, rien du tout
 * quand l'onglet ou le canvas n'est pas visible. La carte d'ombre n'est
 * refaite que si un objet qui projette une ombre a bouge (invalidate,
 * animateur qui renvoie true) : une frame ou seule la vue a bouge, ou
 * seules des couleurs ont change (pas du sequenceur, flash, LED, ecran,
 * survol : repaint, animateur qui renvoie 'paint'), la reutilise.
 * Pendant la lecture la boucle lit l'horloge audio a chaque rAF mais ne
 * rend qu'au changement de pas (et a la fin d'un flash). Dans chaque frame
 * rendue, juste apres le rendu, les ecouteurs onView (les jumeaux, la
 * trace du panneau) relisent la projection : meme passe que le rendu, sans
 * allocation. Quand la boucle s'arrete, onIdle.
 * create() et dispose() sont re-executables (StrictMode double-monte les
 * effets en DEV).
 */

import {
  ACESFilmicToneMapping,
  NeutralToneMapping,
  DirectionalLight,
  HemisphereLight,
  Matrix4,
  PerspectiveCamera,
  PCFShadowMap,
  PointLight,
  Raycaster,
  SRGBColorSpace,
  Scene,
  Vector2,
  Vector3,
  WebGLRenderer,
  type CanvasTexture,
  type InstancedMesh,
  type Mesh,
  type Object3D,
  type Texture,
} from 'three';
import { clock } from '../audio/clock';
import { extHead } from '../plugin/head';
import { sc } from '../audio/soundcloud';
import { context, mix } from '../audio/drums';
import { INSTRUMENTS, VEL_MAX, pattern, velocity } from '../audio/pattern';
import { familyOf, kit } from '../audio/kit';
import { samplesChanged } from '../audio/samples';
import type { ShotId } from '../audio/shotsdsp';
import { machinePlaying, onPlayStart } from '../state/playLock';
import { reserve } from '../audio/sched';
import { VOICE_FX_DEFAULT, voiceFx } from '../audio/voicefx';
import { FLAGS } from '../state/flags';
import { motion } from '../state/motion';
import { editor } from '../state/editor';
import { bankGrid, banksGrid, patterns } from '../state/patterns';
import { PRESET_SLOTS, presetMode, type PresetKey } from '../state/presetMode';
import { bassExplode, explode as explodeState, voyExplode } from '../state/explode';
import { BASS, DJ, MACHINES, focus, startMachine, VOYAGER, type Focus, type MachineId } from '../state/focus';
import { view } from '../state/view';
import { intro } from '../state/intro';
import { playhead } from '../state/playhead';
import { lcd } from '../state/lcd';
import { BROWSER_ROWS, lcdSamples } from '../state/lcdSamples';
import { rytmPage } from '../state/rytmPage';
import { screenDialOf, screenDials } from '../state/screenDials';
import { rytmLock } from '../state/rytmLock';
import { rytmInfos } from '../state/rytmInfos';
import { lockMask } from '../audio/locks';
import { NO_MARKS, trigMarks } from '../rytm/trigMarks';
import { section } from '../state/section';
import { voices } from '../state/voices';
import {
  BACKDROP,
  BODY,
  BLOCKS_ARE_KNOBS,
  BTN_LED,
  CHIP,
  BOARD_CHIPS,
  COARSE_QUERY,
  COLOR,
  DPR_MAX,
  DPR_MIN_DESKTOP,
  FACE_KNOBS,
  KEY_LABELS,
  EXPLODE,
  OPEN_VIEW,
  EXPOSURE,
  APPEARANCE,
  FACE_FOLLOWS_PAGE,
  KNOB_MOTOR,
  KNOB_SHADOW_MS,
  FIRST_FRAME_WAIT_MS,
  FIT_H,
  FRAME_DESKTOP,
  FRAME_MOBILE,
  FRONT_W,
  INTRO,
  ARRIVAL_CAM,
  OLED,
  OLED_BAR,
  OLED_BAR_PAGE,
  OLED_PAGE_ZONES,
  STEP_PRESS,
  STEP_LIT,
  LIGHT_BACK,
  LIGHT_HEMI,
  LIGHT_KEY,
  LIGHT_RIM,
  MACHINE_H,
  MOBILE_QUERY,
  OPEN_BREATHE,
  ORBIT,
  PAD_FX,
  PANEL,
  PANEL_D,
  PCB,
  PAGE_KNOB_IDS,
  GLOBAL_ENCODERS,
  RYTM_PAGE_KEYS,
  PORTRAIT,
  PLATEAU_W,
  SECTION_FRAME,
  TILT,
  TRACE,
  chassisTopY,
  isPage,
  panelLeft,
  type ChipId,
  type PadId,
  type SectionId,
  KEY_LIT_LIGHT,
  SCREEN_TOUCH,
  TRK_FLASH,
  TRK_LIT,
  TRK_LIT_LIGHT,
  XFADE,
  xfadeCapX,
  DT_FACE,
  DT_HEX,
  DT2_FACE,
  PLUGIN, PLUGIN_RYTM,
  PLUGIN_ARP,
  PLUGIN_FACE,
  PLUGIN_PCB_SCREEN,
  PLUGIN_VIEW,
} from '../theme';
import { Encoders } from './encoders';
import { KeyLabelAtlas } from './keyLabels';
import { RytmPageKeys } from './rytmPageKeys';
import { RytmFaceKeys } from './rytmFaceKeys';
import { SideKnobs } from './sideKnobs';
import { autoRingPlan, dialEdit, dialRange, knobBlock, performPads, trackKeySpan, trackStepNow, type AutoRing, type DialId } from '../actions';
import { PERF_PADS, perform, type PerfKind } from '../state/perform';
import { faceKnobs, type FaceKnobChange, type KnobTone } from '../rytm/faceKnobs';
import { faceTouch } from '../state/ctl';
import { activeTrack, trk } from '../state/trk';
import { muteHold } from '../state/muteHold';
import { func } from '../state/func';
import { dtFace } from '../state/dtFace';
import { sceneCtl } from '../state/sceneCtl';
import { muteLeds, soloLeds, trkLeds, type TrkLed } from '../rytm/stepLeds';
import { FX_DETAILS, FX_VOICE_DETAILS, HOME_MENU, PAGE_TABS, fxVoicePageOf, type RytmPageId, type RytmScreenId } from '../rytm/pages';
import { PAD_FACE, SIDE_FACE } from '../theme/base';
import { IOS_BAR_LIFT, IOS_FLOATING_BAR } from '../state/iosBar';
import { Explode, type ExplodeInfo } from './explode';
import { Floor } from './floor';
import { HitMap, type HotspotDef } from './hit';
import { Machine } from './machine';
import { Orbit } from './orbit';
import { Pads } from './pads';
import { Pcb } from './pcb';
import { RYTM_OPEN_FRAME, RytmTweaks, rytmTweakClear } from './rytmTweaks';
import { Screen, infoKeySpot, presetKeySpot } from './screen';
import { BackPlate } from './backplate';
import { BUTTON_INDEX, Sequencer3D, type TransportButton } from './sequencer3d';
import { BezelDecal, PanelSilk, fontsReady, makeBrushTexture, onFonts, whenLogos } from './silk';
import { Tweens, easeInOutCubic, easeOutCubic, linear } from './tween';
import { VoyagerRig } from '../voyager/rig';
import { VOY_BODY, VOY_FRAME, VOY_OPEN_FRAME, VOY_PLUGIN_FACE, VOY_PLUGIN_OPEN, VOY_X } from '../voyager/theme';
import type { DjRig } from '../dj/rig';
import { djLoad } from '../state/djload';
import { DJ_DECK_ONLY, DJ_FRAME, DJ_MIXER_ONLY, DJ_TOP_Y, DJ_UNIT, DJ_W, DJ_X, UNIT_X, unitW } from '../dj/theme';
import { djView } from '../dj/view';
import type { BassRig } from '../bass/rig';
import { bassLoad } from '../state/bassload';
import { boot } from '../state/boot';
import { laneZones } from './zones';
import { BASS_D, BASS_FRAME, BASS_OPEN_FRAME, BASS_W, bassX } from '../bass/theme';

const DEG = Math.PI / 180;

/** Eclair d'un temoin : plein sur BTN_LED.hold de sa duree, puis il s'eteint. */
const holdThenOut = (t: number): number => (t < BTN_LED.hold ? 0 : easeOutCubic((t - BTN_LED.hold) / (1 - BTN_LED.hold)));

/**
 * La bande de la barre de l'ecran (px de la texture, OLED.tex) en centre et
 * demi-profondeur du panneau : OLED_BAR sur l'ecran d'aujourd'hui,
 * OLED_BAR_PAGE en vue PAGE (2026-10-08).
 */
function seekBox(band: { bandY0: number; bandY1: number }): { z: number; hz: number } {
  const [, TH] = OLED.tex;
  const z0 = OLED.z - OLED.d / 2 + (band.bandY0 / TH) * OLED.d;
  const z1 = OLED.z - OLED.d / 2 + (band.bandY1 / TH) * OLED.d;
  return { z: (z0 + z1) / 2, hz: (z1 - z0) / 2 };
}

/** Le rang de chaque touche de page (scene/rytmPageKeys.ts), par page. */
const PAGE_KEY_INDEX: Readonly<Record<string, number>> = Object.fromEntries(RYTM_PAGE_KEYS.map((p, i) => [p.id, i]));

/* ---------------- deux machines (2026-10-03) ---------------- */

/**
 * Le cadrage d'une cible (la 808, le MM-VOYAGER, ou les deux) : centre x
 * du pivot, demi-largeur voulue au pivot (hw0), hauteur projetee fermee
 * (h), pivot ferme et ouvert, rayons du cadrage de section, pile ouverte,
 * etendue de la camera d'ombre. Le Stage interpole entre deux cadrages
 * pendant le zoom d'une machine a l'autre.
 */
interface Frame {
  cx: number;
  hw0: number;
  h: number;
  ty: number;
  explodeTy: number;
  rClosed: number;
  rOpen: number;
  fitHalfH: number;
  extent: number;
  /** ouvert (OPEN, desktop) : la largeur de la plaque a cadrer (0 : la pile entiere, fitHalfH) et son centre dans le monde */
  openW: number;
  openY: number;
  openZ: number;
}

const FRAME_KEYS = ['cx', 'hw0', 'h', 'ty', 'explodeTy', 'rClosed', 'rOpen', 'fitHalfH', 'extent', 'openW', 'openY', 'openZ'] as const;

/**
 * Zoom d'une machine a l'autre (ms) ; la vue d'ensemble garde 88 % de la
 * largeur pour les deux. 450 ms depuis le 2026-10-05 (Mika : "le voyage vers
 * les machines doit etre rapide" ; 900 avant), en ease-out : le depart est
 * immediat, l'arrivee douce.
 */
const FOCUS_MS = 450;
/**
 * Le bout qui depasse (desktop, 2026-10-03, demande de Mika) : une machine
 * utilisee, l'autre se pousse au bord de l'ecran et en montre px pixels (a
 * la vue par defaut) ; au survol elle en montre hoverPx de plus, en ms ;
 * jamais plus pres que gap de la machine utilisee.
 */
/**
 * Le bout de la voisine (desktop) : son bord a px du bord de l'ecran (52 px depuis le 2026-10-07,
 * Mika : "en voyant la machine de droite pour qu'on puisse cliquer dessus et switcher rapidement").
 */
/** openPx (2026-10-08) : capot ouvert, le bord interieur des voisines passe a openPx au-dela du bord de l'ecran (la perspective les ramenait dedans) */
const PEEK = { px: 52, hoverPx: 40, ms: 180, gap: 0.6, openPx: 140 } as const;
/**
 * Une machine utilisee sur desktop (2026-10-07, Mika : "pour cette taille de machine comme la
 * MM-RYTM tu pourrais arriver plus zoome, tout en voyant la machine de droite") : cadree de face,
 * sa vraie largeur sur 80 % de l'ecran (au lieu de la largeur projetee a l'azimut 45 sur 78 %),
 * sa hauteur vue de face ; tournee, elle peut deborder un peu, comme au telephone.
 */
const SINGLE_FILL = 0.8;
const OVERVIEW_FILL = { desktop: 0.88, mobile: 0.92 } as const;
/** Au telephone, d'un bloc du MM-DECKS a l'autre (ms). */
const DJ_UNIT_MS = 420;
/**
 * 60 images par seconde au plus (2026-10-04, Mika : "le son gresille, le
 * CPU chauffe") : un ecran a 120 Hz (MacBook Pro, iPad) rendait deux fois
 * plus d'images pour rien pendant qu'une machine joue. Sous 16.7 ms : a
 * 60 Hz chaque rAF passe, a 120 Hz un sur deux.
 */
// v31 (Mika : "je viens de freez mon cpu") : le plugin plafonne a 30 images par seconde (33 ms), le site garde 12 ms
const FRAME_MIN_MS = PLUGIN_ARP ? 33 : 12;
/** Le resserrement du cadre du plugin MM-ARP (updateCamera) : < 1, la face un peu plus grande que la fenetre. */
const PLUGIN_ARP_COVER = 0.985;
/** v33 (maquette) : apres un mouvement, le plugin reste a 60 images/s ce temps (ms) */
const HOT_MS = 250;

/* ---------------- Stage ---------------- */

/**
 * Un animateur renvoie true s'il a deplace un objet qui projette une ombre
 * (frame rendue avec la passe d'ombre, boucle gardee), 'paint' s'il n'a
 * change que des couleurs, textures ou objets sans ombre (frame rendue
 * sans passe d'ombre), 'poll' s'il n'a rien change mais doit etre relu a
 * la prochaine frame (horloge audio, echeance d'un flash : boucle gardee,
 * rien rendu), false s'il n'a plus rien a faire.
 */
export type Animator = (now: number, dt: number) => boolean | 'paint' | 'poll';

/**
 * Les animateurs d'une machine cachee (2026-11-16, Mika sur iPhone : "quand j'utilise Rytm et Arp le son bogue") : au
 * telephone, la machine qu'on n'utilise pas a son root invisible (setShown) ; ses animateurs tournent toujours (son
 * etat suit la musique) mais ne demandent plus d'image, invisible ne laisse aucun pixel : true et 'paint' deviennent
 * 'poll'. setShown la remontre avec invalidate, l'image repart a jour. Avant : le MM-ARP cache faisait rendre le
 * MM-RYTM a chaque note de l'arpege (et l'inverse), le GPU du telephone chauffait pour rien a cote du son.
 */
const hidden =
  (root: Object3D, fn: Animator): Animator =>
  (now, dt) => {
    const r = fn(now, dt);
    return r === false || r === 'poll' || root.visible ? r : 'poll';
  };

export interface StageOpts {
  /** conteneur du canvas : taille, visibilite */
  host: HTMLElement;
  /** element des pointeurs de l'orbite (.v4-stage : la couche de saisie y remonte) */
  input: HTMLElement;
  /** palier de qualite, fige a la creation : antialias, DPR, ombres, textures */
  mobile: boolean;
  dev: boolean;
  onError: (where: string, message: string) => void;
  onContextLost: () => void;
  onContextRestored: () => void;
  /** onglet ou canvas visible / cache (le son s'y branchera) */
  onVisibility?: (visible: boolean) => void;
  /** pas d'intro (reconstruction apres un changement d'apparence) */
  skipIntro?: boolean;
  /**
   * Premiere construction sans intro (2026-10-11, referencement : arrivee par l'adresse d'une section hors
   * capot, /tracks/, /shows/...) : la meme vue que le mouvement reduit (vue d'ensemble desktop, MM-RYTM au
   * telephone, ?m= respecte), a la difference de skipIntro qui garde la machine en cours.
   */
  noIntro?: boolean;
  /**
   * L'arrivee du site (2026-11-11, state/arrival.ts) : pas d'assemblage ; le MM-RYTM, ferme, attend vu de tres pres que
   * l'arrivee mene la camera (arrivalCamera), puis la rende (finishArrival). Vrai tant que l'arrivee est en cours, meme
   * a une reconstruction (un changement d'apparence depuis le menu).
   */
  arrival?: boolean;
}

export interface StageStats {
  /** frames RENDUES (pas les rAF a vide) */
  frames: number;
  /** rAF executes, rendus ou non (la lecture interroge l'horloge sans rendre) */
  rafs: number;
  /** derniere frame rendue (une frame d'orbite seule n'a pas de passe d'ombre) */
  drawCalls: number;
  triangles: number;
  /** pire frame depuis le montage ou depuis reset() (passe d'ombre comprise) */
  maxDrawCalls: number;
  maxTriangles: number;
  /** frames qui ont refait la carte d'ombre */
  shadowUpdates: number;
  lastRenderAt: number;
  loopActive: boolean;
  dpr: number;
  /** v31 (le compteur CPU du plugin) : le temps JS cumule des rendus (ms, l'appel de dessin compris, le GPU non) */
  renderMs: number;
  /** remet a zero les maxima et le compte des passes d'ombre (tests) */
  reset: () => void;
}

/** Ancre de la trace : un point du canvas (px CSS) et sa visibilite. */
export interface AnchorPoint {
  x: number;
  y: number;
  /** dans le canvas (marge 8 px), calque visible, pas cache par la machine */
  visible: boolean;
}

export interface ScreenBox {
  x: number;
  y: number;
  w: number;
  h: number;
}

/** Emprise projetee de la machine dans la vue courante (unites monde, sur les axes de l'ecran). */
export interface StageFit {
  /** largeur et hauteur projetees, sommets reels (instances comprises, sol exclu) */
  w: number;
  h: number;
  /** centre vertical projete (le long du haut de l'ecran), et le pivot y qui le centrerait */
  cy: number;
  targetY: number;
  /** plus grande distance horizontale d'un sommet a l'axe vertical du pivot (cadrage de section) */
  radius: number;
}

export interface StageMeasure {
  viewport: { w: number; h: number };
  canvas: ScreenBox;
  /** px CSS par unite, zoom compris */
  pxPerUnit: number;
  /** demi-largeur et demi-hauteur du frustum a zoom 1 (unites) */
  frustum: { hw: number; hh: number };
  /** vue de l'orbite (deg) */
  orbit: { azDeg: number; elDeg: number; zoom: number };
  /**
   * cadrage de section (spec 20.2.5) : t de 0 a 1, decalage horizontal du
   * frustum (unites, a zoom 1) ; vue eclatee : t de 0 a 1, hauteur du pivot
   */
  framing: { section: number; ox: number; explode: number; targetY: number };
  /** empreinte 14 x 9 a coins vifs : la definition du cadrage (spec 3.2) */
  footprint: ScreenBox & { ratio: number };
  /** maillages reels, en px CSS de la fenetre : le panneau, le chassis, leur union */
  plateau: ScreenBox & { ratio: number };
  socle: ScreenBox & { ratio: number };
  machine: ScreenBox & { ratio: number };
  /** emprise de toute la machine (unites), pour caler MACHINE_H, ORBIT.targetY, SECTION_FRAME, EXPLODE */
  fit: StageFit;
  /**
   * etendue en espace lumiere des maillages qui projettent une ombre, dans
   * l'etat courant (fermee ou ouverte), contre celle de la camera d'ombre
   */
  shadow: { x: number; y: number; near: number; far: number; extent: number };
  explode: ExplodeInfo;
}

const msg = (e: unknown): string => (e instanceof Error ? e.message : String(e));

/** Un objet a-t-il une cle (sans le tableau d'Object.keys : les temoins des scenes, a chaque pas du crossfader). */
function hasKeys(o: object): boolean {
  for (const k in o) if (Object.prototype.hasOwnProperty.call(o, k)) return true;
  return false;
}
const v3 = new Vector3();
/** les 16 pas (le test de l'intro les allume un par un, 2026-10-19 : la touche, plus de LED) */
const STEP_LEDS = 16;

/**
 * Le coin du chassis en demi-espaces (repere du socle) et ses 8 coins :
 * l'occulteur du picking et la silhouette de la machine (fond ou non).
 * Les pieds comptent dans la silhouette (du sol au dessus).
 */
function wedgeOccluder(): { planes: number[]; corners: number[] } {
  const hx = BODY.w / 2;
  const hz = BODY.d / 2;
  const tanT = Math.tan(TILT);
  const t0 = chassisTopY(0);
  const planes = [-1, 0, 0, -hx, 1, 0, 0, -hx, 0, 0, -1, -hz, 0, 0, 1, -hz, 0, -1, 0, 0, 0, 1, tanT, -t0];
  const corners: number[] = [];
  for (const x of [-hx, hx]) {
    for (const z of [-hz, hz]) corners.push(x, 0, z, x, chassisTopY(z), z);
  }
  return { planes, corners };
}

/**
 * Les pads de PERFORM sur les 16 pas (le plugin, 2026-11-12, state/perform.ts) : chaque pad luit faiblement dans la teinte de
 * sa famille (CUT violet, REPEAT blanc, LOW CUT orange, DELAY et REVERB bleus, HELL rouge, TAPE jaune), plein quand il est
 * tenu ou garde.
 */
const PERF_TONE: Readonly<Record<PerfKind, { tone: TrkLed['tone']; hex: keyof typeof DT_HEX }>> = {
  cut: { tone: 'dmagenta', hex: 'magenta' },
  repeat: { tone: 'dwhite', hex: 'white' },
  lowcut: { tone: 'dorange', hex: 'orange' },
  throwD: { tone: 'dblue', hex: 'blue' },
  throwR: { tone: 'dblue', hex: 'blue' },
  // HELL THROW (2026-11-13) : rouge, comme l'enfer
  throwH: { tone: 'dred', hex: 'red' },
  tape: { tone: 'dyellow', hex: 'yellow' },
};
function perfLeds(): TrkLed[] {
  return PERF_PADS.map((p, i) => {
    const t = PERF_TONE[p.kind];
    return { color: DT_HEX[t.hex], level: perform.isOn(i) ? 1 : 0.09, bar: null, inst: null, tone: t.tone };
  });
}

export class Stage {
  readonly renderer: WebGLRenderer;
  readonly scene = new Scene();
  readonly camera: PerspectiveCamera;
  /** l'orbite de la camera (glisser, molette, pincement, retour a la vue par defaut) */
  readonly orbit: Orbit;
  readonly machine: Machine;
  readonly silk: PanelSilk;
  readonly backPlate: BackPlate;
  /** tweens des objets qui projettent une ombre (enfoncement des pads) : passe d'ombre */
  readonly tweens = new Tweens();
  /** tweens sans ombre (soulevement des puces, cadrage de section) : frames sans passe d'ombre */
  private paintTweens = new Tweens();
  /** les 12 pads (voix, pages, OPEN) et leurs halos ; null quand la face n'en a pas (2026-10-27, la face V.4.0 du desktop) */
  readonly pads: Pads | null;
  /** la face V.4.0 du desktop (2026-10-27) : TRK, EDIT, OPEN, SCENE A et B, le capuchon du crossfader ; null au telephone */
  readonly faceKeys: RytmFaceKeys | null;
  /** la face DT2 (V.6.0, ?face=dt2) : MAIN VOLUME et LEVEL/DATA (scene/sideKnobs.ts), le decalque du cadre de l'ecran ; null sinon */
  readonly sideKnobs: SideKnobs | null;
  readonly bezelDecal: BezelDecal | null;
  /** touches trig, RUN/STOP, CLEAR et les 16 LED */
  readonly seq: Sequencer3D;
  /** MASTER, TEMPO et les huit potards de page A a H (2026-10-08) */
  readonly encoders: Encoders;
  /** les touches de page du MM-RYTM et leurs temoins (2026-10-08 ; quatre depuis le 2026-10-09) */
  /** les touches de page du telephone (VOICE FLTR ENV FX) ; au desktop depuis V.5.0 (2026-10-29), dans la rangee de faceKeys */
  readonly pageKeys: RytmPageKeys | null;
  /** les noms des touches de page et du transport, une texture (2026-10-18) */
  readonly keyAtlas: KeyLabelAtlas;
  /** l'ecran OLED, texte de state/lcd.ts */
  readonly screen: Screen;
  /** le PCB de la vue eclatee : carte texturee et composants */
  readonly pcb: Pcb;
  /** OPEN : les trois couches et leur cadrage */
  readonly explode: Explode;
  /** picking en espace ecran : la liste explicite des objets interactifs */
  readonly hit: HitMap;
  readonly stats: StageStats = {
    frames: 0,
    rafs: 0,
    drawCalls: 0,
    triangles: 0,
    maxDrawCalls: 0,
    maxTriangles: 0,
    shadowUpdates: 0,
    lastRenderAt: 0,
    loopActive: false,
    dpr: 1,
    renderMs: 0,
    reset: () => {
      this.stats.maxDrawCalls = 0;
      this.stats.maxTriangles = 0;
      this.stats.shadowUpdates = 0;
    },
  };

  private opts: StageOpts;
  private canvas: HTMLCanvasElement;
  private key: DirectionalLight;
  private hemi: HemisphereLight;
  /** lisere jaune depuis la gauche (PointLight, voir theme.ts LIGHT_RIM) */
  private rim: PointLight;
  /** contre-jour : la face arriere et sa connectique */
  private back: DirectionalLight;
  /** brossage du panneau (roughnessMap) */
  private brush: CanvasTexture;
  /** le sol a l'encre : halo, ombres, brouillard */
  private floor: Floor;
  /** la carte d'ombre est a refaire (tout sauf une frame d'orbite seule) */
  private shadowDirty = true;
  /** ancre de la trace par section : le pad de la page, la puce LIVE ou STUDIO */
  private anchors = new Map<SectionId, HotspotDef>();
  private animators: Animator[] = [];
  private timers: number[] = [];
  /** le travail d'avance en temps libre (warmIdle) : une fois */
  private warmed = false;
  private width = 1;
  private height = 1;
  private hw = 1;
  private ppu = 1;
  /** v42 (le plugin MM-ARP) : pixels de l'ecran (DPR compris) par unite, face fermee ; la serigraphie s'y regle */
  private faceDpu = 0;
  private silkTimer = 0;
  private layoutMobile: boolean;
  private raf = 0;
  private resizeRaf = 0;
  private last = -1;
  private dirty = true;
  private started = false;
  private disposed = false;
  private contextLost = false;
  private docHidden = false;
  private offscreen = false;
  /** v49 (le plugin MM-ARP) : la carte d'OPEN, opaque, couvre toute la fenetre : plus aucune image (setCovered) */
  private covered = false;
  private paused = false;
  private ro: ResizeObserver;
  private io: IntersectionObserver | null = null;
  private layoutMql: MediaQueryList;
  private coarseMql: MediaQueryList;
  private unsubMotion: () => void;
  private unsubPattern: () => void;
  private unsubVoices: () => void;
  private unsubClock: () => void;
  /** les 16 pas du picking (coupes quand le Dock les remplace) */
  private stepDefs: HotspotDef[];
  /** seq du pas affiche par la tete de lecture, -1 a l'arret */
  private headSeq = -1;
  /** cadrage de section (spec 20.2.5) : 0 = base, 1 = machine decalee pour le panneau */
  private secT = 0;
  private secGoal = 0;
  /** decalage horizontal du frustum, en unites a zoom 1 (cadrage de section) */
  private ox = 0;
  /** relus dans chaque frame rendue (jumeaux, trace du panneau) : un tableau, pas d'iterateur par frame */
  private viewListeners: (() => void)[] = [];
  /** appeles quand la boucle s'arrete et apres un redimensionnement (jumeaux) */
  private idleListeners: (() => void)[] = [];
  /** densite de pixels observee : un ecran 1x -> 2x ne change pas la taille CSS */
  private dprMql: MediaQueryList | null = null;
  private unsubSection: () => void;
  private unsubMix: () => void;
  /** les potards de la face qui suivent la page (2026-10-27, desktop) ; rien au telephone */
  private unsubFace: () => void = () => {};
  private unsubTrk: () => void = () => {};
  private unsubScene: () => void = () => {};
  /** les capuchons qui vont a leur valeur (2026-10-27, les moteurs) : leur nombre ; la passe d'ombre attendue apres un glisser */
  private motors = 0;
  private knobShadowTimer = 0;
  /** le dernier trajet de chaque capuchon (debug : de, a, depuis, duree) */
  private motorPlan: ({ from: number; to: number; t0: number; ms: number } | null)[] = new Array(8).fill(null);
  private motorOn: boolean[] = new Array(8).fill(false);
  /** les quatre puces (allumees pendant l'ouverture et vue ouverte) */
  private chipDefs: HotspotDef[];
  /** les touches de la face V.4.0 (2026-10-27) : trk, pad-edit, pad-open, scene-a, xfade, scene-b */
  private faceDefs: HotspotDef[] = [];
  /** les TWEAKS du MM-RYTM sous le capot (2026-10-04, audio/kit.ts) */
  readonly rytmTweaks: RytmTweaks;
  private tweakDefs: HotspotDef[];
  private unsubKit: () => void = () => undefined;
  private unsubPlay: () => void = () => undefined;
  /** la barre de progression de l'ecran (ligne 3), active quand elle est affichee */
  private seekDef!: HotspotDef;
  /** les touches de l'ecran (mode presets, 2026-10-04) */
  private lcdDefs: HotspotDef[] = [];
  /** La touche i de l'ecran du MM-RYTM (R4, 2026-10-08) : INFOS */
  private infoDef!: HotspotDef;
  /** le centre de sa zone, blocs eteints et blocs vivants (INFOS allume, vue PAGE : au telephone, il s'ecarte du bloc D) */
  private infoAt = { off: { x: 0, z: 0 }, blocks: { x: 0, z: 0 } };
  /** Les huit blocs de la vue PAGE (R4) : vivants seulement INFOS allume, leur carte au survol ou au toucher */
  private blockDefs: HotspotDef[] = [];
  /** Les zones du navigateur des sons (2026-10-18, scene/screen.ts browserRects) : l'en-tete, PREV, NEXT, le corps, ses lignes et leurs x */
  private sbDefs: HotspotDef[] = [];
  /** les six onglets de page du pied de l'ecran en vue PAGE (desktop, 2026-10-08) : des touches de page */
  private tabDefs: HotspotDef[] = [];
  /** Le menu de la voix sous HOME (2026-10-18, scene/screen.ts menuRects) : SOUND VOICE FLTR ENV FX */
  private menuDefs: HotspotDef[] = [];
  /** MASTER et TEMPO dans l'ecran (2026-10-19, scene/screen.ts dialRects) : lcd-master, lcd-tempo */
  private dialDefs: HotspotDef[] = [];
  private unsubPresets: () => void = () => undefined;
  /** les polices attendues par gate() (2026-10-22) */
  private unsubFonts: () => void = () => undefined;
  private unsubSeek: () => void = () => undefined;
  private raycaster = new Raycaster();
  /** les puces repondent (ouverture decouverte, vue ouverte) */
  private chipsOn = false;
  /** puce sous la souris, puce dont le jumeau a le focus clavier */
  private hoverChip: ChipId | null = null;
  private focusChip: ChipId | null = null;
  /** puces soulevees (et LABEL allumee) : survolees ou au focus */
  private hotChips = new Set<ChipId>();
  /** vue eclatee visee : true pendant l'ouverture et vue ouverte */
  private explodeGoal = false;
  /** le capot du MM-ARP : ouvert (ou s'ouvrant) a la derniere notification */
  private voyGoal = false;
  private unsubExplode: () => void;
  private detachExplode: () => void;
  /** intro (spec 7.4) : en cours ; son horloge (ms, chaque image avance de maxStepMs au plus), la derniere image */
  private introOn = false;
  private introClock = 0;
  private introLast = -1;
  /** l'intro d'une machine (2026-10-05) : celle qui s'ouvre et se ferme, le cote d'ou arrive la camera */
  private introPick: MachineId = 'mm808';
  private introSign = 1;
  /** la machine de la visite d'avant sans capot (MM-BASS, MM-DECKS) : on y va a la fin de l'intro (2026-10-18) */
  private introLand: MachineId | null = null;
  /** l'arrivee du site (2026-11-11) : la camera est menee de dehors (arrivalCamera), l'intro ne compte pas le temps */
  private arrivalOn = false;
  /** le MM-DECKS arrive pendant l'intro : pose a sa fin (pas de saccade, pas de saut de cadrage) */
  private pendingDj: typeof DjRig | null = null;
  private pendingBass: typeof BassRig | null = null;
  /** le MM-VOYAGER (2026-10-03, ?voyager=1), null sans lui */
  readonly voy: VoyagerRig | null;
  /** le MM-DECKS (2026-10-04), accroche une fois son code arrive (attachDj) ; null avant, et sans lui (?dj=0) */
  dj: DjRig | null = null;
  /** le MM-BASS (2026-10-07) : son code arrive a part (state/bassload.ts) ; null avant, et sans lui (?bass=0) */
  bass: BassRig | null = null;
  /** l'anisotropie des textures, gardee pour le MM-DECKS qui arrive apres le constructeur */
  private aniso = 1;
  /** cadrage de la cible : courant, depart et arrivee du zoom, cibles, avancement (courbe appliquee) */
  private fr!: Frame;
  private frFrom!: Frame;
  private frTo!: Frame;
  private fFrom: Focus = 'mm808';
  private fTo: Focus = 'mm808';
  private focusK = 1;
  private unsubFocus: () => void = () => undefined;
  private unsubEditor: () => void = () => undefined;
  private unsubPatterns: () => void = () => undefined;
  private unsubVoyExplode: () => void = () => undefined;
  private unsubBassExplode: () => void = () => undefined;
  private bassGoal = false;
  private unsubView: () => void = () => undefined;
  private unsubDjUnit: () => void = () => undefined;
  /** abscisses des machines au depart du zoom (le bout qui depasse les deplace) */
  private nbFrom: Record<MachineId, number> = { mm808: 0, voy: VOY_X, bass: bassX(), dj: DJ_X };
  /** survol du bout de la machine voisine : 0 a 1 */
  private peekHover = 0;
  /**
   * Le panneau HTML pose sous une machine (la playlist du MM-DECKS, la
   * suite du MM-ARP) : sa hauteur (px CSS), courante et visee, et celle de
   * l'en-tete au-dessus ; le cadrage de la machine tient entre les deux.
   */
  private insets: Record<MachineId, { cur: number; goal: number; top: number }> = {
    mm808: { cur: 0, goal: 0, top: 0 },
    voy: { cur: 0, goal: 0, top: 0 },
    bass: { cur: 0, goal: 0, top: 0 },
    dj: { cur: 0, goal: 0, top: 0 },
  };

  static create(opts: StageOpts): Stage | null {
    let canvas: HTMLCanvasElement | null = null;
    let renderer: WebGLRenderer | null = null;
    try {
      canvas = document.createElement('canvas');
      canvas.className = 'v4-canvas';
      canvas.setAttribute('aria-hidden', 'true');
      opts.host.appendChild(canvas);
      // three 0.186 exige WebGL2 : sans lui le constructeur leve, on rend le repli
      renderer = new WebGLRenderer({
        canvas,
        // Lisse aussi sur mobile (2026-10-01) : sans, les aretes crenelaient
        antialias: true,
        // Machine noire : transparent, la page porte le granite (BACKDROP)
        alpha: BACKDROP.transparent,
        powerPreference: 'high-performance',
      });
      // En production, pas de verification des shaders : elle bloquait le fil principal a chaque programme (2026-10-05)
      renderer.debug.checkShaderErrors = opts.dev;
      return new Stage(opts, canvas, renderer);
    } catch (e) {
      opts.onError('create', msg(e));
      // Pas de machine, pas d'intro en attente
      intro.set('done');
      // Un echec APRES la creation du contexte : on le rend tout de suite, il
      // compterait sinon dans le plafond de contextes du navigateur
      if (renderer) {
        try {
          renderer.dispose();
          renderer.forceContextLoss();
        } catch {
          /* contexte deja perdu */
        }
      }
      canvas?.remove();
      return null;
    }
  }

  private constructor(opts: StageOpts, canvas: HTMLCanvasElement, renderer: WebGLRenderer) {
    this.opts = opts;
    this.canvas = canvas;
    this.renderer = renderer;
    const mobile = opts.mobile;
    this.layoutMql = window.matchMedia(MOBILE_QUERY);
    this.coarseMql = window.matchMedia(COARSE_QUERY);
    this.layoutMobile = this.layoutMql.matches;
    // Cadrage de depart : la cible du store (la 808 seule sans le MM-VOYAGER)
    this.fTo = this.fFrom = VOYAGER ? focus.get() : 'mm808';
    this.fr = this.frameOf(this.fTo);
    this.frFrom = { ...this.fr };
    this.frTo = { ...this.fr };

    renderer.setPixelRatio(this.dprCap());
    renderer.setClearColor(COLOR.ink, BACKDROP.transparent ? 0 : 1);
    // Machine claire (2026-10-01) : la courbe Neutral garde ses blancs et l'orange ;
    // l'ACES de la machine noire les grisait
    renderer.toneMapping = APPEARANCE.current === 'light' ? NeutralToneMapping : ACESFilmicToneMapping;
    renderer.toneMappingExposure = EXPOSURE.value;
    renderer.outputColorSpace = SRGBColorSpace;
    renderer.shadowMap.enabled = true;
    // three 0.186 a retire PCFSoftShadowMap (il avertit puis bascule sur PCF) :
    // PCF avec shadow.radius donne la meme ombre douce, sans l'avertissement
    renderer.shadowMap.type = PCFShadowMap;

    // La carte d'ombre n'est refaite que si une ombre a pu changer : une
    // frame ou seule la camera tourne la reutilise (lumiere et machine fixes)
    renderer.shadowMap.autoUpdate = false;

    // Camera : posee par l'orbite (vue par defaut azimut 45, elevation 38)
    this.camera = new PerspectiveCamera(ORBIT.fovDeg, 1, ORBIT.near, ORBIT.far);
    this.orbit = new Orbit({
      camera: this.camera,
      input: opts.input,
      wake: () => this.kick(),
      onZoom: () => this.updateCamera(),
      reduced: motion.reduced,
    });

    // Lumiere principale : blanc chaud, seule a projeter une ombre ; fixe
    // dans le monde, sa camera d'ombre couvre la machine sous tous les angles
    const key = new DirectionalLight(LIGHT_KEY.color, LIGHT_KEY.intensity);
    key.position.set(LIGHT_KEY.x, LIGHT_KEY.y, LIGHT_KEY.z);
    key.target.position.set(0, 0, 0);
    key.castShadow = true;
    const map = mobile ? LIGHT_KEY.mapSize.mobile : LIGHT_KEY.mapSize.desktop;
    key.shadow.mapSize.set(map, map);
    const sc = key.shadow.camera;
    sc.left = -LIGHT_KEY.extent;
    sc.right = LIGHT_KEY.extent;
    sc.top = LIGHT_KEY.extent;
    sc.bottom = -LIGHT_KEY.extent;
    sc.near = LIGHT_KEY.near;
    sc.far = LIGHT_KEY.far;
    sc.updateProjectionMatrix();
    key.shadow.bias = LIGHT_KEY.bias;
    key.shadow.normalBias = LIGHT_KEY.normalBias;
    key.shadow.radius = mobile ? LIGHT_KEY.radius.mobile : LIGHT_KEY.radius.desktop;
    this.key = key;
    this.hemi = new HemisphereLight(LIGHT_HEMI.sky, LIGHT_HEMI.ground, LIGHT_HEMI.intensity);
    // Lisere chaud : un PointLight sans ombre (section 19 point 80)
    this.rim = new PointLight(LIGHT_RIM.color, LIGHT_RIM.intensity, 0, LIGHT_RIM.decay);
    this.rim.position.set(LIGHT_RIM.x, LIGHT_RIM.y, LIGHT_RIM.z);
    // Contre-jour (R2-13) : la cle n'atteint jamais la face arriere
    this.back = new DirectionalLight(LIGHT_BACK.color, LIGHT_BACK.intensity);
    this.back.position.set(LIGHT_BACK.x, LIGHT_BACK.y, LIGHT_BACK.z);
    this.back.target.position.set(0, 0, 0);
    this.scene.add(key, key.target, this.hemi, this.rim, this.back, this.back.target);

    // La machine (chassis en coin, panneau brosse), sa serigraphie, le sol
    // (enfant du socle : il suit l'intro, jamais la vue eclatee) ; le
    // brossage sans anisotropie (il doit se fondre de loin, voir silk.ts),
    // les textures a texte avec
    const aniso = Math.min(8, renderer.capabilities.getMaxAnisotropy());
    this.brush = makeBrushTexture();
    this.machine = new Machine(mobile, this.brush);
    this.silk = new PanelSilk(mobile, aniso);
    // La face arriere (2026-10-01) : logo, noms des prises, numero de serie
    this.backPlate = new BackPlate(mobile, aniso);
    this.machine.socle.add(this.backPlate.mesh);
    // Les logos du panneau arrivent pendant l'intro : un redessin de la serigraphie
    void whenLogos().then(() => {
      if (this.disposed) return;
      this.silk.draw();
      this.bezelDecal?.draw();
      this.backPlate.draw();
      this.repaint();
    });
    const plateau = this.machine.plateau;
    plateau.add(this.silk.mesh);
    // La face DT2 (V.6.0, ?face=dt2, cahier 2.3) : le decalque du cadre de l'ecran (MAUDITE MACHINE, MM-RYTM, le firmware),
    // un petit plan au-dessus du cadre ; la face de la V.5.3 n'en a pas
    this.bezelDecal = DT2_FACE ? new BezelDecal(aniso) : null;
    if (this.bezelDecal) plateau.add(this.bezelDecal.mesh);
    this.floor = new Floor();
    // Le sol est a la scene (2026-10-03) : il reste quand la vue cache une machine
    this.scene.add(this.floor.mesh);
    this.scene.add(this.machine.root);

    // Moitie droite : les 12 pads (ils projettent leur ombre sur mobile
    // aussi ; leur lumiere seule ne refait pas la carte d'ombre) ; plus de pads au desktop depuis la face V.4.0 (2026-10-27)
    // Les noms imprimes sur les touches de page et du transport (2026-10-18, scene/keyLabels.ts) : une seule texture ; les
    // legendes de la face V.4.0 du desktop (2026-10-27 ; V.4.2 : un mot par touche, les signes de RUN/STOP) aussi ; au
    // telephone depuis le 2026-11-13, les numeros des pas et les noms des pads (avant les pads, qui les portent)
    this.keyAtlas = new KeyLabelAtlas(KEY_LABELS, aniso);
    this.pads = PORTRAIT || PAD_FACE
      ? new Pads({
          tweens: this.tweens,
          reduced: motion.reduced,
          repaint: () => this.repaint(),
          castShadow: true,
          mobile,
          atlas: this.keyAtlas,
        })
      : null;
    // La face V.4.0 du desktop (2026-10-27) : TRK, EDIT, OPEN, SCENE A et B, le crossfader
    this.faceKeys = PORTRAIT || PAD_FACE ? null : new RytmFaceKeys({ mobile, atlas: this.keyAtlas, castShadow: !mobile });
    // Bas : touches trig (allumees par leur velocite depuis le 2026-10-19), RUN/STOP, CLEAR ; sous l'ecran : les huit encodeurs.
    // Le transport au telephone seulement depuis V.5.0 (2026-10-29 : au desktop, PLAY et STOP sont dans la rangee de faceKeys)
    this.seq = new Sequencer3D({ mobile, atlas: this.keyAtlas, transport: PORTRAIT || PAD_FACE });
    // L'anneau de valeur de chaque potard (2026-10-27, la face V.4.0 du desktop)
    // V.7.0 (SIDE_FACE) : les potards de la V.4 a droite de l'ecran, avec leur anneau de valeur
    this.encoders = new Encoders({ mobile, castShadow: !mobile, rings: !PORTRAIT && (!PAD_FACE || SIDE_FACE) });
    // Les touches de page (2026-10-08, la refonte facon Digitakt) : juste sous l'ecran depuis le 2026-10-09 ; au telephone
    // seulement depuis V.5.0 (2026-10-29 : au desktop, TRIG SRC FLTR AMP FX MOD sont dans la rangee de faceKeys)
    this.pageKeys = PORTRAIT || PAD_FACE ? new RytmPageKeys({ mobile, atlas: this.keyAtlas }) : null;
    // La face DT2 (V.6.0, ?face=dt2, cahier 2.2) : MAIN VOLUME et LEVEL/DATA dans la colonne gauche
    this.sideKnobs = DT2_FACE ? new SideKnobs({ mobile, castShadow: !mobile }) : null;
    // Les knobs PNG du plugin : la scene redessine quand ils arrivent
    this.encoders.onSwap = () => this.invalidate();
    if (this.sideKnobs) this.sideKnobs.onSwap = () => this.invalidate();
    // MASTER et TEMPO sont dans l'ecran depuis le 2026-10-19 (scene/screen.ts) ; les huit encodeurs au telephone aussi
    plateau.add(
      ...(this.pads ? [this.pads.mesh, this.pads.halos, ...(this.pads.labels ? [this.pads.labels.mesh] : [])] : []),
      ...this.seq.objects(),
      ...this.encoders.objects(),
      ...(this.pageKeys?.objects() ?? []),
      ...(this.faceKeys?.objects() ?? []),
      ...(this.sideKnobs?.objects() ?? [])
    );
    // L'ecran (redessine 4 fois par seconde au plus, jamais par frame) ; il
    // ne s'abonne a state/lcd.ts qu'avec les autres ecouteurs
    this.screen = new Screen(
      aniso,
      () => {
        this.syncScreenTabs();
        // Machine cachee (le telephone sur le MM-ARP) : pas d'image pour rien (2026-11-16, voir hidden)
        if (this.machine.root.visible) this.repaint();
      },
      mobile
    );
    plateau.add(this.screen.mesh);
    // PCB : la carte et ses composants, dans le chassis. Plus de puces de pages
    // (2026-10-04, Mika : "a la place des liens de mauditemachine qui sont deja dans
    // le header") : la plaque des TWEAKS du kit, qui pousse avec les composants
    // Le plugin (2026-11-11) : la zone de l'ecran d'OPEN (PLUGIN_PCB_SCREEN) a la place des TWEAKS, qui n'y sont pas (des
    // pistes de samples seulement)
    this.pcb = new Pcb(mobile, aniso, { chips: false, clear: PLUGIN_RYTM ? { ...PLUGIN_PCB_SCREEN } : rytmTweakClear() });
    this.machine.pcb.add(this.pcb.board, this.pcb.parts);
    this.rytmTweaks = new RytmTweaks({ mobile, anisotropy: aniso });
    if (PLUGIN_RYTM) this.rytmTweaks.group.visible = false;
    else this.pcb.parts.add(this.rytmTweaks.group);
    this.explode = new Explode({ plateau, pcb: this.machine.pcb, parts: this.pcb.parts }, (open) => explodeState.settle(open));
    // Une seule boite relue a chaque frame par le picking (aucune allocation)
    const sizeBox = { w: 1, h: 1 };
    this.hit = new HitMap(
      this.camera,
      () => {
        sizeBox.w = this.width;
        sizeBox.h = this.height;
        return sizeBox;
      },
      () => this.coarseMql.matches
    );
    // L'ecran du MM-RYTM se touche-t-il (V.4.2, 2026-10-27, theme.ts SCREEN_TOUCH) : au desktop, non (ses zones gardent leurs
    // jumeaux, le pointeur les traverse) ; au telephone, oui
    this.hit.screenTouch = SCREEN_TOUCH;
    // Ordre de la liste = ordre de tabulation des jumeaux (spec 20.19) : les
    // 12 pads (4 voix, 7 pages, OPEN), les quatre puces (juste apres OPEN
    // qui les decouvre), les six encodeurs, RUN, CLEAR, les 16 pas
    const padDefs = this.pads?.hotspots(plateau) ?? [];
    this.hit.add(padDefs);
    this.chipDefs = this.pcb.hotspots(this.machine.pcb);
    this.hit.add(this.chipDefs);
    // Les TWEAKS juste apres OPEN qui les decouvre
    this.tweakDefs = PLUGIN_RYTM ? [] : this.rytmTweaks.hotspots();
    this.hit.add(this.tweakDefs);
    // MASTER, TEMPO, puis les potards de page A a H et les touches de page (2026-10-08)
    const encDefs = [...FACE_KNOBS.map((e) => this.encoders.hotspot(e.id, plateau)), ...(this.pageKeys?.hotspots(plateau) ?? [])];
    this.hit.add(encDefs);
    // La face V.4.0 du desktop (2026-10-27) : TRK, EDIT, OPEN, SCENE A, le crossfader, SCENE B
    this.faceDefs = this.faceKeys?.hotspots(plateau) ?? [];
    this.hit.add(this.faceDefs);
    // Les zones des lanes de la refonte DT2 (P0, scene/zones/) : vides en P0, rien ne s'ajoute
    const laneDefs = PORTRAIT ? [] : laneZones({ plateau });
    if (laneDefs.length) this.hit.add(laneDefs);
    const seqDefs = this.seq.hotspots(plateau);
    this.stepDefs = seqDefs.filter((d) => d.kind === 'step');
    this.hit.add(seqDefs.filter((d) => d.kind !== 'step'));
    this.hit.add(this.stepDefs);
    // La bande de la ligne 3 de l'ecran (2026-10-01) : la barre de progression
    // de la piste courante, cliquable seulement quand elle est affichee
    {
      this.seekDef = {
        id: 'seek',
        kind: 'seek',
        layer: plateau,
        shape: 'box',
        x: OLED.x,
        ...seekBox(OLED_BAR),
        hx: OLED.w / 2,
        y0: OLED.y - 0.005,
        y1: OLED.y + 0.03,
        enabled: false,
        screen: true,
      };
      this.hit.add([this.seekDef]);
    }
    // Les presets sur l'ecran (2026-10-04, state/presetMode.ts) : le haut de l'ecran (lignes 1 et 2)
    // ouvre le mode presets ; en mode presets, le haut a gauche et a droite (precedent, suivant), la
    // bande du bas en cinq touches (2026-10-27 : LOAD SAVE NAME DEL EXIT, la ou l'ecran dessine leurs pastilles,
    // scene/screen.ts presetKeySpot ; avant, quatre quarts). La barre de la piste garde sa bande hors du mode
    {
      const [, TH] = OLED.tex;
      const zAt = (y: number): number => OLED.z - OLED.d / 2 + (y / TH) * OLED.d;
      const xAt = (u: number): number => OLED.x - OLED.w / 2 + u * OLED.w;
      const box = (key: PresetKey, u0: number, u1: number, ya: number, yb: number, enabled: boolean): HotspotDef => ({
        id: `lcd-${key}`,
        kind: 'lcd',
        lcd: key,
        layer: plateau,
        shape: 'box',
        x: (xAt(u0) + xAt(u1)) / 2,
        z: (zAt(ya) + zAt(yb)) / 2,
        hx: (xAt(u1) - xAt(u0)) / 2,
        hz: (zAt(yb) - zAt(ya)) / 2,
        y0: OLED.y - 0.005,
        y1: OLED.y + 0.03,
        enabled,
        screen: true,
      });
      const band = OLED_BAR.bandY0;
      this.lcdDefs = [
        box('open', 0, 1, 0, band, true),
        box('prev', 0, 0.5, 0, band, false),
        box('next', 0.5, 1, 0, band, false),
        ...PRESET_SLOTS.map((k, i) => {
          const sp = presetKeySpot(i, mobile);
          return box(k, sp.u0, sp.u1, band, TH, false);
        }),
      ];
      this.hit.add(this.lcdDefs);
      // La touche i de l'ecran (R4, 2026-10-08, state/rytmInfos.ts) : un disque sur son coin, un peu plus haut que
      // l'ecran (il passe devant lcd-open et les presets) ; toujours la, sur toutes les vues (scene/screen.ts INFO_KEY)
      {
        const ik = infoKeySpot(mobile);
        const r = ik.r * OLED.w;
        this.infoDef = { id: 'lcd-i', kind: 'rinfo', layer: plateau, shape: 'disc', x: xAt(ik.u), z: zAt(ik.v * TH), hx: r, hz: r, y0: OLED.y - 0.005, y1: OLED.y + 0.045, enabled: true, screen: true };
        this.hit.add([this.infoDef]);
        // Au telephone, INFOS allume, les blocs ont leur zone : le disque monte dans le coin du verre (revue de R4 : il mordait
        // le coin du bloc D, une tape la eteignait INFOS au lieu de montrer la carte du bloc) ; syncScreenTabs passe de l'un a l'autre
        const ib = infoKeySpot(mobile, true);
        this.infoAt = { off: { x: xAt(ik.u), z: zAt(ik.v * TH) }, blocks: { x: xAt(ib.u), z: zAt(ib.v * TH) } };
      }
      // Les onglets de l'en-tete de la vue PAGE (2026-10-09, scene/screen.ts tabSpots : VOICE MAIN et SYNTH, FX de la voix et
      // GLOBAL) : une tape y passe ; poses et allumes la ou l'ecran les dessine (syncScreenTabs), un rien plus haut que l'ecran
      // (ils passent devant lcd-open, qui ouvre les presets depuis l'en-tete)
      // Les pages de DIST CHORUS DELAY REVERB (2026-10-10) : leurs onglets GLOBAL et de la voix (lcd-tab-fxdelay, lcd-tab-fxvdelay)
      const tabbed: RytmScreenId[] = [...PAGE_TABS.voice, ...PAGE_TABS.fx, ...FX_DETAILS.filter((d) => fxVoicePageOf(d) !== null), ...FX_VOICE_DETAILS];
      this.tabDefs = tabbed.map((id) => ({
        id: `lcd-tab-${id}`,
        kind: 'pkey' as const,
        rpage: id,
        layer: plateau,
        shape: 'box' as const,
        x: OLED.x,
        z: OLED.z,
        hx: 0.1,
        hz: 0.1,
        y0: OLED.y - 0.005,
        // 0.1 (0.04 avant, 2026-10-10, la relecture des onglets GLOBAL / voix) : 0.01 au-dessus de lcd-open restait sous
        // l'egalite du picking (hit.ts TIE 0.05), le centre le plus proche gagnait et une tape au milieu de l'en-tete ouvrait
        // les presets ; franchement devant lui, l'onglet gagne partout ou il est dessine
        y1: OLED.y + 0.1,
        enabled: false,
        screen: true,
      }));
      this.hit.add(this.tabDefs);
      this.tabAt = { xAt, zAt: (v: number) => OLED.z - OLED.d / 2 + v * OLED.d };
      // Les blocs de la vue PAGE (R4 ; l'ecran est l'editeur depuis le 2026-10-09, au desktop aussi) : huit zones au plus,
      // posees sur les blocs que l'ecran dessine (scene/screen.ts blockRects : un bloc large, un bloc haut), jamais sur une
      // case vide ni un dessin
      this.blockDefs = Array.from({ length: 8 }, (_, k) => ({
        id: `lcd-blk-${k}`,
        kind: 'rblock' as const,
        index: k,
        layer: plateau,
        shape: 'box' as const,
        x: OLED.x,
        z: OLED.z,
        hx: 0.1,
        hz: 0.1,
        y0: OLED.y - 0.005,
        y1: OLED.y + 0.03,
        enabled: false,
        screen: true,
      }));
      this.hit.add(this.blockDefs);
      // Le navigateur des sons (2026-10-18) : ses zones, posees et allumees la ou l'ecran le dessine (syncScreenTabs). Plus
      // haut que tout le reste de l'ecran (lcd-open, les blocs et les onglets sont dessous ou eteints) : les lignes et les
      // fleches a +0.17, le corps sous elles a +0.1 (une tape entre deux lignes reste dans la liste), le x d'une ligne
      // au-dessus d'elle a +0.24 ; chaque marche depasse l'egalite du picking (hit.ts TIE 0.05)
      const sb = (id: string, lift: number, index?: number): HotspotDef => ({
        id,
        kind: 'sbrowse' as const,
        ...(index !== undefined ? { index } : {}),
        layer: plateau,
        shape: 'box' as const,
        x: OLED.x,
        z: OLED.z,
        hx: 0.1,
        hz: 0.1,
        y0: OLED.y - 0.005,
        y1: OLED.y + lift,
        enabled: false,
        screen: true,
      });
      this.sbDefs = [
        sb('lcd-sb-body', 0.1),
        sb('lcd-sb-head', 0.17),
        sb('lcd-sb-prev', 0.17),
        sb('lcd-sb-next', 0.17),
        ...Array.from({ length: BROWSER_ROWS }, (_, k) => sb(`lcd-sb-row-${k}`, 0.17, k)),
        ...Array.from({ length: BROWSER_ROWS }, (_, k) => sb(`lcd-sb-del-${k}`, 0.24, k)),
      ];
      this.hit.add(this.sbDefs);
      // Le menu de la voix sous HOME (2026-10-18) : ses touches, posees et allumees la ou l'ecran les dessine
      // (syncScreenTabs), devant lcd-open (qui ouvre les presets d'une tape ailleurs sur l'ecran), comme les onglets
      this.menuDefs = HOME_MENU.map((id) => ({
        id: `lcd-menu-${id}`,
        kind: 'rmenu' as const,
        layer: plateau,
        shape: 'box' as const,
        x: OLED.x,
        z: OLED.z,
        hx: 0.1,
        hz: 0.1,
        y0: OLED.y - 0.005,
        y1: OLED.y + 0.1,
        enabled: false,
        screen: true,
      }));
      this.hit.add(this.menuDefs);
      // MASTER et TEMPO (2026-10-19) : dessines en haut a droite de l'ecran, sur HOME et dans l'en-tete de la vue PAGE
      // (scene/screen.ts dialRects) ; poses et allumes la ou l'ecran les dessine (syncScreenTabs), devant lcd-open (qui
      // ouvre les presets d'une tape sur l'en-tete), comme le menu ; jamais sur la touche i, les onglets ni les blocs
      this.dialDefs = (['level', 'tempo'] as const).map((param) => ({
        id: param === 'level' ? 'lcd-master' : 'lcd-tempo',
        kind: 'rdial' as const,
        param,
        layer: plateau,
        shape: 'box' as const,
        x: OLED.x,
        z: OLED.z,
        hx: 0.1,
        hz: 0.1,
        y0: OLED.y - 0.005,
        y1: OLED.y + 0.1,
        enabled: false,
        screen: true,
      }));
      this.hit.add(this.dialDefs);
    }
    // Les volumes pleins de la machine : ils cachent ce qui est derriere eux
    // (picking, ancre de la trace) et dessinent sa silhouette (fond ou machine)
    const pd = PANEL_D / 2;
    this.hit.addOccluder({ layer: plateau, min: [-BODY.w / 2, -PANEL.t, -pd], max: [BODY.w / 2, 0, pd] });
    this.hit.addOccluder({ layer: this.machine.socle, ...wedgeOccluder() });
    this.hit.addOccluder({ layer: this.machine.pcb, min: [-PCB.w / 2, 0, -PCB.d / 2], max: [PCB.w / 2, PCB.h, PCB.d / 2] });
    // Ancres de la trace : le pad de chaque page, les puces LIVE et STUDIO
    for (const d of padDefs) if (d.section) this.anchors.set(d.section, d);
    for (const d of this.chipDefs) if (d.section) this.anchors.set(d.section, d);

    // Le MM-VOYAGER (2026-10-03) : a droite de la 808 sur la meme table ;
    // ses objets et ses volumes apres ceux de la 808, chacun marque de sa machine
    if (VOYAGER) {
      for (const d of [...padDefs, ...this.chipDefs, ...this.tweakDefs, ...encDefs, ...this.faceDefs, ...seqDefs, this.seekDef, ...this.lcdDefs, this.infoDef, ...this.tabDefs, ...this.blockDefs, ...this.sbDefs, ...this.menuDefs, ...this.dialDefs]) d.machine = 'mm808';
      const voy = new VoyagerRig({
        mobile,
        anisotropy: aniso,
        tweens: this.tweens,
        paintTweens: this.paintTweens,
        reduced: motion.reduced,
        // Le MM-ARP cache (le telephone sur le MM-RYTM) : son etat suit, sans image (2026-11-16, voir hidden)
        repaint: () => {
          if (this.voy?.root.visible !== false) this.repaint();
        },
        invalidate: () => {
          if (this.voy?.root.visible !== false) this.invalidate();
        },
      });
      this.voy = voy;
      this.scene.add(voy.root);
      this.hit.add(voy.hotspots);
      for (const o of voy.occluders()) this.hit.addOccluder(o);
      void whenLogos().then(() => {
        if (!this.disposed) {
          voy.redrawText();
          this.repaint();
        }
      });
    } else {
      this.voy = null;
    }
    // Le MM-DECKS (2026-10-04) : son code arrive a part (state/djload.ts), apres
    // le chargement principal ; le rig s'accroche ensuite (attachDj). Avec ?dj=0, rien
    this.aniso = aniso;
    if (VOYAGER && DJ) void djLoad.load()?.then((m) => this.attachDj(m.DjRig));
    // Le MM-BASS (2026-10-07) : de meme, entre le MM-RYTM et le MM-ARP (state/bassload.ts) ; avec ?bass=0, rien
    if (VOYAGER && BASS) void bassLoad.load()?.then((m) => this.attachBass(m.BassRig));

    // Taille initiale ; le canvas passe a l'encre tout de suite (jamais un noir pur)
    this.width = Math.max(1, opts.host.clientWidth);
    this.height = Math.max(1, opts.host.clientHeight);
    renderer.setSize(this.width, this.height, false);
    this.stats.dpr = renderer.getPixelRatio();
    this.updateCamera();
    // v42 (le plugin MM-ARP) : la serigraphie tout de suite a la definition de l'ecran
    if (PLUGIN_ARP && this.voy) this.voy.fitSilk(this.faceDpu, renderer.capabilities.maxTextureSize);
    this.orbit.apply();
    renderer.clear();

    const rytmRoot = this.machine.root;
    this.animators.push(
      this.stepIntro,
      (now) => this.tweens.update(now),
      (now) => (this.paintTweens.update(now) ? 'paint' : false),
      this.stepExplode,
    hidden(rytmRoot, (now) => this.pads?.update(now) ?? false),
    hidden(rytmRoot, this.pollPlayhead),
    this.stepAutoRings,
      this.stepBreathe,
      hidden(rytmRoot, this.stepLockBlink),
      hidden(rytmRoot, this.modeBlink),
      hidden(rytmRoot, this.faceBlink),
      hidden(rytmRoot, this.stepTrkFlash),
      hidden(rytmRoot, this.ptnBlink)
    );
    const voyRig = this.voy;
    if (voyRig) {
      this.animators.push(
        (now) => {
          if (!voyRig.stepExplode(now)) return false;
          this.updateCamera();
          return true;
        },
        hidden(voyRig.root, voyRig.stepKeys),
        hidden(voyRig.root, voyRig.stepArp),
        hidden(voyRig.root, voyRig.stepSeq)
      );
      // v33 (maquette, le plugin) : les potards glissent vers leur angle (sans passe d'ombre : leur ombre est ronde)
      if (PLUGIN_ARP)
        this.animators.push((now) => {
          if (!voyRig.knobs.step(now)) return false;
          this.hotUntil = performance.now() + HOT_MS;
          return 'paint';
        });
    }
    // Intro (2026-10-01) : mouvement complet seulement ; la machine attend
    // eclatee jusqu'a la premiere frame, puis s'assemble (stepIntro).
    // Une seule machine depuis le 2026-10-05 (Mika : "aleatoirement qu'une
    // seule machine s'ouvre et se ferme et arrive en 3D zoom pour se mettre
    // dans la vue par defaut") : celle de ?m= (MM-RYTM ou MM-ARP), sinon l'une
    // des deux au hasard ; une machine sans capot demandee (?m=dj) :
    // pas d'intro, on y arrive directement.
    // La machine de la visite d'avant (2026-10-18, Mika : "que le site arrive
    // sur la machine la plus recemment utilisee", state/focus.ts) : sans ?m=,
    // l'intro se joue sur elle si elle a un capot, sinon sur l'une des deux au
    // hasard et on la rejoint a la fin (introLand) ; une seule fois (focus.changes).
    const st = startMachine.take();
    const last = st === null && focus.changes === 0 ? startMachine.remembered() : null;
    const hood: readonly MachineId[] = this.voy ? ['mm808', 'voy'] : ['mm808'];
    if (opts.arrival && !motion.reduced()) {
      // L'arrivee du site (2026-11-11, arrival/Arrival.tsx) : le MM-RYTM ferme, vu de tres pres ; la camera attend
      // d'etre menee (arrivalCamera), l'intro reste "en cours" pour tout ce qui l'attend (intro 'pending')
      this.introOn = true;
      this.arrivalOn = true;
      this.introPick = 'mm808';
      this.introLand = null;
      startMachine.remember('mm808');
      if (this.voy) {
        focus.set('mm808');
        this.snapFocus();
      }
      this.arrivalCamera(0);
      this.syncCasters();
      intro.set('pending');
    } else if (!motion.reduced() && !opts.skipIntro && !opts.noIntro && (st === null || hood.includes(st))) {
      this.introOn = true;
      this.introPick = st ?? (last && hood.includes(last) ? last : hood[Math.floor(Math.random() * hood.length)]);
      this.introLand = last && !hood.includes(last) && this.voy ? last : null;
      // La machine de l'arrivee compte comme utilisee (la 808 au depart : focus.set n'ecrirait rien)
      startMachine.remember(this.introLand ?? this.introPick);
      this.introSign = Math.random() < 0.5 ? -1 : 1;
      // L'intro montre le PCB eclate : ses textures se font maintenant
      this.pcb.prepare();
      if (this.introPick === 'mm808') this.explode.assemble(0);
      if (this.voy) {
        if (this.introPick === 'voy') this.voy.assemble(0);
        focus.set(this.introPick);
        this.snapFocus();
      }
      this.introCamera(0);
      this.syncCasters();
      this.updateCamera();
      intro.set('pending');
    } else {
      intro.set('done');
      if (this.voy) {
        // Premiere arrivee sans intro (mouvement reduit, ou noIntro : l'adresse d'une section, 2026-10-11) : la machine de ?m= (2026-10-04),
        // sinon desktop, la vue d'ensemble ; au telephone, jamais la vue d'ensemble hors de l'intro
        // (pris une seule fois : une reconstruction avant la fin de l'intro, React en dev, l'arrivee encore)
        // ... ou la machine qu'une intro demontee avant sa fin devait rejoindre (startMachine.defer)
        const land = st ?? last ?? startMachine.takeDeferred();
        if (land) {
          focus.set(land);
          startMachine.remember(land);
        } else if (!opts.skipIntro && !this.layoutMobile && focus.changes === 0) focus.set('all');
        if (this.layoutMobile && focus.get() === 'all') focus.set('mm808');
        this.snapFocus();
      }
    }
    this.placeLights();

    // Plus rien ne touche au GL d'ici la fin du constructeur : un echec plus
    // haut ne laisse donc aucun ecouteur accroche
    // v49 (le plugin MM-ARP, Mika : "soulager au max le CPU") : l'ecran de la 808 n'y est jamais montre (le MM-ARP seul) ;
    // sans ses abonnements il ne se redessine plus (5 images par seconde au repos avant : sa vague et ses minuteurs)
    if (!PLUGIN_ARP) this.screen.listen();
    this.orbit.listen();
    this.syncMotion();
    this.unsubMotion = motion.subscribe(this.syncMotion);
    this.syncPattern();
    this.unsubPattern = pattern.subscribe(this.syncPattern);
    // Les TWEAKS suivent le kit (un glisser, la molette, un preset) : sous le capot, pas d'ombre a refaire
    const onKit = (): void => {
      if (this.rytmTweaks.sync()) this.repaint();
      // Le potard SAMPLE (la rangee VOICE) suit le son de la voix selectionnee
      this.syncMix();
    };
    const offKit = kit.subscribe(onKit);
    // ... et la liste des samples (revue du 2026-10-18) : un sample depose ou retire change les crans et les noms de
    // la plaque sans que le kit bouge
    const offSamples = samplesChanged.subscribe(onKit);
    this.unsubKit = () => {
      offKit();
      offSamples();
    };
    this.syncVoices();
    this.unsubVoices = voices.subscribe(this.syncVoices);
    this.syncMix();
    this.unsubMix = mix.subscribe(this.syncMix);
    // Au desktop (2026-10-27, Mika : "les knobs de droite doivent se refleter") : les huit potards montrent la page
    if (FACE_FOLLOWS_PAGE) {
      this.unsubFace = faceKnobs.subscribe(this.syncFaceKnobs);
      this.syncFaceKnobs({ cause: 'page', moved: [0, 1, 2, 3, 4, 5, 6, 7] });
    }
    // TRK (2026-10-27, la phase 2) : sa touche allumee tant qu'elle est engagee, les pas 1 a 8 allumes (une seule couleur, V.4.2)
    if (this.faceKeys) {
      // V.5.0 (2026-10-29, la face facon Digitakt) : FUNC, REC et le mode MUTE (FUNC + TRK) suivent leurs stores
      const offTrk = [trk.subscribe(this.syncTrk), func.subscribe(this.syncFunc), dtFace.subscribe(this.syncDt), pattern.subscribe(this.syncTrk), ...(DT2_FACE ? [activeTrack.subscribe(this.syncPattern)] : []), ...(PLUGIN_RYTM ? [muteHold.subscribe(this.syncTrk), perform.subscribe(this.syncTrk)] : [])];
      this.unsubTrk = () => offTrk.forEach((o) => o());
      this.syncTrk();
      this.syncFunc();
      this.syncDt();
      // SCENE A et B (2026-10-27) : la touche armee allumee et son cadre, leurs temoins (des valeurs, ce qu'on en entend)
      // Le crossfader (P2-20) : son capuchon suit x sans passe d'ombre, une seule a la fin du geste
      const offs = [
        sceneCtl.subscribe(this.syncScene),
        pattern.scenes.subscribe(this.syncScene),
        sceneCtl.onX(this.syncScene),
        sceneCtl.onGesture((on) => {
          if (!on && !this.disposed) this.invalidate();
        }),
      ];
      this.unsubScene = () => offs.forEach((o) => o());
      this.syncScene();
    }
    // Section deja ouverte (remontage) : etat pose sans animation
    this.applySection(true);
    this.unsubSection = section.subscribe(this.syncSection);
    {
      // La bande de la barre suit aussi la vue de l'ecran (HOME, PAGE) et EDIT ; les touches de page et
      // les potards de page suivent la page (2026-10-08)
      const offs = [
        lcd.subscribe(this.syncSeek),
        lcdSamples.subscribe(this.syncSeek),
        rytmPage.subscribe(this.syncSeek),
        editor.subscribe(this.syncSeek),
        rytmLock.subscribe(this.syncSeek),
        rytmPage.subscribe(this.syncPageKeys),
        rytmPage.subscribe(this.syncMix),
        // Le LOCK (2026-10-08) : les potards de page montrent les verrous du pas, les touches leurs lueurs
        rytmLock.subscribe(this.syncMix),
        // Les scenes et le crossfader (2026-10-28) : les encodeurs du telephone montrent ce qu'on entend
        pattern.scenes.subscribe(() => this.syncMix()),
        sceneCtl.subscribe(this.syncMix),
        sceneCtl.onX(() => this.syncMix()),
        rytmLock.subscribe(this.syncLocks),
        editor.subscribe(this.syncLocks),
      ];
      this.syncLocks();
      this.syncPageKeys();
      this.unsubSeek = () => {
        for (const off of offs) off();
      };
    }
    this.syncSeek();
    this.syncRun();
    const offRun = clock.subscribe(this.syncRun);
    // Chaque pas programme reveille la boucle (la tete de lecture l'allume a son heure)
    const offStep = clock.onStep(() => this.kick());
    // Le plugin : chaque position du C++ reveille aussi la boucle
    const offHead = extHead.onWake(() => this.kick());
    this.unsubClock = () => {
      offHead();
      offRun();
      offStep();
    };
    this.syncSteps();
    // Vue eclatee deja ouverte (remontage) : posee sans animation ; puis le
    // Stage se declare, OPEN devient possible
    this.applyExplode(true);
    this.unsubExplode = explodeState.subscribe(this.syncExplode);
    this.detachExplode = explodeState.attach();
    // EDIT du MM-RYTM (2026-10-04) : allume tant que l'editeur est ouvert ; depuis le 2026-10-05,
    // les seize steps y sont les patterns (state/patterns.ts)
    const syncPatView = (): void => {
      const p = patterns.get();
      // V.5.2 : la grille montre les 16 patterns de la banque montree ; la vue BANK (FUNC + PTN), les banques A a H
      const view = editor.get() === 'mm808' ? (DT_FACE && dtFace.bank() ? banksGrid(p) : bankGrid(patterns.shown(), p)) : null;
      if (this.seq.setPatternView(view)) this.repaint();
    };
    const syncEditor = (): void => {
      if (this.pads?.setEditing(editor.get() === 'mm808')) this.invalidate();
      if (this.faceKeys?.setEditing(this.editLit())) this.repaint();
      // Le MM-ARP au desktop : l'ecran de la suite monte a la place des pads
      if (this.voy?.setSeqOpen(editor.get() === 'voy')) this.hit.invalidate();
      syncPatView();
    };
    syncEditor();
    this.unsubEditor = editor.subscribe(syncEditor);
    const offPat = [patterns.subscribe(syncPatView), dtFace.subscribe(syncPatView)];
    this.unsubPatterns = () => offPat.forEach((f) => f());
    // Le mode presets : les touches des ecrans suivent
    const syncPresets = (): void => {
      let changed = false;
      // Les deux ecrans : celui du MM-RYTM (lcd) et celui du MM-ARP (vlcd)
      const defs = [...this.lcdDefs, ...(this.voy ? this.voy.hotspots.filter((d) => d.kind === 'vlcd') : [])];
      for (const d of defs) {
        const on = presetMode.on(d.kind === 'lcd' ? 'mm808' : 'voy');
        const want = d.lcd === 'open' ? !on : on;
        if (d.enabled !== want) {
          d.enabled = want;
          changed = true;
        }
      }
      if (changed) this.hit.invalidate();
      // EDIT allume aussi sur les presets (V.4.2 : au desktop, EDIT pressee encore les ouvre et les ferme)
      if (this.faceKeys?.setEditing(this.editLit())) this.repaint();
    };
    syncPresets();
    this.unsubPresets = presetMode.subscribe(syncPresets);
    // La vue verrouillee en lecture (2026-10-04, state/playLock.ts) : un geste parti sur une machine
    // qui joue ne bouge pas la vue ; une machine qui part passe devant, de face (un capot ouvert reste ouvert)
    this.orbit.lock = (x, y, mouse) => {
      const r = this.canvas.getBoundingClientRect();
      const m = this.hit.machineAt(x - r.left, y - r.top);
      if (m === null) return false;
      // Une machine qui joue ; a la souris, celle qu'on utilise (la vue tourne depuis le fond)
      return machinePlaying(m) || (mouse && focus.get() === m);
    };
    this.unsubPlay = onPlayStart((m) => {
      if (this.disposed || this.introOn) return;
      // PLAY du mixer du MM-DECKS (les machines de ses voies 1 a 3) : on reste a la table
      const at = focus.get() === 'dj' ? 'dj' : m;
      if (VOYAGER && focus.get() !== at) focus.set(at);
      else this.orbit.reset();
    });
    if (this.voy) {
      this.voy.listen();
      // Capot deja ouvert (reconstruction) : le cadrage de la pile ouverte
      this.updateCamera();
      this.unsubFocus = focus.subscribe(this.syncFocus);
      // La vue tournee cache la voisine, revenue par defaut elle la remontre
      this.unsubView = view.subscribe(() => {
        if (focus.settled()) this.setShown(this.fTo);
      });
      // Le capot du MM-VOYAGER change le cadrage (pile ouverte) : un recalcul
      this.unsubVoyExplode = voyExplode.subscribe(() => {
        const s = voyExplode.get();
        const goal = s === 'opening' || s === 'open';
        if (goal !== this.voyGoal) {
          this.voyGoal = goal;
          this.openView('voy');
        }
        this.hit.invalidate();
        this.updateCamera();
        this.invalidate();
      });
    }
    this.coarseMql.addEventListener('change', this.onCoarse);
    this.layoutMql.addEventListener('change', this.onLayout);
    canvas.addEventListener('webglcontextlost', this.onLost, false);
    canvas.addEventListener('webglcontextrestored', this.onRestored, false);
    document.addEventListener('visibilitychange', this.onVisibility);
    this.docHidden = document.visibilityState === 'hidden';
    this.ro = new ResizeObserver(this.onResize);
    this.ro.observe(opts.host);
    this.watchDpr();
    if (typeof IntersectionObserver !== 'undefined') {
      this.io = new IntersectionObserver(this.onIntersect, { threshold: 0 });
      this.io.observe(opts.host);
    }
    this.paused = this.docHidden;
    this.gate();
  }

  /* ---------------- API ---------------- */

  /**
   * Demande une frame (le contenu a change : la carte d'ombre est refaite
   * avec). Sans effet au repos tant que rien ne l'appelle.
   */
  invalidate(): void {
    this.dirty = true;
    this.shadowDirty = true;
    // v33 (maquette) : un reglage bouge (un potard, une automation) : 60 images/s un instant
    if (PLUGIN_ARP) this.hotUntil = performance.now() + HOT_MS;
    this.kick();
  }

  /**
   * Demande une frame sans passe d'ombre : seules des couleurs, des
   * emissifs ou des textures ont change (LED, flash, ecran, survol), aucun
   * objet qui projette une ombre n'a bouge.
   */
  repaint(): void {
    this.dirty = true;
    this.kick();
  }

  /**
   * Appui sur un pas (2026-10-01) : la touche s'enfonce et s'eclaire en
   * 40 ms, remonte et s'eteint en 160 ms (sans passe d'ombre : les touches
   * n'en projettent pas). Reduced motion : l'eclat seul.
   */
  pressStep(i: number): void {
    if (this.disposed || i < 0 || i >= STEP_LEDS) return;
    this.pressKey(i);
  }

  /**
   * Un bouton du transport (2026-10-01 : RUN/STOP, CLEAR, RANDOM, MUTE et
   * SOLO) s'enfonce et s'eclaire comme un pas, quel que soit son etat ; son
   * temoin brille (BTN_LED : plein, puis il s'eteint, sauf si l'etat tient).
   */
  pressButton(b: TransportButton): void {
    if (this.disposed) return;
    // La face facon Digitakt du desktop (V.5.0, 2026-10-29) : PLAY (run) est la touche de la rangee ; CLEAR, RANDOM, MUTE et
    // SOLO n'y sont plus (FUNC + PLAY, TRIG + YES, FUNC + TRK...) : la touche vraiment pressee s'enfonce deja
    if (this.faceKeys) {
      if (b === 'run') this.pressFaceKey('run');
      return;
    }
    const flash = (v: number): void => this.seq.setButtonFlash(b, v);
    this.paintTweens.run(`btn.flash.${b}`, flash, 1, 0, BTN_LED.flashMs, holdThenOut, performance.now());
    this.pressKey(BUTTON_INDEX[b]);
  }

  private pressKey(i: number): void {
    const move = !motion.reduced();
    const set = (v: number): void => this.seq.setKeyPress(i, v, move);
    const tw = this.paintTweens;
    const key = `step.press.${i}`;
    tw.run(key, set, 0, 1, STEP_PRESS.downMs, linear, performance.now(), (end) =>
      tw.run(key, set, 1, 0, STEP_PRESS.upMs, easeOutCubic, end)
    );
    this.repaint();
  }

  /**
   * La barre de l'ecran repond au pointeur quand elle est affichee. En vue
   * PAGE du MM-RYTM (2026-10-08, state/rytmPage.ts) elle tient sur la ligne
   * du bas : sa bande descend sous la seconde rangee de blocs
   * (OLED_BAR_PAGE), EDIT garde l'ecran d'avant et sa bande.
   */
  private syncSeek = (): void => {
    // Le navigateur des sons (2026-10-18) ne dessine pas la barre de la piste : sa bande ne prend pas une tape sur ses lignes
    const on = lcd.get().bar !== null && !lcdSamples.isOpen();
    // La vue que l'ecran dessine (scene/screen.ts paint) : le LOCK se montre toujours sur la vue PAGE, meme entre par un
    // chemin qui ne passe pas par rytmLockEnter (un potard tourne un pas tenu, le MIDI ; revue du 2026-10-09 : la zone
    // de HOME couvrait alors le haut des blocs B et C au telephone)
    const paged = editor.get() !== 'mm808' && (rytmPage.get().view === 'page' || rytmLock.get().step >= 0);
    const band = seekBox(paged ? OLED_BAR_PAGE : OLED_BAR);
    // En vue PAGE, la barre est a droite des seize pas du pied (scene/screen.ts PAGE_FOOT) : la bande aussi
    const u0 = paged ? OLED_BAR_PAGE.u0 : 0;
    const u1 = paged ? OLED_BAR_PAGE.u1 : 1;
    const x = OLED.x - OLED.w / 2 + ((u0 + u1) / 2) * OLED.w;
    const hx = ((u1 - u0) / 2) * OLED.w;
    // Toucher l'ecran : les presets depuis l'en-tete seulement en vue PAGE (OLED_PAGE_ZONES), tout le haut ailleurs
    let moved = false;
    const open = this.lcdDefs.find((o) => o.lcd === 'open');
    if (open) {
      const [, TH] = OLED.tex;
      const y1 = paged ? OLED_PAGE_ZONES.openY1 : OLED_BAR.bandY0;
      const oz = OLED.z - OLED.d / 2 + (y1 / TH) * OLED.d * 0.5;
      const ohz = (y1 / TH) * OLED.d * 0.5;
      if (open.z !== oz || open.hz !== ohz) {
        open.z = oz;
        open.hz = ohz;
        moved = true;
      }
    }
    const d = this.seekDef;
    if (d.enabled === on && d.z === band.z && d.hz === band.hz && d.x === x && d.hx === hx && !moved) return;
    d.enabled = on;
    d.z = band.z;
    d.hz = band.hz;
    d.x = x;
    d.hx = hx;
    this.hit.invalidate();
  };

  /** Ou poser les zones des onglets et des blocs : les coordonnees du verre (u, v de 0 a 1) sur la face. */
  private tabAt: { xAt: (u: number) => number; zAt: (v: number) => number } | null = null;

  /**
   * Les zones de l'ecran suivent ce qu'il dessine (apres chaque redessin) :
   * les onglets de l'en-tete et les blocs de la vue PAGE (2026-10-09 : leur
   * place change avec l'ecran, un bloc large, un bloc haut ; au desktop aussi,
   * l'ecran est l'editeur : glisser, molette, deux clics) ; rien sous EDIT,
   * HOME, les presets. La liste des sons a la place des blocs : seul le bloc
   * qui l'a ouverte garde sa zone.
   */
  private syncScreenTabs(): void {
    const at = this.tabAt;
    if (!at) return;
    const page = this.screen.info.view === 'page' && !presetMode.on('mm808');
    let changed = false;
    const place = (d: HotspotDef, r: { u0: number; u1: number; v0: number; v1: number } | null): void => {
      const on = !!r;
      if (r) {
        const x = (at.xAt(r.u0) + at.xAt(r.u1)) / 2;
        const z = (at.zAt(r.v0) + at.zAt(r.v1)) / 2;
        const hx = Math.abs(at.xAt(r.u1) - at.xAt(r.u0)) / 2;
        const hz = Math.abs(at.zAt(r.v1) - at.zAt(r.v0)) / 2;
        if (d.x !== x || d.z !== z || d.hx !== hx || d.hz !== hz) {
          d.x = x;
          d.z = z;
          d.hx = hx;
          d.hz = hz;
          changed = true;
        }
      }
      if (d.enabled !== on) {
        d.enabled = on;
        changed = true;
      }
    };
    for (const d of this.tabDefs) place(d, page ? (this.screen.tabSpots.find((t) => `lcd-tab-${t.screen}` === d.id) ?? null) : null);
    let gone = false;
    for (const d of this.blockDefs) {
      const r = page ? (this.screen.blockRects.find((b) => b.k === d.index) ?? null) : null;
      if (d.enabled && !r) gone = true;
      place(d, r);
    }
    // Le navigateur des sons (2026-10-18) : ses zones la ou il est dessine, a la place des blocs et des onglets (eteints : la
    // vue n'est plus 'page')
    const sbOn = this.screen.info.view === 'browser';
    for (const d of this.sbDefs) place(d, sbOn ? (this.screen.browserRects.find((r) => r.id === d.id) ?? null) : null);
    // Le menu de la voix (2026-10-18) : sous HOME seulement (la vue PAGE, EDIT, les presets et la liste des sons l'eteignent)
    const home = this.screen.info.view === 'home' && !presetMode.on('mm808');
    for (const d of this.menuDefs) place(d, home ? (this.screen.menuRects.find((r) => r.id === d.id) ?? null) : null);
    // MASTER et TEMPO (2026-10-19) : la ou l'ecran les dessine (HOME, la vue PAGE hors P-LOCK), jamais sous les presets
    const dials = (home || page) && !presetMode.on('mm808');
    for (const d of this.dialDefs) place(d, dials ? (this.screen.dialRects.find((r) => r.id === d.id) ?? null) : null);
    // La touche i : au telephone, quand les blocs (ou les fleches du navigateur) ont leur zone, dans le coin du verre (revue de R4)
    const blk = (page && this.screen.blockRects.length > 0) || sbOn;
    const ik = blk ? this.infoAt.blocks : this.infoAt.off;
    if (this.infoDef && (this.infoDef.x !== ik.x || this.infoDef.z !== ik.z)) {
      this.infoDef.x = ik.x;
      this.infoDef.z = ik.z;
      changed = true;
    }
    if (changed) this.hit.invalidate();
    // Les blocs partis (H, EDIT, les presets ; revue de R4) : la carte d'un bloc ne reste pas sur une vue qui ne le montre plus
    const shown = rytmInfos.get().id;
    if (gone && shown !== null && shown.startsWith('lcd-blk-') && !this.blockDefs.some((d) => d.id === shown && d.enabled)) rytmInfos.hide();
    // Le bloc survole parti avec sa zone : plus de cadre de survol
    if (gone && rytmPage.get().hover >= 0 && !this.blockDefs.some((d) => d.index === rytmPage.get().hover && d.enabled)) rytmPage.hover(-1);
  }

  /**
   * Clic sur la barre de l'ecran (2026-10-01), en px CSS de la fenetre : le
   * point touche sur l'ecran (rayon de la camera, coordonnee de texture)
   * donne la position dans la piste. true si la piste a avance.
   */
  seekAt(clientX: number, clientY: number): boolean {
    const b = this.screen.bar;
    if (!b) return false;
    const rect = this.canvas.getBoundingClientRect();
    const ndc = new Vector2(((clientX - rect.left) / rect.width) * 2 - 1, 1 - ((clientY - rect.top) / rect.height) * 2);
    this.raycaster.setFromCamera(ndc, this.camera);
    const hit = this.raycaster.intersectObject(this.screen.mesh, false)[0];
    if (!hit || !hit.uv) return false;
    const px = hit.uv.x * OLED.tex[0];
    return sc.seek((px - b.x0) / (b.x1 - b.x0));
  }

  /**
   * Le point de l'ecran sous la souris (le plugin, 2026-11-09 : la vue penchee fait de l'ecran un trapeze, la boite de
   * screenRect ne suffit plus) : u de gauche a droite, v de haut en bas (0 a 1, la texture de l'ecran) ; null hors de l'ecran.
   */
  screenUV(clientX: number, clientY: number): { u: number; v: number } | null {
    const rect = this.canvas.getBoundingClientRect();
    const ndc = new Vector2(((clientX - rect.left) / rect.width) * 2 - 1, 1 - ((clientY - rect.top) / rect.height) * 2);
    this.raycaster.setFromCamera(ndc, this.camera);
    const hit = this.raycaster.intersectObject(this.screen.mesh, false)[0];
    if (!hit || !hit.uv) return null;
    return { u: hit.uv.x, v: 1 - hit.uv.y };
  }

  /** Alias du contrat debug (spec 14.1). */
  requestRender(): void {
    this.invalidate();
  }

  /** Branche un animateur ; renvoie sa fonction de retrait. */
  addAnimator(fn: Animator): () => void {
    this.animators.push(fn);
    this.kick();
    return () => {
      const i = this.animators.indexOf(fn);
      if (i >= 0) this.animators.splice(i, 1);
    };
  }

  get pxPerUnit(): number {
    return this.ppu;
  }

  /**
   * Le MM-DECKS arrive (son code charge a part) : a droite du MM-ARP, ses
   * objets apres les siens, comme s'il avait ete construit avec la scene ;
   * ses animations (platines, VU, anneaux des jogs, ecrans), son ecoute,
   * le bloc du telephone ; puis la scene se recadre.
   */
  private attachDj(Rig: typeof DjRig): void {
    if (this.disposed || this.dj) return;
    // Pendant l'intro : a sa fin (sa construction et ses shaders ne saccadent pas l'arrivee)
    if (this.introOn) {
      this.pendingDj = Rig;
      return;
    }
    const dj = new Rig({
      mobile: this.opts.mobile,
      anisotropy: this.aniso,
      reduced: motion.reduced,
      repaint: () => this.repaint(),
      invalidate: () => this.invalidate(),
    });
    this.dj = dj;
    this.scene.add(dj.root);
    this.hit.add(dj.hotspots);
    for (const o of dj.occluders()) this.hit.addOccluder(o);
    void whenLogos().then(() => {
      if (!this.disposed) dj.redrawText();
    });
    this.animators.push(dj.step);
    dj.listen();
    this.unsubDjUnit = djView.subscribe(this.syncDjUnit);
    this.setShown(this.fTo);
    this.updateCamera();
    this.precompile();
    this.invalidate();
  }

  /**
   * Le MM-BASS arrive (son code charge a part) : entre le MM-RYTM et le
   * MM-ARP ; ses animations (la tete de lecture, l'ecran), son ecoute ;
   * puis la scene se recadre.
   */
  private attachBass(Rig: typeof BassRig): void {
    if (this.disposed || this.bass) return;
    if (this.introOn) {
      this.pendingBass = Rig;
      return;
    }
    const bs = new Rig({
      mobile: this.opts.mobile,
      anisotropy: this.aniso,
      reduced: motion.reduced,
      repaint: () => this.repaint(),
      invalidate: () => this.invalidate(),
      hitChanged: () => {
        this.hit.invalidate();
        this.invalidate();
      },
    });
    this.bass = bs;
    this.scene.add(bs.root);
    this.hit.add(bs.hotspots);
    for (const o of bs.occluders()) this.hit.addOccluder(o);
    void whenLogos().then(() => {
      if (!this.disposed) bs.redrawText();
    });
    // Son capot (2026-10-08) : les couches, puis le cadrage qui les suit
    this.animators.push(bs.step, (now) => {
      if (!bs.stepExplode(now)) return false;
      this.updateCamera();
      return true;
    });
    bs.listen();
    this.bassGoal = bassExplode.get() === 'opening' || bassExplode.get() === 'open';
    // OPEN et CLOSE : la vue repart de la vue par defaut, le cadrage rejoint l'interieur (ou revient)
    this.unsubBassExplode = bassExplode.subscribe(() => {
      const st = bassExplode.get();
      const goal = st === 'opening' || st === 'open';
      if (goal !== this.bassGoal) {
        this.bassGoal = goal;
        this.openView('bass');
      }
      this.hit.invalidate();
      this.updateCamera();
      this.invalidate();
    });
    this.setShown(this.fTo);
    this.updateCamera();
    this.precompile();
    this.invalidate();
  }

  /**
   * Les programmes d'une machine arrivee, compiles en parallele (2026-10-05) :
   * sa premiere visite ne bloque plus le fil principal (au telephone, une
   * demi-seconde et plus : la musique se coupait).
   */
  private precompile(): void {
    try {
      void this.renderer.compileAsync(this.scene, this.camera).catch(() => undefined);
    } catch {
      /* rien : la premiere image compilera */
    }
  }

  /**
   * Cadrage (spec 20.2.5), fixe par mise en page et proportions, jamais
   * par orientation : tourner ne fait pas "respirer" la machine.
   * 1. Base : 78 % desktop, 92 % mobile de l'empreinte a la vue par defaut,
   *    86 % de la hauteur au plus.
   * 2. Vue eclatee : la pile dans 86 % de la hauteur (le frustum s'agrandit
   *    si besoin, jamais sur un telephone en portrait) ; le pivot de
   *    l'orbite monte de ORBIT.targetY a EXPLODE.targetY.
   * 3. Section ouverte (desktop) : le centre de la machine passe a
   *    stageW / 2 (stageW = bord gauche du panneau - 16) et son cercle
   *    englobant y tient : aucun azimut ne la met sous le panneau a zoom
   *    <= 1 ; jamais plus grande qu'au repos. 400 ms (retargetFraming).
   * 4. Camera perspective (2026-10-01) : hw est la demi-largeur vue dans le
   *    plan du pivot ; la distance de la camera en decoule (champ ORBIT.fovDeg),
   *    le decalage de section passe par setViewOffset, en px (le zoom ne
   *    deplace donc jamais le centre de la machine).
   * 5. Zoom (orthographique, historique) : le decalage du frustum est divise par camera.zoom (three
   *    centre le frustum zoome sur (left + right) / 2) : zoomer ne deplace
   *    jamais le centre de la machine hors de sa zone libre.
   */
  private updateCamera(): void {
    const W = this.width;
    const aspect = W / this.height;
    // La cible (2026-10-03) : la 808, le MM-VOYAGER ou les deux, interpolee pendant le zoom
    const F = this.fr;
    // Le MM-DECKS et le MM-ARP (2026-10-04) : un panneau occupe le bas (playlist, suite) ; la machine
    // tient au-dessus, centree dans la hauteur libre (interpolee pendant le zoom d'une machine a l'autre)
    const k = this.focusK;
    let insetPx = 0;
    let headPx = 0;
    for (const id of ['mm808', 'voy', 'bass', 'dj'] as const) {
      const w = (this.fFrom === id ? 1 - k : 0) + (this.fTo === id ? k : 0);
      insetPx += this.insets[id].cur * w;
      headPx += this.insets[id].top * w;
    }
    // Safari 26 sur iPhone (2026-11-10, state/iosBar.ts) : au repos, la machine tient entre le selecteur et la languette du Dock
    const rest = this.layoutMobile && IOS_FLOATING_BAR;
    const inset = Math.min(this.height * 0.7, Math.max(insetPx, rest ? IOS_BAR_LIFT.bottom : 0));
    const head = Math.min(this.height * 0.2, Math.max(headPx, rest ? IOS_BAR_LIFT.top : 0));
    const free = Math.max(1, this.height - inset - head);
    // Le plugin MM-ARP (2026-12-07, Mika : "le bois sur les cote laisse du noir et ca coupe ! je veux un plugin correctement
    // coupe") : le cadre VOY_PLUGIN_FACE couvre toute la fenetre (le cote de trop est rogne, jamais une bande) et se resserre
    // de PLUGIN_ARP_COVER : la bande noire au-dessus du panneau et les coins arrondis des joues sortent de la fenetre.
    // Capot ouvert : la place libre au-dessus du panneau, comme avant (hwOpen).
    const hwBase =
      PLUGIN_ARP && free >= this.height - 1
        ? Math.min(F.hw0, (F.h / 2) * (W / free)) * PLUGIN_ARP_COVER
        : Math.max(F.hw0, (F.h / (PLUGIN ? 1 : FIT_H) / 2) * (W / free)) * (PLUGIN_RYTM ? PLUGIN_VIEW.fit : 1);
    if (PLUGIN_ARP) this.faceDpu = (W / (2 * hwBase)) * this.renderer.getPixelRatio();
    const e = this.explodeFrame();
    // Ouvert (desktop, 2026-10-05) : l'interieur (la plaque et sa carte) remplit la vue ; sinon la pile entiere
    const inner = F.openW > 0;
    // Le plugin MM-ARP (2026-11-09) : la carte seule, au plus pres, au-dessus du panneau du capot (voyager/theme.ts VOY_PLUGIN_OPEN)
    // Le plugin MM-RYTM (2026-11-11) : la carte seule, vue de dessus, bord a bord (sa largeur ou sa profondeur, la plus juste)
    const hwOpen = !inner
      ? Math.max(hwBase, F.fitHalfH * aspect)
      : PLUGIN_ARP
        ? Math.max(VOY_PLUGIN_OPEN.w / 2, (VOY_PLUGIN_OPEN.h / 2) * (W / free))
        : PLUGIN_RYTM
          ? Math.max(F.openW / 2 / OPEN_VIEW.fill, ((PCB.d / OPEN_VIEW.fill) / 2) * (W / free))
          : Math.max(F.openW / 2 / OPEN_VIEW.fill, (OPEN_VIEW.h / FIT_H / 2) * (W / free));
    let hw = hwBase + (hwOpen - hwBase) * e;
    const t = this.layoutMobile ? 0 : this.secT;
    // Decalage du centre de la machine vers la gauche, en px (cadrage de section)
    let shiftPx = 0;
    if (t > 0) {
      const R = F.rClosed + (F.rOpen - F.rClosed) * e;
      const stageW = Math.max(W / 3, panelLeft(W) - SECTION_FRAME.gap);
      // Echelle min(celle du repos, stageW / 2R) : demi-largeur max(hw, W R / stageW)
      const hwS = Math.max(hw, (W * R) / stageW);
      hw += (hwS - hw) * t;
      shiftPx = ((W - stageW) / 2) * t;
    }
    // px -> unites a l'echelle courante (zoom 1) : le centre de la machine reste a stageW / 2
    const ox = shiftPx * ((2 * hw) / W);
    const hh = hw / aspect;
    const c = this.camera;
    const z = c.zoom;
    c.aspect = aspect;
    // La machine glisse a gauche du panneau, et au-dessus de la playlist du MM-DECKS : la fenetre de rendu se decale, en px
    const shiftY = (inset - head) / 2;
    if (shiftPx > 0 || shiftY !== 0) c.setViewOffset(W, this.height, shiftPx, shiftY, W, this.height);
    else c.clearViewOffset();
    c.updateProjectionMatrix();
    this.hw = hw;
    this.ox = ox;
    this.ppu = (W * z) / (2 * hw);
    // Distance : la demi-hauteur hh tient dans le champ vertical, au pivot
    const D = hh / Math.tan((ORBIT.fovDeg * Math.PI) / 360);
    // Le pivot monte avec la pile eclatee : la camera suit
    // Le plugin (2026-11-09, la vue penchee) : le pivot avance de PLUGIN_VIEW.dz le long du panneau
    const pdz = PLUGIN_RYTM && !inner ? PLUGIN_VIEW.dz : 0;
    const ty = F.ty + ((inner ? F.openY : F.explodeTy) - F.ty) * e - pdz * Math.tan(TILT);
    const tz = (inner ? F.openZ * e : 0) + pdz;
    if (this.orbit.target.y !== ty || this.orbit.target.z !== tz || this.orbit.distance !== D || this.orbit.target.x !== F.cx) {
      this.orbit.target.x = F.cx;
      this.orbit.target.y = ty;
      this.orbit.target.z = tz;
      this.orbit.distance = D;
      this.orbit.place();
    }
    this.placeNeighbors(hw);
  }

  /**
   * Le bout qui depasse (desktop) : une machine utilisee, l'autre se place
   * pour que son bord interieur tombe a PEEK.px du bord de l'ecran (mesure
   * dans le plan du pivot, quelle que soit la largeur de la fenetre) ; vue
   * d'ensemble et telephone : chacune chez elle. Pendant un zoom, les
   * machines glissent avec lui. Le sol suit (ombres de contact).
   */
  private placeNeighbors(hw: number): void {
    const voy = this.voy;
    if (!voy) return;
    const dj = this.dj;
    const bs = this.bass;
    const f = this.fTo;
    const u = (2 * hw) / Math.max(1, this.width);
    // Capot ouvert (2026-10-08, la revue de l'OPEN moins zoome) : les voisines et leurs ecrans vivants sortent du
    // cadre, une marge calme autour de la carte ; elles reviennent avec la fermeture (ferme : Mika, tache 85).
    // Pas pendant l'intro (la machine eclatee qui s'assemble) : les voisines y restent ou elles etaient
    const e = this.introOn ? 0 : this.explodeFrame();
    const peek = ((PEEK.px + PEEK.hoverPx * this.peekHover) * (1 - e) - PEEK.openPx * e) * u;
    const cx = this.fr.cx;
    // Chez elles (vue d'ensemble, telephone) ; une machine utilisee : ses voisines au bord.
    // L'ordre (2026-10-07) : MM-RYTM, MM-BASS, MM-ARP, MM-DECKS (state/focus.ts MACHINES) : celle de gauche
    // et celle de droite de la machine utilisee depassent
    const home: Record<MachineId, number> = { mm808: 0, bass: bassX(), voy: VOY_X, dj: DJ_X };
    const half: Record<MachineId, number> = { mm808: BODY.w / 2, bass: BASS_W / 2, voy: VOY_BODY.w / 2, dj: DJ_W / 2 };
    const goal: Record<MachineId, number> = { ...home };
    const at = f === 'all' ? -1 : MACHINES.indexOf(f);
    if (!this.layoutMobile && at >= 0 && f !== 'all') {
      const left = MACHINES[at - 1];
      const right = MACHINES[at + 1];
      if (left) goal[left] = Math.min(home[f] - half[f] - PEEK.gap - half[left], cx - hw + peek - half[left]);
      if (right) goal[right] = Math.max(home[f] + half[f] + PEEK.gap + half[right], cx + hw - peek + half[right]);
    }
    const k = this.focusK;
    const x808 = this.nbFrom.mm808 + (goal.mm808 - this.nbFrom.mm808) * k;
    const xVoy = this.nbFrom.voy + (goal.voy - this.nbFrom.voy) * k;
    const xDj = this.nbFrom.dj + (goal.dj - this.nbFrom.dj) * k;
    const xBass = this.nbFrom.bass + (goal.bass - this.nbFrom.bass) * k;
    let moved = false;
    if (this.machine.root.position.x !== x808) {
      this.machine.root.position.x = x808;
      moved = true;
    }
    if (voy.root.position.x !== xVoy) {
      voy.root.position.x = xVoy;
      moved = true;
    }
    if (dj && dj.root.position.x !== xDj) {
      dj.root.position.x = xDj;
      moved = true;
    }
    if (bs && bs.root.position.x !== xBass) {
      bs.root.position.x = xBass;
      moved = true;
    }
    if (this.floor.setCenters(x808, xVoy, xDj, xBass)) moved = true;
    if (moved) {
      this.shadowDirty = true;
      this.dirty = true;
    }
  }

  /**
   * La hauteur (px CSS) du panneau pose sous une machine en bas de l'ecran
   * (la playlist du MM-DECKS, la suite du MM-ARP, l'editeur du MM-RYTM), et celle de l'en-tete en
   * haut : son cadrage tient entre les deux (200 ms). 0 : pas de panneau.
   */
  setInset(id: MachineId, px: number, top = 0): void {
    if (this.disposed) return;
    const st = this.insets[id];
    const goal = Math.max(0, Math.round(px));
    const t = Math.max(0, Math.round(top));
    if (t !== st.top) {
      st.top = t;
      this.updateCamera();
      this.invalidate();
    }
    if (goal === st.goal) return;
    st.goal = goal;
    this.tweens.run(
      `inset.${id}`,
      (v) => {
        st.cur = v;
        this.updateCamera();
      },
      st.cur,
      goal,
      motion.reduced() ? 0 : 200,
      easeOutCubic,
      performance.now()
    );
    this.invalidate();
  }

  /** La playlist du MM-DECKS (dj/TrackBrowser.tsx) : setInset('dj'). */
  setDjInset(px: number, top = 0): void {
    this.setInset('dj', px, top);
  }

  /** Survol du bout de la machine voisine : il sort un peu (180 ms). */
  setPeekHover(on: boolean): void {
    if (!this.voy || this.disposed) return;
    const goal = on && focus.get() !== 'all' ? 1 : 0;
    this.tweens.run(
      'peek.hover',
      (v) => {
        this.peekHover = v;
        this.updateCamera();
      },
      this.peekHover,
      goal,
      motion.reduced() ? 0 : PEEK.ms,
      easeOutCubic,
      performance.now()
    );
    this.kick();
  }

  /* ---------------- deux machines (2026-10-03) ---------------- */

  /**
   * Le cadrage d'une cible. La 808 : ses constantes d'origine (desktop :
   * la largeur projetee a l'azimut 45, mobile : la largeur de face). Le
   * MM-VOYAGER : les siennes (voyager/theme.ts). Les deux : de la joue
   * gauche de la 808 a la joue droite du Voyager, 88 % de la largeur.
   */
  private frameOf(f: Focus): Frame {
    const mob = this.layoutMobile;
    const m808: Frame = {
      cx: 0,
      // Le plugin (2026-11-08) : la face (PANEL_W x PANEL_D le long de la pente) remplit la fenetre, bord a bord
      hw0: PLUGIN ? PLUGIN_FACE.w / 2 : mob ? FRONT_W / 2 / FRAME_MOBILE : f === 'mm808' ? BODY.w / 2 / SINGLE_FILL : PLATEAU_W / 2 / FRAME_DESKTOP,
      h: PLUGIN ? PLUGIN_FACE.d : !mob && f === 'mm808' ? BODY.d + 0.5 : MACHINE_H,
      ty: ORBIT.targetY,
      explodeTy: EXPLODE.targetY,
      rClosed: SECTION_FRAME.radius.closed,
      rOpen: SECTION_FRAME.radius.open,
      fitHalfH: EXPLODE.fitHalfH,
      extent: LIGHT_KEY.extent,
      // La carte entiere et ses TWEAKS soudes (OPEN_VIEW ; 2026-10-08, moins zoome), au telephone aussi
      openW: RYTM_OPEN_FRAME.w,
      openY: RYTM_OPEN_FRAME.y,
      openZ: RYTM_OPEN_FRAME.z,
    };
    if (!VOYAGER || f === 'mm808') return m808;
    const voy: Frame = {
      cx: VOY_X,
      hw0: mob ? VOY_BODY.w / 2 / FRAME_MOBILE : f === 'voy' ? VOY_BODY.w / 2 / SINGLE_FILL : VOY_FRAME.plate / 2 / FRAME_DESKTOP,
      h: VOY_FRAME.h,
      ty: VOY_FRAME.targetY,
      explodeTy: VOY_FRAME.explodeTargetY,
      rClosed: VOY_FRAME.radius.closed,
      rOpen: VOY_FRAME.radius.open,
      fitHalfH: VOY_FRAME.fitHalfH,
      extent: LIGHT_KEY.extent + 1,
      openW: VOY_OPEN_FRAME.w,
      openY: VOY_OPEN_FRAME.y,
      openZ: VOY_OPEN_FRAME.z,
    };
    // Le plugin MM-ARP (2026-11-09) : sa face vue de dessus remplit la fenetre, bord a bord (voyager/theme.ts VOY_PLUGIN_FACE) ;
    // ouvert, la carte et ses TWEAKS, comme au site (VOY_OPEN_FRAME)
    if (PLUGIN_ARP) return { ...voy, hw0: VOY_PLUGIN_FACE.w / 2, h: VOY_PLUGIN_FACE.h, ty: VOY_PLUGIN_FACE.ty, openZ: VOY_PLUGIN_OPEN.z };
    if (f === 'voy') return voy;
    // Le MM-DECKS : l'ensemble de face (deux platines, la table) ; au telephone, un bloc a la fois. Tenu droit
    // (2026-10-18, la table seule) : un seul bloc, 'mix', centre sur DJ_X (son ombre, unitW / 2 + 3, couvre ses 11 de profondeur)
    const u = djView.get();
    const dj: Frame = {
      cx: mob ? DJ_X + UNIT_X[u] : DJ_X,
      hw0: mob ? unitW(u) / 2 / FRAME_MOBILE : DJ_W / 2 / DJ_FRAME.fill,
      h: DJ_FRAME.h,
      ty: DJ_FRAME.targetY,
      explodeTy: DJ_FRAME.targetY,
      rClosed: DJ_FRAME.radius.closed,
      rOpen: DJ_FRAME.radius.open,
      fitHalfH: DJ_FRAME.h / 2,
      extent: mob ? unitW(u) / 2 + 3 : DJ_FRAME.extent,
      openW: 0,
      openY: DJ_FRAME.targetY,
      openZ: 0,
    };
    if (f === 'dj') return dj;
    // Le MM-BASS (2026-10-07) : le bloc entier de face, comme une platine du MM-DECKS ; ouvert (2026-10-08),
    // sa plaque TWEAKS et sa carte (OPEN_VIEW), au telephone aussi
    const bass: Frame = {
      cx: bassX(),
      hw0: BASS_W / 2 / (mob ? FRAME_MOBILE : SINGLE_FILL),
      h: BASS_FRAME.h,
      ty: BASS_FRAME.targetY,
      explodeTy: DJ_TOP_Y + BASS_OPEN_FRAME.y,
      rClosed: BASS_W / 2 + 0.6,
      rOpen: BASS_W / 2 + 0.6,
      fitHalfH: BASS_FRAME.h / 2,
      extent: BASS_W / 2 + (mob ? 3 : 2),
      openW: BASS_OPEN_FRAME.w + OPEN_VIEW.margin,
      openY: DJ_TOP_Y + BASS_OPEN_FRAME.y,
      openZ: BASS_OPEN_FRAME.z,
    };
    if (f === 'bass') return bass;
    const left = -BODY.w / 2;
    const right = DJ ? DJ_X + DJ_W / 2 : VOY_X + VOY_BODY.w / 2;
    const half = (right - left) / 2;
    return {
      cx: (left + right) / 2,
      hw0: half / (mob ? OVERVIEW_FILL.mobile : OVERVIEW_FILL.desktop),
      h: Math.max(m808.h, voy.h, DJ ? dj.h : 0, BASS ? bass.h : 0),
      ty: (m808.ty + voy.ty) / 2,
      explodeTy: Math.max(m808.explodeTy, voy.explodeTy),
      rClosed: half + 1,
      rOpen: half + 1.8,
      fitHalfH: Math.max(m808.fitHalfH, voy.fitHalfH),
      extent: half + 5,
      openW: 0,
      openY: Math.max(m808.explodeTy, voy.explodeTy),
      openZ: 0,
    };
  }

  /** Avancement de l'ouverture de la cible (les deux : la plus ouverte), interpole pendant le zoom. */
  private explodeOf(f: Focus): number {
    const a = this.explode.p.frame;
    const b = this.voy ? this.voy.explode.p.frame : 0;
    if (f === 'bass') return this.bass ? this.bass.explode.p.frame : 0;
    return f === 'mm808' ? a : f === 'voy' ? b : f === 'dj' ? 0 : Math.max(a, b);
  }

  private explodeFrame(): number {
    const k = this.focusK;
    return k >= 1 ? this.explodeOf(this.fTo) : this.explodeOf(this.fFrom) * (1 - k) + this.explodeOf(this.fTo) * k;
  }

  /**
   * Lumieres de la cible : la cle (et sa camera d'ombre, etendue a la
   * cible), le contre-jour et le lisere suivent le centre ; la carte
   * d'ombre est a refaire.
   */
  private placeLights(): void {
    const F = this.fr;
    const cx = F.cx;
    this.key.position.set(LIGHT_KEY.x + cx, LIGHT_KEY.y, LIGHT_KEY.z);
    this.key.target.position.set(cx, 0, 0);
    this.key.target.updateMatrixWorld();
    const sc = this.key.shadow.camera;
    if (sc.right !== F.extent) {
      sc.left = -F.extent;
      sc.right = F.extent;
      sc.top = F.extent;
      sc.bottom = -F.extent;
      sc.updateProjectionMatrix();
    }
    this.back.position.set(LIGHT_BACK.x + cx, LIGHT_BACK.y, LIGHT_BACK.z);
    this.back.target.position.set(cx, 0, 0);
    this.back.target.updateMatrixWorld();
    // Le lisere jaune reste a gauche de la machine utilisee (vue d'ensemble : la 808)
    this.rim.position.x = LIGHT_RIM.x + (this.fTo === 'voy' || this.fTo === 'dj' || this.fTo === 'bass' ? cx : 0);
    this.shadowDirty = true;
  }

  /**
   * Machines montrees : les deux pendant un zoom et en vue d'ensemble ;
   * celle qu'on utilise seulement, une fois arrivee (l'orbite ne la fait
   * jamais passer derriere l'autre). Le sol suit (ombres de contact).
   */
  private setShown(f: Focus): void {
    const voy = this.voy;
    if (!voy) return;
    // Desktop, vue par defaut : la voisine reste, au bord (le bout qui depasse) ;
    // la vue tournee, elle se cache (elle passerait devant)
    // (jamais dans le plugin : la machine seule)
    const peek = !PLUGIN && !this.layoutMobile && !view.get();
    const dj = this.dj;
    const bs = this.bass;
    // Les voisines immediates seulement, dans l'ordre de la scene (state/focus.ts MACHINES :
    // MM-RYTM, MM-BASS, MM-ARP, MM-DECKS)
    const at = f === 'all' ? -1 : MACHINES.indexOf(f);
    const shown = (id: MachineId): boolean => f === 'all' || id === f || (peek && at >= 0 && Math.abs(MACHINES.indexOf(id) - at) === 1);
    const a = shown('mm808');
    const b = shown('voy');
    const c = !!dj && shown('dj');
    const d = !!bs && shown('bass');
    if (this.machine.root.visible === a && voy.root.visible === b && (!dj || dj.root.visible === c) && (!bs || bs.root.visible === d)) return;
    this.machine.root.visible = a;
    voy.root.visible = b;
    if (dj) dj.root.visible = c;
    if (bs) bs.root.visible = d;
    this.floor.setMachines(a, b, c, d);
    this.hit.invalidate();
    this.invalidate();
  }

  /** Les objets de la machine utilisee repondent ; vue d'ensemble ou zoom en cours : aucun. */
  private syncActive(): void {
    if (!this.voy) return;
    this.hit.setActive(focus.settled() ? focus.machine() : null);
  }

  /** Cadrage pose d'un coup sur la cible du store (construction, intro, mouvement reduit). */
  private snapFocus(): void {
    const f = focus.get();
    this.fFrom = this.fTo = f;
    this.focusK = 1;
    this.peekHover = 0;
    this.fr = this.frameOf(f);
    this.frFrom = { ...this.fr };
    this.frTo = { ...this.fr };
    this.tweens.cancel('frame.focus');
    this.setShown(f);
    focus.settle();
    this.syncActive();
    this.placeLights();
    this.updateCamera();
  }

  private syncFocus = (): void => {
    const f = focus.get();
    if (f === this.fTo) {
      this.syncActive();
      return;
    }
    // Pendant l'intro : la cible est posee, l'intro la cadre elle-meme
    if (this.introOn) {
      this.snapFocus();
      return;
    }
    this.frFrom = { ...this.fr };
    this.fFrom = this.fTo;
    this.fTo = f;
    this.frTo = this.frameOf(f);
    this.focusK = 0;
    this.nbFrom = { mm808: this.machine.root.position.x, voy: this.voy ? this.voy.root.position.x : VOY_X, bass: this.bass ? this.bass.root.position.x : bassX(), dj: this.dj ? this.dj.root.position.x : DJ_X };
    this.peekHover = 0;
    this.tweens.cancel('peek.hover');
    this.setShown('all');
    this.syncActive();
    // Une autre machine : la vue revient de face (la vue d'ensemble aussi)
    this.orbit.reset();
    const dur = motion.reduced() ? 0 : FOCUS_MS;
    this.tweens.run(
      'frame.focus',
      (v) => {
        this.focusK = v;
        const a = this.frFrom;
        const b = this.frTo;
        const out = this.fr;
        for (const k of FRAME_KEYS) out[k] = a[k] + (b[k] - a[k]) * v;
        this.placeLights();
        this.updateCamera();
      },
      0,
      1,
      dur,
      easeOutCubic,
      performance.now(),
      () => {
        this.focusK = 1;
        this.setShown(f);
        focus.settle();
        this.syncActive();
      }
    );
    this.invalidate();
  };

  /** Au telephone, le bloc du MM-DECKS change (un glisser) : le cadrage y glisse. */
  private syncDjUnit = (): void => {
    if (this.fTo !== 'dj' || !this.layoutMobile || this.disposed) return;
    this.frFrom = { ...this.fr };
    this.frTo = this.frameOf('dj');
    this.tweens.run(
      'frame.djunit',
      (v) => {
        const a = this.frFrom;
        const b = this.frTo;
        for (const k of FRAME_KEYS) this.fr[k] = a[k] + (b[k] - a[k]) * v;
        this.placeLights();
        this.updateCamera();
      },
      0,
      1,
      motion.reduced() ? 0 : DJ_UNIT_MS,
      easeInOutCubic,
      performance.now()
    );
    this.invalidate();
  };

  private dprCap(): number {
    const dpr = window.devicePixelRatio || 1;
    if (this.opts.mobile) return Math.min(dpr, DPR_MAX.mobile);
    return Math.min(Math.max(dpr, DPR_MIN_DESKTOP), DPR_MAX.desktop);
  }

  /** Taille du canvas ; rendu synchrone pour ne jamais montrer un tampon vide. */
  resize(w: number, h: number): void {
    if (this.disposed || w < 1 || h < 1) return;
    const dpr = this.dprCap();
    if (w === this.width && h === this.height && dpr === this.renderer.getPixelRatio()) return;
    this.width = w;
    this.height = h;
    this.renderer.setPixelRatio(dpr);
    this.renderer.setSize(w, h, false);
    this.stats.dpr = dpr;
    this.updateCamera();
    // v42 (le plugin MM-ARP) : la serigraphie suit la taille de la fenetre, une fois le geste fini
    if (PLUGIN_ARP && this.voy) {
      window.clearTimeout(this.silkTimer);
      this.silkTimer = window.setTimeout(() => {
        if (!this.disposed && this.voy?.fitSilk(this.faceDpu, this.renderer.capabilities.maxTextureSize)) this.repaint();
      }, 400);
    }
    this.dirty = true;
    this.render(performance.now());
    if (this.dirty) this.kick();
    // Rendu direct, hors boucle : les jumeaux se recalent ici si elle dort
    if (this.raf === 0) this.emitIdle();
  }

  /**
   * Emprise de la machine dans la vue courante (revue, calage des
   * constantes) : tous les sommets des maillages visibles, instances
   * comprises, sauf le sol ; projetes sur les axes droite et haut de la
   * camera (unites monde).
   */
  private fit(): StageFit {
    const cam = this.camera;
    cam.updateMatrixWorld();
    const e = cam.matrixWorld.elements;
    // Colonnes de la matrice monde de la camera : droite (x), haut (y)
    const rx = e[0];
    const ry = e[1];
    const rz = e[2];
    const ux = e[4];
    const uy = e[5];
    const uz = e[6];
    let x0 = Infinity;
    let x1 = -Infinity;
    let y0 = Infinity;
    let y1 = -Infinity;
    let radius = 0;
    const tx = this.orbit.target.x;
    const tz = this.orbit.target.z;
    const inst = new Matrix4();
    const lm = new Matrix4();
    this.scene.updateMatrixWorld(true);
    this.scene.traverseVisible((node) => {
      const m = node as Mesh;
      if (!m.isMesh || m === this.floor.mesh) return;
      const im = node as InstancedMesh;
      const n = im.isInstancedMesh ? im.count : 1;
      const pos = m.geometry.getAttribute('position');
      for (let k = 0; k < n; k += 1) {
        lm.copy(m.matrixWorld);
        if (im.isInstancedMesh) {
          im.getMatrixAt(k, inst);
          lm.multiply(inst);
        }
        for (let i = 0; i < pos.count; i += 1) {
          v3.fromBufferAttribute(pos, i).applyMatrix4(lm);
          const px = v3.x * rx + v3.y * ry + v3.z * rz;
          const py = v3.x * ux + v3.y * uy + v3.z * uz;
          if (px < x0) x0 = px;
          if (px > x1) x1 = px;
          if (py < y0) y0 = py;
          if (py > y1) y1 = py;
          const r = Math.hypot(v3.x - tx, v3.z - tz);
          if (r > radius) radius = r;
        }
      }
    });
    const cy = (y0 + y1) / 2;
    const r4 = (v: number): number => +v.toFixed(4);
    return { w: r4(x1 - x0), h: r4(y1 - y0), cy: r4(cy), targetY: r4(cy / uy), radius: r4(radius) };
  }

  /** Revue : boites projetees (px CSS de la fenetre) de l'empreinte et des maillages. */
  measure(): StageMeasure {
    this.scene.updateMatrixWorld(true);
    this.camera.updateMatrixWorld();
    const rect = this.canvas.getBoundingClientRect();
    const vw = window.innerWidth;
    const toBox = (x0: number, x1: number, y0: number, y1: number) => ({
      x: +x0.toFixed(1),
      y: +y0.toFixed(1),
      w: +(x1 - x0).toFixed(1),
      h: +(y1 - y0).toFixed(1),
      ratio: +((x1 - x0) / vw).toFixed(4),
    });
    const acc = { x0: Infinity, x1: -Infinity, y0: Infinity, y1: -Infinity };
    const reset = () => {
      acc.x0 = Infinity;
      acc.x1 = -Infinity;
      acc.y0 = Infinity;
      acc.y1 = -Infinity;
    };
    const add = (p: Vector3) => {
      p.project(this.camera);
      const x = rect.left + ((p.x + 1) / 2) * rect.width;
      const y = rect.top + ((1 - p.y) / 2) * rect.height;
      if (x < acc.x0) acc.x0 = x;
      if (x > acc.x1) acc.x1 = x;
      if (y < acc.y0) acc.y0 = y;
      if (y > acc.y1) acc.y1 = y;
    };
    const meshBox = (m: Mesh) => {
      reset();
      const pos = m.geometry.getAttribute('position');
      for (let i = 0; i < pos.count; i += 1) add(v3.fromBufferAttribute(pos, i).applyMatrix4(m.matrixWorld));
      return toBox(acc.x0, acc.x1, acc.y0, acc.y1);
    };
    const plateau = meshBox(this.machine.panel);
    const socle = meshBox(this.machine.chassis);
    const machine = toBox(
      Math.min(plateau.x, socle.x),
      Math.max(plateau.x + plateau.w, socle.x + socle.w),
      Math.min(plateau.y, socle.y),
      Math.max(plateau.y + plateau.h, socle.y + socle.h)
    );
    // Empreinte 14 x 9 a coins vifs, au sol (celle qui definit PLATEAU_W)
    reset();
    const hx = BODY.w / 2;
    const hz = BODY.d / 2;
    for (const [x, z] of [
      [-hx, -hz],
      [hx, -hz],
      [hx, hz],
      [-hx, hz],
    ]) {
      add(v3.set(x, 0, z).applyMatrix4(this.machine.root.matrixWorld));
    }
    const footprint = toBox(acc.x0, acc.x1, acc.y0, acc.y1);
    // Espace lumiere : tous les sommets des maillages visibles qui projettent
    // une ombre (instances comprises), contre la camera d'ombre de la cle
    const sc = this.key.shadow.camera;
    sc.updateMatrixWorld(true);
    const lm = new Matrix4();
    const inst = new Matrix4();
    const sh = { x: 0, y: 0, near: Infinity, far: -Infinity };
    this.scene.traverseVisible((node) => {
      const m = node as Mesh;
      if (!m.isMesh || !m.castShadow) return;
      const im = node as InstancedMesh;
      const n = im.isInstancedMesh ? im.count : 1;
      const pos = m.geometry.getAttribute('position');
      for (let k = 0; k < n; k += 1) {
        lm.multiplyMatrices(sc.matrixWorldInverse, m.matrixWorld);
        if (im.isInstancedMesh) {
          im.getMatrixAt(k, inst);
          lm.multiply(inst);
        }
        for (let i = 0; i < pos.count; i += 1) {
          v3.fromBufferAttribute(pos, i).applyMatrix4(lm);
          sh.x = Math.max(sh.x, Math.abs(v3.x));
          sh.y = Math.max(sh.y, Math.abs(v3.y));
          sh.near = Math.min(sh.near, -v3.z);
          sh.far = Math.max(sh.far, -v3.z);
        }
      }
    });
    const DEGR = 180 / Math.PI;
    return {
      viewport: { w: vw, h: window.innerHeight },
      canvas: { x: rect.left, y: rect.top, w: rect.width, h: rect.height },
      pxPerUnit: +this.ppu.toFixed(3),
      frustum: { hw: +this.hw.toFixed(4), hh: +(this.hw * (this.height / this.width)).toFixed(4) },
      orbit: {
        azDeg: +(this.orbit.azimuth * DEGR).toFixed(3),
        elDeg: +(this.orbit.elevation * DEGR).toFixed(3),
        zoom: +this.orbit.zoom.toFixed(4),
      },
      framing: {
        section: +this.secT.toFixed(4),
        ox: +this.ox.toFixed(4),
        explode: +this.explode.p.frame.toFixed(4),
        targetY: +this.orbit.target.y.toFixed(4),
      },
      footprint,
      plateau,
      socle,
      machine,
      fit: this.fit(),
      shadow: { x: +sh.x.toFixed(3), y: +sh.y.toFixed(3), near: +sh.near.toFixed(3), far: +sh.far.toFixed(3), extent: LIGHT_KEY.extent },
      explode: this.explode.info(),
    };
  }

  /* ---------------- demarrage ---------------- */

  /**
   * Le premier rendu attend les polices (au plus 1.5 s) : la serigraphie
   * n'est pas redessinee sous les yeux. Au-dela, on rend avec la police de
   * repli et la serigraphie se redessine a leur arrivee.
   */
  private gate(): void {
    if (fontsReady()) {
      this.start();
      return;
    }
    this.timers.push(window.setTimeout(() => this.start(), FIRST_FRAME_WAIT_MS));
    // 2026-10-22 (audit SB-01) : onFonts, une seconde fois si les polices arrivent apres le delai de 3 s (la serigraphie
    // restait sinon en police de repli) ; les ecrans des machines s'abonnent de leur cote (Screen.listen, rigs)
    this.unsubFonts = onFonts(() => {
      if (this.disposed) return;
      this.silk.draw();
      this.bezelDecal?.draw();
      this.keyAtlas.draw();
      this.backPlate.draw();
      this.pcb.redraw();
      this.rytmTweaks.draw();
      this.start();
      this.invalidate();
    });
  }

  private start(): void {
    if (this.started || this.disposed) return;
    this.started = true;
    for (const t of this.timers) window.clearTimeout(t);
    this.timers.length = 0;
    try {
      // Programmes compiles avant la premiere frame : pas d'a-coup a l'arrivee
      this.renderer.compile(this.scene, this.camera);
    } catch (e) {
      this.opts.onError('compile', msg(e));
    }
    // Sans intro : le travail d'avance tout de suite (avec, a sa fin : finishIntro)
    if (!this.introOn) this.warmIdle();
    this.invalidate();
  }

  /**
   * En temps libre, apres l'intro (2026-10-05, Mika : "des que je fais un
   * petit truc le son se coupe") : au desktop, les PCB du MM-RYTM et du
   * MM-ARP se preparent d'avance et leurs grandes textures partent au GPU ;
   * le premier OPEN ne gele plus la page (plusieurs secondes sur certaines
   * machines). Au telephone, rien d'avance (la memoire) : la preparation
   * reserve la musique (Pcb.prepare), elle ne se coupe pas.
   */
  private warmIdle(): void {
    if (this.warmed || this.opts.mobile) return;
    this.warmed = true;
    const ric = (window as Window & { requestIdleCallback?: (cb: () => void, o?: { timeout: number }) => number }).requestIdleCallback;
    const later = (fn: () => void, ms: number): void => {
      this.timers.push(
        window.setTimeout(() => {
          if (this.disposed) return;
          if (ric) ric(() => !this.disposed && fn(), { timeout: 4000 });
          else fn();
        }, ms)
      );
    };
    const upload = (pcb: Pcb): void => {
      reserve(1.2);
      for (const t of pcb.bigTextures()) this.renderer.initTexture(t);
    };
    later(() => {
      this.pcb.prepare();
      later(() => upload(this.pcb), 300);
    }, 1500);
    later(() => {
      const v = this.voy;
      if (!v) return;
      v.pcb.prepare();
      later(() => upload(v.pcb), 300);
    }, 2600);
  }

  /* ---------------- intro (spec 7.4) ---------------- */

  /**
   * Animateur de l'intro (2026-10-01) : la machine eclatee s'assemble en
   * 3 s (Explode.assemble, le cadrage la suit), puis les LED des pas font
   * leur test (aller et retour en 400 ms). Le temps part de la premiere
   * frame rendue ; depuis le 2026-10-05 (Mika : "a l'intro l'image flick
   * un peu"), chaque image l'avance de INTRO.maxStepMs au plus : une image
   * lente (les shaders qui se compilent) ralentit l'intro au lieu de la
   * faire sauter. Seule la machine choisie s'assemble.
   */
  private stepIntro = (now: number): boolean => {
    if (!this.introOn) return false;
    // L'arrivee du site : sa camera est menee de dehors, rien ne s'anime ici
    if (this.arrivalOn) return false;
    this.introClock += this.introLast < 0 ? 0 : Math.min(INTRO.maxStepMs, Math.max(0, now - this.introLast));
    this.introLast = now;
    const t = this.introClock;
    if (t >= INTRO.ms) {
      this.finishIntro();
      return true;
    }
    if (this.introPick === 'mm808') this.explode.assemble(t);
    else if (this.introPick === 'voy') this.voy?.assemble(t);
    this.introCamera(t);
    this.updateCamera();
    this.syncCasters();
    if (this.introPick === 'mm808') {
      const u = (t - INTRO.ledFromMs) / INTRO.ledMs;
      const n = STEP_LEDS;
      // 0 -> 15 puis 15 -> 0 : une LED a la fois
      const led = u < 0 || u >= 1 ? -1 : u < 0.5 ? Math.floor(u * 2 * n) : n - 1 - Math.floor((u - 0.5) * 2 * n);
      this.seq.setIntroLed(led);
    }
    return true;
  };

  /**
   * Pendant l'intro, la camera arrive en 3D (2026-10-05) : elle descend de
   * INTRO.elFromDeg (les couches eclatees se voient) a ORBIT.elDeg, revient
   * de INTRO.azFromDeg (d'un cote ou de l'autre) a l'azimut par defaut et
   * s'approche de INTRO.zoomFrom a 1, le tout en douceur sur la duree de
   * l'intro. Posee directement (pas de commit de l'orbite) : la vue n'est
   * pas "deplacee", RESET VIEW reste cache.
   */
  private introCamera(t: number): void {
    const u = easeInOutCubic(Math.min(1, Math.max(0, t / INTRO.ms)));
    const deg = Math.PI / 180;
    const el = INTRO.elFromDeg + (ORBIT.elDeg - INTRO.elFromDeg) * u;
    const az = (ORBIT.azDeg + this.introSign * INTRO.azFromDeg * (1 - u)) * deg;
    this.orbit.elevation = el * deg;
    this.orbit.azimuth = ((az % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI);
    this.orbit.zoom = ORBIT.zoom * Math.exp(Math.log(INTRO.zoomFrom) * (1 - u));
    this.orbit.apply();
  }

  /**
   * La camera de l'arrivee du site (2026-11-11, Mika : "RYTM qui arrive de super zoome a directement la fenetre") : u de 0
   * (tres pres : ARRIVAL_CAM.zoomFrom fois le cadrage, basse et tournee, la face en gros plan) a 1 (la vue par defaut).
   * Le zoom s'interpole en log (un recul regulier a l'oeil) ; l'appelant adoucit u. Posee directement, comme introCamera.
   */
  arrivalCamera(u: number): void {
    if (!this.arrivalOn || this.disposed) return;
    const k = Math.min(1, Math.max(0, u));
    const deg = Math.PI / 180;
    const A = ARRIVAL_CAM;
    // L'angle rejoint la vue par defaut un peu avant le zoom (angleEnd) : la fin du recul se fait de face, sans roulis
    const ka = Math.min(1, k / A.angleEnd);
    const sa = ka * ka * (3 - 2 * ka);
    const az = (ORBIT.azDeg + A.azFromDeg * (1 - sa)) * deg;
    this.orbit.elevation = (A.elFromDeg + (ORBIT.elDeg - A.elFromDeg) * sa) * deg;
    this.orbit.azimuth = ((az % (2 * Math.PI)) + 2 * Math.PI) % (2 * Math.PI);
    this.orbit.zoom = ORBIT.zoom * Math.exp(Math.log(A.zoomFrom) * (1 - k));
    this.orbit.apply();
    this.updateCamera();
    this.syncCasters();
    this.shadowDirty = true;
    this.invalidate();
  }

  /** La fin de l'arrivee du site : la vue par defaut, l'intro finie (tout ce qui l'attendait part). */
  finishArrival(): void {
    if (!this.arrivalOn) return;
    this.arrivalOn = false;
    this.finishIntro();
    this.invalidate();
  }

  /** Fin de l'intro, tout de suite (premier geste, fin du temps, reduced motion, demontage). */
  finishIntro(): void {
    if (!this.introOn) return;
    // L'arrivee du site (2026-11-11) : un premier geste (un clic, un doigt, une touche) ne la finit pas, elle seule rend
    // la camera (finishArrival)
    if (this.arrivalOn) return;
    this.introOn = false;
    // Assemblee d'un coup (premier geste, fin du temps, demontage), a la vue par defaut
    this.explode.snap(explodeState.get() === 'open');
    this.orbit.elevation = (ORBIT.elDeg * Math.PI) / 180;
    this.orbit.azimuth = (ORBIT.azDeg * Math.PI) / 180;
    this.orbit.zoom = ORBIT.zoom;
    this.orbit.apply();
    this.updateCamera();
    this.syncCasters();
    this.seq.setIntroLed(-1);
    intro.set('done');
    if (this.voy) {
      this.voy.finishIntro();
      this.updateCamera();
      // Au telephone, une machine a la fois (l'intro en montre deja une, celle de ?m= ou au hasard)
      if (this.layoutMobile && focus.get() === 'all') focus.set('mm808');
      // La machine sans capot de la visite d'avant (2026-10-18) : on la rejoint maintenant
      if (this.introLand) {
        const land = this.introLand;
        this.introLand = null;
        if (MACHINES.includes(land)) focus.set(land);
      }
    }
    // Le MM-DECKS arrive pendant l'intro se pose maintenant
    const dj = this.pendingDj;
    const bs = this.pendingBass;
    this.pendingDj = null;
    this.pendingBass = null;
    if (dj) this.attachDj(dj);
    if (bs) this.attachBass(bs);
    this.warmIdle();
    this.invalidate();
  }

  /* ---------------- boucle ---------------- */

  private kick(): void {
    if (this.raf !== 0 || this.disposed || this.paused || this.contextLost || !this.started) return;
    this.raf = requestAnimationFrame(this.frame);
    this.stats.loopActive = true;
  }

  /**
   * Plafond de cadence (2026-10-01) : une frame toutes les capMs au plus,
   * pendant que la visionneuse du press kit couvre la machine ; 0 : chaque
   * rAF.
   */
  private capMs = 0;
  private lastFrameAt = -Infinity;

  setFrameCap(ms: number): void {
    this.capMs = Math.max(0, ms);
  }

  /** v31 : le plugin attend la prochaine image sous un minuteur (raf -1), plus de rAF a vide a la cadence de l'ecran */
  private capTimer = 0;
  /** v33 (maquette, Mika : "des knobs qui tournent bien") : jusqu'a quand le plugin rend a 60 images/s (un potard tourne,
   *  une automation, la bascule du capot) ; au repos, le plafond de 30 */
  private hotUntil = -1;
  private capNow(now: number): number {
    return PLUGIN_ARP && now < this.hotUntil ? 16 : Math.max(this.capMs, FRAME_MIN_MS);
  }

  /** La boucle continue : tout de suite (le site), ou au plafond suivant sous un minuteur (le plugin, 30 images/s). */
  private kickNext(): void {
    if (!PLUGIN_ARP) {
      this.kick();
      return;
    }
    if (this.raf !== 0 || this.disposed || this.paused || this.contextLost || !this.started) return;
    const wait = this.capNow(performance.now()) - (performance.now() - this.lastFrameAt) - 4;
    if (wait <= 1) {
      this.kick();
      return;
    }
    this.raf = -1;
    this.capTimer = window.setTimeout(() => {
      this.capTimer = 0;
      if (this.raf !== -1) return;
      this.raf = 0;
      this.kick();
    }, wait);
  }

  private frame = (now: number): void => {
    this.raf = 0;
    if (this.disposed) return;
    // (le plugin : l'horloge reelle, l'heure du rAF est celle du debut de l'image d'avant quand le minuteur l'a demande ;
    // 6 ms de tolerance, le minuteur part 4 ms avant)
    const clock = PLUGIN_ARP ? performance.now() : now;
    if (clock - this.lastFrameAt < this.capNow(clock) - (PLUGIN_ARP ? 6 : 0)) {
      if (PLUGIN_ARP) {
        this.kickNext();
        return;
      }
      this.raf = requestAnimationFrame(this.frame);
      return;
    }
    this.lastFrameAt = clock;
    this.stats.rafs += 1;
    // Reveil apres un repos : un pas de 16.7 ms, pas l'ecart depuis la derniere frame
    const dt = this.last < 0 ? 16.667 : Math.min(50, now - this.last);
    this.last = now;
    let moved = false;
    let painted = false;
    let poll = false;
    let viewMoved = false;
    try {
      // L'orbite d'abord : les animateurs (cadrage de l'eclate) partent de la vue de la frame
      viewMoved = this.orbit.update(now, dt);
      const list = this.animators;
      for (let i = 0; i < list.length; i += 1) {
        const r = list[i](now, dt);
        if (r === true) moved = true;
        else if (r === 'paint') painted = true;
        else if (r === 'poll') poll = true;
      }
      // Un objet qui projette une ombre a bouge : la carte d'ombre aussi ;
      // la vue seule, ou des couleurs seules, non
      if (moved) {
        this.dirty = true;
        this.shadowDirty = true;
      }
      if (PLUGIN_ARP && (moved || viewMoved)) this.hotUntil = performance.now() + HOT_MS;
      if (viewMoved || painted) this.dirty = true;
      if (this.dirty) this.render(now);
    } catch (e) {
      this.stats.loopActive = false;
      this.opts.onError('frame', msg(e));
      return;
    }
    if (viewMoved || moved || painted || poll) {
      this.kickNext();
    } else {
      this.last = -1;
      this.stats.loopActive = false;
      this.emitIdle();
    }
  };

  private breatheAt = -Infinity;

  /**
   * OPEN respire (OPEN_BREATHE) : une image toutes les frameMs ('paint',
   * sans passe d'ombre), 'poll' entre deux. Machine ouverte, mouvement
   * reduit ou palier mobile : la lumiere pleine, et plus rien a faire.
   */
  private stepBreathe = (now: number): 'paint' | 'poll' | false => {
    const v = this.voy;
    // OPEN respire : le pad au telephone, la touche de la face V.4.0 au desktop (2026-10-27)
    const p808 = this.pads ?? this.faceKeys;
    const on808 = !!p808 && p808.breathing && this.machine.root.visible;
    const onVoy = !!v && v.breathing && v.root.visible;
    if (this.opts.mobile || motion.reduced() || (!on808 && !onVoy)) {
      const a = p808 ? p808.stopBreath() : false;
      const b = v ? v.stopBreath() : false;
      return a || b ? 'paint' : false;
    }
    if (now - this.breatheAt < OPEN_BREATHE.frameMs) return 'poll';
    this.breatheAt = now;
    let changed = on808 && !!p808 && p808.breathe(now);
    if (onVoy && v.breathe(now)) changed = true;
    return changed ? 'paint' : 'poll';
  };

  /** La boucle s'arrete : les jumeaux se recalent une fois (hors de la boucle de rendu). */
  private emitIdle(): void {
    const list = this.idleListeners;
    for (let i = 0; i < list.length; i += 1) {
      try {
        list[i]();
      } catch (e) {
        this.opts.onError('view', msg(e));
      }
    }
  }

  /**
   * Les controles de cadence et de charge (2026-10-27, la phase 2, ?debug=1 seulement) : la boucle tourne, ses animateurs,
   * les anneaux, les temoins et l'ecran se peignent et chaque image se compte, sans l'appel de dessin WebGL lui-meme
   * (sous swiftshader, le rendu logiciel des tests, une image coute 0.6 s du fil principal ; sur une vraie carte, quelques ms).
   */
  private skipDraw = false;
  setSkipDraw(on: boolean): void {
    if (!FLAGS.debug) throw new Error('setSkipDraw: ?debug=1 only');
    this.skipDraw = on;
  }

  private render(now: number): void {
    if (!this.started || this.paused || this.contextLost || this.disposed) return;
    // Passe d'ombre seulement si une ombre a pu changer (autoUpdate coupe)
    const shadow = this.shadowDirty;
    this.renderer.shadowMap.needsUpdate = shadow;
    this.shadowDirty = false;
    const t0 = performance.now();
    if (!this.skipDraw) this.renderer.render(this.scene, this.camera);
    this.stats.renderMs += performance.now() - t0;
    this.dirty = false;
    const r = this.renderer.info.render;
    const s = this.stats;
    s.frames += 1;
    s.lastRenderAt = now;
    s.drawCalls = r.calls;
    s.triangles = r.triangles;
    if (r.calls > s.maxDrawCalls) s.maxDrawCalls = r.calls;
    if (r.triangles > s.maxTriangles) s.maxTriangles = r.triangles;
    if (shadow) s.shadowUpdates += 1;
    // 2026-10-21 (audit SEO F1, state/boot.ts) : la premiere image est dessinee, elle sera a l'ecran a la prochaine
    // image du navigateur : la coquille du HTML s'efface, ce qui attendait le demarrage part
    if (s.frames === 1) requestAnimationFrame(() => boot.mark());
    // Meme passe que le rendu : les jumeaux et la trace suivent la vue
    // (orbite, cadrage, taille) ; une erreur chez un ecouteur ne coupe
    // jamais le WebGL. Boucle indexee : aucun iterateur
    const list = this.viewListeners;
    for (let i = 0; i < list.length; i += 1) {
      try {
        list[i]();
      } catch (e) {
        this.opts.onError('view', msg(e));
      }
    }
  }

  /**
   * Vignette d'une machine (2026-10-03, le volet des machines) : elle seule,
   * de trois quarts, sans le sol, rendue dans un coin du canevas puis copiee
   * (meme tache : l'ecran n'en montre rien), et la vue normale rendue
   * aussitot par-dessus. dataURL PNG, null sans le MM-VOYAGER.
   */
  thumbnail(m: MachineId, w = 220, h = 138): string | null {
    const voy = this.voy;
    if (!voy || this.disposed || this.contextLost || !this.started) return null;
    const dj = this.dj;
    const bs = this.bass;
    if (m === 'dj' && !dj) return null;
    if (m === 'bass' && !bs) return null;
    const a = this.machine.root.visible;
    const b = voy.root.visible;
    const c = dj ? dj.root.visible : false;
    const dv = bs ? bs.root.visible : false;
    const fl = this.floor.mesh.visible;
    this.machine.root.visible = m === 'mm808';
    voy.root.visible = m === 'voy';
    if (dj) dj.root.visible = m === 'dj';
    if (bs) bs.root.visible = m === 'bass';
    this.floor.mesh.visible = false;
    const cam = new PerspectiveCamera(24, w / h, 0.1, 200);
    const cx = m === 'voy' ? VOY_X : m === 'dj' && dj ? dj.root.position.x : m === 'bass' && bs ? bs.root.position.x : 0;
    const ty = m === 'voy' ? VOY_FRAME.targetY : m === 'dj' ? DJ_FRAME.targetY : m === 'bass' ? BASS_FRAME.targetY : ORBIT.targetY;
    // La table ou le deck seul du telephone tenu droit est plus profond que large : son rayon, comme le MM-BASS
    const djR = (DJ_DECK_ONLY || DJ_MIXER_ONLY) ? Math.hypot(DJ_W, DJ_UNIT.d) / 2 : (DJ_W / 2) * 0.82;
    const R = m === 'voy' ? Math.hypot(VOY_BODY.w, VOY_BODY.d) / 2 : m === 'dj' ? djR : m === 'bass' ? Math.hypot(BASS_W, BASS_D) / 2 : Math.hypot(BODY.w, BODY.d) / 2;
    const az = (26 * Math.PI) / 180;
    const el = (30 * Math.PI) / 180;
    const D = (R / Math.sin((24 * Math.PI) / 360)) * 0.62;
    cam.position.set(cx + D * Math.cos(el) * Math.sin(az), ty + D * Math.sin(el), D * Math.cos(el) * Math.cos(az));
    cam.lookAt(cx, ty, 0);
    const r = this.renderer;
    let url: string | null = null;
    try {
      r.setScissorTest(true);
      r.setScissor(0, 0, w, h);
      r.setViewport(0, 0, w, h);
      r.clear();
      r.shadowMap.needsUpdate = false;
      r.render(this.scene, cam);
      const dpr = r.getPixelRatio();
      const c = document.createElement('canvas');
      c.width = Math.round(w * dpr);
      c.height = Math.round(h * dpr);
      const x = c.getContext('2d');
      if (x) {
        x.drawImage(this.canvas, 0, this.canvas.height - c.height, c.width, c.height, 0, 0, c.width, c.height);
        url = c.toDataURL('image/png');
      }
    } finally {
      r.setScissorTest(false);
      r.setViewport(0, 0, this.width, this.height);
      this.machine.root.visible = a;
      voy.root.visible = b;
      if (dj) dj.root.visible = c;
      if (bs) bs.root.visible = dv;
      this.floor.mesh.visible = fl;
      // La vue normale, tout de suite : le coin rendu ne s'affiche jamais
      this.dirty = true;
      this.render(performance.now());
    }
    return url;
  }

  /** Appele dans chaque frame rendue, juste apres le rendu ; renvoie la fonction de retrait. */
  onView(fn: () => void): () => void {
    this.viewListeners.push(fn);
    return () => {
      const i = this.viewListeners.indexOf(fn);
      if (i >= 0) this.viewListeners.splice(i, 1);
    };
  }

  /**
   * Appele quand la boucle s'arrete (plus rien ne bouge) et apres un
   * redimensionnement rendu hors boucle ; renvoie la fonction de retrait.
   */
  onIdle(fn: () => void): () => void {
    this.idleListeners.push(fn);
    return () => {
      const i = this.idleListeners.indexOf(fn);
      if (i >= 0) this.idleListeners.splice(i, 1);
    };
  }

  /**
   * Un point du panneau (repere local) en px CSS du canvas ; `out` evite
   * une allocation.
   */
  projectPlateau(x: number, y: number, z: number, out: { x: number; y: number } = { x: 0, y: 0 }): { x: number; y: number } {
    return this.hit.project(this.machine.plateau, x, y, z, out);
  }

  /** La section s a-t-elle une ancre de trace (pad de page, puce LIVE ou STUDIO) ? */
  hasAnchor(s: SectionId | null): boolean {
    return s !== null && this.anchorsNow().has(s);
  }

  /** Les ancres de la machine utilisee (le MM-VOYAGER quand on l'utilise, la 808 sinon). */
  private anchorsNow(): Map<SectionId, HotspotDef> {
    return this.voy && this.fTo === 'voy' ? this.voy.anchors : this.anchors;
  }

  /**
   * Ancre de la trace de la section s (spec 20.2.7) : le centre du dessus
   * de l'objet qui l'a ouverte, en px CSS du canvas, et sa visibilite (dans
   * le canvas a 8 px pres, calque visible, pas cachee par la machine : rayon
   * vers la camera contre les volumes de la machine). Appele a chaque frame
   * rendue tant qu'un panneau est ouvert : aucune allocation.
   */
  projectAnchor(s: SectionId, out: AnchorPoint): AnchorPoint {
    const d = this.anchorsNow().get(s);
    if (!d) {
      out.visible = false;
      return out;
    }
    this.hit.project(d.layer, d.x, d.y1, d.z, out);
    const m = TRACE.edgeMargin;
    out.visible =
      out.x >= m && out.x <= this.width - m && out.y >= m && out.y <= this.height - m && this.hit.visible(d.layer, d.x, d.y1, d.z, d.id);
    return out;
  }

  /** Bord droit projete de la machine (px CSS du canvas) : les coins de ses volumes visibles. */
  machineRightEdge(): number {
    return this.hit.rightEdge();
  }

  /* ---------------- evenements ---------------- */

  /**
   * Densite de pixels : une requete (resolution: N dppx) par valeur, reposee
   * a chaque changement (fenetre passee d'un ecran 1x a un ecran 2x).
   */
  private watchDpr(): void {
    this.dprMql?.removeEventListener('change', this.onDpr);
    this.dprMql = window.matchMedia(`(resolution: ${window.devicePixelRatio || 1}dppx)`);
    this.dprMql.addEventListener('change', this.onDpr);
  }

  private onDpr = (): void => {
    if (this.disposed) return;
    this.watchDpr();
    // resize() compare aussi le DPR plafonne : rien a faire s'il est inchange
    this.resize(this.opts.host.clientWidth, this.opts.host.clientHeight);
  };

  private onResize = (): void => {
    if (this.resizeRaf !== 0) return;
    // Une rafale de notifications = un seul redimensionnement par frame
    this.resizeRaf = requestAnimationFrame(() => {
      this.resizeRaf = 0;
      this.resize(this.opts.host.clientWidth, this.opts.host.clientHeight);
    });
  };

  private onLayout = (): void => {
    const m = this.layoutMql.matches;
    if (m === this.layoutMobile) return;
    this.layoutMobile = m;
    // Le cadrage de section n'existe que sur desktop : coupe franche au changement
    this.retargetFraming(true);
    if (this.voy) {
      // Au telephone pas de vue d'ensemble (sauf l'intro)
      if (m && focus.get() === 'all' && !this.introOn) focus.set('mm808');
      this.snapFocus();
    } else {
      this.fr = this.frameOf('mm808');
    }
    this.updateCamera();
    this.syncSteps();
    this.invalidate();
  };

  /** Le pointeur change de nature (tactile, souris) : les rectangles cibles des jumeaux aussi. */
  private onCoarse = (): void => {
    this.hit.invalidate();
    this.repaint();
  };

  /**
   * Survol au pointeur fin (HitLayer) : la LED du pas survole passe en
   * ledHover ; un pad de page (ou OPEN) s'eclaire un peu plus ; une puce du
   * PCB se souleve (LABEL, qui sort du site, passe aussi au jaune avec son
   * chevron) ; le quitter les repose.
   */
  setHover(id: string | null): void {
    const i = id !== null && id.startsWith('step-') ? Number(id.slice(5)) - 1 : -1;
    let changed = this.seq.setHover(i);
    // Le MM-VOYAGER : ses ids commencent par v (vpad, vbtn, vchip, vk)
    if (this.voy && this.voy.setHover(id !== null && id.startsWith('v') ? id : null)) changed = true;
    if (this.dj && this.dj.setHover(id !== null && id.startsWith('dj-') ? id : null)) changed = true;
    if (this.bass && this.bass.setHover(id !== null && id.startsWith('bass-') ? id : null)) changed = true;
    // INFOS du MM-RYTM (R4, 2026-10-08) : la carte de la commande survolee (le store ne garde que les siennes)
    rytmInfos.hover(id);
    // Un bloc de l'ecran sous la souris (2026-10-09, l'ecran est l'editeur) : son cadre de survol ; au desktop depuis le
    // 2026-10-27 un potard de la face survole cerne aussi le bloc qu'il tourne (le miroir)
    const pencHover = FACE_FOLLOWS_PAGE && id !== null && id.startsWith('penc-') ? Number(id.slice(5)) : -1;
    rytmPage.hover(id !== null && id.startsWith('lcd-blk-') ? Number(id.slice(8)) : pencHover >= 0 ? (knobBlock(pencHover) ?? -1) : -1);
    // MASTER ou TEMPO dans l'ecran (2026-10-19) : le leur
    screenDials.hover(screenDialOf(id));
    // Une ligne du navigateur des sons sous la souris (2026-10-18) : son rang a l'ecran (elle reste sous la souris quand la
    // liste defile), un fond a peine plus clair
    const sbRow = id !== null ? /^lcd-sb-(?:row|del)-([0-9]+)$/.exec(id) : null;
    lcdSamples.hover(sbRow ? Number(sbRow[1]) : -1);
    const pad = id !== null && id.startsWith('pad-') ? (id.slice(4) as PadId) : null;
    if (this.pads?.setHover(pad)) changed = true;
    // La face V.4.0 (2026-10-27) : EDIT, OPEN et TRK (la phase 2) s'eclairent un rien ; les scenes et le crossfader restent eteints
    if (this.faceKeys?.setHover(id)) changed = true;
    // Les encodeurs, les touches de page et le transport (2026-10-22, audit : ils ne changeaient que de curseur)
    // Au desktop (2026-10-27) : un bloc de l'ecran survole eclaire les potards qui le tournent (le sien et ceux qu'il couvre)
    const blkHover = FACE_FOLLOWS_PAGE && id !== null && id.startsWith('lcd-blk-') ? Number(id.slice(8)) : -1;
    const knobsLit = blkHover >= 0 ? faceKnobs.get().filter((v) => v.block === blkHover).map((v) => v.k) : id !== null && id.startsWith('penc-') ? Number(id.slice(5)) : -1;
    if (this.encoders.setHover(knobsLit)) changed = true;
    // La face DT2 (V.6.0) : MAIN VOLUME et LEVEL/DATA (leurs zones mvol, data)
    if (this.sideKnobs?.setHover(id)) changed = true;
    if (this.pageKeys?.setHover(id !== null && id.startsWith('pkey-') ? id.slice(5) : null)) changed = true;
    if (this.seq.setButtonHover(id)) changed = true;
    // Puce du PCB (vue ouverte)
    this.hoverChip = id !== null && id.startsWith('chip-') ? (id.slice(5) as ChipId) : null;
    if (this.syncChipHot()) changed = true;
    if (changed) this.repaint();
  }

  /**
   * Focus clavier (focus-visible) sur le jumeau d'une puce, ou null : la
   * puce reagit comme au survol (spec 20.5). Ignore tant que les puces ne
   * repondent pas.
   */
  setChipFocus(id: ChipId | null): void {
    const next = this.chipsOn ? id : null;
    if (next === this.focusChip) return;
    this.focusChip = next;
    if (this.syncChipHot()) this.repaint();
  }

  /** Soulevement (et LABEL allumee) des puces survolees ou au focus ; true si l'une a change. */
  private syncChipHot(): boolean {
    let changed = false;
    for (const c of BOARD_CHIPS) {
      const hot = c.id === this.hoverChip || c.id === this.focusChip;
      if (hot === this.hotChips.has(c.id)) continue;
      if (hot) this.hotChips.add(c.id);
      else this.hotChips.delete(c.id);
      this.liftChip(c.id, hot);
      this.pcb.setLit(c.id, hot);
      changed = true;
    }
    return changed;
  }

  /** Les puces ne projettent pas d'ombre : leur soulevement ne refait pas la carte. */
  private liftChip(id: ChipId, on: boolean): void {
    this.paintTweens.run(
      `chip.rise.${id}`,
      (v) => this.pcb.setRise(id, v),
      this.pcb.riseOf(id),
      on ? CHIP.rise : 0,
      motion.reduced() ? 0 : CHIP.riseMs,
      easeOutCubic,
      performance.now()
    );
  }

  /** Animateur de la vue eclatee : les couches, puis le cadrage qui les suit. */
  private stepExplode = (now: number): boolean => {
    if (!this.explode.update(now)) return false;
    this.updateCamera();
    this.syncChips();
    this.syncCasters();
    return true;
  };

  /**
   * Palier mobile : le panneau ne projette son ombre que leve (revue de la
   * revision 2). Ferme, celle du chassis la couvre (un draw call de moins) ;
   * leve, sans elle les pads qu'il porte jetaient six carres flottants sur
   * le sol derriere la machine. true si le drapeau a change (la carte
   * d'ombre est a refaire : l'appelant invalide).
   */
  private syncCasters(): boolean {
    if (!this.opts.mobile) return false;
    const on = this.explode.p.plateau > 0;
    const panel = this.machine.panel;
    if (panel.castShadow === on) return false;
    panel.castShadow = on;
    return true;
  }

  /**
   * Les puces repondent au pointeur vue ouverte, et pendant l'ouverture des
   * que le panneau les a decouvertes (EXPLODE.chipsFrom) ; jamais pendant
   * la fermeture. true si un drapeau a change.
   */
  private syncChips(): boolean {
    const s = explodeState.get();
    const live = s === 'open' || (s === 'opening' && this.explode.p.plateau >= EXPLODE.chipsFrom);
    this.chipsOn = live;
    let changed = false;
    for (const d of [...this.chipDefs, ...this.tweakDefs]) {
      if (d.enabled === live) continue;
      d.enabled = live;
      changed = true;
    }
    // Le capot leve sort du cadre ouvert (2026-10-08) : ses commandes ne repondent plus tant que la carte repond
    const lid = this.machine.plateau.userData;
    if (lid.noPick !== live) {
      lid.noPick = live;
      changed = true;
    }
    if (!live) {
      // La vue se referme : plus de survol ni de focus sur les puces
      this.hoverChip = null;
      this.focusChip = null;
      if (this.syncChipHot()) changed = true;
    }
    if (changed) this.hit.invalidate();
    return changed;
  }

  /**
   * OPEN et CLOSE d'une machine qu'on regarde (2026-10-05, Mika : "quand on
   * OPEN une machine j'aimerais que ca puisse zoom vers le contenu de
   * l'interieur ; quand on ferme on revient dans la vue reset view") : la vue
   * repart de la vue par defaut (500 ms) ; ouverte, le cadrage (updateCamera)
   * rejoint l'interieur de la machine, fermee il revient a la machine. Pas
   * pendant l'intro, qui conduit sa propre camera.
   */
  private openView(id: 'mm808' | 'voy' | 'bass'): void {
    if (this.introOn || this.fTo !== id) return;
    this.orbit.reset();
  }

  /**
   * OPEN (store state/explode.ts) : opening ou closing lance l'animation
   * (coupe franche a la frame suivante en reduced motion) ; le pad OPEN
   * s'allume (yellowHi) et sa serigraphie passe a CLOSE des le depart ; les
   * puces repondent une fois decouvertes (syncChips). open et closed sont
   * poses par l'animation elle-meme (settle) ; une remise a closed pendant
   * une animation (demontage) coupe net.
   */
  private syncExplode = (): void => {
    this.applyExplode(false);
  };

  private applyExplode(instant: boolean): void {
    const s = explodeState.get();
    const goal = s === 'opening' || s === 'open';
    let changed = false;
    if (instant) {
      this.explodeGoal = goal;
      if (goal) this.pcb.prepare();
      this.explode.snap(goal);
      // Pas d'ecouteur de ce Stage encore : pas de reentrance
      if (s === 'opening' || s === 'closing') explodeState.settle(goal);
      changed = true;
    } else if (goal !== this.explodeGoal) {
      this.explodeGoal = goal;
      // Le capot s'ouvre : textures, ombres, programmes, la musique est programmee d'avance (2026-10-05)
      if (goal) reserve(1.2);
      // Premiere apparition du PCB : textures de cuivre et de serigraphie
      if (goal) this.pcb.prepare();
      if (s === 'opening' || s === 'closing') this.explode.start(goal, performance.now(), motion.reduced());
      else this.explode.snap(goal);
      this.openView('mm808');
      changed = true;
    }
    if (this.pads?.setOpen(goal)) changed = true;
    if (this.faceKeys?.setOpen(goal)) changed = true;
    if (this.silk.setOpenLabel(goal ? 'CLOSE' : 'OPEN')) changed = true;
    if (this.syncChips()) changed = true;
    if (this.syncCasters()) changed = true;
    if (!changed) return;
    this.hit.invalidate();
    this.updateCamera();
    this.invalidate();
  }

  /**
   * Section ouverte (spec 20.6.2 PAGE) : le pad de sa page passe en
   * yellowHi, le precedent revient au jaune faible ; une seule a la fois.
   * Sur desktop la camera recadre pour le panneau (400 ms).
   */
  private syncSection = (): void => {
    this.applySection(false);
  };

  private applySection(instant: boolean): void {
    const s = section.get();
    let changed = this.pads?.setActivePage(isPage(s) ? s : null) ?? false;
    if (this.retargetFraming(instant)) changed = true;
    // Lumiere d'un pad et cadrage : rien qui projette une ombre ne bouge
    if (changed) this.repaint();
  }

  /** Cadrage de section : vise 1 si une section est ouverte sur desktop ; true s'il change. */
  private retargetFraming(cut: boolean): boolean {
    const goal = section.get() !== null && !this.layoutMobile ? 1 : 0;
    if (goal === this.secGoal) return false;
    this.secGoal = goal;
    const dur = cut || motion.reduced() ? 0 : SECTION_FRAME.ms;
    this.paintTweens.run(
      'frame.section',
      (v) => {
        this.secT = v;
        this.updateCamera();
      },
      this.secT,
      goal,
      dur,
      easeInOutCubic,
      performance.now()
    );
    return true;
  }

  /** Un encodeur a tourne : carte d'ombre refaite la ou ils en projettent une (desktop). */
  private encodersMoved(): void {
    if (this.encoders.mesh.castShadow) this.invalidate();
    else this.repaint();
  }

  /**
   * Les encodeurs suivent leur cible : depuis le 2026-10-09, chaque encodeur
   * montre son FX global (theme.ts GLOBAL_ENCODERS), jamais la page ; au
   * telephone aussi depuis le 2026-10-19. TONE et STRETCH vont de -1 a 1 :
   * course centree (repere a midi a 0). MASTER et TEMPO sont dessines dans
   * l'ecran (scene/screen.ts), plus sur la face.
   */
  private syncMix = (): void => {
    // La face DT2 (V.6.0, ?face=dt2) : MAIN VOLUME montre le niveau general (le dial level, celui de rytm:enc:level)
    const sk = this.sideKnobs;
    if (sk) {
      const [lo, hi] = dialRange('level');
      if (sk.setValue('mvol', hi > lo ? (dialEdit('level') - lo) / (hi - lo) : 0)) this.encodersMoved();
    }
    // Au desktop depuis le 2026-10-27 : les potards suivent la page (syncFaceKnobs)
    if (FACE_FOLLOWS_PAGE) return;
    const e = this.encoders;
    let changed = false;
    PAGE_KNOB_IDS.forEach((id, k) => {
      const g = GLOBAL_ENCODERS[k] as DialId | undefined;
      if (!g) return;
      const [lo, hi] = dialRange(g);
      // Ce qu'on entend (2026-10-28) : armee la scene, sinon la base ou ce qu'une scene en fait entendre (sceneFollow)
      if (e.setValue(id, hi > lo ? (dialEdit(g) - lo) / (hi - lo) : 0)) changed = true;
    });
    if (changed) this.encodersMoved();
  };

  /**
   * Les huit potards de la face du desktop (2026-10-27, rytm/faceKnobs.ts) : pour chaque potard dont la vue a change,
   * l'anneau (sa course, sa teinte) et le capuchon ; une case vide ou un dessin : l'anneau eteint, le capuchon reste ou il
   * est (un moteur ne bouge pas pour rien).
   */
  private syncFaceKnobs = (c: FaceKnobChange): void => {
    if (this.disposed) return;
    const views = faceKnobs.get();
    const e = this.encoders;
    // Une page, une voix, le P-LOCK (2026-10-27) : les capuchons vont a leur valeur comme des potards motorises, sans passe
    // d'ombre en route (une seule a l'arrivee) ; un potard tenu ne bouge pas sous la main
    const motor = (c.cause === 'page' || c.cause === 'voice' || c.cause === 'lock' || c.cause === 'scene') && !motion.reduced();
    // Le crossfader (P2-20) : les capuchons le suivent tout de suite, sans moteur ni ombre en route (une a la fin du geste)
    const xfade = c.cause === 'xfade';
    const now = performance.now();
    let ring = false;
    let cap = false;
    // LEVEL/DATA (V.6.0, la face DT2, lane B5) : son anneau suit le TRK LEV de la piste active ; son capuchon, un encodeur
    // sans butee, tourne avec ses crans (actions/face.ts dataTurn, la lane B4 ; l'integration garde celui-la)
    if (this.sideKnobs) {
      const d = faceKnobs.data();
      if (this.sideKnobs.setRing('data', d)) ring = true;
    }
    for (const k of c.moved) {
      const v = views[k];
      if (!v) continue;
      // Un seul objet d'arguments, rempli sur place (P2-20 : aucune allocation par pas du crossfader)
      const ra = this.ringArg;
      ra.t = v.state === 'live' ? v.pos : 0;
      ra.bipolar = v.bipolar;
      ra.tone = v.tone;
      ra.band = v.state === 'live' ? v.band : null;
      if (e.setRing(k, ra)) ring = true;
      // Une case vide ou un dessin : le capuchon reste ou il est (un moteur ne bouge pas pour rien)
      if (v.state === 'empty' || v.state === 'picture') continue;
      const key = `knob.${k}`;
      const from = e.capT(k);
      const d = Math.abs(v.pos - from);
      if (motor && !faceTouch.held(k) && d > 1e-4) {
        const ms = KNOB_MOTOR.ms(d);
        this.paintTweens.cancel(key);
        if (!this.motorOn[k]) {
          this.motorOn[k] = true;
          this.motors += 1;
        }
        this.motorPlan[k] = { from, to: v.pos, t0: now, ms };
        this.paintTweens.run(key, (t) => this.encoders.setCap(k, t), from, v.pos, ms, easeInOutCubic, now, () => this.motorDone(k));
        cap = true;
      } else {
        if (this.motorOn[k]) {
          this.paintTweens.cancel(key);
          this.motorDone(k);
        }
        if (e.setCap(k, v.pos)) cap = true;
      }
    }
    if (!ring && !cap) return;
    if (xfade && sceneCtl.moving()) this.repaint();
    else if (!motor) this.knobsMoved();
    else this.repaint();
  };

  private ringArg: { t: number; bipolar: boolean; tone: KnobTone; band: readonly [number, number] | null } = { t: 0, bipolar: false, tone: 'off', band: null };

  /**
   * Le plugin : la touche sous la tete de lecture pour la piste active, son pas a elle (TLEN : rel modulo sa longueur), sur
   * la page affichee ; -1 a l'arret ou hors de la page.
   */
  private keyHead(): number {
    const at = activeTrack.get();
    const x = extHead.get();
    if (!x) return -1;
    const g = at ? trackStepNow(at) : x.step;
    const k = g - pattern.editPage() * 16;
    return g >= 0 && k >= 0 && k < 16 ? k : -1;
  }

  /* Les anneaux suivent l'automation en lecture (le plugin, 2026-11-12) */
  private autoKeep: AutoRing[] = Array.from({ length: 8 }, () => ({ c0: 0, c1: 0 }));
  private autoPlan: (AutoRing | null)[] = Array.from({ length: 8 }, () => null);
  private autoOn: boolean[] = Array.from({ length: 8 }, () => false);
  private autoArg: { t: number; bipolar: boolean; tone: KnobTone; band: readonly [number, number] | null } = { t: 0, bipolar: false, tone: 'off', band: null };
  private autoSeq = -1;
  private autoVer = -1;
  private autoLocks: unknown = null;
  private autoAny = false;
  /** l'heure du pas sous la tete (son arrivee ici) et la duree d'un pas, lissee sur les derniers pas */
  private autoT0 = 0;
  private autoDur = 125;

  /**
   * Mika (2026-11-12) : "ce sont les petits carres autour des knobs qui doivent bouger au rythme de ce que nous avons bouge
   * avec l'enregistrement". En lecture, l'anneau de chaque potard de la page montre ce que l'automation de la piste active
   * joue au pas sous la tete (actions/autoRing.ts) ; entre deux pas d'un geste enregistre il va de l'un a l'autre, comme le
   * son. Le capuchon reste sur la valeur de base. Jamais sous la main (un potard tenu ou tourne a l'instant), ni en P-LOCK
   * (l'anneau montre le pas tenu), ni scene armee. Le plan se refait a chaque pas ; chaque image ne fait qu'interpoler.
   */
  private stepAutoRings = (now: number): 'paint' | 'poll' | false => {
    if (!PLUGIN_RYTM) return false;
    const e = this.encoders;
    const head = extHead.get();
    const views = faceKnobs.get();
    const ra = this.autoArg;
    let painted = false;
    const base = (k: number): void => {
      if (!this.autoOn[k]) return;
      this.autoOn[k] = false;
      const v = views[k];
      ra.t = v.state === 'live' ? v.pos : 0;
      ra.bipolar = v.bipolar;
      ra.tone = v.tone;
      ra.band = v.state === 'live' ? v.band : null;
      if (e.setRing(k, ra)) painted = true;
    };
    if (!head || rytmLock.active() || sceneCtl.get().armed) {
      for (let k = 0; k < 8; k += 1) base(k);
      this.autoSeq = -1;
      this.autoAny = false;
      return painted ? 'paint' : false;
    }
    // Un nouveau pas : son heure, la duree du pas d'avant (la tete arrive 30 fois par seconde : lissee), le plan
    if (head.seq !== this.autoSeq) {
      if (this.autoSeq >= 0 && head.seq === this.autoSeq + 1) {
        const d = now - this.autoT0;
        if (d > 20 && d < 2000) this.autoDur += (d - this.autoDur) * 0.35;
      }
      // Le premier pas : la duree d'un pas au tempo du motif (celui de l'hote, s'il differe, la corrige en quelques pas)
      else if (this.autoSeq < 0) this.autoDur = 15000 / Math.max(30, pattern.get().bpm);
      this.autoSeq = head.seq;
      this.autoT0 = now;
      this.autoVer = -1;
    }
    const locks = pattern.get().locks;
    const ver = faceKnobs.version();
    if (ver !== this.autoVer || locks !== this.autoLocks) {
      this.autoVer = ver;
      this.autoLocks = locks;
      this.autoAny = autoRingPlan(this.autoPlan, this.autoKeep);
    }
    const frac = Math.max(0, Math.min(1, (now - this.autoT0) / Math.max(20, this.autoDur)));
    for (let k = 0; k < 8; k += 1) {
      const p = this.autoPlan[k];
      const v = views[k];
      if (!p || v.state !== 'live' || faceTouch.held(k) || faceTouch.recent(k, 350, now)) {
        base(k);
        continue;
      }
      this.autoOn[k] = true;
      ra.t = p.c0 + (p.c1 - p.c0) * frac;
      ra.bipolar = v.bipolar;
      ra.tone = v.tone;
      ra.band = null;
      if (e.setRing(k, ra)) painted = true;
    }
    return painted ? 'paint' : this.autoAny ? 'poll' : false;
  };

  /** Les capuchons des potards en route (le moteur d'une page, d'une voix, du P-LOCK ou d'une scene) : les tests. */
  get knobMotors(): number {
    return this.motors;
  }

  /**
   * Le crossfader (2026-10-27, P2-20) : les deux bouts de la course du capuchon (A puis B), projetes en px CSS du canvas
   * sur le dessus du capuchon : le glisser 3D suit cet axe, a tout angle de la vue (la recette du fader du MM-DECKS).
   * null : pas de face V.4.0 (le telephone).
   */
  private xfA = { x: 0, y: 0 };
  private xfB = { x: 0, y: 0 };
  xfadeAxis(): { ax: number; ay: number; bx: number; by: number } | null {
    // La face DT2 (V.6.0) : plus de crossfader sur la face (cahier 1.3)
    if (!this.faceKeys?.cap) return null;
    const a = this.projectPlateau(xfadeCapX(0), XFADE.cap.h, XFADE.z, this.xfA);
    const b = this.projectPlateau(xfadeCapX(1), XFADE.cap.h, XFADE.z, this.xfB);
    return { ax: a.x, ay: a.y, bx: b.x, by: b.y };
  }

  /** Un capuchon est arrive (ou sa course est reprise) : la passe d'ombre quand le dernier s'arrete. */
  private motorDone(k: number): void {
    if (!this.motorOn[k]) return;
    this.motorOn[k] = false;
    this.motors = Math.max(0, this.motors - 1);
    if (this.motors === 0) this.invalidate();
  }

  /**
   * Un potard a tourne ou une valeur a change (2026-10-27) : l'image tout de suite sans ombre, la passe d'ombre une seule
   * fois KNOB_SHADOW_MS apres le dernier changement (un glisser de 2 s en coutait 120) ; au telephone, comme avant.
   */
  private knobsMoved(): void {
    if (!this.encoders.mesh.castShadow) {
      this.repaint();
      return;
    }
    this.repaint();
    this.armKnobShadow();
  }

  /** La passe d'ombre attendue : KNOB_SHADOW_MS apres le dernier changement, et jamais tant qu'un potard est tenu (le glisser continue). */
  private armKnobShadow(): void {
    window.clearTimeout(this.knobShadowTimer);
    this.knobShadowTimer = window.setTimeout(() => {
      this.knobShadowTimer = 0;
      if (this.disposed) return;
      for (let k = 0; k < 8; k += 1)
        if (faceTouch.held(k)) {
          this.armKnobShadow();
          return;
        }
      if (this.motors === 0) this.invalidate();
    }, KNOB_SHADOW_MS);
  }

  /** Les trajets des capuchons (debug, P2-03) : les moteurs en route et le dernier trajet de chacun. */
  motorInfo(): { motors: number; plans: ({ from: number; to: number; t0: number; ms: number } | null)[]; tweens: number } {
    return { motors: this.motors, plans: this.motorPlan.map((p) => (p ? { ...p } : null)), tweens: this.paintTweens.alive };
  }

  /** Avance les tweens de peinture a un instant (tests muets du moteur : le milieu d'un trajet, sans attendre une image). */
  stepPaintTweens(now: number): boolean {
    return this.paintTweens.update(now);
  }

  /** Les touches de page : le temoin de la page affichee (a peine en vue HOME). */
  private syncPageKeys = (): void => {
    const rp = rytmPage.get();
    // Le desktop (V.5.0) : la touche de la page affichee s'allume en rouge dans la rangee (TEMPO, MIXER et SEND FX, des
    // pages de FUNC, ne sont sur aucune touche)
    if (this.faceKeys?.setPage(rp.page, rp.view === 'home')) this.repaint();
    if (this.pageKeys?.setPage(rp.page, rp.view === 'home')) this.repaint();
  };

  /** Une touche de page s'enfonce et s'eclaire, comme un pas (2026-10-08). */
  pressPageKey(id: RytmPageId): void {
    if (this.disposed) return;
    // Le desktop (V.5.0) : la touche de la rangee (pkey-trig ... pkey-mod)
    if (this.faceKeys) {
      this.pressFaceKey(`pkey-${id}`);
      return;
    }
    const i = PAGE_KEY_INDEX[id];
    const pk = this.pageKeys;
    if (i === undefined || !pk) return;
    const move = !motion.reduced();
    const set = (v: number): void => pk.setPress(i, v, move);
    const tw = this.paintTweens;
    const key = `pkey.press.${i}`;
    tw.run(key, set, 0, 1, STEP_PRESS.downMs, linear, performance.now(), (end) => tw.run(key, set, 1, 0, STEP_PRESS.upMs, easeOutCubic, end));
    this.repaint();
  }

  /**
   * Un pad du MM-RYTM (une voix, une page, EDIT, OPEN) s'enfonce (actions.ts, 2026-10-27) : le pad 3D quand la face en a.
   */
  pressRytmPad(id: PadId): void {
    if (this.disposed) return;
    if (this.pads) this.pads.press(id);
    // La face V.4.0 du desktop (2026-10-27) : EDIT (PTN depuis V.5.0) est une touche, elle s'enfonce comme une touche de
    // page ; OPEN est le logo M depuis V.5.0 (rien ne s'enfonce) ; une voix ou une page n'a pas de pad 3D a enfoncer
    else if (id === 'edit') this.pressFaceKey('pad-edit');
  }

  /**
   * L'eclair blanc d'une touche de la rangee (V.5.0, 2026-10-29 : STOP, YES, NO) : plein, puis il s'eteint (BTN_LED, comme
   * un temoin du transport d'avant), et la touche s'enfonce.
   */
  flashFaceKey(hotspot: string): void {
    const fk = this.faceKeys;
    if (this.disposed || !fk) return;
    const flash = (v: number): void => fk.setFlash(hotspot, v);
    this.paintTweens.run(`face.flash.${hotspot}`, flash, 1, 0, BTN_LED.flashMs, holdThenOut, performance.now());
    this.pressFaceKey(hotspot);
  }

  /** Une touche de la face V.4.0 (EDIT, OPEN, TRK depuis la phase 2) s'enfonce et s'eclaire, comme une touche de page (2026-10-27). */
  pressFaceKey(hotspot: string): void {
    const fk = this.faceKeys;
    if (!fk) return;
    const i = fk.indexOf(hotspot);
    if (i < 0) return;
    const move = !motion.reduced();
    const set = (v: number): void => fk.setPress(i, v, move);
    const tw = this.paintTweens;
    const key = `face.press.${i}`;
    tw.run(key, set, 0, 1, STEP_PRESS.downMs, linear, performance.now(), (end) => tw.run(key, set, 1, 0, STEP_PRESS.upMs, easeOutCubic, end));
    this.repaint();
  }

  /** Le clignotement du pas en LOCK (2026-10-08) : 280 ms allume, 280 ms en retrait. */
  private static readonly LOCK_BLINK_MS = 280;

  /**
   * Les verrous sur les touches (2026-10-08) : la lueur des pas qui en ont
   * (la voix choisie), le pas en LOCK qui clignote ; rien en EDIT. true s'il
   * faut une frame.
   */
  private lockLeds(now: number): boolean {
    const ed = editor.get() === 'mm808';
    const p = pattern.get();
    const step = ed ? -1 : rytmLock.get().step;
    const blink = step >= 0 && Math.floor(now / Stage.LOCK_BLINK_MS) % 2 === 0;
    // Le plugin (2026-11-11) : la piste choisie, 9 a 16 comprises : ses verrous et ses lock trigs se voient sur les pas comme
    // ceux des pistes 1 a 8 (une automation de LIVE REC sur BD2 ne laissait aucune trace) ; une rangee absente : vide
    const who = PLUGIN_RYTM ? activeTrack.get() : p.instrument;
    const row = who ? (p.steps[who] ?? (PLUGIN_RYTM ? '0000000000000000' : undefined)) : undefined;
    const a = this.seq.setLocks(ed ? 0 : lockMask(p.locks, who), step, blink);
    // Les lock trigs en jaune et le point des conditions (V.5.1, au desktop ; le telephone n'en montre rien)
    const m = DT_FACE && !ed ? trigMarks(row, p.locks, p.trigs, who as Parameters<typeof trigMarks>[3]) : NO_MARKS;
    const b = this.seq.setTrigMarks(m.ltrg, m.cond);
    return a || b;
  }

  private syncLocks = (): void => {
    if (this.disposed) return;
    if (this.lockLeds(performance.now())) this.repaint();
    // Le clignotement a besoin de la boucle tant que le LOCK dure
    if (rytmLock.get().step >= 0) this.kick();
  };

  /** Animateur : le pas en LOCK clignote (une image a chaque changement de phase, rien sinon). */
  private stepLockBlink = (now: number): 'paint' | 'poll' | false => {
    if (rytmLock.get().step < 0 || editor.get() === 'mm808') return false;
    return this.lockLeds(now) ? 'paint' : 'poll';
  };

  /**
   * Store du motif : le pad de l'instrument selectionne reste allume, les
   * pas s'allument a leur velocite (2026-10-19) ; le tempo est a l'ecran.
   */
  private syncPattern = (): void => {
    const p = pattern.get();
    let lit = this.pads?.setSelected(p.instrument) ?? false;
    // La face DT2 (V.6.0, lane B4) : les TRIG montrent la piste active (1 a 16)
    if (this.seq.setPattern(p.steps, DT2_FACE ? activeTrack.get() : p.instrument)) lit = true;
    // Le plugin (2026-11-12) : les touches que la piste active joue (sa longueur TLEN, celle du pattern) ; la tete aussi
    if (PLUGIN_RYTM) {
      const at = activeTrack.get();
      const [lo, hi] = at ? trackKeySpan(at) : [0, 16];
      if (this.seq.setSpan(lo, hi)) lit = true;
      if (this.seq.setPlayhead(this.keyHead())) lit = true;
    }
    // Les verrous suivent le motif et la voix choisie (2026-10-08)
    if (this.lockLeds(performance.now())) lit = true;
    if (this.syncVoiceKeys()) lit = true;
    if (lit) this.repaint();
    // TRK : la voix choisie passe en pleine lumiere
    this.syncTrk();
    // Selection changee : les potards d'effets montrent la nouvelle cible
    this.syncMix();
  };

  /**
   * MUTE et SOLO : allumes tant que leur mode est arme ou qu'une voix reste
   * coupee (en solo) ; un appui de plus les eteint (2026-10-07, state/
   * voices.ts). true s'il faut une frame.
   */
  private syncVoiceKeys = (now: number = performance.now()): boolean => {
    // 2026-10-09 : le temoin dit l'etat du mode (state/voices.ts led) : il clignote en attendant une voix (ONE), fixe en
    // MULTI, a peine quand le mode est eteint mais des voix restent coupees (en solo)
    const blink = Math.floor(now / Stage.MODE_BLINK_MS) % 2 === 0;
    const lv = (k: 'mute' | 'solo'): number => {
      const led = voices.led(k);
      return led === 'on' ? 1 : led === 'blink' ? (blink ? 1 : 0.12) : led === 'dim' ? Stage.MODE_DIM : 0;
    };
    // La touche allumee en entier tant qu'elle agit (2026-10-18, voices.lit) : MUTE tant que des voix sont coupees (une tape
    // les rend toutes, depuis le 2026-10-10), SOLO arme ou des voix en solo ; son temoin dit le detail (clignote, fixe, a peine)
    const on = (k: 'mute' | 'solo'): number => (voices.lit(k) ? 1 : 0);
    return this.seq.setVoiceKeys(lv('mute'), lv('solo'), on('mute'), on('solo'));
  };

  /** EDIT allumee (la face du desktop) : l'editeur des patterns ouvert, ou les presets quand l'ecran ne se touche pas (V.4.2). */
  private editLit(): boolean {
    return editor.get() === 'mm808' || (!SCREEN_TOUCH && presetMode.on('mm808'));
  }

  /** La vue TRK est-elle posee sur les pas (2026-10-27) ? */
  private trkShown = false;

  /**
   * TRK (2026-10-27, la phase 2) : la touche allumee tant qu'elle est engagee (son temoin clignote gardee) ; les pas 1 a 8
   * allumes (rytm/stepLeds.ts ; V.4.2 : l'orange de la machine pour les huit), la voix choisie pleine, une voix coupee a
   * peine avec la barre de MUTE, une voix en solo avec celle de SOLO ; 9 a 16 eteints ; pendant la lecture, chaque coup
   * flashe dans le carre de sa voix (pollPlayhead, stepTrkFlash). Lue a chaque changement de TRK, de la voix choisie, des
   * mutes et des solos ; rien quand TRK est eteinte et sa vue deja partie.
   */
  private syncTrk = (): void => {
    const fk = this.faceKeys;
    if (!fk || this.disposed) return;
    const m = trk.get().mode;
    let changed = fk.setTrk(m);
    // V.5.0 (2026-10-29) : le mode MUTE de FUNC + TRK / MUTE et SOLO passent avant TRK sur les pas 1 a 16
    const mv = dtFace.mute();
    const sv = dtFace.solo();
    if (fk.setMuteMode(mv !== 'off')) changed = true;
    if (fk.setSoloMode(sv || voices.soloAll().length > 0)) changed = true;
    // PERFORM (le plugin, 2026-11-12) : les 16 pas sont des pads ; leurs legendes disent leur fonction
    const perf = PLUGIN_RYTM && performPads();
    if (this.seq.setPerformLabels(perf)) changed = true;
    if (m !== 'off' || mv !== 'off' || sv || this.trkShown || perf) {
      const v = voices.get();
      const pm = pattern.get().pmutes;
      let view: TrkLed[] | null = null;
      if (perf) view = perfLeds();
      // La face DT2 (V.6.0, lane B4) : les 16 pistes sur les 16 TRIG, la piste active (1 a 16)
      else if (sv) view = DT2_FACE ? soloLeds(voices.soloAll(), DT_HEX, true) : soloLeds(v.solo, DT_HEX);
      else if (mv !== 'off') {
        view = DT2_FACE ? muteLeds(mv, voices.mutedAll(), pm, voices.soloAll(), DT_HEX, true) : muteLeds(mv, v.muted, pm, v.solo, DT_HEX);
        // Le plugin (2026-11-11) : une piste tenue par Maj (state/muteHold.ts) a son pas en violet, plein
        if (PLUGIN_RYTM && muteHold.size() > 0) view = view.map((l) => (l.inst && muteHold.has(l.inst) ? { ...l, color: DT_HEX.magenta, level: 1, tone: 'dmagenta' as const } : l));
      }
      else if (m !== 'off' && DT2_FACE) view = trkLeds(activeTrack.get(), voices.mutedAll(), voices.soloAll(), KEY_LIT_LIGHT.tint ? TRK_LIT_LIGHT : TRK_LIT, DT_HEX, pm, true);
      else if (m !== 'off') view = trkLeds(pattern.get().instrument, v.muted, v.solo, KEY_LIT_LIGHT.tint ? TRK_LIT_LIGHT : TRK_LIT, DT_FACE ? DT_HEX : undefined, pm);
      this.trkShown = view !== null;
      if (this.seq.setTrkView(view)) changed = true;
    }
    if (changed) this.repaint();
    // Gardee : le clignotement de son temoin a besoin de la boucle
    if (m === 'latched') this.kick();
  };

  /**
   * SCENE A et B (2026-10-27) : la touche de la scene armee allumee, son cadre fixe tenue, clignotant gardee ; leurs temoins
   * eteints quand la scene est vide, sinon a 0.15 + 0.85 x ce qu'on en entend (1 - x pour A, x pour B).
   */
  private syncScene = (): void => {
    const fk = this.faceKeys;
    if (!fk || this.disposed) return;
    const a = sceneCtl.get();
    const s = pattern.scenes.get();
    let changed = fk.setScene(a.armed, a.how);
    // Aucune allocation par pas du crossfader (P2-20) : un objet vide se lit sans Object.keys
    if (fk.setSceneLeds(hasKeys(s.a), hasKeys(s.b), sceneCtl.x())) changed = true;
    // Le capuchon du crossfader (P2-20) : a x ; il projette une ombre, refaite une fois a la fin du geste (onGesture)
    const cap = fk.setXfade(sceneCtl.x());
    // Le plugin (2026-11-11, Mika : "quand je bouge le crossfader l'ombre ne suit pas directement") : l'ombre a chaque pas du geste
    if (cap && (PLUGIN_RYTM || !sceneCtl.moving())) this.invalidate();
    else if (changed || cap) this.repaint();
    if (a.how === 'latched') this.kick();
  };

  /**
   * Animateur : TRK ou une scene gardee, FUNC gardee, PLAY en pause (V.5.0) : son temoin ou son cadre clignote (une image a
   * chaque phase, rien sinon).
   */
  private faceBlink = (now: number): 'paint' | 'poll' | false => {
    const fk = this.faceKeys;
    if (!fk || !fk.blinking) return false;
    return fk.blink(now, Stage.MODE_BLINK_MS) ? 'paint' : 'poll';
  };

  /** Le clignotement de MUTE et SOLO en attente d'une voix (2026-10-09) : 320 ms allume, 320 ms eteint ; a peine : 0.45. */
  private static readonly MODE_BLINK_MS = 320;
  private static readonly MODE_DIM = 0.45;

  /** Animateur : MUTE ou SOLO clignote tant qu'il attend une voix (une image a chaque phase, rien sinon). */
  private modeBlink = (now: number): 'paint' | 'poll' | false => {
    if (voices.led('mute') !== 'blink' && voices.led('solo') !== 'blink') return false;
    return this.syncVoiceKeys(now) ? 'paint' : 'poll';
  };

  private syncVoices = (): void => {
    const v = voices.get();
    // Les pads aussi : rouge LED pour une voix coupee, bleu pour le solo
    // (revue du 2026-10-09 : le mode MUTE ferme, les voix gardees coupees ont leur LED a peine, comme la touche MUTE)
    const pads = this.pads?.setVoiceState(v.muted, v.solo, v.muteMode) ?? false;
    if (this.syncVoiceKeys() || pads) this.repaint();
    // TRK : les barres de MUTE et de SOLO sur les pas 1 a 8
    this.syncTrk();
    // Le clignotement a besoin de la boucle tant qu'un mode attend une voix
    if (voices.led('mute') === 'blink' || voices.led('solo') === 'blink') this.kick();
  };

  /** RUN/STOP : couleur du bouton ; la boucle se met a lire l'horloge audio. PLAY (V.5.0) : vert, vert clignotant en pause. */
  private syncRun = (): void => {
    if (this.seq.setRunning(clock.running)) this.repaint();
    if (this.faceKeys?.setPlay(clock.running ? 'run' : clock.paused ? 'pause' : 'stop')) this.repaint();
    this.kick();
  };

  /** FUNC (V.5.0) : son capuchon orange s'eclaire engagee, son temoin blanc tenu, clignotant gardee. */
  private syncFunc = (): void => {
    const fk = this.faceKeys;
    if (!fk || this.disposed) return;
    if (fk.setFunc(func.get().mode)) this.repaint();
    if (fk.blinking) this.kick();
  };

  /** REC (V.5.0) : rouge en mode ecriture ; le mode MUTE (FUNC + TRK) passe sur les pas 1 a 8 (syncTrk). */
  private syncDt = (): void => {
    const fk = this.faceKeys;
    if (!fk || this.disposed) return;
    if (fk.setRec(dtFace.rec(), dtFace.live())) this.repaint();
    this.syncTrk();
  };

  /** Animateur : la vue PTN, le pattern suivant et la chaine clignotent (V.5.0 ; une image a chaque phase, rien sinon). */
  private ptnBlink = (now: number): 'paint' | 'poll' | false => {
    if (!this.seq.patternBlinking) {
      if (this.seq.setPatternBlink(true)) return 'paint';
      return false;
    }
    return this.seq.setPatternBlink(Math.floor(now / STEP_LIT.dtEdit.blinkMs) % 2 === 0) ? 'paint' : 'poll';
  };

  /**
   * Les pas 3D se coupent quand le Dock HTML les remplace (mise en page
   * mobile : 15 px entre deux touches sur un telephone, section 19) ; en
   * portrait (2026-10-01) ils font environ 40 px : ils repondent.
   */
  private syncSteps(): void {
    const on = !this.layoutMobile || PORTRAIT;
    let changed = false;
    for (const d of this.stepDefs) {
      if (d.enabled === on) continue;
      d.enabled = on;
      changed = true;
    }
    if (!changed) return;
    this.hit.invalidate();
    if (!on && this.seq.setHover(-1)) this.repaint();
  }

  /**
   * Tete de lecture (spec 7.5 et 14.1). Pendant la lecture chaque rAF lit
   * l'horloge audio ; une frame n'est rendue que quand le pas change : LED,
   * flash des pads du pas (a l'instant ou il sonne, pas a sa programmation),
   * Dock ; des couleurs seulement, 'paint' (pas de passe d'ombre). Entre
   * deux pas, 'poll' garde la boucle sans rien rendre.
   */
  private pollPlayhead = (now: number): 'paint' | 'poll' | false => {
    // Le plugin (2026-11-08) : la tete vient du C++ (plugin/head.ts), l'horloge du navigateur ne joue pas
    if (extHead.active()) {
      const x = extHead.get();
      const xSeq = x ? x.seq : -1;
      if (xSeq === this.headSeq) return x ? 'poll' : false;
      this.headSeq = xSeq;
      const xStep = x ? x.step : -1;
      // Le plugin (2026-11-12) : sur les touches, le pas que joue la piste active (TLEN : elle boucle sur sa longueur)
      this.seq.setPlayhead(PLUGIN_RYTM ? this.keyHead() : xStep);
      playhead.set(xStep);
      if (x && x.mask !== 0) {
        for (let k = 0; k < INSTRUMENTS.length; k += 1) {
          if (x.mask & (1 << k)) this.pads?.flash(INSTRUMENTS[k], PAD_FX.seqFlashMs, now);
        }
        // PERFORM : les pas sont des pads, aucun eclair de piste n'y passe
        if (this.trkShown && !performPads()) this.trkHits(x.mask, x.step, this.flashClock());
      }
      return 'paint';
    }
    const c = context();
    const e = clock.running && c ? clock.entryAt(c.currentTime) : null;
    // En pause au desktop (V.5.0, la revue de D1, R6) : la tete reste sur le dernier pas entendu (la face seulement, l'ecran et
    // le Dock lisent playhead, a -1 hors lecture)
    const ps = DT_FACE && !e ? clock.pausedStep : -1;
    const seqNo = e ? e.seq : ps >= 0 ? -2 - ps : -1;
    if (seqNo === this.headSeq) return clock.running ? 'poll' : false;
    this.headSeq = seqNo;
    const step = e ? e.step : -1;
    this.seq.setPlayhead(e ? step : ps);
    playhead.set(step);
    if (e && e.mask !== 0) {
      for (let k = 0; k < INSTRUMENTS.length; k += 1) {
        if (e.mask & (1 << k)) this.pads?.flash(INSTRUMENTS[k], PAD_FX.seqFlashMs, now);
      }
      // La vue TRK (V.4.2, 2026-10-27) : le carre de chaque voix qui frappe s'eclaire, a l'heure audio du coup (e.when, la
      // meme entree que la tete de lecture ; une voix coupee n'est pas dans le masque)
      if (this.trkShown) this.trkHits(e.mask, e.step, e.when);
    }
    return 'paint';
  };

  /**
   * Le plugin (2026-11-08, Mika : "quand on cherche un preset je voudrais le selectionner a la souris dans l'ecran") : le
   * rectangle de la surface dessinee de l'ecran du MM-RYTM sur la page (px CSS), la vue fixe de dessus en fait un
   * rectangle ; plugin/ScreenMouse.tsx y pose sa couche de souris. null : pas de machine.
   */
  /**
   * Le plugin (2026-11-11) : le rectangle, sur la page (px CSS), de la zone de l'ecran de la carte (PLUGIN_PCB_SCREEN), capot
   * ouvert ; la vue de dessus en fait un rectangle. plugin/OpenPanel.tsx s'y pose. null : pas de carte.
   */
  /**
   * Le plugin (2026-11-11) : le bas du capot ouvert sur la page (px CSS), son bord avant qui reste en haut de la fenetre
   * (EXPLODE.slideZ) : plugin/OpenPanel.tsx y pose la bande qui le referme. null : pas de machine.
   */
  lidEdgeY(): number | null {
    const g = this.machine?.plateau;
    if (!g) return null;
    g.updateMatrixWorld();
    const r = this.canvas.getBoundingClientRect();
    let y = -Infinity;
    for (const x of [-PANEL.shapeW / 2, 0, PANEL.shapeW / 2]) {
      const v = new Vector3(x, 0, PANEL.shapeD / 2).applyMatrix4(g.matrixWorld).project(this.camera);
      y = Math.max(y, r.top + ((1 - v.y) / 2) * r.height);
    }
    return Number.isFinite(y) ? y : null;
  }

  pcbScreenRect(): { left: number; top: number; width: number; height: number } | null {
    const g = this.machine?.pcb;
    if (!g) return null;
    g.updateMatrixWorld();
    const r = this.canvas.getBoundingClientRect();
    const S = PLUGIN_PCB_SCREEN;
    let x0 = Infinity;
    let y0 = Infinity;
    let x1 = -Infinity;
    let y1 = -Infinity;
    for (const [x, z] of [
      [S.x0, S.z0],
      [S.x1, S.z0],
      [S.x0, S.z1],
      [S.x1, S.z1],
    ] as const) {
      const v = new Vector3(x, PCB.h, z).applyMatrix4(g.matrixWorld).project(this.camera);
      const px = r.left + ((v.x + 1) / 2) * r.width;
      const py = r.top + ((1 - v.y) / 2) * r.height;
      x0 = Math.min(x0, px);
      y0 = Math.min(y0, py);
      x1 = Math.max(x1, px);
      y1 = Math.max(y1, py);
    }
    return Number.isFinite(x0) ? { left: x0, top: y0, width: x1 - x0, height: y1 - y0 } : null;
  }

  screenRect(): { left: number; top: number; width: number; height: number } | null {
    const plateau = this.machine?.plateau;
    if (!plateau) return null;
    plateau.updateMatrixWorld();
    const r = this.canvas.getBoundingClientRect();
    let x0 = Infinity;
    let y0 = Infinity;
    let x1 = -Infinity;
    let y1 = -Infinity;
    for (const [dx, dz] of [
      [-1, -1],
      [1, -1],
      [-1, 1],
      [1, 1],
    ] as const) {
      const v = new Vector3(OLED.x + (dx * OLED.w) / 2, OLED.y, OLED.z + (dz * OLED.d) / 2).applyMatrix4(plateau.matrixWorld).project(this.camera);
      const px = r.left + ((v.x + 1) / 2) * r.width;
      const py = r.top + ((1 - v.y) / 2) * r.height;
      x0 = Math.min(x0, px);
      y0 = Math.min(y0, py);
      x1 = Math.max(x1, px);
      y1 = Math.max(y1, py);
    }
    return Number.isFinite(x0) ? { left: x0, top: y0, width: x1 - x0, height: y1 - y0 } : null;
  }

  /** Les coups d'un pas en vue TRK : un eclair par voix du masque, a l'eclat de sa velocite (TRK_FLASH.velFloor a 1). */
  private trkHits(mask: number, step: number, at: number): void {
    const steps = pattern.get().steps;
    const F = TRK_FLASH.velFloor;
    for (let k = 0; k < INSTRUMENTS.length; k += 1) {
      if ((mask & (1 << k)) === 0) continue;
      const v = velocity(steps, INSTRUMENTS[k], step);
      this.seq.trkHit(k, at, F + ((1 - F) * Math.max(1, v)) / VEL_MAX);
    }
    this.kick();
  }

  /** L'horloge des eclairs : l'heure audio (celle de la tete de lecture) ; sans contexte (le crochet de test), celle de la page. */
  private flashClock(): number {
    const c = context();
    return c ? c.currentTime : performance.now() / 1000;
  }

  /** Animateur : les eclairs de la vue TRK s'eteignent, une image par cran ('paint' : des couleurs seules), rien sinon. */
  private stepTrkFlash = (): 'paint' | 'poll' | false => {
    if (!this.seq.flashing) return false;
    return this.seq.stepFlash(this.flashClock()) ? 'paint' : 'poll';
  };

  /**
   * Le crochet de test des eclairs (V.4.2, ?debug=1 seulement, jamais un son) : les voix du masque (bit k : INSTRUMENTS[k])
   * frappent maintenant au pas step, par le meme chemin que la lecture (trkHits) ; rien hors de la vue TRK.
   */
  trkHitTest(mask: number, step = 0): void {
    if (!FLAGS.debug) throw new Error('trkHitTest: ?debug=1 only');
    if (this.trkShown) this.trkHits(mask, step, this.flashClock());
  }

  /**
   * Reduced motion coupe l'intro. (Sous reduced motion l'orbite suit le
   * doigt sans inertie et le retour a la vue par defaut est une coupe.)
   */
  private syncMotion = (): void => {
    if (motion.reduced()) this.finishIntro();
  };

  /**
   * v49 (le plugin MM-ARP) : la carte d'OPEN couvre toute la fenetre (HoodBoard.tsx, phase open) : la scene, cachee
   * dessous, ne rend plus rien (avant : 15 images par seconde pour la touche OPEN qui respire sous la carte) ; decouverte,
   * elle se redessine aussitot. Sans effet hors du plugin MM-ARP.
   */
  setCovered(on: boolean): void {
    if (!PLUGIN_ARP || on === this.covered) return;
    this.covered = on;
    this.setPaused();
  }

  private setPaused(): void {
    const paused = this.docHidden || this.offscreen || this.covered;
    if (paused === this.paused) return;
    this.paused = paused;
    this.opts.onVisibility?.(!paused);
    if (paused) {
      cancelAnimationFrame(this.raf);
      this.raf = 0;
      this.last = -1;
      this.stats.loopActive = false;
    } else {
      this.invalidate();
    }
  }

  private onVisibility = (): void => {
    this.docHidden = document.visibilityState === 'hidden';
    this.setPaused();
  };

  private onIntersect = (entries: IntersectionObserverEntry[]): void => {
    const e = entries[entries.length - 1];
    if (!e) return;
    this.offscreen = !e.isIntersecting;
    this.setPaused();
  };

  private onLost = (e: Event): void => {
    e.preventDefault();
    this.contextLost = true;
    cancelAnimationFrame(this.raf);
    this.raf = 0;
    this.stats.loopActive = false;
    this.opts.onContextLost();
  };

  private onRestored = (): void => {
    // three reconstruit son etat GL (textures et geometries se re-televersent)
    // mais recree aussi son fond : la couleur de clear retomberait au noir ;
    // la carte d'ombre est a refaire (invalidate s'en charge)
    this.contextLost = false;
    this.renderer.setClearColor(COLOR.ink, BACKDROP.transparent ? 0 : 1);
    this.opts.onContextRestored();
    this.invalidate();
  };

  /* ---------------- fin de vie ---------------- */

  /** Texture DFG de three (module, partagee) : lue avant de liberer les materiaux. */
  private sharedTextures(): Texture[] {
    const out: Texture[] = [];
    try {
      const p = this.renderer.properties.get(this.machine.chassisMat) as {
        uniforms?: { dfgLUT?: { value?: Texture | null } };
      };
      const dfg = p.uniforms?.dfgLUT?.value;
      if (dfg) out.push(dfg);
    } catch {
      /* materiau jamais compile */
    }
    return out;
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    window.clearTimeout(this.silkTimer);
    // L'intro demontee avant sa fin (2026-10-18) : la machine qu'elle devait rejoindre passe a la scene suivante
    if (this.introOn && this.introLand) startMachine.defer(this.introLand);
    this.introLand = null;
    cancelAnimationFrame(this.raf);
    cancelAnimationFrame(this.resizeRaf);
    window.clearTimeout(this.capTimer);
    this.raf = 0;
    this.resizeRaf = 0;
    for (const t of this.timers) window.clearTimeout(t);
    this.timers.length = 0;
    this.animators.length = 0;
    this.stats.loopActive = false;
    this.introOn = false;
    // L'arrivee du site en cours (une reconstruction depuis le menu) : la scene suivante la reprend, l'intro reste en attente
    if (!this.arrivalOn) intro.set('done');
    this.arrivalOn = false;
    this.ro.disconnect();
    this.io?.disconnect();
    this.unsubMotion();
    this.unsubPattern();
    this.unsubKit();
    this.unsubVoices();
    this.unsubSeek();
    this.unsubClock();
    this.unsubMix();
    this.unsubFace();
    this.unsubTrk();
    this.unsubScene();
    window.clearTimeout(this.knobShadowTimer);
    this.unsubSection();
    this.unsubExplode();
    this.detachExplode();
    this.unsubFocus();
    this.unsubEditor();
    this.unsubPatterns();
    this.unsubPresets();
    this.unsubFonts();
    this.unsubPlay();
    this.orbit.lock = () => false;
    this.unsubVoyExplode();
    this.unsubBassExplode();
    this.unsubView();
    this.viewListeners.length = 0;
    this.idleListeners.length = 0;
    this.dprMql?.removeEventListener('change', this.onDpr);
    this.dprMql = null;
    playhead.set(-1);
    this.tweens.clear();
    this.paintTweens.clear();
    this.orbit.dispose();
    this.coarseMql.removeEventListener('change', this.onCoarse);
    this.layoutMql.removeEventListener('change', this.onLayout);
    this.canvas.removeEventListener('webglcontextlost', this.onLost, false);
    this.canvas.removeEventListener('webglcontextrestored', this.onRestored, false);
    document.removeEventListener('visibilitychange', this.onVisibility);

    // La texture partagee de three (DFG) est liberee ici et re-televersee au
    // prochain montage depuis ses donnees en memoire
    const shared = this.sharedTextures();
    this.machine.dispose();
    this.brush.dispose();
    this.silk.dispose();
    this.backPlate.dispose();
    this.pads?.dispose();
    this.faceKeys?.dispose();
    this.sideKnobs?.dispose();
    this.bezelDecal?.dispose();
    this.seq.dispose();
    this.encoders.dispose();
    this.pageKeys?.dispose();
    this.keyAtlas.dispose();
    this.screen.dispose();
    this.pcb.dispose();
    this.rytmTweaks.dispose();
    this.voy?.dispose();
    this.unsubDjUnit();
    this.dj?.dispose();
    this.bass?.dispose();
    this.floor.dispose();
    this.key.dispose();
    this.hemi.dispose();
    this.rim.dispose();
    this.back.dispose();
    for (const t of shared) t.dispose();
    this.scene.clear();
    this.renderer.dispose();
    if (this.opts.dev) {
      // Revue : 0 geometrie ici, avant la perte de contexte (spec 14.4). Lu apres renderer.dispose() depuis le
      // 2026-10-21 (audit RS-5 : il lisait 9 / 1 avant) : les cartes d'environnement des PCB (equirectangulaires) passent
      // par le PMREM interne de three, ses 9 plans de niveaux appartiennent au renderer et partent avec lui. Reste 1
      // texture au compteur : la cible de ping-pong de ce PMREM, que three libere apres avoir vide sa table des
      // proprietes (le compteur ne la decompte pas) ; la perte de contexte juste dessous la rend au GPU.
      const m = this.renderer.info.memory;
      window.__v4LastDispose = { geometries: m.geometries, textures: m.textures };
    }
    this.renderer.forceContextLoss();
    this.canvas.remove();
  }
}

declare global {
  interface Window {
    __v4LastDispose?: { geometries: number; textures: number };
  }
}

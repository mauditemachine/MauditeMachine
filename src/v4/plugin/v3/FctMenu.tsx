/**
 * La liste FCT du plugin (2026-12-06, Mika : "le bouton function je l'aime pas ... ca rend l'interface tres complexe" ; "fait
 * quelque chose de correct et discret, sobre et au design de RYTM ... si il y a des choses de function que je dois mettre,
 * mets-le dans un bouton FCT") : un clic sur FCT (state/fctMenu.ts) ouvre ce panneau a cote de la touche, les fonctions des
 * touches en quatre groupes ; un clic sur une ligne la fait (actions/face.ts fctRun) et ferme le panneau. Echap, un clic
 * ailleurs ou FCT : ferme.
 */

import React, { useEffect, useSyncExternalStore } from 'react';
import { fctRun } from '../../actions/face';
import type { Dt2ButtonId } from '../../rytm/dtFaceIds';
import { fctMenu } from '../../state/fctMenu';

const GROUPS: readonly { title: string; rows: readonly { id: Dt2ButtonId; label: string; key: string }[] }[] = [
  {
    title: 'TRACKS',
    rows: [
      { id: 'trk', label: 'Pattern mute', key: 'TRK' },
      { id: 'mute', label: 'Unmute all', key: 'MUTE' },
      { id: 'solo', label: 'Unsolo all', key: 'SOLO' },
    ],
  },
  {
    title: 'PATTERN',
    rows: [
      { id: 'rec', label: 'Copy', key: 'REC' },
      { id: 'stop', label: 'Paste', key: 'STOP' },
      { id: 'play', label: 'Clear', key: 'PLAY' },
      { id: 'random', label: 'Random beat', key: 'RND' },
    ],
  },
  {
    title: 'SOUND',
    rows: [
      { id: 'src', label: 'Machine', key: 'SRC' },
      { id: 'trig', label: 'Quantize', key: 'TRIG' },
      { id: 'fx', label: 'Send FX', key: 'FX' },
      { id: 'mod', label: 'Mixer', key: 'LFO' },
    ],
  },
  {
    title: 'PRESETS',
    rows: [
      { id: 'preset', label: 'Preset list', key: 'PERF' },
      { id: 'settings', label: 'Save preset', key: 'PRST' },
      { id: 'sounds', label: 'Samples', key: 'SND' },
      { id: 'open', label: 'Add a sample', key: 'OPEN' },
    ],
  },
];

/** Le panneau, en unites de la face (1600 x 975), a son zoom k. */
export const FctMenu: React.FC<{ k: number }> = ({ k }) => {
  const on = useSyncExternalStore(fctMenu.subscribe, fctMenu.get);
  useEffect(() => {
    if (!on) return undefined;
    const onKey = (e: KeyboardEvent): void => {
      if (e.key !== 'Escape') return;
      e.preventDefault();
      e.stopImmediatePropagation();
      fctMenu.set(false);
    };
    window.addEventListener('keydown', onKey, true);
    return () => window.removeEventListener('keydown', onKey, true);
  }, [on]);
  if (!on) return null;
  return (
    <div className="mm3-row mm3-fctwrap" style={{ transform: `scale(${k})` }} onContextMenu={(e) => e.preventDefault()}>
      <div
        className="mm3-fctveil"
        style={{ left: 0, top: 0, width: 1600, height: 975 }}
        onPointerDown={(e) => {
          // Un clic ailleurs ferme ; sur FCT elle-meme, la touche le fait
          e.preventDefault();
          fctMenu.set(false);
        }}
      />
      <div className="mm3-fct" style={{ left: 196, top: 268 }} role="menu" aria-label="FCT: the second functions">
        <div className="mm3-fcthead">
          FCT <span>· CLICK A FUNCTION</span>
        </div>
        <div className="mm3-fctgrid">
          {GROUPS.map((g) => (
            <div key={g.title} className="mm3-fctcol">
              <div className="mm3-fcttitle">{g.title}</div>
              {g.rows.map((r) => (
                <div
                  key={r.id}
                  className="mm3-fctrow"
                  role="menuitem"
                  onPointerDown={(e) => {
                    if (e.button !== 0) return;
                    e.preventDefault();
                    e.stopPropagation();
                    fctMenu.set(false);
                    fctRun(r.id);
                  }}
                >
                  {r.label}
                  <em>{r.key}</em>
                </div>
              ))}
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};

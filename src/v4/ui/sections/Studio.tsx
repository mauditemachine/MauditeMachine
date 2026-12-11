/**
 * STUDIO (2026-11-28, Mika : "faut reunir rytm arp et deckmix dans Studio ! et on doit pouvoir telecharger les full
 * plugins quand on est dans studio") : MM-RYTM et MM-ARP au meme endroit, une carte chacun.
 * 2026-12-01 (Mika : "par defaut en desktop ca doit jouer le full plugin donc on doit meme pas voir le bouton! pour les
 * download RYTM et ARP je veux un seul lien qui se placerait en haut de la page toujours bouton orange et une seule
 * page details pour les deux plugins" ; "je ne veux plus Ask about lessons je donne pas de cours pour l'instant") :
 * en haut, un seul DOWNLOAD VST3 orange (/download/, les deux plugins, Ko-fi facultatif) ; les cartes sans bouton ;
 * un seul DETAILS (/vst3/, PluginPage.tsx, les deux plugins) ; plus de PLAY THE FULL PLUGIN ni de cours.
 * Le texte : src/data/studio.json (le prerendu, scripts/prerender-seo.mjs, lit le meme).
 */

import React from 'react';
import { openSection } from '../../actions';
import { MASSIVE_LINK, STUDIO } from '../../data';
import { track } from '../../state/analytics';
import { ExternalLink } from '../ExternalLink';
import { DownloadMark, SectionFrame, tabOf, type SectionProps } from './common';
import DATA from '../../../data/studio.json';

interface StudioMachine {
  id: string;
  name: string;
  kind: string;
  text: string;
}

const MACHINES = DATA.machines as readonly StudioMachine[];

export const Studio: React.FC<SectionProps> = ({ active, focusable }) => {
  const tab = tabOf(focusable);
  return (
    <SectionFrame id="studio" active={active}>
      <div className="v4-plug-actions v4-studio-top">
        <a className="v4-plug-btn v4-plug-btn--main" href={DATA.download} tabIndex={tab} onClick={() => track('vst_studio_download', { plugin: 'all' })}>
          <DownloadMark />
          <span>&nbsp;Download VST3</span>
        </a>
        <button type="button" className="v4-plug-btn" tabIndex={tab} aria-controls="v4-section-vst3" onClick={() => openSection('vst3')}>
          Details
        </button>
      </div>
      <p className="v4-sec-text v4-plug-lead">{DATA.lead}</p>
      <ul className="v4-studio-list">
        {MACHINES.map((m) => (
          <li key={m.id} className="v4-studio-card">
            <p className="v4-plug-kicker">
              {m.kind}
              {' · Free VST3 · Mac · Windows'}
            </p>
            <h3 className="v4-studio-name">{m.name}</h3>
            <p className="v4-sec-text">{m.text}</p>
          </li>
        ))}
      </ul>
      <p className="v4-vst-note">The VST3 plugins work in any host: Ableton Live, Bitwig, Reaper, Cubase, FL Studio. macOS 11 or later, Windows 10 or 11 (64-bit). A coffee on Ko-fi is welcome, never required.</p>
      <h3 className="v4-sec-sub">The setup</h3>
      <p className="v4-sec-text">{STUDIO.setup}</p>
      <h3 className="v4-sec-sub">Print and merch production</h3>
      <p className="v4-sec-text">{STUDIO.print}</p>
      <ul className="v4-links">
        <li>
          <ExternalLink className="v4-link" href={MASSIVE_LINK.href} tabIndex={tab}>
            <span>{MASSIVE_LINK.label}</span>
          </ExternalLink>
        </li>
      </ul>
    </SectionFrame>
  );
};

export default Studio;

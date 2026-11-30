/**
 * Le niveau de sortie des plugins du site (/mm-rytm/play/, /mm-arp/play/), 30 nov 2026, Mika : "rytm et arp doivent
 * sortir tous deux a -3db sur le site, actuellement arp sort moins fort que rytm".
 *
 * Les deux moteurs sont ceux des VST3 (master a 0 dB) : leur son ne change pas, un gain fixe s'ajoute seulement entre le
 * moteur et les enceintes du navigateur. Les VST3 ne sont pas touches.
 *
 * Mesure (scripts/plugin-level.mjs, .github/workflows/plugin-level.yml : Chromium muet, etat d'un nouveau visiteur, RUN,
 * 16 s ; MM-ARP avec quatre pads, le patch par defaut) avant ce gain :
 *   MM-RYTM : crete -4.72 dBFS, -17.0 LUFS
 *   MM-ARP  : crete -8.46 dBFS, -20.8 LUFS
 * Cible : -3 dBFS en crete pour les deux (la sonie tombe alors a ~-15.3 LUFS pour les deux).
 */
// Apres (meme banc) : MM-RYTM -3.00 dBFS / -15.1 LUFS ; MM-ARP -2.75 dBFS / -15.7 LUFS (l'ARP varie de ~0.3 dB d'une
// prise a l'autre : DRIFT et graine du hasard), d'ou 5.34 pour centrer l'ARP sur -3.
export const WEB_LEVEL_DB = { rytm: 1.72, arp: 5.34 } as const;

/** Le moteur vers la sortie, par son gain de niveau. */
export function connectAtLevel(c: BaseAudioContext, node: AudioNode, kind: keyof typeof WEB_LEVEL_DB): GainNode {
  const g = c.createGain();
  g.gain.value = Math.pow(10, WEB_LEVEL_DB[kind] / 20);
  node.connect(g);
  g.connect(c.destination);
  return g;
}

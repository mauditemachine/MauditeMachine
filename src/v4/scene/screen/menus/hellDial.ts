/**
 * HELL sur SEND FX (2026-12-06, Mika : "faut qu'on puisse modif le Hell et le reste d'ailleurs") : le MIX de HELL (le
 * retour, le parametre Hell Mix d'Ableton) a sa fiche de potard, z:hell, pour la case HELL de SEND FX au plugin
 * (rytm/pages.ts FXG). Ecrit dans le pattern (hmix), comme OPEN > HELL ; la valeur qui joue est celle de perform.hell.
 */

import { pattern } from '../../../audio/pattern';
import { perform } from '../../../state/perform';
import { registerDialSpec } from './registry';

registerDialSpec('z:hell', {
  value: () => Math.round(perform.hell() * 127),
  set(v) {
    pattern.fx.set({ hmix: Math.round((Math.max(0, Math.min(127, v)) / 127) * 1000) / 1000 });
  },
  range: () => [0, 127],
  steps: () => 128,
  text: (v) => String(Math.round(v)),
  unit: (v) => `${Math.round((v / 127) * 100)}%`,
  reset: () => Math.round(0.75 * 127),
});

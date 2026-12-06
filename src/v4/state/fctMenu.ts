/**
 * FCT, la liste des fonctions du plugin (2026-12-06, Mika : "le bouton function je l'aime pas ... si il y a des choses de
 * function que je dois mettre, mets-le dans un bouton FCT") : la touche FUNC du plugin s'appelle FCT et n'arme plus un mode
 * (FUNC + une touche) ; un clic ouvre une liste sobre des fonctions des touches (plugin/v3/FctMenu.tsx), un clic sur une
 * ligne la fait. Maj au clavier reste FUNC tenue, pour qui a l'habitude.
 */

let open = false;
const listeners = new Set<() => void>();

export const fctMenu = {
  get: (): boolean => open,
  set(on: boolean): void {
    if (on === open) return;
    open = on;
    listeners.forEach((fn) => fn());
  },
  toggle(): void {
    fctMenu.set(!open);
  },
  subscribe(fn: () => void): () => void {
    listeners.add(fn);
    return () => listeners.delete(fn);
  },
};

/** Etat partage du panneau : notifications et garde des modifications non publiees. */

import React, { createContext, useCallback, useContext, useEffect, useRef, useState } from 'react';

type Tone = 'ok' | 'err' | 'info';
interface Toast { id: number; text: string; tone: Tone }

interface Ctx {
  toast: (text: string, tone?: Tone) => void;
  dirty: boolean;
  setDirty: (d: boolean) => void;
  /** Demande avant de quitter une section non publiee ; true = on peut partir. */
  confirmLeave: () => Promise<boolean>;
}

const PanelCtx = createContext<Ctx | null>(null);
export const usePanel = () => useContext(PanelCtx)!;

export const PanelProvider: React.FC<{ children: React.ReactNode }> = ({ children }) => {
  const [toasts, setToasts] = useState<Toast[]>([]);
  const [dirty, setDirty] = useState(false);
  const [asking, setAsking] = useState(false);
  const resolver = useRef<((ok: boolean) => void) | null>(null);

  const toast = useCallback((text: string, tone: Tone = 'ok') => {
    const id = Date.now() + Math.random();
    setToasts((t) => [...t, { id, text, tone }]);
    window.setTimeout(() => setToasts((t) => t.filter((x) => x.id !== id)), tone === 'err' ? 7000 : 4500);
  }, []);

  const confirmLeave = useCallback(() => {
    if (!dirty) return Promise.resolve(true);
    setAsking(true);
    return new Promise<boolean>((ok) => (resolver.current = ok));
  }, [dirty]);

  useEffect(() => {
    if (!dirty) return;
    const h = (e: BeforeUnloadEvent) => {
      e.preventDefault();
      e.returnValue = '';
    };
    window.addEventListener('beforeunload', h);
    return () => window.removeEventListener('beforeunload', h);
  }, [dirty]);

  const answer = (ok: boolean) => {
    setAsking(false);
    if (ok) setDirty(false);
    resolver.current?.(ok);
    resolver.current = null;
  };

  return (
    <PanelCtx.Provider value={{ toast, dirty, setDirty, confirmLeave }}>
      {children}
      <div className="mma-toasts" aria-live="polite">
        {toasts.map((t) => (
          <div key={t.id} className={`mma-toast ${t.tone}`}>{t.text}</div>
        ))}
      </div>
      {asking && (
        <div className="mma-modal-back" onClick={() => answer(false)}>
          <div className="mma-modal" role="dialog" aria-modal="true" onClick={(e) => e.stopPropagation()}>
            <h3>Modifications non publiées</h3>
            <p>Tu as des changements qui ne sont pas encore en ligne. Les abandonner ?</p>
            <div className="mma-modal-actions">
              <button type="button" className="mma-btn ghost" onClick={() => answer(false)} autoFocus>Rester</button>
              <button type="button" className="mma-btn danger" onClick={() => answer(true)}>Abandonner</button>
            </div>
          </div>
        </div>
      )}
    </PanelCtx.Provider>
  );
};

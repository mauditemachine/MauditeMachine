/** Bio presse (src/data/pressBio.json) : courte et longue en EN / FR / ES, et les lignes de la bio Instagram. */

import React, { useCallback, useEffect, useState } from 'react';
import { loadData, saveData } from './api';
import { usePanel } from './ctx';

type Lang = 'en' | 'fr' | 'es';
interface Bio {
  instagram: string[];
  en: { short: string; long: string[] };
  fr: { short: string; long: string[] };
  es: { short: string; long: string[] };
  [k: string]: unknown;
}
const LANGS: { id: Lang; label: string }[] = [
  { id: 'en', label: 'English' },
  { id: 'fr', label: 'Français' },
  { id: 'es', label: 'Español' },
];

const BioPage: React.FC = () => {
  const { toast, setDirty } = usePanel();
  const [bio, setBio] = useState<Bio | null>(null);
  const [base, setBase] = useState('');
  const [sha, setSha] = useState('');
  const [lang, setLang] = useState<Lang>('en');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');

  const load = useCallback(async () => {
    setError('');
    try {
      const r = await loadData<Bio>('bio');
      setBio(r.data);
      setBase(JSON.stringify(r.data));
      setSha(r.sha);
    } catch (e) {
      setError((e as Error).message);
    }
  }, []);
  useEffect(() => {
    load();
  }, [load]);

  const dirty = !!bio && JSON.stringify(bio) !== base;
  useEffect(() => setDirty(dirty), [dirty, setDirty]);
  useEffect(() => () => setDirty(false), [setDirty]);

  const publish = async () => {
    if (!bio) return;
    setBusy(true);
    try {
      const r = await saveData('bio', bio, sha, 'bio presse');
      setSha(r.sha);
      setBase(JSON.stringify(bio));
      toast('Bio publiée. /press/ et le press kit en ligne se mettent à jour dans 1 à 2 minutes.');
    } catch (e) {
      toast((e as Error).message, 'err');
    } finally {
      setBusy(false);
    }
  };

  if (error) return <div className="mma-empty"><p className="mma-err">{error}</p><button className="mma-btn" onClick={load}>Réessayer</button></div>;
  if (!bio) return <div className="mma-skel big"><i /><i /><i /></div>;

  const b = bio[lang];
  const setLangPart = (patch: Partial<Bio['en']>) => setBio({ ...bio, [lang]: { ...b, ...patch } });
  const words = (t: string) => (t.trim() ? t.trim().split(/\s+/).length : 0);

  return (
    <div>
      <header className="mma-page-head">
        <div>
          <p className="mma-kicker">Boutique & presse</p>
          <h1>Bio presse</h1>
          <p className="mma-intro">La section Bio de /press/ (EN, FR, ES), ses boutons Copy et le bio.txt du press kit.</p>
        </div>
        <div className="mma-head-actions">
          <a className="mma-btn ghost" href="/press/" target="_blank" rel="noreferrer">Voir /press/ ↗</a>
        </div>
      </header>

      {dirty && (
        <div className="mma-pubbar" role="status">
          <span className="mma-pubbar-dot" />
          <span><b>Bio modifiée</b>, pas encore en ligne</span>
          <span className="mma-grow" />
          <button type="button" className="mma-btn ghost sm" onClick={() => setBio(JSON.parse(base))} disabled={busy}>Annuler</button>
          <button type="button" className="mma-btn primary sm" onClick={publish} disabled={busy}>{busy ? 'Publication…' : 'Publier sur le site'}</button>
        </div>
      )}

      <div className="mma-tabs" role="tablist">
        {LANGS.map((l) => (
          <button key={l.id} type="button" role="tab" aria-selected={lang === l.id} className={lang === l.id ? 'is-on' : ''} onClick={() => setLang(l.id)}>
            {l.label}
          </button>
        ))}
      </div>

      <div className="mma-card">
        <div className="mma-field">
          <label className="mma-label" htmlFor="bio-short">Bio courte <span className="mma-count-inline">{b.short.length} caractères</span></label>
          <textarea id="bio-short" rows={3} value={b.short} onChange={(e) => setLangPart({ short: e.target.value })} />
        </div>
        {b.long.map((p, i) => (
          <div className="mma-field" key={i}>
            <label className="mma-label" htmlFor={`bio-long-${i}`}>
              Bio longue, paragraphe {i + 1} <span className="mma-count-inline">{words(p)} mots</span>
              {b.long.length > 1 && (
                <button type="button" className="mma-link danger-text" onClick={() => setLangPart({ long: b.long.filter((_, j) => j !== i) })}>retirer</button>
              )}
            </label>
            <textarea id={`bio-long-${i}`} rows={5} value={p} onChange={(e) => setLangPart({ long: b.long.map((x, j) => (j === i ? e.target.value : x)) })} />
          </div>
        ))}
        <button type="button" className="mma-btn ghost sm" onClick={() => setLangPart({ long: [...b.long, ''] })}>+ Paragraphe</button>
      </div>

      <div className="mma-card">
        <h3 className="mma-card-title">Bio Instagram <span className="mma-hint">(en anglais, une ligne par ligne)</span></h3>
        {bio.instagram.map((line, i) => (
          <div className="mma-field" key={i}>
            <input className="mma-input" value={line} onChange={(e) => setBio({ ...bio, instagram: bio.instagram.map((x, j) => (j === i ? e.target.value : x)) })} />
          </div>
        ))}
      </div>
    </div>
  );
};

export default BioPage;

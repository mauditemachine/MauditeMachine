/**
 * Editeur generique d'une section (shows, discographie, mixtapes, merch, radar) : liste a gauche,
 * formulaire a droite, publication = un commit sur main par l'API, le site se republie tout seul.
 */

import React, { useCallback, useEffect, useMemo, useState } from 'react';
import { useNavigate, useParams } from 'react-router-dom';
import { loadData, saveData, ApiError } from './api';
import { byId, missing, slugify, type Collection, type Item } from './schema';
import { FieldInput } from './Fields';
import { usePanel } from './ctx';

interface Row { k: number; item: Item }
let seq = 1;
const wrap = (items: Item[]): Row[] => items.map((item) => ({ k: seq++, item }));

const Editor: React.FC<{ col: Collection }> = ({ col }) => {
  const { toast, setDirty } = usePanel();
  const [rows, setRows] = useState<Row[] | null>(null);
  const [baseline, setBaseline] = useState<string>('');
  const [original, setOriginal] = useState<unknown>(null);
  const [sha, setSha] = useState('');
  const [error, setError] = useState('');
  const [sel, setSel] = useState<number | null>(null);
  const [q, setQ] = useState('');
  const [busy, setBusy] = useState(false);
  const [publishing, setPublishing] = useState(false);
  const [message, setMessage] = useState('');
  const [confirmDel, setConfirmDel] = useState<number | null>(null);
  const [showErrors, setShowErrors] = useState(false);
  const [mobileForm, setMobileForm] = useState(false);

  const load = useCallback(async () => {
    setError('');
    setRows(null);
    try {
      const r = await loadData<unknown>(col.id);
      const items = col.load(r.data);
      const w = wrap(items);
      setRows(w);
      setOriginal(r.data);
      setSha(r.sha);
      setBaseline(JSON.stringify(items));
      setSel(null);
      setShowErrors(false);
    } catch (e) {
      setError((e as Error).message);
    }
  }, [col]);

  useEffect(() => {
    load();
  }, [load]);

  const items = useMemo(() => rows?.map((r) => r.item) ?? [], [rows]);
  const dirty = rows !== null && JSON.stringify(items) !== baseline;
  useEffect(() => setDirty(dirty), [dirty, setDirty]);
  useEffect(() => () => setDirty(false), [setDirty]);

  const changedKeys = useMemo(() => {
    if (!rows) return new Set<number>();
    const base = JSON.parse(baseline || '[]') as Item[];
    const baseSet = new Set(base.map((b) => JSON.stringify(b)));
    return new Set(rows.filter((r) => !baseSet.has(JSON.stringify(r.item))).map((r) => r.k));
  }, [rows, baseline]);
  const removedCount = useMemo(() => {
    if (!rows) return 0;
    const base = JSON.parse(baseline || '[]') as Item[];
    const now = new Set(items.map((i) => JSON.stringify(i)));
    return Math.max(0, base.filter((b) => !now.has(JSON.stringify(b))).length - changedKeys.size);
  }, [rows, baseline, items, changedKeys]);

  const visible = useMemo(() => {
    if (!rows) return [];
    let list = [...rows];
    if (col.sort) list.sort((a, b) => col.sort!(a.item, b.item));
    const t = q.trim().toLowerCase();
    if (t) list = list.filter((r) => col.searchKeys.some((k) => String(r.item[k] ?? '').toLowerCase().includes(t)));
    return list;
  }, [rows, q, col]);

  const current = rows?.find((r) => r.k === sel) ?? null;
  const invalid = useMemo(() => (rows ?? []).filter((r) => missing(col, r.item).length > 0), [rows, col]);

  const update = (k: number, key: string, v: unknown) =>
    setRows((rs) =>
      rs!.map((r) => {
        if (r.k !== k) return r;
        const next: Item = { ...r.item };
        if (v === undefined) delete next[key];
        else next[key] = v;
        // Nouveau morceau : l'identifiant suit le titre tant qu'il n'a pas ete touche a la main
        if (col.id === 'discography' && key === 'title' && (!r.item.id || r.item.id === slugify(String(r.item.title ?? '')))) next.id = slugify(String(v ?? ''));
        return { ...r, item: next };
      })
    );

  const add = () => {
    const row = { k: seq++, item: col.blank(items) };
    setRows((rs) => [row, ...rs!]);
    setSel(row.k);
    setQ('');
    setMobileForm(true);
  };
  const duplicate = (k: number) => {
    const src = rows!.find((r) => r.k === k)!;
    const copy: Item = JSON.parse(JSON.stringify(src.item));
    if ('id' in copy && typeof copy.id === 'number') copy.id = items.reduce((m, it) => Math.max(m, Number(it.id) || 0), 0) + 1;
    if (col.id === 'discography') copy.id = `${String(copy.id)}-copie`;
    const row = { k: seq++, item: copy };
    setRows((rs) => {
      const i = rs!.findIndex((r) => r.k === k);
      return [...rs!.slice(0, i + 1), row, ...rs!.slice(i + 1)];
    });
    setSel(row.k);
  };
  const remove = (k: number) => {
    setRows((rs) => rs!.filter((r) => r.k !== k));
    setSel(null);
    setConfirmDel(null);
    setMobileForm(false);
  };
  const move = (k: number, d: -1 | 1) =>
    setRows((rs) => {
      const list = [...rs!];
      const i = list.findIndex((r) => r.k === k);
      const j = i + d;
      if (j < 0 || j >= list.length) return list;
      [list[i], list[j]] = [list[j], list[i]];
      return list;
    });
  const revert = () => {
    const base = JSON.parse(baseline) as Item[];
    setRows(wrap(base));
    setSel(null);
    setShowErrors(false);
  };

  const publish = async () => {
    if (invalid.length) {
      setShowErrors(true);
      setSel(invalid[0].k);
      toast(`Champs obligatoires manquants : ${col.label(invalid[0].item)}`, 'err');
      return;
    }
    setBusy(true);
    try {
      let list = items;
      if (col.sortOnSave && col.sort) list = [...items].sort(col.sort);
      const data = col.save(list, original);
      const msg = message.trim() || autoMessage();
      const r = await saveData(col.id, data, sha, msg);
      setSha(r.sha);
      setOriginal(data);
      const reloaded = col.load(data);
      setRows(wrap(reloaded));
      setBaseline(JSON.stringify(reloaded));
      setSel(null);
      setPublishing(false);
      setMessage('');
      toast('Publié. Le site se met à jour dans 1 à 2 minutes.', 'ok');
    } catch (e) {
      const err = e as ApiError;
      toast(err.message, 'err');
    } finally {
      setBusy(false);
    }
  };

  const autoMessage = () => {
    const parts: string[] = [];
    const ch = rows!.filter((r) => changedKeys.has(r.k)).map((r) => col.label(r.item));
    if (ch.length) parts.push(ch.slice(0, 3).join(', ') + (ch.length > 3 ? ` +${ch.length - 3}` : ''));
    if (removedCount) parts.push(`${removedCount} retiré(s)`);
    return parts.join(' ; ');
  };

  if (error) {
    return (
      <div className="mma-empty">
        <p className="mma-err">{error}</p>
        <button type="button" className="mma-btn" onClick={load}>Réessayer</button>
      </div>
    );
  }

  return (
    <div className={`mma-coll${mobileForm && current ? ' show-form' : ''}`}>
      <header className="mma-page-head">
        <div>
          <p className="mma-kicker">{col.group}</p>
          <h1>{col.title}</h1>
          <p className="mma-intro">{col.intro}</p>
        </div>
        <div className="mma-head-actions">
          <a className="mma-btn ghost" href={col.live} target="_blank" rel="noreferrer">Voir sur le site ↗</a>
          <button type="button" className="mma-btn primary" onClick={add} disabled={!rows}>+ Ajouter un {col.singular}</button>
        </div>
      </header>

      {dirty && (
        <div className="mma-pubbar" role="status">
          <span className="mma-pubbar-dot" />
          <span>
            <b>{changedKeys.size + removedCount} modification{changedKeys.size + removedCount > 1 ? 's' : ''}</b> pas encore en ligne
          </span>
          <span className="mma-grow" />
          <button type="button" className="mma-btn ghost sm" onClick={revert} disabled={busy}>Annuler</button>
          <button type="button" className="mma-btn primary sm" onClick={() => setPublishing(true)} disabled={busy}>Publier sur le site</button>
        </div>
      )}

      <div className="mma-split">
        <section className="mma-list" aria-label={`Liste : ${col.title}`}>
          <div className="mma-search">
            <input type="search" placeholder="Rechercher…" value={q} onChange={(e) => setQ(e.target.value)} />
            <span className="mma-count">{rows ? visible.length : '…'}</span>
          </div>
          {!rows ? (
            <div className="mma-skel">{Array.from({ length: 6 }, (_, i) => <i key={i} />)}</div>
          ) : visible.length === 0 ? (
            <p className="mma-none">{q ? 'Aucun résultat.' : `Aucun ${col.singular} pour l'instant.`}</p>
          ) : (
            <ul>
              {visible.map((r) => {
                const b = col.badge?.(r.item);
                const t = col.thumb?.(r.item);
                const bad = showErrors && missing(col, r.item).length > 0;
                return (
                  <li key={r.k}>
                    <button
                      type="button"
                      className={`mma-row${r.k === sel ? ' is-sel' : ''}${bad ? ' is-bad' : ''}`}
                      onClick={() => {
                        setSel(r.k);
                        setMobileForm(true);
                        setConfirmDel(null);
                      }}
                    >
                      {col.thumb && <span className="mma-thumb">{t ? <img src={t} alt="" loading="lazy" /> : null}</span>}
                      <span className="mma-row-text">
                        <span className="mma-row-title">{col.label(r.item)}</span>
                        <span className="mma-row-sub">{col.sub(r.item)}</span>
                      </span>
                      {changedKeys.has(r.k) && <span className="mma-changed" title="Modifié, pas encore publié" />}
                      {b && <span className={`mma-badge ${b.tone}`}>{b.text}</span>}
                    </button>
                  </li>
                );
              })}
            </ul>
          )}
        </section>

        <section className="mma-form" aria-label="Édition">
          {!current ? (
            <div className="mma-placeholder">
              <p>Choisis un {col.singular} dans la liste pour le modifier,</p>
              <p>ou <button type="button" className="mma-link" onClick={add} disabled={!rows}>ajoutes-en un nouveau</button>.</p>
            </div>
          ) : (
            <>
              <div className="mma-form-head">
                <button type="button" className="mma-back" onClick={() => setMobileForm(false)}>← Liste</button>
                <h2>{col.label(current.item)}</h2>
                <div className="mma-form-tools">
                  {!col.sort && (
                    <>
                      <button type="button" className="mma-icon" title="Monter" onClick={() => move(current.k, -1)}>↑</button>
                      <button type="button" className="mma-icon" title="Descendre" onClick={() => move(current.k, 1)}>↓</button>
                    </>
                  )}
                  <button type="button" className="mma-btn ghost sm" onClick={() => duplicate(current.k)}>Dupliquer</button>
                  {confirmDel === current.k ? (
                    <>
                      <button type="button" className="mma-btn danger sm" onClick={() => remove(current.k)}>Confirmer</button>
                      <button type="button" className="mma-btn ghost sm" onClick={() => setConfirmDel(null)}>Non</button>
                    </>
                  ) : (
                    <button type="button" className="mma-btn ghost sm danger-text" onClick={() => setConfirmDel(current.k)}>Supprimer</button>
                  )}
                </div>
              </div>
              <div className="mma-fields">
                {col.fields.map((f) => (
                  <FieldInput
                    key={f.key}
                    field={f}
                    item={current.item}
                    onChange={(key, v) => update(current.k, key, v)}
                    error={showErrors && missing(col, current.item).includes(f.label)}
                  />
                ))}
              </div>
              <p className="mma-hint mma-form-foot">Les changements restent ici tant que tu n'as pas cliqué sur « Publier sur le site ».</p>
            </>
          )}
        </section>
      </div>

      {publishing && (
        <div className="mma-modal-back" onClick={() => !busy && setPublishing(false)}>
          <div className="mma-modal" role="dialog" aria-modal="true" onClick={(e) => e.stopPropagation()}>
            <h3>Publier sur le site</h3>
            <p>
              {changedKeys.size + removedCount} modification{changedKeys.size + removedCount > 1 ? 's' : ''} dans « {col.title} ». Le site se met à jour tout seul en 1 à 2 minutes.
            </p>
            <label className="mma-label" htmlFor="pub-msg">Note (facultatif)</label>
            <input id="pub-msg" className="mma-input" value={message} onChange={(e) => setMessage(e.target.value)} placeholder={autoMessage() || 'Ce qui a changé'} autoFocus />
            <div className="mma-modal-actions">
              <button type="button" className="mma-btn ghost" onClick={() => setPublishing(false)} disabled={busy}>Annuler</button>
              <button type="button" className="mma-btn primary" onClick={publish} disabled={busy}>{busy ? 'Publication…' : 'Publier'}</button>
            </div>
          </div>
        </div>
      )}
    </div>
  );
};

const CollectionPage: React.FC = () => {
  const { section } = useParams();
  const navigate = useNavigate();
  const col = byId(section || '');
  useEffect(() => {
    if (!col) navigate('/admin', { replace: true });
  }, [col, navigate]);
  if (!col) return null;
  return <Editor key={col.id} col={col} />;
};

export default CollectionPage;

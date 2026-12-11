/**
 * /admin/spotify (2026-12-11, Mika : "integrer l'API Spotify for Developers cote serveur uniquement ... un statut de
 * connexion API, un bouton Forcer la synchro et un tableau des releases avec toggle afficher/masquer sur le site public").
 *
 * Tout passe par la fonction mm-admin (supabase/functions/mm-admin, section Spotify) : jeton Client Credentials,
 * cache 24 h, fichier public public/data/spotify.json. Le navigateur ne voit jamais le Client secret.
 */

import React, { useEffect, useMemo, useState } from 'react';
import { disconnectSpotify, loadSpotify, saveSpotifyKeys, setSpotifyHidden, syncSpotify, type SpRelease, type SpotifyState } from './api';
import { usePanel } from './ctx';

const DEFAULT_ARTIST_URL = 'https://open.spotify.com/artist/2FHPGWPEBQbCsgkLP9uuI4';
const REDIRECT = 'https://mauditemachine.com/admin/spotify';

const TYPE_LABEL: Record<string, string> = { album: 'Album', single: 'Single / EP', compilation: 'Compil' };
type Filter = 'all' | 'album' | 'single' | 'compilation' | 'hidden';

const fmtDate = (iso: string | null, withTime = false) => {
  if (!iso) return '-';
  const d = new Date(iso.length === 4 ? `${iso}-01-01` : iso.length === 7 ? `${iso}-01` : iso);
  if (Number.isNaN(d.getTime())) return iso;
  return withTime
    ? d.toLocaleString('fr-CA', { dateStyle: 'medium', timeStyle: 'short' })
    : iso.length === 4 ? iso : d.toLocaleDateString('fr-CA', { dateStyle: 'medium', timeZone: 'UTC' });
};
const fmtDur = (ms: number) => `${Math.floor(ms / 60000)}:${String(Math.round((ms % 60000) / 1000)).padStart(2, '0')}`;

const Ext: React.FC<{ href: string; children: React.ReactNode }> = ({ href, children }) => (
  <a className="mma-ext" href={href} target="_blank" rel="noreferrer">
    {children} ↗
  </a>
);

const Copy: React.FC<{ text: string }> = ({ text }) => {
  const [done, setDone] = useState(false);
  return (
    <div className="mma-copy">
      <code>{text}</code>
      <button
        type="button"
        className="mma-btn ghost sm"
        onClick={() =>
          navigator.clipboard.writeText(text).then(() => {
            setDone(true);
            window.setTimeout(() => setDone(false), 1800);
          })
        }
      >
        {done ? 'Copié' : 'Copier'}
      </button>
    </div>
  );
};

/* ------------------------------ Etat de la connexion ------------------------------ */

const StatusCard: React.FC<{ s: SpotifyState; busy: boolean; onDisconnect: () => void }> = ({ s, busy, onDisconnect }) => {
  const ok = s.configured && s.token.ok === true && !s.error;
  const label = !s.configured
    ? 'non configurée'
    : s.token.ok === false
      ? 'clés refusées'
      : s.error
        ? 'erreur à la dernière synchro'
        : 'connectée';
  return (
    <section className="mma-card">
      <div className="mma-card-row">
        <h2 className="mma-card-title">API Spotify</h2>
        <span className={`mma-status ${ok ? 'on' : ''}`}>
          <span className={`mma-dot ${ok ? 'on' : s.configured ? 'bad' : ''}`} />
          {busy ? 'synchro en cours…' : label}
        </span>
      </div>
      <dl className="mma-sp-facts">
        <div><dt>Clés</dt><dd>{s.source === 'env' ? 'secrets du serveur' : s.source === 'admin' ? `collées ici (${s.clientId})` : '-'}</dd></div>
        <div><dt>Jeton</dt><dd>{s.token.expiresAt ? `renouvelé tout seul, valable jusqu'à ${new Date(s.token.expiresAt).toLocaleTimeString('fr-CA', { timeStyle: 'short' })}` : '-'}</dd></div>
        <div><dt>Dernière synchro</dt><dd>{fmtDate(s.syncedAt, true)}</dd></div>
        <div><dt>Prochaine synchro auto</dt><dd>{s.nextSync ? fmtDate(s.nextSync, true) : '-'}</dd></div>
      </dl>
      {s.token.error && <p className="mma-err">{s.token.error}</p>}
      {s.error && <p className="mma-err">Dernière erreur ({fmtDate(s.errorAt, true)}) : {s.error}</p>}
      {s.publishError && <p className="mma-err">Synchro faite, mais le fichier du site n'a pas pu être écrit : {s.publishError}</p>}
      {s.source === 'admin' && (
        <div className="mma-conn-actions">
          <button type="button" className="mma-btn ghost sm" onClick={onDisconnect}>Retirer les clés</button>
        </div>
      )}
    </section>
  );
};

/* ------------------------------ Premiere configuration ------------------------------ */

const Setup: React.FC<{ onSaved: (s: SpotifyState) => void }> = ({ onSaved }) => {
  const { toast } = usePanel();
  const [id, setId] = useState('');
  const [secret, setSecret] = useState('');
  const [artist, setArtist] = useState(DEFAULT_ARTIST_URL);
  const [busy, setBusy] = useState(false);
  return (
    <section className="mma-card">
      <h2 className="mma-card-title">Brancher Spotify (une seule fois)</h2>
      <ol className="mma-steps">
        <li>
          <b>Ouvre le tableau de bord.</b> <Ext href="https://developer.spotify.com/dashboard">developer.spotify.com/dashboard</Ext>, connecte-toi avec ton
          compte Spotify (il doit être Premium), accepte les conditions si on te les demande.
        </li>
        <li>
          <b>Crée l'appli.</b> Bouton <b>Create app</b> en haut à droite. App name : <code>Maudite Machine Admin</code>, App description :{' '}
          <code>Catalogue du site</code>, Redirect URIs (obligatoire mais pas utilisé) :
          <Copy text={REDIRECT} />
          puis <b>Add</b>. Sous « Which API/SDKs are you planning to use? », coche <b>Web API</b>, coche l'acceptation des conditions, <b>Save</b>.
        </li>
        <li>
          <b>Copie les deux clés.</b> Sur la page de l'appli, <b>Settings</b> en haut à droite : copie le <b>Client ID</b>, puis clique{' '}
          <b>View client secret</b> et copie le <b>Client secret</b>. Colle-les ici :
        </li>
        <li>
          <form
            className="mma-sp-form"
            onSubmit={async (e) => {
              e.preventDefault();
              setBusy(true);
              try {
                onSaved(await saveSpotifyKeys(id.trim(), secret.trim(), artist.trim()));
                toast('Spotify est branché, première synchro faite.');
              } catch (err) {
                toast((err as Error).message, 'err');
              } finally {
                setBusy(false);
              }
            }}
          >
            <label className="mma-field">
              <span className="mma-label">Client ID</span>
              <input value={id} onChange={(e) => setId(e.target.value)} autoComplete="off" spellCheck={false} placeholder="32 caractères" />
            </label>
            <label className="mma-field">
              <span className="mma-label">Client secret</span>
              <input type="password" value={secret} onChange={(e) => setSecret(e.target.value)} autoComplete="off" placeholder="32 caractères" />
            </label>
            <label className="mma-field mma-sp-wide">
              <span className="mma-label">Profil artiste Spotify</span>
              <input value={artist} onChange={(e) => setArtist(e.target.value)} autoComplete="off" spellCheck={false} />
            </label>
            <button className="mma-btn primary" disabled={busy || !id || !secret}>{busy ? 'Vérification et synchro…' : 'Enregistrer et synchroniser'}</button>
          </form>
        </li>
      </ol>
      <p className="mma-hint">Les clés restent sur le serveur de l'admin, jamais dans le site ni dans GitHub.</p>
    </section>
  );
};

/* ------------------------------ Profil + Top Tracks ------------------------------ */

const Profile: React.FC<{ s: SpotifyState }> = ({ s }) => {
  const a = s.data?.artist;
  if (!a) return null;
  const img = a.images[0];
  const gone = 'retiré par Spotify';
  return (
    <section className="mma-card mma-sp-profile">
      {img && (
        <a href={img.url} target="_blank" rel="noreferrer" className="mma-sp-avatar" title={`Image HD ${img.width ?? ''} px`}>
          <img src={img.url} alt={a.name} />
        </a>
      )}
      <div className="mma-sp-profile-body">
        <p className="mma-card-kicker">Profil artiste</p>
        <h2>{a.name}</h2>
        <div className="mma-sp-nums">
          <div><b>{a.followers != null ? a.followers.toLocaleString('fr-CA') : '-'}</b><span>followers{a.followers == null ? ` (${gone})` : ''}</span></div>
          <div><b>{a.popularity != null ? `${a.popularity}/100` : '-'}</b><span>popularité{a.popularity == null ? ` (${gone})` : ''}</span></div>
          <div><b>{s.data!.releases.length}</b><span>sorties</span></div>
          <div><b>{s.data!.releases.reduce((n, r) => n + r.tracks.length, 0)}</b><span>titres</span></div>
        </div>
        <p className="mma-hint">
          Genres : {a.genres.length ? a.genres.join(', ') : 'aucun donné par Spotify'} · <Ext href={a.url}>Ouvrir sur Spotify</Ext>
        </p>
      </div>
    </section>
  );
};

const TopTracks: React.FC<{ s: SpotifyState }> = ({ s }) => {
  const d = s.data;
  if (!d) return null;
  return (
    <section className="mma-card">
      <h2 className="mma-card-title">Top Tracks</h2>
      {d.topTracks && d.topTracks.length ? (
        <ol className="mma-sp-top">
          {d.topTracks.map((t) => (
            <li key={t.id}>
              {t.image ? <img src={t.image} alt="" /> : <span className="mma-sp-ph" />}
              <a href={t.url} target="_blank" rel="noreferrer">{t.name}</a>
              <span className="mma-hint">{t.album}</span>
              <span className="mma-sp-mono">{t.isrc ?? ''}</span>
              <span className="mma-hint">{fmtDur(t.durationMs)}</span>
            </li>
          ))}
        </ol>
      ) : (
        <p className="mma-hint">{d.topTracksNote ?? 'Aucun titre renvoyé.'} Les écoutes par titre sont dans Spotify for Artists.</p>
      )}
    </section>
  );
};

/* ------------------------------ Tableau des releases ------------------------------ */

const ReleaseRow: React.FC<{ r: SpRelease; visible: boolean; changed: boolean; onToggle: () => void }> = ({ r, visible, changed, onToggle }) => {
  const [open, setOpen] = useState(false);
  const cover = r.images[r.images.length > 1 ? 1 : 0] ?? r.images[0];
  const isrcs = r.tracks.map((t) => t.isrc).filter(Boolean) as string[];
  return (
    <>
      <tr className={visible ? '' : 'is-hidden'}>
        <td>
          {cover ? (
            <a href={r.images[0].url} target="_blank" rel="noreferrer" title="Pochette HD">
              <img className="mma-sp-cover" src={cover.url} alt="" loading="lazy" />
            </a>
          ) : <span className="mma-sp-ph" />}
        </td>
        <td>
          <button type="button" className="mma-sp-title" onClick={() => setOpen((v) => !v)} aria-expanded={open}>
            {r.name}
          </button>
          <span className="mma-hint">{r.artists.join(', ')} · {r.totalTracks} titre{r.totalTracks > 1 ? 's' : ''}</span>
        </td>
        <td><span className="mma-badge">{TYPE_LABEL[r.type] ?? r.type}</span></td>
        <td className="mma-sp-nowrap">{fmtDate(r.date)}</td>
        <td className="mma-sp-mono">
          {isrcs[0] ?? '-'}
          {isrcs.length > 1 && <button type="button" className="mma-link" onClick={() => setOpen(true)}> +{isrcs.length - 1}</button>}
          {r.upc && <span className="mma-hint">UPC {r.upc}</span>}
        </td>
        <td><Ext href={r.url}>Spotify</Ext></td>
        <td>
          <label className="mma-switch" title={visible ? 'Affichée sur le site' : 'Masquée sur le site'}>
            <input type="checkbox" checked={visible} onChange={onToggle} aria-label={`Afficher ${r.name} sur le site`} />
            <i />
          </label>
          {changed && <span className="mma-changed" title="Pas encore publié" />}
        </td>
      </tr>
      {open && (
        <tr className="mma-sp-tracks">
          <td />
          <td colSpan={6}>
            <ol>
              {r.tracks.map((t) => (
                <li key={t.id}>
                  <a href={t.url} target="_blank" rel="noreferrer">{t.name}</a>
                  <span className="mma-sp-mono">{t.isrc ?? 'ISRC ?'}</span>
                  <span className="mma-hint">{fmtDur(t.durationMs)}</span>
                </li>
              ))}
            </ol>
          </td>
        </tr>
      )}
    </>
  );
};

const Releases: React.FC<{ s: SpotifyState; onPublished: (s: SpotifyState) => void }> = ({ s, onPublished }) => {
  const { toast, setDirty } = usePanel();
  const [hidden, setHidden] = useState<Set<string>>(() => new Set(s.hidden));
  const [filter, setFilter] = useState<Filter>('all');
  const [q, setQ] = useState('');
  const [busy, setBusy] = useState(false);
  const saved = useMemo(() => new Set(s.hidden), [s.hidden]);
  useEffect(() => setHidden(new Set(s.hidden)), [s.hidden]);

  const releases = s.data?.releases ?? [];
  const changed = releases.filter((r) => hidden.has(r.id) !== saved.has(r.id));
  useEffect(() => {
    setDirty(changed.length > 0);
    return () => setDirty(false);
  }, [changed.length, setDirty]);

  const list = releases.filter((r) => {
    if (filter === 'hidden' ? !hidden.has(r.id) : filter !== 'all' && r.type !== filter) return false;
    return !q || `${r.name} ${r.tracks.map((t) => `${t.name} ${t.isrc ?? ''}`).join(' ')} ${r.upc ?? ''}`.toLowerCase().includes(q.toLowerCase());
  });
  const count = (f: Filter) => (f === 'all' ? releases.length : f === 'hidden' ? hidden.size : releases.filter((r) => r.type === f).length);

  const toggle = (id: string) =>
    setHidden((h) => {
      const n = new Set(h);
      if (n.has(id)) n.delete(id);
      else n.add(id);
      return n;
    });

  const publish = async () => {
    setBusy(true);
    try {
      const r = await setSpotifyHidden([...hidden]);
      onPublished(r);
      toast(r.commit ? 'Publié : le site se met à jour dans 1 à 2 minutes.' : 'Rien à changer sur le site.');
    } catch (e) {
      toast((e as Error).message, 'err');
    } finally {
      setBusy(false);
    }
  };

  if (!releases.length) return null;
  return (
    <section className="mma-card mma-sp-rel">
      {changed.length > 0 && (
        <div className="mma-pubbar" role="status">
          <span className="mma-pubbar-dot" />
          <span>
            <b>{changed.length} changement{changed.length > 1 ? 's' : ''}</b> pas encore sur le site
          </span>
          <span className="mma-grow" />
          <button type="button" className="mma-btn ghost sm" onClick={() => setHidden(new Set(saved))} disabled={busy}>Annuler</button>
          <button type="button" className="mma-btn primary sm" onClick={publish} disabled={busy}>{busy ? 'Publication…' : 'Publier'}</button>
        </div>
      )}
      <div className="mma-card-row">
        <h2 className="mma-card-title">Releases</h2>
        <span className="mma-hint">{releases.length - hidden.size} affichée{releases.length - hidden.size > 1 ? 's' : ''} sur le site, {hidden.size} masquée{hidden.size > 1 ? 's' : ''}</span>
      </div>
      <div className="mma-sp-tools">
        <div className="mma-sizes" role="group" aria-label="Filtrer">
          {(['all', 'album', 'single', 'compilation', 'hidden'] as Filter[]).map((f) => (
            <button key={f} type="button" className={`mma-size${filter === f ? ' is-on' : ''}`} onClick={() => setFilter(f)}>
              {f === 'all' ? 'Toutes' : f === 'hidden' ? 'Masquées' : TYPE_LABEL[f]} {count(f)}
            </button>
          ))}
        </div>
        <input className="mma-input mma-sp-search" placeholder="Titre, ISRC, UPC…" value={q} onChange={(e) => setQ(e.target.value)} />
      </div>
      <div className="mma-sp-scroll">
        <table className="mma-sp-table">
          <thead>
            <tr>
              <th />
              <th>Titre</th>
              <th>Type</th>
              <th>Date</th>
              <th>ISRC</th>
              <th>Lien</th>
              <th>Site</th>
            </tr>
          </thead>
          <tbody>
            {list.map((r) => (
              <ReleaseRow key={r.id} r={r} visible={!hidden.has(r.id)} changed={hidden.has(r.id) !== saved.has(r.id)} onToggle={() => toggle(r.id)} />
            ))}
          </tbody>
        </table>
        {!list.length && <p className="mma-none">Aucune sortie.</p>}
      </div>
      <p className="mma-hint">Le site lit /{s.publicPath.replace(/^public\//, '')} : seules les sorties affichées y sont.</p>
    </section>
  );
};

/* ------------------------------ Page ------------------------------ */

const SpotifyPage: React.FC = () => {
  const { toast } = usePanel();
  const [s, setS] = useState<SpotifyState | null>(null);
  const [err, setErr] = useState('');
  const [busy, setBusy] = useState(true);

  useEffect(() => {
    loadSpotify().then(setS, (e) => setErr(e.message)).finally(() => setBusy(false));
  }, []);

  const force = async () => {
    setBusy(true);
    try {
      const r = await syncSpotify();
      setS(r);
      toast(r.error ? `Synchro refusée : ${r.error}` : 'Synchro faite.', r.error ? 'err' : 'ok');
    } catch (e) {
      toast((e as Error).message, 'err');
    } finally {
      setBusy(false);
    }
  };

  const disconnect = async () => {
    try {
      setS(await disconnectSpotify());
      toast('Clés retirées.');
    } catch (e) {
      toast((e as Error).message, 'err');
    }
  };

  if (err) return <p className="mma-err">{err}</p>;
  if (!s) return <div className="mma-skel"><i /><i /><i /></div>;

  return (
    <div className="mma-sp">
      <div className="mma-page-head">
        <div>
          <p className="mma-kicker">Musique</p>
          <h1>Spotify</h1>
          <p className="mma-intro">Profil, catalogue et Top Tracks, relus tout seuls toutes les 24 h.</p>
        </div>
        {s.configured && (
          <div className="mma-head-actions">
            <button type="button" className="mma-btn primary" onClick={force} disabled={busy}>
              {busy ? 'Synchro…' : 'Forcer la synchro'}
            </button>
          </div>
        )}
      </div>

      <StatusCard s={s} busy={busy} onDisconnect={disconnect} />
      {!s.configured && <Setup onSaved={setS} />}
      <Profile s={s} />
      <Releases s={s} onPublished={setS} />
      <TopTracks s={s} />
    </div>
  );
};

export default SpotifyPage;

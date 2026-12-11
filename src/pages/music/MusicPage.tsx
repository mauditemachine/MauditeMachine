/**
 * TRACKS et MIXTAPES en page a part (2026-11-28, Mika : "MMDECK enleve le du site et le mix aussi ... je veux une page
 * dedie pour les track et mixtape en desktop on affiche les deux en mobile separee") : /tracks/ et /mixtapes/ (et les
 * pages des morceaux, /tracks/<morceau>/), hors de la machine, dans la coquille du site (SiteShell).
 *
 * En haut, le lecteur simple : pochette, titre, PRECEDENT, LECTURE / PAUSE, SUIVANT, la position, Buy. Sur ordi, les
 * deux listes cote a cote (TRACKS | MIXTAPES) ; au telephone, la liste de l'adresse seule et un lien vers l'autre.
 * Le moteur : le lecteur SoundCloud du site (v2 AudioPlayerContext, le widget), rien de la machine.
 */

import React, { useEffect, useMemo, useState } from 'react';
import { useLocation } from 'react-router-dom';
import { AudioPlayerProvider, useAudioPlayer } from '../../v2/context/AudioPlayerContext';
import { SiteShell } from '../site/SiteShell';
import { MUSIC_MIXTAPES, MUSIC_TRACKS, queueOf, type MusicItem } from './musicData';
import '../site/site.css';
import './music.css';

const fmt = (s: number): string => {
  if (!Number.isFinite(s) || s <= 0) return '0:00';
  const t = Math.floor(s);
  const h = Math.floor(t / 3600);
  const m = Math.floor((t % 3600) / 60);
  const sec = String(t % 60).padStart(2, '0');
  return h ? `${h}:${String(m).padStart(2, '0')}:${sec}` : `${m}:${sec}`;
};

const Cover: React.FC<{ src: string | null; size: number; className: string }> = ({ src, size, className }) =>
  src ? <img className={className} src={src} width={size} height={size} alt="" loading="lazy" decoding="async" draggable={false} /> : <span className={`${className} mmm-blank`} aria-hidden="true" />;

const PlayIcon: React.FC = () => (
  <svg viewBox="0 0 24 24" width="26" height="26" aria-hidden="true" focusable="false">
    <path d="M8 5.5v13l10.5-6.5z" fill="currentColor" />
  </svg>
);
const PauseIcon: React.FC = () => (
  <svg viewBox="0 0 24 24" width="26" height="26" aria-hidden="true" focusable="false">
    <path d="M7 5.5h3.6v13H7zM13.4 5.5H17v13h-3.6z" fill="currentColor" />
  </svg>
);
const SkipIcon: React.FC<{ back?: boolean }> = ({ back }) => (
  <svg viewBox="0 0 24 24" width="22" height="22" aria-hidden="true" focusable="false" style={back ? { transform: 'scaleX(-1)' } : undefined}>
    <path d="M6 6.5v11l8.5-5.5zM16.5 6.5h2.2v11h-2.2z" fill="currentColor" />
  </svg>
);

const ALL = [...MUSIC_TRACKS, ...MUSIC_MIXTAPES];

const Player: React.FC<{ fallback: MusicItem; fallbackQueue: MusicItem[] }> = ({ fallback, fallbackQueue }) => {
  const p = useAudioPlayer();
  const shown = (p.current && ALL.find((i) => i.id === p.current?.id)) || fallback;
  const busy = p.playing && p.current?.id === shown.id;
  return (
    <section className="mmm-player" aria-label="Player">
      <Cover src={shown.cover} size={96} className="mmm-player-cover" />
      <div className="mmm-player-body">
        <p className="mmm-player-title">{shown.title}</p>
        <p className="mmm-player-meta">{shown.meta}</p>
        <div className="mmm-player-ctrl">
          <button type="button" className="mmm-ico" aria-label="Previous" onClick={() => p.prev()} disabled={!p.current}>
            <SkipIcon back />
          </button>
          <button
            type="button"
            className="mmm-play"
            aria-label={`${busy ? 'Pause' : 'Play'} ${shown.title}`}
            onClick={() => (p.current?.id === shown.id ? p.toggle() : p.play(shown.track, queueOf(fallbackQueue)))}
          >
            {busy ? <PauseIcon /> : <PlayIcon />}
          </button>
          <button type="button" className="mmm-ico" aria-label="Next" onClick={() => p.next()} disabled={!p.current}>
            <SkipIcon />
          </button>
          {shown.buy && (
            <a className="mmm-buy" href={shown.buy} target="_blank" rel="noopener noreferrer">
              Buy ↗
            </a>
          )}
        </div>
        <div className="mmm-pos">
          <input
            type="range"
            min={0}
            max={1000}
            value={p.current?.id === shown.id ? Math.round(p.progress * 1000) : 0}
            disabled={p.current?.id !== shown.id}
            aria-label={`Position in ${shown.title}`}
            onChange={(e) => p.seek(Number(e.target.value) / 1000)}
          />
          <span className="mmm-time">
            {fmt(p.current?.id === shown.id ? p.progress * p.duration : 0)} / {p.current?.id === shown.id ? fmt(p.duration) : '-:--'}
          </span>
        </div>
        {p.notice && <p className="mmm-notice">Skipped: {p.notice}</p>}
      </div>
    </section>
  );
};

/* RELEASES (2026-12-11, option A) : la discographie publiee par /admin/spotify
 * (public/data/spotify.json, releases masquees deja retirees). Rien si le fichier manque. */
type SpRel = { id: string; name: string; type: string; date: string; url: string; cover: string | null; coverSmall: string | null; tracks?: unknown[] };
type SpData = { artist?: { url?: string }; releases?: SpRel[] };
const RELEASES_FIRST = 12;

const relKind = (r: SpRel) => (r.type === 'album' ? 'Album' : r.type === 'compilation' ? 'Compilation' : (r.tracks?.length ?? 1) > 1 ? 'EP' : 'Single');

const Releases: React.FC = () => {
  const [data, setData] = useState<SpData | null>(null);
  const [all, setAll] = useState(false);
  useEffect(() => {
    let on = true;
    fetch('/data/spotify.json', { cache: 'no-cache' })
      .then((r) => (r.ok ? r.json() : null))
      .then((d) => on && setData(d))
      .catch(() => undefined);
    return () => {
      on = false;
    };
  }, []);
  const rels = data?.releases ?? [];
  if (!rels.length) return null;
  const shown = all ? rels : rels.slice(0, RELEASES_FIRST);
  return (
    <section className="mmm-rel" id="releases" aria-labelledby="releases-h">
      <div className="mmm-rel-head">
        <h2 className="mms-k" id="releases-h">
          Releases <span className="mmm-count">{rels.length}</span>
        </h2>
        {data?.artist?.url && (
          <a className="mmm-rel-sp" href={data.artist.url} target="_blank" rel="noopener noreferrer">
            Spotify ↗
          </a>
        )}
      </div>
      <ul className="mmm-rel-grid">
        {shown.map((r) => (
          <li key={r.id}>
            <a className="mmm-rel-card" href={r.url} target="_blank" rel="noopener noreferrer">
              {r.cover ? <img src={r.cover} alt="" loading="lazy" width={300} height={300} /> : <span className="mmm-rel-blank" />}
              <span className="mmm-rel-title">{r.name}</span>
              <span className="mmm-rel-meta">
                {relKind(r)} · {r.date.slice(0, 4)}
              </span>
            </a>
          </li>
        ))}
      </ul>
      {rels.length > RELEASES_FIRST && (
        <button type="button" className="mmm-rel-more" onClick={() => setAll((v) => !v)}>
          {all ? 'Show less' : `Show all ${rels.length}`}
        </button>
      )}
    </section>
  );
};

const List: React.FC<{ id: string; title: string; items: readonly MusicItem[] }> = ({ id, title, items }) => {
  const p = useAudioPlayer();
  const queue = useMemo(() => queueOf(items), [items]);
  return (
    <section className="mmm-col" id={id} aria-labelledby={`${id}-h`}>
      <h2 className="mms-k" id={`${id}-h`}>
        {title} <span className="mmm-count">{items.length}</span>
      </h2>
      <ol className="mmm-list">
        {items.map((it) => {
          const current = p.current?.id === it.id;
          const on = current && p.playing;
          return (
            <li key={it.id} data-current={current ? '1' : undefined}>
              {it.playable ? (
                <button type="button" className="mmm-row" aria-current={current ? 'true' : undefined} onClick={() => (current ? p.toggle() : p.play(it.track, queue))}>
                  <Cover src={it.cover} size={52} className="mmm-row-cover" />
                  <span className="mmm-row-text">
                    <span className="mmm-row-title">{it.title}</span>
                    <span className="mmm-row-meta">{it.meta}</span>
                  </span>
                  <span className="mmm-row-state" aria-hidden="true">
                    {on ? <PauseIcon /> : <PlayIcon />}
                  </span>
                </button>
              ) : (
                <a className="mmm-row" href={it.buy ?? it.link} target="_blank" rel="noopener noreferrer">
                  <Cover src={it.cover} size={52} className="mmm-row-cover" />
                  <span className="mmm-row-text">
                    <span className="mmm-row-title">{it.title}</span>
                    <span className="mmm-row-meta">On Bandcamp</span>
                  </span>
                  <span className="mmm-row-state" aria-hidden="true">
                    ↗
                  </span>
                </a>
              )}
            </li>
          );
        })}
      </ol>
    </section>
  );
};

const WIDE = '(min-width: 900px)';

const MusicInner: React.FC = () => {
  const { pathname } = useLocation();
  const mix = pathname.toLowerCase().startsWith('/mixtapes');
  const [wide, setWide] = useState(() => (typeof window === 'undefined' ? true : window.matchMedia(WIDE).matches));
  useEffect(() => {
    const mq = window.matchMedia(WIDE);
    const on = (): void => setWide(mq.matches);
    mq.addEventListener('change', on);
    return () => mq.removeEventListener('change', on);
  }, []);
  // Une page de morceau (/tracks/<morceau>/) : ce morceau en tete du lecteur
  const slug = /^\/tracks\/([a-z0-9-]+)\/?$/i.exec(pathname)?.[1]?.toLowerCase();
  const picked = slug ? MUSIC_TRACKS.find((t) => t.id === slug) : undefined;
  const list = mix ? MUSIC_MIXTAPES : MUSIC_TRACKS;
  const first = picked ?? list.find((i) => i.playable) ?? list[0];
  return (
    <SiteShell current={mix ? '/mixtapes/' : '/tracks/'}>
      <div className="mms-up-head">
        <h1 className="mms-title">{wide ? 'Tracks & Mixtapes' : mix ? 'Mixtapes' : 'Tracks'}</h1>
        {!wide && (
          <a className="mms-k" href={mix ? '/tracks/' : '/mixtapes/'}>
            {mix ? 'Tracks' : 'Mixtapes'} →
          </a>
        )}
      </div>
      <Player fallback={first} fallbackQueue={[...list]} />
      <Releases />
      {wide ? (
        <div className="mmm-cols">
          <List id="tracks" title="Tracks" items={MUSIC_TRACKS} />
          <List id="mixtapes" title="Mixtapes" items={MUSIC_MIXTAPES} />
        </div>
      ) : mix ? (
        <List id="mixtapes" title="Mixtapes" items={MUSIC_MIXTAPES} />
      ) : (
        <List id="tracks" title="Tracks" items={MUSIC_TRACKS} />
      )}
    </SiteShell>
  );
};

const MusicPage: React.FC = () => (
  <AudioPlayerProvider>
    <MusicInner />
  </AudioPlayerProvider>
);

export default MusicPage;

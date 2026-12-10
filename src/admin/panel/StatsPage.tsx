/**
 * Stats du panneau /admin (2026-12-10, Mika : "completer au maximum les statistiques").
 *
 * Deux familles de chiffres :
 * - Diffusion : public/data/stats-public.json, un releve par jour (cron .github/workflows/stats.yml,
 *   scripts/fetch-stats.mjs) : YouTube, SoundCloud (profil public), Spotify (auditeurs mensuels), telechargements
 *   des VST3 (releases GitHub -public), et Instagram / Facebook / Google Analytics quand leurs cles existent.
 * - Carriere et catalogue : calcules ici depuis les fichiers du site (shows, morceaux, mixtapes).
 */

import React, { useEffect, useMemo, useState } from 'react';
import discography from '../../v2/data/discography.json';
import mixtapes from '../../v2/data/mixtapes.json';

/* ------------------------------ types souples ------------------------------ */

type Src = { status?: string; error?: string; source?: string; [k: string]: unknown };
interface Snap {
  generatedAt: string;
  youtube?: Src & { subscribers?: number; totalViews?: number; videoCount?: number; videos?: Video[] };
  spotify?: Src & { followers?: number; monthlyListeners?: number; popularity?: number };
  soundcloud?: Src & { followers?: number; trackCount?: number; playlistCount?: number; tracks?: { title: string; plays: number; likes: number }[] };
  instagram?: Src & { followers?: number };
  facebook?: Src & { followers?: number };
  ga4?: Src & { users?: number; sessions?: number; pageViews?: number; countries?: KV[]; cities?: KV[]; channels?: KV[]; topPages?: KV[] };
  vst3?: Src & { total?: number; files?: { plugin: string; name: string; os: string; downloads: number }[] };
  youtubeGeo?: Src & { countries?: Record<string, number> };
}
interface Video { id: string; title: string; publishedAt: string; thumbnail: string; views: number; likes: number; comments: number }
interface KV { key: string; value: number }
interface Show { date: string; name: string; venue?: string; city?: string }

/* ------------------------------ outils ------------------------------ */

const nf = new Intl.NumberFormat('fr-CA');
const fmt = (n: number | null | undefined) => (n == null ? '-' : nf.format(Math.round(n)));
const today = () => new Date().toISOString().slice(0, 10);
const ok = (s?: Src) => s?.status === 'ok';

/** Un releve par jour (le dernier de la journee). */
function daily(snaps: Snap[]): Snap[] {
  const byDay = new Map<string, Snap>();
  for (const s of snaps) byDay.set(s.generatedAt.slice(0, 10), s);
  return [...byDay.values()].sort((a, b) => a.generatedAt.localeCompare(b.generatedAt));
}

type Metric = { id: string; label: string; get: (s: Snap) => number | undefined };
const METRICS: Metric[] = [
  { id: 'yt-subs', label: 'Abonnés YouTube', get: (s) => (ok(s.youtube) ? s.youtube!.subscribers : undefined) },
  { id: 'yt-views', label: 'Vues YouTube', get: (s) => (ok(s.youtube) ? s.youtube!.totalViews : undefined) },
  { id: 'sc', label: 'Abonnés SoundCloud', get: (s) => (ok(s.soundcloud) ? s.soundcloud!.followers : undefined) },
  { id: 'sp', label: 'Auditeurs Spotify', get: (s) => (ok(s.spotify) ? s.spotify!.monthlyListeners ?? s.spotify!.followers : undefined) },
  { id: 'vst', label: 'Téléchargements VST3', get: (s) => (ok(s.vst3) ? s.vst3!.total : undefined) },
  { id: 'ig', label: 'Abonnés Instagram', get: (s) => (ok(s.instagram) ? s.instagram!.followers : undefined) },
];

/** Valeur et ecart sur N jours d'une serie. */
function trend(days: Snap[], m: Metric, span: number) {
  const pts = days.map((s) => ({ t: s.generatedAt, v: m.get(s) })).filter((p): p is { t: string; v: number } => typeof p.v === 'number');
  if (!pts.length) return { now: null as number | null, delta: null as number | null, pts };
  const now = pts[pts.length - 1];
  const limit = new Date(new Date(now.t).getTime() - span * 86400000).toISOString();
  const before = [...pts].reverse().find((p) => p.t <= limit) ?? (pts.length > 1 ? pts[0] : null);
  return { now: now.v, delta: before ? now.v - before.v : null, pts };
}

const durMin = (d: string) => {
  const p = d.split(':').map(Number);
  return p.length === 3 ? p[0] * 60 + p[1] + p[2] / 60 : p[0] + (p[1] ?? 0) / 60;
};

/* ------------------------------ graphiques ------------------------------ */

const LineChart: React.FC<{ pts: { t: string; v: number }[] }> = ({ pts }) => {
  const [hover, setHover] = useState<number | null>(null);
  if (pts.length < 2) return <p className="mma-hint mma-chart-empty">Pas encore assez de relevés : la courbe se remplit chaque jour.</p>;
  const W = 760, H = 220, P = { l: 48, r: 14, t: 14, b: 26 };
  const vs = pts.map((p) => p.v);
  let lo = Math.min(...vs), hi = Math.max(...vs);
  if (lo === hi) { lo -= 1; hi += 1; }
  const pad = (hi - lo) * 0.08;
  lo = Math.max(0, lo - pad); hi += pad;
  const t0 = new Date(pts[0].t).getTime(), t1 = new Date(pts[pts.length - 1].t).getTime();
  const x = (t: string) => P.l + ((new Date(t).getTime() - t0) / Math.max(1, t1 - t0)) * (W - P.l - P.r);
  const y = (v: number) => P.t + (1 - (v - lo) / (hi - lo)) * (H - P.t - P.b);
  const d = pts.map((p, i) => `${i ? 'L' : 'M'}${x(p.t).toFixed(1)},${y(p.v).toFixed(1)}`).join('');
  const area = `${d}L${x(pts[pts.length - 1].t).toFixed(1)},${H - P.b}L${P.l},${H - P.b}Z`;
  const ticks = [lo, (lo + hi) / 2, hi];
  const months: { t: string; label: string }[] = [];
  let lastM = '';
  for (const p of pts) {
    const m = p.t.slice(0, 7);
    if (m !== lastM) { months.push({ t: p.t, label: new Date(p.t).toLocaleDateString('fr-CA', { month: 'short' }) }); lastM = m; }
  }
  const h = hover != null ? pts[hover] : null;
  return (
    <div className="mma-chart">
      <svg
        viewBox={`0 0 ${W} ${H}`}
        onMouseMove={(e) => {
          const r = (e.currentTarget as SVGSVGElement).getBoundingClientRect();
          const px = ((e.clientX - r.left) / r.width) * W;
          let best = 0;
          pts.forEach((p, i) => { if (Math.abs(x(p.t) - px) < Math.abs(x(pts[best].t) - px)) best = i; });
          setHover(best);
        }}
        onMouseLeave={() => setHover(null)}
      >
        <defs>
          <linearGradient id="mma-area" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0" stopColor="#f2c230" stopOpacity="0.22" />
            <stop offset="1" stopColor="#f2c230" stopOpacity="0" />
          </linearGradient>
        </defs>
        {ticks.map((v) => (
          <g key={v}>
            <line x1={P.l} x2={W - P.r} y1={y(v)} y2={y(v)} stroke="#26241f" />
            <text x={P.l - 8} y={y(v) + 4} textAnchor="end" fill="#5f5b53" fontSize="11">{fmt(v)}</text>
          </g>
        ))}
        {months.map((m) => (
          <text key={m.t} x={x(m.t)} y={H - 6} fill="#5f5b53" fontSize="11">{m.label}</text>
        ))}
        <path d={area} fill="url(#mma-area)" />
        <path d={d} fill="none" stroke="#f2c230" strokeWidth="2" strokeLinejoin="round" />
        {h && (
          <g>
            <line x1={x(h.t)} x2={x(h.t)} y1={P.t} y2={H - P.b} stroke="#34312a" />
            <circle cx={x(h.t)} cy={y(h.v)} r="4" fill="#f2c230" />
          </g>
        )}
      </svg>
      {h && (
        <div className="mma-chart-tip">
          <b>{fmt(h.v)}</b> · {new Date(h.t).toLocaleDateString('fr-CA', { day: 'numeric', month: 'long', year: 'numeric' })}
        </div>
      )}
    </div>
  );
};

const Bars: React.FC<{ rows: { label: string; value: number; sub?: string }[]; max?: number }> = ({ rows, max }) => {
  const top = max ?? Math.max(1, ...rows.map((r) => r.value));
  return (
    <div className="mma-bars">
      {rows.map((r) => (
        <div key={r.label} className="mma-bar">
          <span className="mma-bar-l" title={r.label}>{r.label}</span>
          <span className="mma-bar-t"><i style={{ width: `${(r.value / top) * 100}%` }} /></span>
          <span className="mma-bar-v">{fmt(r.value)}{r.sub && <small> {r.sub}</small>}</span>
        </div>
      ))}
    </div>
  );
};

const Tile: React.FC<{ label: string; value: number | null; delta?: number | null; sub?: string; off?: string }> = ({ label, value, delta, sub, off }) => (
  <div className={`mma-kpi${value == null ? ' is-off' : ''}`}>
    <span className="mma-kpi-l">{label}</span>
    <span className="mma-kpi-n">{value == null ? '-' : fmt(value)}</span>
    {value == null ? (
      <span className="mma-kpi-s">{off ?? 'pas encore branché'}</span>
    ) : delta != null ? (
      <span className={`mma-kpi-s ${delta > 0 ? 'up' : delta < 0 ? 'down' : ''}`}>
        {delta > 0 ? '+' : ''}{fmt(delta)} en 30 jours
      </span>
    ) : (
      sub && <span className="mma-kpi-s">{sub}</span>
    )}
  </div>
);

/* ------------------------------ page ------------------------------ */

const SOURCES: { key: keyof Snap; label: string; how: string }[] = [
  { key: 'youtube', label: 'YouTube', how: 'Clé API YouTube' },
  { key: 'soundcloud', label: 'SoundCloud', how: 'Profil public, sans clé' },
  { key: 'spotify', label: 'Spotify', how: "Spotify refuse ses chiffres aux applis (erreur 403) : regarde Spotify for Artists" },
  { key: 'vst3', label: 'Téléchargements VST3', how: 'Releases GitHub publiques' },
  { key: 'instagram', label: 'Instagram', how: 'Compte pro + jeton Meta à créer' },
  { key: 'facebook', label: 'Facebook', how: 'Page + jeton Meta à créer' },
  { key: 'ga4', label: 'Visiteurs du site (Google Analytics)', how: 'Accès Google Analytics à autoriser' },
  { key: 'youtubeGeo', label: 'Pays des spectateurs YouTube', how: 'Accès YouTube Analytics à autoriser' },
];

const StatsPage: React.FC = () => {
  const [snaps, setSnaps] = useState<Snap[] | null>(null);
  const [events, setEvents] = useState<Record<string, unknown>[]>([]);
  const [past, setPast] = useState<{ year: number; shows: Show[] }[]>([]);
  const [metric, setMetric] = useState('yt-views');
  const [err, setErr] = useState('');

  useEffect(() => {
    const bust = `?t=${Date.now()}`;
    fetch(`/data/stats-public.json${bust}`).then((r) => r.json()).then((j) => setSnaps(j.snapshots ?? []), () => { setSnaps([]); setErr('Relevés illisibles.'); });
    fetch(`/events.json${bust}`).then((r) => r.json()).then(setEvents, () => {});
    fetch(`/past-events.json${bust}`).then((r) => r.json()).then((j) => setPast(j.events ?? []), () => {});
  }, []);

  const days = useMemo(() => daily(snaps ?? []), [snaps]);
  const last = days[days.length - 1];
  const t = (id: string, span = 30) => trend(days, METRICS.find((m) => m.id === id)!, span);

  /* Carriere : shows passes (archives + agenda deja passe), sans doublon de date */
  const career = useMemo(() => {
    const now = today();
    const shows: Show[] = past.flatMap((y) => y.shows.map((s) => ({ ...s, date: s.date || `${y.year}-01-01` })));
    for (const e of events) {
      const date = String(e.date ?? '');
      if (date && date < now) shows.push({ date, name: String(e.title ?? ''), venue: String(e.venue ?? e.location ?? ''), city: String(e.city ?? '') });
    }
    const seen = new Set<string>();
    const uniq = shows.filter((s) => {
      const k = `${s.date}|${s.name.toLowerCase().slice(0, 12)}`;
      if (seen.has(k)) return false;
      seen.add(k);
      return true;
    });
    const normCity = (c?: string) => {
      const v = (c ?? '').split(',')[0].trim();
      if (!v || v === 'QC') return '';
      return v.replace(/^Quebec$/i, 'Québec');
    };
    const byYear = new Map<number, number>();
    const cities = new Map<string, number>();
    const venues = new Map<string, number>();
    for (const s of uniq) {
      const y = Number(s.date.slice(0, 4));
      byYear.set(y, (byYear.get(y) ?? 0) + 1);
      const c = normCity(s.city);
      if (c) cities.set(c, (cities.get(c) ?? 0) + 1);
      const v = (s.venue ?? '').trim();
      if (v && v !== c && !/^montr[ée]al$/i.test(v)) venues.set(v, (venues.get(v) ?? 0) + 1);
    }
    const years = [...byYear.keys()].sort();
    const upcoming = events.filter((e) => String(e.date ?? '') >= now).sort((a, b) => String(a.date).localeCompare(String(b.date)));
    const best = [...byYear.entries()].sort((a, b) => b[1] - a[1])[0];
    return {
      total: uniq.length,
      first: years[0],
      years: years.length ? years[years.length - 1] - years[0] + 1 : 0,
      byYear: years.length
        ? Array.from({ length: years[years.length - 1] - years[0] + 1 }, (_, i) => years[0] + i).map((y) => ({ label: String(y), value: byYear.get(y) ?? 0 }))
        : [],
      cities: [...cities.entries()].sort((a, b) => b[1] - a[1]).map(([label, value]) => ({ label, value })),
      venues: [...venues.entries()].sort((a, b) => b[1] - a[1]).slice(0, 8).map(([label, value]) => ({ label, value })),
      upcoming,
      best,
    };
  }, [past, events]);

  /* Catalogue */
  const catalog = useMemo(() => {
    const tracks = (discography as { tracks: { category: string; year: number }[] }).tracks;
    const cat = { originals: 0, remixes: 0, vrstl: 0 } as Record<string, number>;
    const years = new Map<number, number>();
    for (const tr of tracks) {
      cat[tr.category] = (cat[tr.category] ?? 0) + 1;
      years.set(tr.year, (years.get(tr.year) ?? 0) + 1);
    }
    const mx = (mixtapes as { mixtapes: { duration?: string }[] }).mixtapes;
    const minutes = mx.reduce((n, m) => n + (m.duration ? durMin(m.duration) : 0), 0);
    return {
      total: tracks.length,
      cat,
      byYear: [...years.entries()].sort((a, b) => a[0] - b[0]).map(([y, value]) => ({ label: String(y), value })),
      mixtapes: mx.length,
      hours: minutes / 60,
    };
  }, []);

  /* YouTube */
  const yt = last && ok(last.youtube) ? last.youtube! : null;
  const vids = [...(yt?.videos ?? [])].sort((a, b) => b.views - a.views);
  const ytLikes = vids.reduce((n, v) => n + v.likes, 0);
  const ytComments = vids.reduce((n, v) => n + v.comments, 0);
  const ytViewsListed = vids.reduce((n, v) => n + v.views, 0);
  const vst = last && ok(last.vst3) ? last.vst3! : null;
  const sc = last && ok(last.soundcloud) ? last.soundcloud! : null;
  const ga = last && ok(last.ga4) ? last.ga4! : null;

  const vstByPlugin = useMemo(() => {
    const m = new Map<string, { mac: number; windows: number; zip: number }>();
    for (const f of vst?.files ?? []) {
      const r = m.get(f.plugin) ?? { mac: 0, windows: 0, zip: 0 };
      r[f.os as 'mac' | 'windows' | 'zip'] += f.downloads;
      m.set(f.plugin, r);
    }
    return [...m.entries()];
  }, [vst]);

  const cur = METRICS.find((m) => m.id === metric)!;
  const curTrend = trend(days, cur, 30);
  const available = METRICS.filter((m) => trend(days, m, 30).pts.length > 0);

  if (!snaps) return <div className="mma-skel"><i /><i /><i /></div>;

  return (
    <div className="mma-statspage">
      <div className="mma-page-head">
        <div>
          <p className="mma-card-kicker">Outils</p>
          <h1>Statistiques</h1>
        </div>
        {last && (
          <span className="mma-hint">
            Dernier relevé : {new Date(last.generatedAt).toLocaleString('fr-CA', { dateStyle: 'long', timeStyle: 'short' })} · un relevé par jour
          </span>
        )}
      </div>
      {err && <p className="mma-hint">{err}</p>}

      {/* Chiffres principaux */}
      <div className="mma-kpis">
        <Tile label="Abonnés YouTube" value={t('yt-subs').now} delta={t('yt-subs').delta} />
        <Tile label="Vues YouTube" value={t('yt-views').now} delta={t('yt-views').delta} />
        <Tile label="Abonnés SoundCloud" value={t('sc').now} delta={t('sc').delta} off="en attente du relevé" />
        <Tile label="Auditeurs Spotify / mois" value={t('sp').now} delta={t('sp').delta} off="Spotify ne les partage pas" />
        <Tile label="Téléchargements VST3" value={t('vst').now} delta={t('vst').delta} off="en attente du relevé" />
        <Tile label="Shows joués" value={career.total || null} sub={career.first ? `depuis ${career.first}` : undefined} />
      </div>

      {/* Evolution */}
      <section className="mma-card">
        <div className="mma-card-row">
          <p className="mma-card-kicker">Évolution</p>
          <div className="mma-seg">
            {available.map((m) => (
              <button key={m.id} type="button" className={m.id === metric ? 'is-on' : ''} onClick={() => setMetric(m.id)}>
                {m.label}
              </button>
            ))}
          </div>
        </div>
        <div className="mma-evo-head">
          <span className="mma-evo-n">{fmt(curTrend.now)}</span>
          {curTrend.delta != null && (
            <span className={`mma-evo-d ${curTrend.delta > 0 ? 'up' : curTrend.delta < 0 ? 'down' : ''}`}>
              {curTrend.delta > 0 ? '+' : ''}{fmt(curTrend.delta)} en 30 jours
            </span>
          )}
          {(() => {
            const y = trend(days, cur, 365);
            return y.delta != null && y.pts.length > 30 ? <span className="mma-hint">{y.delta > 0 ? '+' : ''}{fmt(y.delta)} depuis le premier relevé</span> : null;
          })()}
        </div>
        <LineChart pts={curTrend.pts} />
      </section>

      <div className="mma-grid2">
        {/* YouTube */}
        <section className="mma-card">
          <p className="mma-card-kicker">YouTube</p>
          {yt ? (
            <>
              <div className="mma-mini">
                <div><b>{fmt(yt.videoCount)}</b><span>vidéos</span></div>
                <div><b>{fmt(ytLikes)}</b><span>j'aime</span></div>
                <div><b>{fmt(ytComments)}</b><span>commentaires</span></div>
                <div><b>{ytViewsListed ? ((ytLikes / ytViewsListed) * 100).toFixed(1) : '-'} %</b><span>j'aime / vues</span></div>
              </div>
              <ol className="mma-vids">
                {vids.slice(0, 8).map((v, i) => (
                  <li key={v.id}>
                    <span className="mma-vids-i">{i + 1}</span>
                    <a href={`https://www.youtube.com/watch?v=${v.id}`} target="_blank" rel="noreferrer" className="mma-vids-a">
                      <img src={v.thumbnail} alt="" loading="lazy" />
                      <span className="mma-vids-t">
                        {v.title}
                        <small>{new Date(v.publishedAt).toLocaleDateString('fr-CA', { month: 'short', year: 'numeric' })} · {fmt(v.likes)} j'aime</small>
                      </span>
                    </a>
                    <span className="mma-vids-v">{fmt(v.views)}</span>
                  </li>
                ))}
              </ol>
            </>
          ) : (
            <p className="mma-hint">YouTube indisponible pour l'instant.</p>
          )}
        </section>

        <div className="mma-col">
          {/* Plugins */}
          <section className="mma-card">
            <p className="mma-card-kicker">Plugins VST3 téléchargés</p>
            {vst ? (
              <>
                <div className="mma-mini">
                  <div><b>{fmt(vst.total)}</b><span>au total</span></div>
                  {vstByPlugin.map(([p, r]) => (
                    <div key={p}><b>{fmt(r.mac + r.windows + r.zip)}</b><span>{p}</span></div>
                  ))}
                </div>
                <table className="mma-table">
                  <thead><tr><th>Plugin</th><th>Mac</th><th>Windows</th><th>Zip</th></tr></thead>
                  <tbody>
                    {vstByPlugin.map(([p, r]) => (
                      <tr key={p}><td>{p}</td><td>{fmt(r.mac)}</td><td>{fmt(r.windows)}</td><td>{fmt(r.zip)}</td></tr>
                    ))}
                  </tbody>
                </table>
              </>
            ) : (
              <p className="mma-hint">En attente du relevé quotidien.</p>
            )}
          </section>

          {/* SoundCloud / Spotify */}
          <section className="mma-card">
            <p className="mma-card-kicker">SoundCloud et Spotify</p>
            <div className="mma-mini">
              <div><b>{fmt(sc?.followers)}</b><span>abonnés SoundCloud</span></div>
              <div><b>{fmt(sc?.trackCount)}</b><span>morceaux en ligne</span></div>
              <div><b>{fmt(sc?.playlistCount)}</b><span>playlists</span></div>
              <div><b>{fmt(t('sp').now)}</b><span>auditeurs Spotify / mois</span></div>
            </div>
            {sc?.tracks?.length ? (
              <Bars rows={[...sc.tracks].sort((a, b) => b.plays - a.plays).slice(0, 8).map((x) => ({ label: x.title, value: x.plays }))} />
            ) : !sc ? (
              <p className="mma-hint">En attente du relevé quotidien.</p>
            ) : null}
          </section>
        </div>
      </div>

      {/* Visiteurs du site */}
      {ga && (
        <section className="mma-card">
          <p className="mma-card-kicker">Visiteurs du site · 90 jours</p>
          <div className="mma-mini">
            <div><b>{fmt(ga.users)}</b><span>visiteurs</span></div>
            <div><b>{fmt(ga.sessions)}</b><span>visites</span></div>
            <div><b>{fmt(ga.pageViews)}</b><span>pages vues</span></div>
          </div>
          <div className="mma-grid3">
            <div><p className="mma-sub">Pays</p><Bars rows={(ga.countries ?? []).map((r) => ({ label: r.key, value: r.value }))} /></div>
            <div><p className="mma-sub">Villes</p><Bars rows={(ga.cities ?? []).slice(0, 10).map((r) => ({ label: r.key, value: r.value }))} /></div>
            <div><p className="mma-sub">Pages</p><Bars rows={(ga.topPages ?? []).slice(0, 10).map((r) => ({ label: r.key, value: r.value }))} /></div>
          </div>
        </section>
      )}

      {/* Carriere */}
      <section className="mma-card">
        <p className="mma-card-kicker">Carrière live</p>
        <div className="mma-mini">
          <div><b>{fmt(career.total)}</b><span>shows joués</span></div>
          <div><b>{fmt(career.years)}</b><span>ans de scène</span></div>
          <div><b>{fmt(career.cities.length)}</b><span>villes</span></div>
          <div><b>{fmt(career.upcoming.length)}</b><span>dates à venir</span></div>
          {career.best && <div><b>{career.best[0]}</b><span>meilleure année ({career.best[1]} shows)</span></div>}
        </div>
        <div className="mma-grid3">
          <div><p className="mma-sub">Shows par année</p><Bars rows={career.byYear} /></div>
          <div><p className="mma-sub">Villes</p><Bars rows={career.cities.slice(0, 10)} /></div>
          <div><p className="mma-sub">Salles les plus jouées</p><Bars rows={career.venues} /></div>
        </div>
      </section>

      {/* Catalogue */}
      <section className="mma-card">
        <p className="mma-card-kicker">Catalogue</p>
        <div className="mma-mini">
          <div><b>{fmt(catalog.total)}</b><span>morceaux</span></div>
          <div><b>{fmt(catalog.cat.originals)}</b><span>originaux</span></div>
          <div><b>{fmt(catalog.cat.remixes)}</b><span>remixes</span></div>
          <div><b>{fmt(catalog.cat.vrstl)}</b><span>sorties VRSTL</span></div>
          <div><b>{fmt(catalog.mixtapes)}</b><span>mixtapes ({catalog.hours.toFixed(1)} h)</span></div>
        </div>
        <div className="mma-grid3">
          <div><p className="mma-sub">Morceaux par année</p><Bars rows={catalog.byYear} /></div>
        </div>
      </section>

      {/* Sources */}
      <section className="mma-card">
        <p className="mma-card-kicker">Sources</p>
        <table className="mma-table mma-sources">
          <tbody>
            {SOURCES.map((s) => {
              const st = last?.[s.key] as Src | undefined;
              const on = ok(st);
              return (
                <tr key={s.key}>
                  <td><span className={`mma-dot ${on ? 'on' : ''}`} />{s.label}</td>
                  <td>{on ? 'branché' : st ? 'à brancher' : 'en attente du relevé'}</td>
                  <td className="mma-hint">{s.how}</td>
                </tr>
              );
            })}
          </tbody>
        </table>
      </section>
    </div>
  );
};

export default StatsPage;

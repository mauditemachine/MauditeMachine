/** Tableau de bord du panneau /admin : prochain show, chiffres, etat de la mise en ligne, derniers changements. */

import React, { useCallback, useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { loadData, loadDeploy, type DeployInfo } from './api';
import { COLLECTIONS, type Item } from './schema';

const today = () => new Date().toISOString().slice(0, 10);
const ago = (iso: string) => {
  const m = Math.round((Date.now() - new Date(iso).getTime()) / 60000);
  if (m < 1) return "à l'instant";
  if (m < 60) return `il y a ${m} min`;
  const h = Math.round(m / 60);
  if (h < 24) return `il y a ${h} h`;
  return `il y a ${Math.round(h / 24)} j`;
};
const daysTo = (d: string) => Math.round((new Date(`${d}T12:00:00`).getTime() - Date.now()) / 86400000);

const Stat: React.FC<{ to: string; n: number | null; label: string; sub?: string }> = ({ to, n, label, sub }) => (
  <Link to={to} className="mma-stat">
    <span className="mma-stat-n">{n ?? '…'}</span>
    <span className="mma-stat-l">{label}</span>
    {sub && <span className="mma-stat-s">{sub}</span>}
  </Link>
);

const Dashboard: React.FC = () => {
  const [events, setEvents] = useState<Item[] | null>(null);
  const [counts, setCounts] = useState<Record<string, number | null>>({});
  const [deploy, setDeploy] = useState<DeployInfo | null>(null);
  const [deployErr, setDeployErr] = useState('');

  const refreshDeploy = useCallback(() => {
    loadDeploy().then(setDeploy, (e) => setDeployErr(e.message));
  }, []);

  useEffect(() => {
    loadData<Item[]>('events').then((r) => setEvents(r.data), () => setEvents([]));
    for (const id of ['discography', 'mixtapes', 'store', 'past']) {
      const col = COLLECTIONS.find((c) => c.id === id)!;
      loadData<unknown>(id).then(
        (r) => setCounts((c) => ({ ...c, [id]: col.load(r.data).length })),
        () => setCounts((c) => ({ ...c, [id]: null }))
      );
    }
    refreshDeploy();
  }, [refreshDeploy]);

  // Tant qu'une mise en ligne tourne, on regarde toutes les 15 s
  const running = deploy?.runs.some((r) => r.status !== 'completed');
  useEffect(() => {
    if (!running) return;
    const t = window.setInterval(refreshDeploy, 15000);
    return () => window.clearInterval(t);
  }, [running, refreshDeploy]);

  const upcoming = (events ?? []).filter((e) => String(e.date) >= today()).sort((a, b) => String(a.date).localeCompare(String(b.date)));
  const next = upcoming[0];
  const last = deploy?.runs[0];

  return (
    <div>
      <header className="mma-page-head">
        <div>
          <p className="mma-kicker">Maudite Machine</p>
          <h1>Tableau de bord</h1>
          <p className="mma-intro">Tout ce que tu publies ici part en ligne sur mauditemachine.com en 1 à 2 minutes.</p>
        </div>
      </header>

      <div className="mma-dash">
        <div className="mma-col">
        <section className="mma-card mma-next">
          <p className="mma-card-kicker">Prochain show</p>
          {events === null ? (
            <div className="mma-skel"><i /><i /></div>
          ) : next ? (
            <div className="mma-next-body">
              {next.image ? <img src={`/${String(next.image).replace(/^\//, '')}`} alt="" /> : <div className="mma-next-ph" />}
              <div>
                <h2>{String(next.title)}</h2>
                <p className="mma-next-meta">
                  {new Date(`${next.date}T12:00:00`).toLocaleDateString('fr-CA', { weekday: 'long', day: 'numeric', month: 'long', year: 'numeric' })}
                  {next.startTime ? ` · ${String(next.startTime).split('-')[0]}` : ''}
                </p>
                <p className="mma-next-meta">{[next.venue, next.city].filter(Boolean).join(', ')}</p>
                <p className="mma-next-count">{daysTo(String(next.date)) <= 0 ? "C'est aujourd'hui" : `Dans ${daysTo(String(next.date))} jour${daysTo(String(next.date)) > 1 ? 's' : ''}`}</p>
                <div className="mma-next-actions">
                  <Link to="/admin/events" className="mma-btn sm">Gérer les shows</Link>
                  {next.ticketUrl ? <a className="mma-btn ghost sm" href={String(next.ticketUrl)} target="_blank" rel="noreferrer">Billetterie ↗</a> : <span className="mma-badge warn">pas de billetterie</span>}
                </div>
              </div>
            </div>
          ) : (
            <div className="mma-next-empty">
              <p>Aucun show à venir.</p>
              <Link to="/admin/events" className="mma-btn primary sm">+ Ajouter un show</Link>
            </div>
          )}
          {upcoming.length > 1 && (
            <ul className="mma-mini">
              {upcoming.slice(1, 4).map((e) => (
                <li key={`${e.date}${e.title}`}>
                  <span>{new Date(`${e.date}T12:00:00`).toLocaleDateString('fr-CA', { day: 'numeric', month: 'short' })}</span>
                  <b>{String(e.title)}</b>
                </li>
              ))}
            </ul>
          )}
        </section>

        <section className="mma-card mma-quick">
          <p className="mma-card-kicker">Raccourcis</p>
          <div className="mma-quick-grid">
            <a href="/" target="_blank" rel="noreferrer">Le site ↗</a>
            <a href="/shows/" target="_blank" rel="noreferrer">Shows ↗</a>
            <a href="/tracks/" target="_blank" rel="noreferrer">Tracks ↗</a>
            <a href="/presskit/" target="_blank" rel="noreferrer">Press ↗</a>
            <Link to="/admin/stats">Stats</Link>
            <a href="https://search.google.com/search-console?resource_id=sc-domain:mauditemachine.com" target="_blank" rel="noreferrer">Search Console ↗</a>
          </div>
        </section>
        </div>

        <div className="mma-col">
        <div className="mma-stats">
          <Stat to="/admin/events" n={events ? upcoming.length : null} label="shows à venir" />
          <Stat to="/admin/past" n={counts.past ?? null} label="shows passés" />
          <Stat to="/admin/discography" n={counts.discography ?? null} label="morceaux" />
          <Stat to="/admin/mixtapes" n={counts.mixtapes ?? null} label="mixtapes" />
          <Stat to="/admin/store" n={counts.store ?? null} label="produits merch" />
        </div>

        <section className="mma-card mma-deploy">
          <div className="mma-card-row">
            <p className="mma-card-kicker">Mise en ligne</p>
            <button type="button" className="mma-link" onClick={refreshDeploy}>Actualiser</button>
          </div>
          {deployErr ? (
            <p className="mma-err">{deployErr}</p>
          ) : !deploy ? (
            <div className="mma-skel"><i /><i /></div>
          ) : (
            <>
              {last && (
                <div className={`mma-deploy-now ${last.status !== 'completed' ? 'run' : last.conclusion === 'success' ? 'ok' : 'bad'}`}>
                  <span className="mma-deploy-dot" />
                  <div>
                    <b>
                      {last.status !== 'completed'
                        ? 'Mise en ligne en cours…'
                        : last.conclusion === 'success'
                          ? 'Le site est à jour'
                          : last.conclusion === 'cancelled'
                            ? 'Dernière mise en ligne remplacée par une plus récente'
                            : 'La dernière mise en ligne a échoué'}
                    </b>
                    <span>{last.title} · {ago(last.updated)}</span>
                  </div>
                </div>
              )}
              <ul className="mma-commits">
                {deploy.commits.slice(0, 8).map((c) => (
                  <li key={c.sha}>
                    <a href={c.url} target="_blank" rel="noreferrer">
                      <span className="mma-commit-msg">{c.message}</span>
                      <span className="mma-commit-meta">{ago(c.date)}</span>
                    </a>
                  </li>
                ))}
              </ul>
            </>
          )}
        </section>

        </div>
      </div>
    </div>
  );
};

export default Dashboard;

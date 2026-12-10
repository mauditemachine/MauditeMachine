/**
 * Panneau d'administration de mauditemachine.com, /admin (2026-12-10, Mika : "je voudrais que ca s'appelle admin
 * tout court et que ca me demande un mot de passe, faut que je me log avec mon courriel, personne d'autre ne peut se
 * log dessus ... une interface sombre et vraiment complete").
 *
 * Connexion obligatoire, verifiee par la fonction Supabase mm-admin (un seul compte, voir supabase/functions/mm-admin).
 * Chaque publication est un commit sur main ; GitHub Actions republie le site.
 */

import React, { Suspense, useEffect, useState } from 'react';
import { NavLink, Navigate, Route, Routes, useLocation, useNavigate } from 'react-router-dom';
import './panel.css';
import { checkSession, clearSession, getSession, health, login, setup, UNAUTHORIZED } from './api';
import { PanelProvider, usePanel } from './ctx';
import Dashboard from './Dashboard';

const CollectionPage = React.lazy(() => import('./CollectionPage'));
const BioPage = React.lazy(() => import('./BioPage'));
const AdminStatsPage = React.lazy(() => import('../../pages/AdminStatsPage'));

const LOGO = '/logo/mauditemachine-logo-gold.svg';

function useAdminDocument() {
  useEffect(() => {
    const prevTitle = document.title;
    document.title = 'Admin · Maudite Machine';
    document.documentElement.classList.add('mma-root');
    let meta = document.querySelector('meta[name="robots"]') as HTMLMetaElement | null;
    const prevRobots = meta?.content;
    if (!meta) {
      meta = document.createElement('meta');
      meta.name = 'robots';
      document.head.appendChild(meta);
    }
    meta.content = 'noindex, nofollow';
    return () => {
      document.title = prevTitle;
      document.documentElement.classList.remove('mma-root');
      if (meta && prevRobots !== undefined) meta.content = prevRobots;
    };
  }, []);
}

/* ---------------- Connexion ---------------- */

const Login: React.FC<{ onDone: () => void; expired?: boolean }> = ({ onDone, expired }) => {
  const [email, setEmail] = useState(() => localStorage.getItem('mm.admin.lastEmail') || '');
  const [password, setPassword] = useState('');
  const [show, setShow] = useState(false);
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState(expired ? 'Ta session a expiré, reconnecte-toi.' : '');

  const submit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!email || !password) return;
    setBusy(true);
    setError('');
    try {
      await login(email.trim(), password);
      localStorage.setItem('mm.admin.lastEmail', email.trim());
      onDone();
    } catch (err) {
      setError((err as Error).message);
      setPassword('');
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="mma-login">
      <div className="mma-login-glow" aria-hidden="true" />
      <form className="mma-login-card" onSubmit={submit}>
        <img src={LOGO} alt="Maudite Machine" className="mma-login-logo" />
        <h1>Administration</h1>
        <p className="mma-login-sub">Accès réservé au compte de l'artiste.</p>
        <label className="mma-label" htmlFor="mma-email">Courriel</label>
        <input id="mma-email" className="mma-input" type="email" autoComplete="username" value={email} onChange={(e) => setEmail(e.target.value)} autoFocus={!email} required />
        <label className="mma-label" htmlFor="mma-pass">Mot de passe</label>
        <div className="mma-pass">
          <input id="mma-pass" className="mma-input" type={show ? 'text' : 'password'} autoComplete="current-password" value={password} onChange={(e) => setPassword(e.target.value)} autoFocus={!!email} required />
          <button type="button" className="mma-link" onClick={() => setShow((v) => !v)}>{show ? 'Masquer' : 'Afficher'}</button>
        </div>
        {error && <p className="mma-err" role="alert">{error}</p>}
        <button type="submit" className="mma-btn primary block" disabled={busy}>{busy ? 'Connexion…' : 'Se connecter'}</button>
        <a className="mma-login-back" href="/">← Retour au site</a>
      </form>
    </div>
  );
};

/* ---------------- Activation (premiere fois) ---------------- */

const Setup: React.FC<{ onDone: () => void }> = ({ onDone }) => {
  const [code, setCode] = useState(() => new URLSearchParams(window.location.search).get('code') || '');
  const [email, setEmail] = useState('');
  const [password, setPassword] = useState('');
  const [password2, setPassword2] = useState('');
  const [token, setToken] = useState('');
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState('');

  const submit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (password !== password2) return setError('Les deux mots de passe ne sont pas pareils.');
    setBusy(true);
    setError('');
    try {
      await setup(code.trim(), email.trim(), password, token.trim());
      localStorage.setItem('mm.admin.lastEmail', email.trim());
      window.history.replaceState(null, '', '/admin');
      onDone();
    } catch (err) {
      setError((err as Error).message);
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="mma-login">
      <div className="mma-login-glow" aria-hidden="true" />
      <form className="mma-login-card" onSubmit={submit}>
        <img src={LOGO} alt="Maudite Machine" className="mma-login-logo" />
        <h1>Activer l'admin</h1>
        <p className="mma-login-sub">Une seule fois. Ensuite, seul ce courriel pourra se connecter.</p>
        <label className="mma-label" htmlFor="mma-code">Code d'activation</label>
        <input id="mma-code" className="mma-input" value={code} onChange={(e) => setCode(e.target.value)} placeholder="XXXX-XXXX" autoComplete="off" required />
        <label className="mma-label" htmlFor="mma-semail">Ton courriel</label>
        <input id="mma-semail" className="mma-input" type="email" autoComplete="username" value={email} onChange={(e) => setEmail(e.target.value)} required />
        <label className="mma-label" htmlFor="mma-spass">Choisis ton mot de passe (10 caractères minimum)</label>
        <input id="mma-spass" className="mma-input" type="password" autoComplete="new-password" minLength={10} value={password} onChange={(e) => setPassword(e.target.value)} required />
        <label className="mma-label" htmlFor="mma-spass2">Le même, encore une fois</label>
        <input id="mma-spass2" className="mma-input" type="password" autoComplete="new-password" minLength={10} value={password2} onChange={(e) => setPassword2(e.target.value)} required />
        <label className="mma-label" htmlFor="mma-token">Clé GitHub (github_pat_...)</label>
        <input id="mma-token" className="mma-input" value={token} onChange={(e) => setToken(e.target.value)} placeholder="github_pat_..." autoComplete="off" spellCheck={false} required />
        {error && <p className="mma-err" role="alert">{error}</p>}
        <button type="submit" className="mma-btn primary block" disabled={busy}>{busy ? 'Activation…' : 'Activer'}</button>
      </form>
    </div>
  );
};

/** Ouvre ses enfants seulement avec une session valide, confirmee par le serveur. */
export const PanelGate: React.FC<{ children: React.ReactNode }> = ({ children }) => {
  const [state, setState] = useState<'checking' | 'in' | 'out' | 'expired' | 'setup'>('checking');

  useEffect(() => {
    if (state !== 'checking') return;
    health().then(
      (h) => {
        if (!h.configured) return setState('setup');
        if (!getSession()) return setState('out');
        checkSession().then(
          () => setState('in'),
          (e) => setState(e.status === 401 ? 'expired' : 'in')
        );
      },
      () => setState(getSession() ? 'in' : 'out')
    );
  }, [state]);

  useEffect(() => {
    const h = () => setState('expired');
    window.addEventListener(UNAUTHORIZED, h);
    return () => window.removeEventListener(UNAUTHORIZED, h);
  }, []);

  if (state === 'checking') return <div className="mma-login"><div className="mma-spinner" aria-label="Chargement" /></div>;
  if (state === 'setup') return <Setup onDone={() => setState('in')} />;
  if (state === 'out' || state === 'expired') return <Login expired={state === 'expired'} onDone={() => setState('in')} />;
  return <>{children}</>;
};

/* ---------------- Coquille ---------------- */

const NAV_GROUPS: { title: string; items: { to: string; label: string; icon: string }[] }[] = [
  { title: '', items: [{ to: '/admin', label: 'Tableau de bord', icon: '◧' }] },
  {
    title: 'Contenu',
    items: [
      { to: '/admin/events', label: 'Agenda des shows', icon: '◆' },
      { to: '/admin/past', label: 'Archives des shows', icon: '◇' },
    ],
  },
  {
    title: 'Musique',
    items: [
      { to: '/admin/discography', label: 'Discographie', icon: '♫' },
      { to: '/admin/mixtapes', label: 'Mixtapes', icon: '◎' },
      { to: '/admin/releases', label: 'Radar', icon: '◉' },
    ],
  },
  {
    title: 'Boutique & presse',
    items: [
      { to: '/admin/store', label: 'Merch', icon: '▣' },
      { to: '/admin/bio', label: 'Bio presse', icon: '✎' },
    ],
  },
  { title: 'Outils', items: [{ to: '/admin/stats', label: 'Stats', icon: '▲' }] },
];

const Shell: React.FC = () => {
  const { confirmLeave, dirty } = usePanel();
  const navigate = useNavigate();
  const location = useLocation();
  const [open, setOpen] = useState(false);
  const session = getSession();

  useEffect(() => setOpen(false), [location.pathname]);

  const go = async (e: React.MouseEvent, to: string) => {
    e.preventDefault();
    if (location.pathname === to) return;
    if (await confirmLeave()) navigate(to);
  };

  const logout = async () => {
    if (!(await confirmLeave())) return;
    clearSession();
    window.location.href = '/admin';
  };

  return (
    <div className="mma">
      <aside className={`mma-side${open ? ' is-open' : ''}`}>
        <a href="/admin" className="mma-brand" onClick={(e) => go(e, '/admin')}>
          <img src={LOGO} alt="Maudite Machine" />
          <span>Admin</span>
        </a>
        <nav>
          {NAV_GROUPS.map((g) => (
            <div key={g.title || 'home'} className="mma-nav-group">
              {g.title && <p className="mma-nav-title">{g.title}</p>}
              {g.items.map((it) => (
                <NavLink
                  key={it.to}
                  to={it.to}
                  end={it.to === '/admin'}
                  onClick={(e) => go(e, it.to)}
                  className={({ isActive }) => `mma-nav${isActive ? ' is-active' : ''}`}
                >
                  <span className="mma-nav-icon" aria-hidden="true">{it.icon}</span>
                  {it.label}
                  {dirty && location.pathname === it.to && <span className="mma-changed" title="Non publié" />}
                </NavLink>
              ))}
            </div>
          ))}
        </nav>
        <div className="mma-side-foot">
          <div className="mma-user">
            <span className="mma-avatar" aria-hidden="true">MM</span>
            <span className="mma-user-mail" title={session?.email}>{session?.email}</span>
          </div>
          <button type="button" className="mma-btn ghost sm block" onClick={logout}>Se déconnecter</button>
        </div>
      </aside>
      {open && <div className="mma-backdrop" onClick={() => setOpen(false)} />}

      <div className="mma-main">
        <div className="mma-topbar">
          <button type="button" className="mma-burger" aria-label="Menu" aria-expanded={open} onClick={() => setOpen((v) => !v)}>
            <i /><i /><i />
          </button>
          <img src={LOGO} alt="" className="mma-topbar-logo" />
          <span className="mma-topbar-title">Admin</span>
        </div>
        <main className="mma-content">
          <Suspense fallback={<div className="mma-skel big"><i /><i /><i /></div>}>
            <Routes>
              <Route index element={<Dashboard />} />
              <Route path="bio" element={<BioPage />} />
              <Route path=":section" element={<CollectionPage />} />
              <Route path="*" element={<Navigate to="/admin" replace />} />
            </Routes>
          </Suspense>
        </main>
      </div>
    </div>
  );
};

const Panel: React.FC = () => {
  useAdminDocument();
  const location = useLocation();
  // Les stats gardent leur page pleine largeur, derriere la meme connexion
  if (location.pathname.replace(/\/$/, '') === '/admin/stats') {
    return (
      <PanelGate>
        <Suspense fallback={null}>
          <div className="mma-stats-wrap">
            <a href="/admin" className="mma-btn ghost sm mma-stats-back">← Admin</a>
            <AdminStatsPage />
          </div>
        </Suspense>
      </PanelGate>
    );
  }
  return (
    <PanelProvider>
      <PanelGate>
        <Shell />
      </PanelGate>
    </PanelProvider>
  );
};

export default Panel;

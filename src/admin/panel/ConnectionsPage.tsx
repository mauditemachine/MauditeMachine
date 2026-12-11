/**
 * /admin/connexions (2026-12-11, Mika : "oui a tout") : brancher Google (Analytics 4 + YouTube Analytics) et
 * Instagram pour la page Stats. Mika cree son appli chez Google et chez Meta en suivant les etapes, colle
 * l'identifiant et le secret ici, puis clique Connecter. Les jetons restent dans la fonction mm-admin.
 */

import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { disconnectProvider, loadConnections, oauthUrl, saveApp, setGaProperty, type Connections, type Provider } from './api';
import { usePanel } from './ctx';

const Copy: React.FC<{ text: string }> = ({ text }) => {
  const [done, setDone] = useState(false);
  return (
    <div className="mma-copy">
      <code>{text}</code>
      <button
        type="button"
        className="mma-btn ghost sm"
        onClick={() => {
          navigator.clipboard.writeText(text).then(() => {
            setDone(true);
            window.setTimeout(() => setDone(false), 1800);
          });
        }}
      >
        {done ? 'Copié' : 'Copier'}
      </button>
    </div>
  );
};

const Ext: React.FC<{ href: string; children: React.ReactNode }> = ({ href, children }) => (
  <a className="mma-ext" href={href} target="_blank" rel="noreferrer">
    {children} ↗
  </a>
);

const Status: React.FC<{ on: boolean; label: string }> = ({ on, label }) => (
  <span className={`mma-status ${on ? 'on' : ''}`}>
    <span className={`mma-dot ${on ? 'on' : ''}`} />
    {label}
  </span>
);

const AppForm: React.FC<{ p: Provider; idLabel: string; secretLabel: string; idValue: string; onSaved: (c: Connections) => void }> = ({ p, idLabel, secretLabel, idValue, onSaved }) => {
  const { toast } = usePanel();
  const [id, setId] = useState(idValue);
  const [secret, setSecret] = useState('');
  const [busy, setBusy] = useState(false);
  return (
    <form
      className="mma-conn-form"
      onSubmit={async (e) => {
        e.preventDefault();
        setBusy(true);
        try {
          onSaved(await saveApp(p, id.trim(), secret.trim()));
          setSecret('');
          toast('Enregistré. Clique maintenant sur Connecter.');
        } catch (err) {
          toast((err as Error).message, 'err');
        } finally {
          setBusy(false);
        }
      }}
    >
      <label className="mma-field">
        <span className="mma-label">{idLabel}</span>
        <input value={id} onChange={(e) => setId(e.target.value)} autoComplete="off" spellCheck={false} />
      </label>
      <label className="mma-field">
        <span className="mma-label">{secretLabel}</span>
        <input type="password" value={secret} onChange={(e) => setSecret(e.target.value)} autoComplete="off" />
      </label>
      <button className="mma-btn" disabled={busy || !id || !secret}>{busy ? 'Enregistrement…' : 'Enregistrer'}</button>
    </form>
  );
};

const ConnectionsPage: React.FC = () => {
  const { toast } = usePanel();
  const [c, setC] = useState<Connections | null>(null);
  const [err, setErr] = useState('');

  useEffect(() => {
    const q = new URLSearchParams(window.location.search);
    if (q.get('ok')) toast(q.get('ok') === 'google' ? 'Google est connecté.' : 'Instagram est connecté.');
    if (q.get('err')) toast(`Connexion refusée : ${q.get('err')}`, 'err');
    if (q.get('ok') || q.get('err')) window.history.replaceState(null, '', '/admin/connexions');
    loadConnections().then(setC, (e) => setErr(e.message));
  }, [toast]);

  const connect = async (p: Provider) => {
    try {
      const { url } = await oauthUrl(p);
      window.location.href = url;
    } catch (e) {
      toast((e as Error).message, 'err');
    }
  };
  const disconnect = async (p: Provider) => {
    try {
      setC(await disconnectProvider(p));
      toast('Déconnecté.');
    } catch (e) {
      toast((e as Error).message, 'err');
    }
  };

  if (err) return <p className="mma-hint">{err}</p>;
  if (!c) return <div className="mma-skel"><i /><i /><i /></div>;
  const g = c.google;
  const ig = c.instagram;

  return (
    <div className="mma-conn">
      <div className="mma-page-head">
        <div>
          <p className="mma-card-kicker">Outils</p>
          <h1>Connexions</h1>
        </div>
        <Link to="/admin/stats" className="mma-btn ghost sm">Voir les stats</Link>
      </div>
      <p className="mma-hint mma-conn-intro">
        Une seule fois par service. Tes clés restent sur le serveur de l'admin, jamais dans le site ni dans GitHub.
      </p>

      {/* ------------------------------ Google ------------------------------ */}
      <section className="mma-card">
        <div className="mma-card-row">
          <h2 className="mma-card-title">Google : visiteurs du site + pays YouTube</h2>
          <Status on={g.connected} label={g.connected ? `connecté${g.account ? ` (${g.account})` : ''}` : g.app ? 'prêt à connecter' : 'à faire'} />
        </div>

        {g.connected ? (
          <>
            {g.properties.length > 1 ? (
              <label className="mma-field">
                <span className="mma-label">Propriété Google Analytics du site</span>
                <select
                  value={g.property}
                  onChange={async (e) => {
                    try {
                      setC(await setGaProperty(e.target.value));
                      toast('Propriété changée.');
                    } catch (er) {
                      toast((er as Error).message, 'err');
                    }
                  }}
                >
                  {g.properties.map((p) => (
                    <option key={p.id} value={p.id}>{p.name} ({p.account})</option>
                  ))}
                </select>
              </label>
            ) : (
              <p className="mma-hint">
                {g.property ? `Propriété Google Analytics : ${g.properties[0]?.name ?? g.property}` : "Aucune propriété Google Analytics trouvée sur ce compte : vérifie que c'est le compte du site."}
              </p>
            )}
            <div className="mma-conn-actions">
              <button type="button" className="mma-btn ghost sm" onClick={() => connect('google')}>Reconnecter</button>
              <button type="button" className="mma-btn ghost sm" onClick={() => disconnect('google')}>Déconnecter</button>
            </div>
          </>
        ) : (
          <ol className="mma-steps">
            <li>
              <b>Crée le projet.</b> <Ext href="https://console.cloud.google.com/projectcreate">Ouvrir Google Cloud</Ext>, connecte-toi avec le compte Google
              du site et de la chaîne YouTube, nom : <code>Maudite Machine Stats</code>, puis <b>Créer</b>.
            </li>
            <li>
              <b>Active les 4 API.</b>{' '}
              <Ext href="https://console.cloud.google.com/flows/enableapi?apiid=analyticsdata.googleapis.com,analyticsadmin.googleapis.com,youtubeanalytics.googleapis.com,youtube.googleapis.com">
                Ouvrir
              </Ext>
              , vérifie que le projet en haut est <b>Maudite Machine Stats</b>, puis <b>Suivant</b> et <b>Activer</b>.
            </li>
            <li>
              <b>Écran de connexion.</b> <Ext href="https://console.cloud.google.com/auth/overview">Ouvrir</Ext>, <b>Commencer</b>, nom de l'appli :{' '}
              <code>Maudite Machine Stats</code>, ton courriel, <b>Externe</b>, ton courriel encore, accepte et <b>Créer</b>.
            </li>
            <li>
              <b>Passe-la en production</b> (sinon Google te déconnecte tous les 7 jours).{' '}
              <Ext href="https://console.cloud.google.com/auth/audience">Ouvrir Audience</Ext>, <b>Publier l'application</b>, <b>Confirmer</b>.
            </li>
            <li>
              <b>Crée la clé.</b> <Ext href="https://console.cloud.google.com/auth/clients/create">Ouvrir</Ext>, type <b>Application Web</b>, puis sous{' '}
              <b>URI de redirection autorisés</b>, <b>Ajouter un URI</b> et colle :
              <Copy text={g.redirect} />
              <b>Créer</b>. Copie l'<b>ID client</b> et le <b>Code secret du client</b> dans les cases ci-dessous.
            </li>
            <li>
              <AppForm p="google" idLabel="ID client" secretLabel="Code secret du client" idValue={g.clientId} onSaved={setC} />
            </li>
            <li>
              <b>Connecte.</b> Choisis ton compte. Google dit « Google n'a pas validé cette application » : c'est normal, c'est la tienne. Clique{' '}
              <b>Paramètres avancés</b>, puis <b>Accéder à Maudite Machine Stats</b>, coche tout, <b>Continuer</b>.
              <div className="mma-conn-actions">
                <button type="button" className="mma-btn" disabled={!g.app} onClick={() => connect('google')}>Connecter Google</button>
              </div>
            </li>
          </ol>
        )}
      </section>

      {/* ------------------------------ Instagram ------------------------------ */}
      <section className="mma-card">
        <div className="mma-card-row">
          <h2 className="mma-card-title">Instagram : abonnés, portée, posts</h2>
          <Status on={ig.connected} label={ig.connected ? `connecté${ig.username ? ` (@${ig.username})` : ''}` : ig.app ? 'prêt à connecter' : 'à faire'} />
        </div>

        {ig.connected ? (
          <>
            {ig.expires && (
              <p className="mma-hint">
                Accès valable jusqu'au {new Date(ig.expires).toLocaleDateString('fr-CA', { dateStyle: 'long' })}, prolongé tout seul quand tu ouvres les stats.
              </p>
            )}
            <div className="mma-conn-actions">
              <button type="button" className="mma-btn ghost sm" onClick={() => connect('instagram')}>Reconnecter</button>
              <button type="button" className="mma-btn ghost sm" onClick={() => disconnect('instagram')}>Déconnecter</button>
            </div>
          </>
        ) : (
          <ol className="mma-steps">
            <li>
              <b>Compte professionnel.</b> Dans l'appli Instagram : Profil, menu ☰, <b>Type de compte et outils</b>,{' '}
              <b>Passer à un compte professionnel</b>, <b>Créateur</b>. (Rien à faire si c'est déjà le cas.)
            </li>
            <li>
              <b>Crée l'appli Meta.</b> <Ext href="https://developers.facebook.com/apps/creation/">Ouvrir Meta for Developers</Ext>, connecte-toi avec Facebook,
              nom : <code>Maudite Machine Stats</code>, cas d'utilisation <b>Gérer les messages et le contenu sur Instagram</b>, pas de portfolio, <b>Créer</b>.
            </li>
            <li>
              <b>Réglages de connexion.</b> Dans l'appli : <b>Cas d'utilisation</b>, <b>Personnaliser</b> à côté d'Instagram,{' '}
              <b>Configuration de l'API avec la connexion Instagram</b>. À l'étape 3 <b>Configurer la connexion professionnelle Instagram</b>,{' '}
              <b>Paramètres de connexion professionnelle</b>, dans <b>URI de redirection OAuth</b> colle :
              <Copy text={ig.redirect} />
              <b>Enregistrer</b>. En haut de cette page : copie l'<b>ID de l'app Instagram</b> et la <b>Clé secrète de l'app Instagram</b> ci-dessous.
            </li>
            <li>
              <AppForm p="instagram" idLabel="ID de l'app Instagram" secretLabel="Clé secrète de l'app Instagram" idValue={ig.appId} onSaved={setC} />
            </li>
            <li>
              <b>Ajoute-toi comme testeur.</b> Dans l'appli Meta : <b>Rôles de l'application</b>, <b>Rôles</b>, <b>Ajouter des personnes</b>,{' '}
              <b>Testeur Instagram</b>, ton nom d'utilisateur Instagram. Puis accepte l'invitation :{' '}
              <Ext href="https://www.instagram.com/accounts/manage_access/">Instagram, Applications et sites web, Invitations de testeur</Ext>.
            </li>
            <li>
              <b>Connecte.</b> Connecte-toi à Instagram et clique <b>Autoriser</b>.
              <div className="mma-conn-actions">
                <button type="button" className="mma-btn" disabled={!ig.app} onClick={() => connect('instagram')}>Connecter Instagram</button>
              </div>
            </li>
          </ol>
        )}
      </section>
    </div>
  );
};

export default ConnectionsPage;

/**
 * API du panneau /admin de mauditemachine.com (2026-12-10).
 *
 * Le site est statique (GitHub Pages) : cette fonction est le seul chemin d'ecriture en ligne.
 * - Reglages (un seul compte) : table mm_admin_config (service role seulement), remplie une fois par POST /setup
 *   depuis l'ecran d'activation de /admin avec le code d'activation a usage unique (cle setup_code) : courriel
 *   autorise, empreinte PBKDF2 du mot de passe, jeton GitHub. Les secrets MM_ADMIN_EMAIL / MM_ADMIN_PASSWORD /
 *   MM_GITHUB_TOKEN, s'ils existent, passent avant la table.
 * - POST /login : courriel + mot de passe (comparaisons a temps constant), 8 echecs par IP et par 15 min au plus
 *   (table mm_admin_login_attempts). Renvoie un jeton signe (HMAC-SHA256) valable 24 h.
 * - Tout le reste exige ce jeton : lecture et ecriture des fichiers de donnees du depot (liste blanche),
 *   televersement d'images (dossiers en liste blanche, type verifie par les octets), etat du deploiement.
 * Les ecritures sont des commits sur main par l'API GitHub (secret MM_GITHUB_TOKEN) ; GitHub Actions
 * republie le site en 1 a 2 minutes. Changer le mot de passe invalide toutes les sessions.
 *
 * Spotify (2026-12-11) : GET /spotify, POST /spotify/sync, /spotify/credentials, /spotify/disconnect, /spotify/visibility
 * (voir la section Spotify for Developers plus bas, table mm_spotify_cache).
 *
 * Deployee sur le projet Supabase massive-medias (fonction mm-admin, verify_jwt false : l'auth est ici).
 */
import { createClient } from 'jsr:@supabase/supabase-js@2';

const REPO = 'mauditemachine/MauditeMachine';
const BRANCH = 'main';
const SESSION_MS = 24 * 3600 * 1000;
const MAX_FAILS = 8;
const FAIL_WINDOW_MS = 15 * 60 * 1000;
const ORIGINS = ['https://mauditemachine.com', 'https://www.mauditemachine.com', 'http://localhost:5173', 'http://127.0.0.1:5173'];

const env = (k: string) => Deno.env.get(k) ?? '';

interface Config { email: string; pwHash: string; token: string; setupCode: string }
let CFG: Config = { email: '', pwHash: '', token: '', setupCode: '' };

async function loadConfig() {
  const rows: Record<string, string> = {};
  try {
    const { data } = await db().from('mm_admin_config').select('key, value');
    for (const r of data ?? []) rows[r.key] = r.value;
  } catch { /* table absente */ }
  CFG = {
    email: (env('MM_ADMIN_EMAIL') || rows.email || '').trim().toLowerCase(),
    pwHash: env('MM_ADMIN_PASSWORD') ? `plain:${env('MM_ADMIN_PASSWORD')}` : rows.pw_hash || '',
    token: env('MM_GITHUB_TOKEN') || rows.github_token || '',
    setupCode: rows.setup_code || '',
  };
}
const ownerEmail = () => CFG.email;

type Check = (d: unknown) => string | null;
const isObj = (d: unknown): d is Record<string, unknown> => !!d && typeof d === 'object' && !Array.isArray(d);
const arrOf = (d: unknown, key?: string): unknown[] | null => {
  const v = key ? (isObj(d) ? d[key] : null) : d;
  return Array.isArray(v) ? v : null;
};
const DATE = /^\d{4}-\d{2}-\d{2}$/;

/** Les fichiers modifiables, et la verification minimale de chacun. */
const FILES: Record<string, { path: string; check: Check }> = {
  events: {
    path: 'public/events.json',
    check: (d) => {
      const a = arrOf(d);
      if (!a) return 'tableau attendu';
      for (const e of a) {
        if (!isObj(e) || typeof e.title !== 'string' || !e.title) return 'titre manquant';
        if (typeof e.date !== 'string' || !DATE.test(e.date)) return `date invalide (${e.title})`;
      }
      return null;
    },
  },
  past: {
    path: 'public/past-events.json',
    check: (d) => {
      const a = arrOf(d, 'events');
      if (!a) return 'events manquant';
      for (const y of a) {
        if (!isObj(y) || !Number.isInteger(y.year) || !Array.isArray(y.shows)) return 'annee invalide';
        for (const s of y.shows as unknown[]) if (!isObj(s) || typeof s.name !== 'string' || !s.name) return `nom manquant (${y.year})`;
      }
      return null;
    },
  },
  discography: {
    path: 'src/v2/data/discography.json',
    check: (d) => {
      const a = arrOf(d, 'tracks');
      if (!a) return 'tracks manquant';
      const ids = new Set<string>();
      for (const t of a) {
        if (!isObj(t) || typeof t.id !== 'string' || !/^[a-z0-9-]+$/.test(t.id)) return `id invalide (${isObj(t) ? t.title : '?'})`;
        if (ids.has(t.id)) return `id en double (${t.id})`;
        ids.add(t.id);
        if (typeof t.title !== 'string' || !t.title) return `titre manquant (${t.id})`;
        if (!['originals', 'remixes', 'vrstl'].includes(String(t.category))) return `categorie invalide (${t.title})`;
        if (!Number.isInteger(t.year)) return `annee invalide (${t.title})`;
        if (t.soundcloudUrl && !/^https:\/\/soundcloud\.com\//.test(String(t.soundcloudUrl))) return `lien SoundCloud invalide (${t.title})`;
      }
      return null;
    },
  },
  mixtapes: {
    path: 'src/v2/data/mixtapes.json',
    check: (d) => {
      const a = arrOf(d, 'mixtapes');
      if (!a) return 'mixtapes manquant';
      for (const m of a) {
        if (!isObj(m) || typeof m.title !== 'string' || !m.title) return 'titre manquant';
        if (!Number.isFinite(m.number)) return `numero invalide (${m.title})`;
        if (!/^https:\/\/soundcloud\.com\//.test(String(m.soundcloudUrl || ''))) return `lien SoundCloud invalide (${m.title})`;
      }
      return null;
    },
  },
  store: {
    path: 'public/store.json',
    check: (d) => {
      const a = arrOf(d);
      if (!a) return 'tableau attendu';
      for (const p of a) if (!isObj(p) || !Number.isFinite(p.id) || typeof p.caption !== 'string') return 'produit invalide';
      return null;
    },
  },
  releases: {
    path: 'public/releases.json',
    check: (d) => {
      const a = arrOf(d);
      if (!a) return 'tableau attendu';
      for (const r of a) if (!isObj(r) || !Number.isFinite(r.id) || typeof r.artist !== 'string' || typeof r.title !== 'string') return 'sortie invalide';
      return null;
    },
  },
  bio: {
    path: 'src/data/pressBio.json',
    check: (d) => {
      if (!isObj(d) || !Array.isArray(d.instagram)) return 'bio invalide';
      for (const l of ['en', 'fr', 'es']) {
        const b = d[l];
        if (!isObj(b) || typeof b.short !== 'string' || !Array.isArray(b.long)) return `bio ${l} invalide`;
      }
      return null;
    },
  },
};

/** Dossiers ou une image peut etre deposee. */
const UPLOAD_DIRS: Record<string, string> = {
  events: 'public/events',
  mixtapes: 'public/images/mixtapes',
  merch: 'public/images/merch',
  releases: 'public/images/releases',
};
const MAX_UPLOAD = 4 * 1024 * 1024;

const enc = new TextEncoder();
const b64url = (b: Uint8Array) => btoa(String.fromCharCode(...b)).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
const fromB64url = (s: string) => Uint8Array.from(atob(s.replace(/-/g, '+').replace(/_/g, '/')), (c) => c.charCodeAt(0));
const b64 = (b: Uint8Array) => {
  let s = '';
  for (let i = 0; i < b.length; i += 0x8000) s += String.fromCharCode(...b.subarray(i, i + 0x8000));
  return btoa(s);
};
const utf8b64 = (s: string) => b64(enc.encode(s));

function timingSafeEqual(a: Uint8Array, b: Uint8Array): boolean {
  if (a.length !== b.length) return false;
  let r = 0;
  for (let i = 0; i < a.length; i++) r |= a[i] ^ b[i];
  return r === 0;
}

async function sha256(s: string) {
  return new Uint8Array(await crypto.subtle.digest('SHA-256', enc.encode(s)));
}

async function hmacKey() {
  const raw = await sha256(`mm-admin|${CFG.email}|${CFG.pwHash}|${CFG.token}`);
  return crypto.subtle.importKey('raw', raw, { name: 'HMAC', hash: 'SHA-256' }, false, ['sign', 'verify']);
}

async function signToken(): Promise<{ token: string; exp: number }> {
  const exp = Date.now() + SESSION_MS;
  const payload = b64url(enc.encode(JSON.stringify({ sub: ownerEmail(), exp })));
  const sig = new Uint8Array(await crypto.subtle.sign('HMAC', await hmacKey(), enc.encode(payload)));
  return { token: `${payload}.${b64url(sig)}`, exp };
}

async function verifyToken(req: Request): Promise<boolean> {
  const h = req.headers.get('x-mm-admin') ?? '';
  const [payload, sig] = h.split('.');
  if (!payload || !sig || !ownerEmail()) return false;
  try {
    const ok = await crypto.subtle.verify('HMAC', await hmacKey(), fromB64url(sig), enc.encode(payload));
    if (!ok) return false;
    const p = JSON.parse(new TextDecoder().decode(fromB64url(payload)));
    return p.sub === ownerEmail() && typeof p.exp === 'number' && p.exp > Date.now();
  } catch {
    return false;
  }
}

function cors(req: Request): Record<string, string> {
  const o = req.headers.get('origin') ?? '';
  return {
    'Access-Control-Allow-Origin': ORIGINS.includes(o) ? o : ORIGINS[0],
    'Access-Control-Allow-Headers': 'content-type, x-mm-admin, authorization, apikey, x-client-info',
    'Access-Control-Allow-Methods': 'GET, POST, PUT, OPTIONS',
    'Access-Control-Max-Age': '600',
    Vary: 'Origin',
  };
}

const json = (req: Request, status: number, body: unknown) =>
  new Response(JSON.stringify(body), { status, headers: { ...cors(req), 'Content-Type': 'application/json', 'Cache-Control': 'no-store' } });

function gh(path: string, init: RequestInit = {}, accept = 'application/vnd.github+json') {
  return fetch(`https://api.github.com/repos/${REPO}${path}`, {
    ...init,
    headers: {
      Accept: accept,
      Authorization: `Bearer ${CFG.token}`,
      'X-GitHub-Api-Version': '2022-11-28',
      'User-Agent': 'mm-admin',
      ...(init.body ? { 'Content-Type': 'application/json' } : {}),
    },
  });
}

async function readFile(path: string): Promise<{ text: string; sha: string } | null> {
  const r = await gh(`/contents/${path}?ref=${BRANCH}`);
  if (r.status === 404) return null;
  if (!r.ok) throw new Error(`GitHub ${r.status}`);
  const j = await r.json();
  let text: string;
  if (j.content && j.encoding === 'base64') {
    const bin = atob(String(j.content).replace(/\n/g, ''));
    text = new TextDecoder().decode(Uint8Array.from(bin, (c) => c.charCodeAt(0)));
  } else {
    // Fichier de plus de 1 Mo : contenu brut
    text = await (await gh(`/contents/${path}?ref=${BRANCH}`, {}, 'application/vnd.github.raw')).text();
  }
  return { text, sha: j.sha };
}

async function writeFile(path: string, contentB64: string, message: string, sha?: string) {
  const r = await gh(`/contents/${path}`, {
    method: 'PUT',
    body: JSON.stringify({ message, content: contentB64, branch: BRANCH, ...(sha ? { sha } : {}) }),
  });
  if (r.status === 409 || r.status === 422) return { conflict: true as const };
  if (!r.ok) throw new Error(`GitHub ${r.status}: ${(await r.text()).slice(0, 200)}`);
  const j = await r.json();
  return { conflict: false as const, sha: j.content?.sha as string, commit: j.commit?.sha as string };
}

const db = () => createClient(env('SUPABASE_URL'), env('SUPABASE_SERVICE_ROLE_KEY'), { auth: { persistSession: false } });

function clientIp(req: Request) {
  return (req.headers.get('x-forwarded-for') ?? '').split(',')[0].trim() || 'inconnue';
}

const configured = () => !!CFG.pwHash && !!CFG.token && ownerEmail().includes('@');

const hex = (b: Uint8Array) => Array.from(b, (x) => x.toString(16).padStart(2, '0')).join('');
const unhex = (s: string) => Uint8Array.from(s.match(/../g) ?? [], (h) => parseInt(h, 16));

async function pbkdf2(password: string, salt: Uint8Array, iter: number) {
  const key = await crypto.subtle.importKey('raw', enc.encode(password), 'PBKDF2', false, ['deriveBits']);
  return new Uint8Array(await crypto.subtle.deriveBits({ name: 'PBKDF2', hash: 'SHA-256', salt, iterations: iter }, key, 256));
}

async function hashPassword(password: string) {
  const salt = crypto.getRandomValues(new Uint8Array(16));
  const iter = 210000;
  return `pbkdf2$${iter}$${hex(salt)}$${hex(await pbkdf2(password, salt, iter))}`;
}

async function checkPassword(given: string): Promise<boolean> {
  const h = CFG.pwHash;
  if (h.startsWith('plain:')) return timingSafeEqual(await sha256(given), await sha256(h.slice(6)));
  const [kind, iter, salt, want] = h.split('$');
  if (kind !== 'pbkdf2') {
    await sha256(given);
    return false;
  }
  return timingSafeEqual(await pbkdf2(given, unhex(salt), Number(iter)), unhex(want));
}

async function tooManyFails(ip: string) {
  const since = new Date(Date.now() - FAIL_WINDOW_MS).toISOString();
  const { count } = await db().from('mm_admin_login_attempts').select('id', { count: 'exact', head: true }).eq('ip', ip).eq('ok', false).gte('created_at', since);
  return (count ?? 0) >= MAX_FAILS;
}

/** Premiere configuration depuis /admin, avec le code d'activation a usage unique. */
async function setup(req: Request) {
  if (configured()) return json(req, 409, { error: "L'admin est deja configure." });
  const ip = clientIp(req);
  if (await tooManyFails(ip)) return json(req, 429, { error: 'Trop de tentatives. Reessaie dans 15 minutes.' });
  let body: { code?: string; email?: string; password?: string; token?: string } = {};
  try {
    body = await req.json();
  } catch { /* corps vide */ }
  const code = String(body.code ?? '').trim().toUpperCase();
  const okCode = !!CFG.setupCode && timingSafeEqual(await sha256(code), await sha256(CFG.setupCode));
  if (!okCode) {
    await db().from('mm_admin_login_attempts').insert({ ip, ok: false });
    await new Promise((r) => setTimeout(r, 600));
    return json(req, 401, { error: "Code d'activation incorrect." });
  }
  const email = String(body.email ?? '').trim().toLowerCase();
  const password = String(body.password ?? '');
  const token = String(body.token ?? '').trim();
  if (!/^[^@\s]+@[^@\s]+\.[^@\s]+$/.test(email)) return json(req, 400, { error: 'Courriel invalide.' });
  if (password.length < 10) return json(req, 400, { error: 'Mot de passe trop court : 10 caracteres minimum.' });
  if (!/^(github_pat_|ghp_)[A-Za-z0-9_]{20,}$/.test(token)) return json(req, 400, { error: 'La cle GitHub doit commencer par github_pat_.' });
  // La cle doit pouvoir ecrire dans le depot
  const r = await fetch(`https://api.github.com/repos/${REPO}`, {
    headers: { Accept: 'application/vnd.github+json', Authorization: `Bearer ${token}`, 'User-Agent': 'mm-admin', 'X-GitHub-Api-Version': '2022-11-28' },
  });
  if (!r.ok) return json(req, 400, { error: `GitHub refuse cette cle (${r.status}). Verifie qu'elle donne acces au depot MauditeMachine.` });
  const repo = await r.json();
  if (!repo.permissions?.push) return json(req, 400, { error: "Cette cle ne peut pas ecrire dans MauditeMachine : mets Contents sur Read and write." });
  const rows = [
    { key: 'email', value: email },
    { key: 'pw_hash', value: await hashPassword(password) },
    { key: 'github_token', value: token },
  ];
  const { error } = await db().from('mm_admin_config').upsert(rows.map((x) => ({ ...x, updated_at: new Date().toISOString() })));
  if (error) return json(req, 500, { error: 'Enregistrement impossible : ' + error.message });
  await db().from('mm_admin_config').delete().eq('key', 'setup_code');
  await db().from('mm_admin_login_attempts').insert({ ip, ok: true });
  await loadConfig();
  return json(req, 200, { ...(await signToken()), email: ownerEmail() });
}

/** Changer le mot de passe (session + ancien mot de passe). Toutes les autres sessions tombent. */
async function changePassword(req: Request) {
  const body = await req.json().catch(() => ({}));
  if (!(await checkPassword(String(body.current ?? '')))) return json(req, 401, { error: 'Mot de passe actuel incorrect.' });
  const next = String(body.next ?? '');
  if (next.length < 10) return json(req, 400, { error: 'Nouveau mot de passe trop court : 10 caracteres minimum.' });
  if (env('MM_ADMIN_PASSWORD')) return json(req, 409, { error: 'Le mot de passe est fixe par un secret Supabase : change-le la-bas.' });
  const { error } = await db().from('mm_admin_config').upsert({ key: 'pw_hash', value: await hashPassword(next), updated_at: new Date().toISOString() });
  if (error) return json(req, 500, { error: error.message });
  await loadConfig();
  return json(req, 200, { ...(await signToken()), email: ownerEmail() });
}

async function login(req: Request) {
  if (!configured()) return json(req, 503, { error: "L'admin n'est pas encore active.", setup: true });
  const ip = clientIp(req);
  const sb = db();
  if (await tooManyFails(ip)) return json(req, 429, { error: 'Trop de tentatives. Reessaie dans 15 minutes.' });

  let body: { email?: string; password?: string } = {};
  try {
    body = await req.json();
  } catch { /* corps vide */ }
  const email = String(body.email ?? '').trim().toLowerCase();
  const given = String(body.password ?? '');
  // Les deux comparaisons sont toujours faites, a temps constant
  const okPw = await checkPassword(given);
  const okEmail = timingSafeEqual(await sha256(email), await sha256(ownerEmail()));
  const ok = okPw && okEmail;
  await sb.from('mm_admin_login_attempts').insert({ ip, ok });
  if (!ok) {
    await new Promise((r) => setTimeout(r, 600));
    return json(req, 401, { error: 'Courriel ou mot de passe incorrect.' });
  }
  return json(req, 200, { ...(await signToken()), email: ownerEmail() });
}

/* ============================ Connexions Google et Instagram ============================
 * Mika colle dans /admin/connexions l'identifiant et le secret de SON appli Google (OAuth) et de SON appli Meta
 * (Instagram API with Instagram Login), puis clique Connecter : le consentement revient ici (/oauth/<p>/callback),
 * le jeton est garde dans mm_admin_config (service role seulement) et ne quitte jamais le serveur.
 * GET /stats/live lit Google Analytics 4, YouTube Analytics (pays) et Instagram, garde un releve par jour
 * dans mm_stats_daily (historique des courbes) et sert le cache de moins de 3 h.
 */
const FN_URL = 'https://jmpznduhnbcqyyznsyhe.supabase.co/functions/v1/mm-admin';
const ADMIN_URL = 'https://mauditemachine.com/admin/connexions';
const GOOGLE_SCOPES = [
  'https://www.googleapis.com/auth/analytics.readonly',
  'https://www.googleapis.com/auth/yt-analytics.readonly',
  'https://www.googleapis.com/auth/youtube.readonly',
  'openid',
  'email',
];
const IG_SCOPES = ['instagram_business_basic', 'instagram_business_manage_insights'];
const redirectUri = (p: string) => `${FN_URL}/oauth/${p}/callback`;

let RAW: Record<string, string> = {};
async function loadRaw() {
  const { data } = await db().from('mm_admin_config').select('key, value');
  RAW = {};
  for (const r of data ?? []) RAW[r.key] = r.value;
}
async function setRaw(rows: Record<string, string | null>) {
  const sb = db();
  const up = Object.entries(rows).filter(([, v]) => v != null).map(([key, value]) => ({ key, value: String(value), updated_at: new Date().toISOString() }));
  const del = Object.entries(rows).filter(([, v]) => v == null).map(([k]) => k);
  if (up.length) {
    const { error } = await sb.from('mm_admin_config').upsert(up);
    if (error) throw new Error(error.message);
  }
  if (del.length) await sb.from('mm_admin_config').delete().in('key', del);
  await loadRaw();
}

async function signState(p: string) {
  const payload = b64url(enc.encode(JSON.stringify({ p, exp: Date.now() + 15 * 60000, n: hex(crypto.getRandomValues(new Uint8Array(8))) })));
  const sig = new Uint8Array(await crypto.subtle.sign('HMAC', await hmacKey(), enc.encode(payload)));
  return `${payload}.${b64url(sig)}`;
}
async function checkState(state: string, p: string) {
  const [payload, sig] = state.split('.');
  if (!payload || !sig) return false;
  try {
    if (!(await crypto.subtle.verify('HMAC', await hmacKey(), fromB64url(sig), enc.encode(payload)))) return false;
    const j = JSON.parse(new TextDecoder().decode(fromB64url(payload)));
    return j.p === p && j.exp > Date.now();
  } catch {
    return false;
  }
}
const back = (q: string) => new Response(null, { status: 302, headers: { Location: `${ADMIN_URL}?${q}` } });

async function connectionsInfo(req: Request) {
  await loadRaw();
  return json(req, 200, {
    google: {
      app: !!(RAW.google_client_id && RAW.google_client_secret),
      clientId: RAW.google_client_id || '',
      connected: !!RAW.google_refresh,
      account: RAW.google_account || '',
      property: RAW.ga4_property || '',
      properties: RAW.ga4_properties ? JSON.parse(RAW.ga4_properties) : [],
      redirect: redirectUri('google'),
    },
    instagram: {
      app: !!(RAW.ig_app_id && RAW.ig_app_secret),
      appId: RAW.ig_app_id || '',
      connected: !!RAW.ig_token,
      username: RAW.ig_username || '',
      expires: RAW.ig_token_exp ? Number(RAW.ig_token_exp) : null,
      redirect: redirectUri('instagram'),
    },
  });
}

async function saveApp(req: Request, p: string) {
  const b = await req.json().catch(() => ({}));
  const id = String(b.id ?? '').trim();
  const secret = String(b.secret ?? '').trim();
  if (p === 'google') {
    if (!/\.apps\.googleusercontent\.com$/.test(id)) return json(req, 400, { error: "L'ID client Google finit par .apps.googleusercontent.com." });
    if (secret.length < 10) return json(req, 400, { error: 'Code secret du client manquant.' });
    await setRaw({ google_client_id: id, google_client_secret: secret });
  } else {
    if (!/^\d{6,}$/.test(id)) return json(req, 400, { error: "L'ID de l'appli Instagram est une suite de chiffres." });
    if (secret.length < 10) return json(req, 400, { error: "Clé secrète de l'appli Instagram manquante." });
    await setRaw({ ig_app_id: id, ig_app_secret: secret });
  }
  return connectionsInfo(req);
}

async function oauthStart(req: Request, p: string) {
  await loadRaw();
  const state = await signState(p);
  if (p === 'google') {
    if (!RAW.google_client_id) return json(req, 400, { error: "Colle d'abord l'ID client Google." });
    const q = new URLSearchParams({
      client_id: RAW.google_client_id, redirect_uri: redirectUri('google'), response_type: 'code',
      scope: GOOGLE_SCOPES.join(' '), access_type: 'offline', prompt: 'consent', include_granted_scopes: 'true', state,
    });
    return json(req, 200, { url: `https://accounts.google.com/o/oauth2/v2/auth?${q}` });
  }
  if (!RAW.ig_app_id) return json(req, 400, { error: "Colle d'abord l'ID de l'appli Instagram." });
  const q = new URLSearchParams({ client_id: RAW.ig_app_id, redirect_uri: redirectUri('instagram'), response_type: 'code', scope: IG_SCOPES.join(','), state });
  return json(req, 200, { url: `https://www.instagram.com/oauth/authorize?${q}` });
}

async function googleAccess(): Promise<string> {
  const r = await fetch('https://oauth2.googleapis.com/token', {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
    body: new URLSearchParams({ client_id: RAW.google_client_id, client_secret: RAW.google_client_secret, refresh_token: RAW.google_refresh, grant_type: 'refresh_token' }),
  });
  const j = await r.json();
  if (!r.ok) throw new Error(`Google ${r.status} ${j.error ?? ''} ${j.error_description ?? ''}`.trim());
  return j.access_token;
}

async function googleProperties(token: string) {
  const r = await fetch('https://analyticsadmin.googleapis.com/v1beta/accountSummaries?pageSize=200', { headers: { Authorization: `Bearer ${token}` } });
  const j = await r.json();
  if (!r.ok) throw new Error(`Analytics Admin ${r.status} ${j.error?.message ?? ''}`);
  const out: { id: string; name: string; account: string }[] = [];
  for (const a of j.accountSummaries ?? []) for (const p of a.propertySummaries ?? []) out.push({ id: String(p.property).replace('properties/', ''), name: p.displayName, account: a.displayName });
  return out;
}

async function oauthCallback(req: Request, p: string, url: URL) {
  await loadRaw();
  const err = url.searchParams.get('error');
  if (err) return back(`err=${encodeURIComponent(p + ': ' + (url.searchParams.get('error_description') || err))}`);
  if (!(await checkState(url.searchParams.get('state') ?? '', p))) return back(`err=${encodeURIComponent('Lien expire, recommence.')}`);
  const code = url.searchParams.get('code') ?? '';
  try {
    if (p === 'google') {
      const r = await fetch('https://oauth2.googleapis.com/token', {
        method: 'POST',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
        body: new URLSearchParams({ code, client_id: RAW.google_client_id, client_secret: RAW.google_client_secret, redirect_uri: redirectUri('google'), grant_type: 'authorization_code' }),
      });
      const j = await r.json();
      if (!r.ok || !j.refresh_token) throw new Error(j.error_description || j.error || 'pas de jeton longue duree');
      let account = '';
      try {
        const id = JSON.parse(new TextDecoder().decode(fromB64url(String(j.id_token ?? '').split('.')[1] ?? '')));
        account = id.email ?? '';
      } catch { /* pas d'id_token */ }
      let props: { id: string; name: string; account: string }[] = [];
      try { props = await googleProperties(j.access_token); } catch { /* API Admin pas activee */ }
      const pick = props.find((x) => /maudite/i.test(x.name + x.account)) ?? props[0];
      await setRaw({ google_refresh: j.refresh_token, google_account: account || null, ga4_properties: JSON.stringify(props), ga4_property: pick?.id ?? null });
      await db().from('mm_stats_daily').delete().eq('source', 'google').eq('day', new Date().toISOString().slice(0, 10));
      return back('ok=google');
    }
    const form = new FormData();
    form.set('client_id', RAW.ig_app_id);
    form.set('client_secret', RAW.ig_app_secret);
    form.set('grant_type', 'authorization_code');
    form.set('redirect_uri', redirectUri('instagram'));
    form.set('code', code.replace(/#_$/, ''));
    const r = await fetch('https://api.instagram.com/oauth/access_token', { method: 'POST', body: form });
    const j = await r.json();
    if (!r.ok || !j.access_token) throw new Error(j.error_message || j.error?.message || 'echange refuse');
    const ll = await fetch(`https://graph.instagram.com/access_token?grant_type=ig_exchange_token&client_secret=${encodeURIComponent(RAW.ig_app_secret)}&access_token=${encodeURIComponent(j.access_token)}`).then((x) => x.json());
    if (!ll.access_token) throw new Error(ll.error?.message || 'jeton longue duree refuse');
    const me = await fetch(`https://graph.instagram.com/me?fields=user_id,username&access_token=${encodeURIComponent(ll.access_token)}`).then((x) => x.json());
    await setRaw({ ig_token: ll.access_token, ig_token_exp: String(Date.now() + Number(ll.expires_in ?? 5184000) * 1000), ig_username: me.username ?? null, ig_user: String(me.user_id ?? j.user_id ?? '') });
    await db().from('mm_stats_daily').delete().eq('source', 'instagram').eq('day', new Date().toISOString().slice(0, 10));
    return back('ok=instagram');
  } catch (e) {
    return back(`err=${encodeURIComponent(p + ': ' + String((e as Error).message).slice(0, 160))}`);
  }
}

async function disconnect(req: Request, p: string) {
  if (p === 'google') await setRaw({ google_refresh: null, google_account: null, ga4_property: null, ga4_properties: null });
  else await setRaw({ ig_token: null, ig_token_exp: null, ig_username: null, ig_user: null });
  return connectionsInfo(req);
}

async function setProperty(req: Request) {
  const b = await req.json().catch(() => ({}));
  const id = String(b.property ?? '');
  if (!/^\d+$/.test(id)) return json(req, 400, { error: 'Propriete invalide' });
  await setRaw({ ga4_property: id });
  await db().from('mm_stats_daily').delete().eq('source', 'google').eq('day', new Date().toISOString().slice(0, 10));
  return connectionsInfo(req);
}

async function fetchGoogleStats() {
  const token = await googleAccess();
  const out: Record<string, unknown> = { status: 'ok' };
  const soft = async <T>(fn: () => Promise<T>) => { try { return await fn(); } catch (e) { return { error: String((e as Error).message).slice(0, 160) } as unknown as T; } };
  if (RAW.ga4_property) {
    const run = async (dimensions: string[], metrics: string[], limit = 12, days = 90) => {
      const r = await fetch(`https://analyticsdata.googleapis.com/v1beta/properties/${RAW.ga4_property}:runReport`, {
        method: 'POST',
        headers: { Authorization: `Bearer ${token}`, 'Content-Type': 'application/json' },
        body: JSON.stringify({
          dateRanges: [{ startDate: `${days}daysAgo`, endDate: 'today' }],
          dimensions: dimensions.map((name) => ({ name })), metrics: metrics.map((name) => ({ name })), limit,
          ...(dimensions[0] === 'date' ? { orderBys: [{ dimension: { dimensionName: 'date' } }] } : {}),
        }),
      });
      const j = await r.json();
      if (!r.ok) throw new Error(`GA4 ${r.status} ${j.error?.message ?? ''}`);
      return j;
    };
    const rows = (j: { rows?: { dimensionValues: { value: string }[]; metricValues: { value: string }[] }[] }) =>
      (j?.rows ?? []).map((x) => ({ key: x.dimensionValues.map((d) => d.value).join(' · '), value: Number(x.metricValues[0].value) }));
    const [tot, tot30, daily, countries, cities, channels, pages, sources, devices, events] = await Promise.all([
      run([], ['activeUsers', 'sessions', 'screenPageViews', 'averageSessionDuration', 'engagementRate', 'newUsers'], 1),
      run([], ['activeUsers', 'sessions', 'screenPageViews'], 1, 30),
      run(['date'], ['activeUsers'], 120),
      soft(() => run(['country'], ['activeUsers'], 12)),
      soft(() => run(['city'], ['activeUsers'], 12)),
      soft(() => run(['sessionDefaultChannelGroup'], ['sessions'], 10)),
      soft(() => run(['pagePath'], ['screenPageViews'], 12)),
      soft(() => run(['sessionSource'], ['sessions'], 10)),
      soft(() => run(['deviceCategory'], ['activeUsers'], 5)),
      soft(() => run(['eventName'], ['eventCount'], 15)),
    ]);
    const t = tot?.rows?.[0]?.metricValues ?? [];
    const t30 = tot30?.rows?.[0]?.metricValues ?? [];
    out.ga4 = {
      property: RAW.ga4_property,
      users: Number(t[0]?.value ?? 0), sessions: Number(t[1]?.value ?? 0), pageViews: Number(t[2]?.value ?? 0),
      avgSession: Number(t[3]?.value ?? 0), engagement: Number(t[4]?.value ?? 0), newUsers: Number(t[5]?.value ?? 0),
      users30: Number(t30[0]?.value ?? 0), sessions30: Number(t30[1]?.value ?? 0), pageViews30: Number(t30[2]?.value ?? 0),
      daily: rows(daily).map((r) => ({ date: `${r.key.slice(0, 4)}-${r.key.slice(4, 6)}-${r.key.slice(6, 8)}`, value: r.value })),
      countries: rows(countries), cities: rows(cities), channels: rows(channels), pages: rows(pages), sources: rows(sources),
      devices: rows(devices), events: rows(events),
    };
  } else {
    out.ga4 = { error: 'Aucune propriete Google Analytics trouvee sur ce compte Google.' };
  }
  out.youtube = await soft(async () => {
    const q = (extra: Record<string, string>) =>
      fetch(`https://youtubeanalytics.googleapis.com/v2/reports?${new URLSearchParams({ ids: 'channel==MINE', startDate: new Date(Date.now() - 365 * 86400000).toISOString().slice(0, 10), endDate: new Date().toISOString().slice(0, 10), ...extra })}`, { headers: { Authorization: `Bearer ${token}` } }).then(async (r) => {
        const j = await r.json();
        if (!r.ok) throw new Error(`YouTube Analytics ${r.status} ${j.error?.message ?? ''}`);
        return j;
      });
    const [geo, age, totals] = await Promise.all([
      q({ dimensions: 'country', metrics: 'views,estimatedMinutesWatched', sort: '-views', maxResults: '15' }),
      soft(() => q({ dimensions: 'ageGroup,gender', metrics: 'viewerPercentage' })),
      q({ metrics: 'views,estimatedMinutesWatched,subscribersGained,subscribersLost,averageViewDuration' }),
    ]);
    const tr = totals.rows?.[0] ?? [];
    return {
      countries: (geo.rows ?? []).map((r: [string, number, number]) => ({ key: r[0], value: r[1], minutes: r[2] })),
      demographics: ((age as { rows?: [string, string, number][] })?.rows ?? []).map((r) => ({ key: `${r[0].replace('age', '')} ${r[1] === 'female' ? 'F' : r[1] === 'male' ? 'H' : ''}`.trim(), value: r[2] })),
      views365: tr[0] ?? 0, minutes365: tr[1] ?? 0, subsGained365: tr[2] ?? 0, subsLost365: tr[3] ?? 0, avgViewSec: tr[4] ?? 0,
    };
  });
  return out;
}

async function fetchInstagramStats() {
  // Le jeton dure 60 jours : on le prolonge des qu'il a plus de 24 h et qu'il reste moins de 30 jours
  const exp = Number(RAW.ig_token_exp ?? 0);
  if (exp && exp - Date.now() < 30 * 86400000) {
    const r = await fetch(`https://graph.instagram.com/refresh_access_token?grant_type=ig_refresh_token&access_token=${encodeURIComponent(RAW.ig_token)}`).then((x) => x.json()).catch(() => ({}));
    if (r.access_token) await setRaw({ ig_token: r.access_token, ig_token_exp: String(Date.now() + Number(r.expires_in ?? 5184000) * 1000) });
  }
  const tok = encodeURIComponent(RAW.ig_token);
  const G = 'https://graph.instagram.com/v21.0';
  const get = async (path: string) => {
    const r = await fetch(`${G}${path}${path.includes('?') ? '&' : '?'}access_token=${tok}`);
    const j = await r.json();
    if (!r.ok) throw new Error(`Instagram ${r.status} ${j.error?.message ?? ''}`);
    return j;
  };
  const soft = async <T>(fn: () => Promise<T>) => { try { return await fn(); } catch (e) { return { error: String((e as Error).message).slice(0, 160) } as unknown as T; } };
  const me = await get('/me?fields=user_id,username,name,followers_count,follows_count,media_count,profile_picture_url');
  const media = await soft(() => get('/me/media?fields=id,caption,media_type,media_product_type,thumbnail_url,media_url,permalink,timestamp,like_count,comments_count&limit=30'));
  const since = Math.floor(Date.now() / 1000) - 28 * 86400;
  const until = Math.floor(Date.now() / 1000);
  const insights = await soft(() => get(`/me/insights?metric=reach,views,profile_views,accounts_engaged,total_interactions,likes,comments,shares,saves,follows_and_unfollows,website_clicks&period=day&metric_type=total_value&since=${since}&until=${until}`));
  const demo = async (breakdown: string) =>
    soft(() => get(`/me/insights?metric=follower_demographics&period=lifetime&metric_type=total_value&timeframe=this_month&breakdown=${breakdown}`));
  const [byCountry, byCity, byAge] = await Promise.all([demo('country'), demo('city'), demo('age')]);
  const flat = (j: { data?: { total_value?: { breakdowns?: { results?: { dimension_values: string[]; value: number }[] }[] } }[] }) =>
    (j?.data?.[0]?.total_value?.breakdowns?.[0]?.results ?? []).map((r) => ({ key: r.dimension_values.join(' '), value: r.value })).sort((a, b) => b.value - a.value);
  const ins: Record<string, number> = {};
  for (const d of (insights as { data?: { name: string; total_value?: { value: number } }[] })?.data ?? []) ins[d.name] = d.total_value?.value ?? 0;
  // Media : on garde l'essentiel, plus les vues de chaque reel/post (soft)
  const list = ((media as { data?: Record<string, unknown>[] })?.data ?? []).map((m) => ({
    id: m.id, caption: String(m.caption ?? '').slice(0, 120), type: m.media_product_type ?? m.media_type, thumb: m.thumbnail_url ?? m.media_url,
    url: m.permalink, date: m.timestamp, likes: Number(m.like_count ?? 0), comments: Number(m.comments_count ?? 0),
  }));
  return {
    status: 'ok',
    username: me.username, name: me.name, picture: me.profile_picture_url,
    followers: Number(me.followers_count ?? 0), follows: Number(me.follows_count ?? 0), mediaCount: Number(me.media_count ?? 0),
    last28: ins, insightsError: (insights as { error?: string })?.error,
    countries: flat(byCountry as never), cities: flat(byCity as never), ages: flat(byAge as never),
    demoError: (byCountry as { error?: string })?.error,
    media: list,
  };
}

async function statsLive(req: Request, force: boolean) {
  await loadRaw();
  const day = new Date().toISOString().slice(0, 10);
  const sb = db();
  const { data: cached } = await sb.from('mm_stats_daily').select('source, data, updated_at').eq('day', day);
  const fresh = (s: string) => {
    const c = cached?.find((x) => x.source === s);
    return c && !force && Date.now() - new Date(c.updated_at).getTime() < 3 * 3600000 ? c.data : null;
  };
  const out: Record<string, unknown> = {};
  const jobs: [string, boolean, () => Promise<unknown>][] = [
    ['google', !!RAW.google_refresh, fetchGoogleStats],
    ['instagram', !!RAW.ig_token, fetchInstagramStats],
  ];
  await Promise.all(jobs.map(async ([s, on, fn]) => {
    if (!on) { out[s] = { status: 'off' }; return; }
    const c = fresh(s);
    if (c) { out[s] = c; return; }
    try {
      const d = await fn();
      out[s] = d;
      await sb.from('mm_stats_daily').upsert({ day, source: s, data: d, updated_at: new Date().toISOString() });
    } catch (e) {
      const prev = cached?.find((x) => x.source === s)?.data;
      out[s] = prev ?? { status: 'error', error: String((e as Error).message).slice(0, 200) };
    }
  }));
  // Historique : un point par jour
  const { data: hist } = await sb.from('mm_stats_daily').select('day, source, data').order('day').limit(1000);
  out.history = (hist ?? []).map((h) => ({
    day: h.day, source: h.source,
    followers: h.source === 'instagram' ? (h.data as { followers?: number })?.followers ?? null : null,
    users30: h.source === 'google' ? (h.data as { ga4?: { users30?: number } })?.ga4?.users30 ?? null : null,
  }));
  return json(req, 200, out);
}

/* ================================== Spotify for Developers ==================================
 * (2026-12-11, Mika : "integrer l'API Spotify for Developers cote serveur uniquement")
 * - Cles : SPOTIFY_CLIENT_ID / SPOTIFY_CLIENT_SECRET / SPOTIFY_ARTIST_ID en secrets de la fonction (le .env du serveur)
 *   passent avant ; sinon celles collees dans /admin/spotify (table mm_admin_config, service role seulement).
 *   Le secret ne quitte jamais le serveur.
 * - OAuth 2.0 Client Credentials : jeton garde en memoire, redemande 60 s avant son expiration et sur un 401.
 * - Synchro : profil, catalogue (albums, singles, compilations : pochette, date, UPC, ISRC de chaque titre, lien),
 *   Top Tracks. Cache 24 h dans mm_spotify_cache ; GET /spotify resynchronise tout seul si le cache a plus de 24 h,
 *   POST /spotify/sync force. Depuis fevrier 2026, Spotify ne donne plus aux applis en mode developpement
 *   followers, popularity ni label, et a retire /artists/{id}/top-tracks : les champs restent null et l'admin le dit.
 * - Site public : public/data/spotify.json (releases visibles seulement) ; masquer / afficher = cle spotify_hidden,
 *   publie par POST /spotify/visibility (un commit sur main, seulement si le fichier change).
 */
const SP_DEFAULT_ARTIST = '2FHPGWPEBQbCsgkLP9uuI4'; // Maudite Machine
const SP_TTL_MS = 24 * 3600 * 1000;
const SP_PUBLIC_PATH = 'public/data/spotify.json';
const SP_API = 'https://api.spotify.com/v1';
let SP_TOKEN: { token: string; exp: number; id: string } | null = null;

function spCreds() {
  const fromEnv = !!(env('SPOTIFY_CLIENT_ID') && env('SPOTIFY_CLIENT_SECRET'));
  return {
    id: fromEnv ? env('SPOTIFY_CLIENT_ID') : RAW.spotify_client_id || '',
    secret: fromEnv ? env('SPOTIFY_CLIENT_SECRET') : RAW.spotify_client_secret || '',
    artist: env('SPOTIFY_ARTIST_ID') || RAW.spotify_artist_id || SP_DEFAULT_ARTIST,
    source: fromEnv ? 'env' : RAW.spotify_client_id ? 'admin' : null,
  };
}

async function spRequestToken(id: string, secret: string) {
  const r = await fetch('https://accounts.spotify.com/api/token', {
    method: 'POST',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded', Authorization: `Basic ${btoa(`${id}:${secret}`)}` },
    body: new URLSearchParams({ grant_type: 'client_credentials' }),
  });
  const j = await r.json().catch(() => ({}));
  if (!r.ok || !j.access_token) {
    const why = j.error === 'invalid_client' ? 'Client ID ou Client secret refuse par Spotify' : `${j.error ?? r.status} ${j.error_description ?? ''}`.trim();
    throw new Error(`Jeton Spotify : ${why}`);
  }
  return { token: String(j.access_token), exp: Date.now() + Number(j.expires_in ?? 3600) * 1000, id };
}

/** Jeton Client Credentials, renouvele tout seul (60 s avant l'expiration, ou apres un 401). */
async function spToken(force = false) {
  const c = spCreds();
  if (!c.id || !c.secret) throw new Error('Cles Spotify manquantes');
  if (force || !SP_TOKEN || SP_TOKEN.id !== c.id || SP_TOKEN.exp - Date.now() < 60_000) SP_TOKEN = await spRequestToken(c.id, c.secret);
  return SP_TOKEN.token;
}

// deno-lint-ignore no-explicit-any
async function spGet(pathOrUrl: string, tries = 3): Promise<any> {
  const url = pathOrUrl.startsWith('http') ? pathOrUrl : `${SP_API}${pathOrUrl}`;
  let renew = false;
  for (let i = 0; ; i++) {
    const r = await fetch(url, { headers: { Authorization: `Bearer ${await spToken(renew)}` } });
    renew = false;
    if (r.ok) return r.json();
    const body = await r.json().catch(() => ({}));
    if (i < tries - 1 && r.status === 401) { renew = true; continue; }
    if (i < tries - 1 && (r.status === 429 || r.status >= 500)) {
      const wait = Math.min(8, Number(r.headers.get('retry-after') ?? 2)) * 1000;
      await new Promise((ok) => setTimeout(ok, wait));
      continue;
    }
    const e = new Error(`Spotify ${r.status} ${body?.error?.message ?? ''}`.trim()) as Error & { status?: number };
    e.status = r.status;
    throw e;
  }
}

/** Lance fn sur chaque element, n a la fois. */
async function pool<T, R>(items: T[], n: number, fn: (x: T) => Promise<R>): Promise<R[]> {
  const out: R[] = new Array(items.length);
  let k = 0;
  await Promise.all(Array.from({ length: Math.min(n, items.length) }, async () => {
    while (k < items.length) {
      const i = k++;
      out[i] = await fn(items[i]);
    }
  }));
  return out;
}

// deno-lint-ignore no-explicit-any
const spImages = (imgs: any[] | undefined) => (imgs ?? []).map((i) => ({ url: String(i.url), width: i.width ?? null, height: i.height ?? null })).sort((a, b) => (b.width ?? 0) - (a.width ?? 0));

async function spotifyFetchAll() {
  const c = spCreds();
  const a = await spGet(`/artists/${c.artist}`);
  const artist = {
    id: a.id, name: a.name, url: a.external_urls?.spotify ?? `https://open.spotify.com/artist/${a.id}`,
    images: spImages(a.images), genres: Array.isArray(a.genres) ? a.genres : [],
    followers: typeof a.followers?.total === 'number' ? a.followers.total : null,
    popularity: typeof a.popularity === 'number' ? a.popularity : null,
  };

  // Catalogue : toutes les pages (limit 10, sur pour tous les modes de quota)
  // deno-lint-ignore no-explicit-any
  const simple: any[] = [];
  let next: string | null = `/artists/${c.artist}/albums?include_groups=album,single,compilation&limit=10`;
  for (let guard = 0; next && guard < 60; guard++) {
    const page = await spGet(next);
    simple.push(...(page.items ?? []));
    next = page.next ?? null;
  }
  const seen = new Set<string>();
  const albumsSimple = simple.filter((x) => x?.id && !seen.has(x.id) && seen.add(x.id));

  // Detail de chaque sortie (UPC, titres), puis ISRC de chaque titre (plus de lot depuis fevrier 2026)
  const details = await pool(albumsSimple, 4, (x) => spGet(`/albums/${x.id}`));
  // deno-lint-ignore no-explicit-any
  const trackIds = details.flatMap((d: any) => (d.tracks?.items ?? []).map((t: any) => t.id)).filter(Boolean) as string[];
  const isrc: Record<string, string | null> = {};
  await pool([...new Set(trackIds)], 6, async (id) => {
    try {
      const t = await spGet(`/tracks/${id}`);
      isrc[id] = t.external_ids?.isrc ?? null;
    } catch {
      isrc[id] = null;
    }
  });

  // deno-lint-ignore no-explicit-any
  const releases = details.map((d: any, i: number) => ({
    id: d.id,
    name: d.name,
    type: (albumsSimple[i].album_type ?? d.album_type ?? 'album') as string,
    group: albumsSimple[i].album_group ?? null,
    date: d.release_date ?? null,
    datePrecision: d.release_date_precision ?? null,
    totalTracks: d.total_tracks ?? d.tracks?.items?.length ?? 0,
    upc: d.external_ids?.upc ?? null,
    label: d.label ?? null,
    url: d.external_urls?.spotify ?? `https://open.spotify.com/album/${d.id}`,
    images: spImages(d.images),
    // deno-lint-ignore no-explicit-any
    artists: (d.artists ?? []).map((x: any) => x.name),
    // deno-lint-ignore no-explicit-any
    tracks: (d.tracks?.items ?? []).map((t: any) => ({
      id: t.id, name: t.name, number: t.track_number, disc: t.disc_number, durationMs: t.duration_ms,
      explicit: !!t.explicit, isrc: isrc[t.id] ?? null, url: t.external_urls?.spotify ?? `https://open.spotify.com/track/${t.id}`,
      // deno-lint-ignore no-explicit-any
      artists: (t.artists ?? []).map((x: any) => x.name),
    })),
  })).sort((x, y) => String(y.date ?? '').localeCompare(String(x.date ?? '')));

  // Top Tracks : retire des applis en mode developpement depuis fevrier 2026, garde si l'appli y a droit
  // deno-lint-ignore no-explicit-any
  let topTracks: any[] | null = null;
  let topTracksNote: string | null = null;
  try {
    const t = await spGet(`/artists/${c.artist}/top-tracks?market=CA`, 1);
    // deno-lint-ignore no-explicit-any
    topTracks = (t.tracks ?? []).map((x: any) => ({
      id: x.id, name: x.name, album: x.album?.name ?? null, albumId: x.album?.id ?? null, image: spImages(x.album?.images)[0]?.url ?? null,
      durationMs: x.duration_ms, popularity: typeof x.popularity === 'number' ? x.popularity : null, isrc: x.external_ids?.isrc ?? null,
      url: x.external_urls?.spotify ?? `https://open.spotify.com/track/${x.id}`,
    }));
  } catch (e) {
    const st = (e as { status?: number }).status;
    topTracksNote = st === 403 || st === 404
      ? 'Spotify a retiré les Top Tracks aux applis en mode développement (février 2026).'
      : String((e as Error).message).slice(0, 160);
  }

  return { artist, releases, topTracks, topTracksNote, fetchedAt: new Date().toISOString() };
}

// deno-lint-ignore no-explicit-any
async function spCacheRow(): Promise<{ data: any; synced_at: string | null; error: string | null; error_at: string | null } | null> {
  const { data } = await db().from('mm_spotify_cache').select('data, synced_at, error, error_at').eq('id', 1).maybeSingle();
  return data;
}

const spHidden = (): string[] => {
  try { return JSON.parse(RAW.spotify_hidden || '[]'); } catch { return []; }
};

/** Fichier lu par le site public : sorties visibles seulement, sans les champs internes. */
// deno-lint-ignore no-explicit-any
function spPublicJson(data: any, hidden: string[]) {
  const hide = new Set(hidden);
  return {
    source: 'spotify',
    artist: data.artist ? { id: data.artist.id, name: data.artist.name, url: data.artist.url, image: data.artist.images?.[0]?.url ?? null, genres: data.artist.genres ?? [] } : null,
    // deno-lint-ignore no-explicit-any
    releases: (data.releases ?? []).filter((r: any) => !hide.has(r.id)).map((r: any) => ({
      id: r.id, name: r.name, type: r.type, date: r.date, url: r.url, upc: r.upc,
      cover: r.images?.[0]?.url ?? null, coverSmall: r.images?.[r.images.length - 1]?.url ?? null,
      // deno-lint-ignore no-explicit-any
      tracks: (r.tracks ?? []).map((t: any) => ({ name: t.name, isrc: t.isrc, url: t.url, durationMs: t.durationMs })),
    })),
    // deno-lint-ignore no-explicit-any
    topTracks: data.topTracks ? data.topTracks.map((t: any) => ({ name: t.name, url: t.url, image: t.image, isrc: t.isrc })) : null,
  };
}

/** Ecrit public/data/spotify.json sur main, seulement si le contenu change. */
// deno-lint-ignore no-explicit-any
async function spPublish(data: any, why: string): Promise<{ commit: string | null }> {
  const pub = spPublicJson(data, spHidden());
  const cur = await readFile(SP_PUBLIC_PATH).catch(() => null);
  if (cur) {
    try {
      const old = JSON.parse(cur.text);
      delete old.updated;
      if (JSON.stringify(old) === JSON.stringify(pub)) return { commit: null };
    } catch { /* fichier abime : on le reecrit */ }
  }
  const text = JSON.stringify({ updated: new Date().toISOString(), ...pub }, null, 2).replace(/[\u2013\u2014]/g, '-') + '\n';
  const r = await writeFile(SP_PUBLIC_PATH, utf8b64(text), `admin(spotify): ${why}`, cur?.sha);
  if (r.conflict) throw new Error('Le fichier du site a change entre-temps, reessaie.');
  return { commit: r.commit ?? null };
}

async function spotifySync(why = 'synchro') {
  const sb = db();
  try {
    const data = await spotifyFetchAll();
    await sb.from('mm_spotify_cache').upsert({ id: 1, data, synced_at: new Date().toISOString(), error: null, error_at: null });
    let publishError: string | null = null;
    try { await spPublish(data, why); } catch (e) { publishError = String((e as Error).message).slice(0, 160); }
    return { ok: true as const, publishError };
  } catch (e) {
    const msg = String((e as Error).message).slice(0, 240);
    await sb.from('mm_spotify_cache').upsert({ id: 1, error: msg, error_at: new Date().toISOString() });
    return { ok: false as const, error: msg };
  }
}

async function spotifyInfo(req: Request, opts: { force?: boolean; extra?: Record<string, unknown> } = {}) {
  await loadRaw();
  const c = spCreds();
  let row = await spCacheRow();
  let syncResult: Awaited<ReturnType<typeof spotifySync>> | null = null;
  const age = row?.synced_at ? Date.now() - new Date(row.synced_at).getTime() : Infinity;
  // Une erreur recente (moins de 15 min) ne relance pas la synchro automatique a chaque visite
  const recentError = row?.error_at && Date.now() - new Date(row.error_at).getTime() < 15 * 60000;
  if (c.source && (opts.force || (age > SP_TTL_MS && !recentError))) {
    syncResult = await spotifySync(opts.force ? 'synchro forcee depuis /admin' : 'synchro automatique (24 h)');
    row = await spCacheRow();
  }
  let tokenOk: boolean | null = null;
  let tokenError: string | null = null;
  if (c.source) {
    try { await spToken(); tokenOk = true; } catch (e) { tokenOk = false; tokenError = String((e as Error).message); }
  }
  return json(req, 200, {
    configured: !!c.source,
    source: c.source,
    clientId: c.id ? `${c.id.slice(0, 6)}…${c.id.slice(-4)}` : '',
    artistId: c.artist,
    artistFromEnv: !!env('SPOTIFY_ARTIST_ID'),
    token: { ok: tokenOk, error: tokenError, expiresAt: SP_TOKEN?.exp ?? null },
    syncedAt: row?.synced_at ?? null,
    nextSync: row?.synced_at ? new Date(new Date(row.synced_at).getTime() + SP_TTL_MS).toISOString() : null,
    error: row?.error ?? null,
    errorAt: row?.error_at ?? null,
    publishError: syncResult && syncResult.ok ? syncResult.publishError : null,
    hidden: spHidden(),
    publicPath: SP_PUBLIC_PATH,
    data: row?.data ?? null,
    ...(opts.extra ?? {}),
  });
}

async function spotifySaveCreds(req: Request) {
  if (env('SPOTIFY_CLIENT_ID') && env('SPOTIFY_CLIENT_SECRET')) return json(req, 409, { error: 'Les cles sont fixees par les secrets du serveur.' });
  const b = await req.json().catch(() => ({}));
  const id = String(b.id ?? '').trim();
  const secret = String(b.secret ?? '').trim();
  const artistIn = String(b.artist ?? '').trim();
  const artist = (artistIn.match(/artist[/:]([A-Za-z0-9]{22})/)?.[1] ?? artistIn) || SP_DEFAULT_ARTIST;
  if (!/^[a-f0-9]{32}$/i.test(id)) return json(req, 400, { error: 'Le Client ID Spotify fait 32 caracteres (chiffres et lettres a-f).' });
  if (!/^[a-f0-9]{32}$/i.test(secret)) return json(req, 400, { error: 'Le Client secret Spotify fait 32 caracteres (chiffres et lettres a-f).' });
  if (!/^[A-Za-z0-9]{22}$/.test(artist)) return json(req, 400, { error: "ID d'artiste invalide : colle le lien du profil Spotify ou ses 22 caracteres." });
  // Les cles doivent donner un jeton avant d'etre gardees
  try {
    SP_TOKEN = await spRequestToken(id, secret);
  } catch (e) {
    return json(req, 400, { error: String((e as Error).message) });
  }
  await setRaw({ spotify_client_id: id, spotify_client_secret: secret, spotify_artist_id: artist === SP_DEFAULT_ARTIST ? null : artist });
  await db().from('mm_spotify_cache').delete().eq('id', 1);
  return spotifyInfo(req, { force: true });
}

async function spotifyDisconnect(req: Request) {
  await setRaw({ spotify_client_id: null, spotify_client_secret: null, spotify_artist_id: null });
  SP_TOKEN = null;
  return spotifyInfo(req);
}

async function spotifyVisibility(req: Request) {
  const b = await req.json().catch(() => ({}));
  const hidden = Array.isArray(b.hidden) ? [...new Set(b.hidden.map(String).filter((x: string) => /^[A-Za-z0-9]{22}$/.test(x)))] : null;
  if (!hidden) return json(req, 400, { error: 'Liste invalide' });
  await setRaw({ spotify_hidden: JSON.stringify(hidden) });
  const row = await spCacheRow();
  if (!row?.data) return json(req, 409, { error: "Pas encore de synchro : clique d'abord Forcer la synchro." });
  const r = await spPublish(row.data, `${hidden.length} sortie${hidden.length > 1 ? 's' : ''} masquee${hidden.length > 1 ? 's' : ''} sur le site`);
  return spotifyInfo(req, { extra: { commit: r.commit } });
}

function sniffImage(b: Uint8Array): string | null {
  if (b.length > 12 && b[0] === 0x52 && b[1] === 0x49 && b[2] === 0x46 && b[3] === 0x46 && b[8] === 0x57 && b[9] === 0x45 && b[10] === 0x42 && b[11] === 0x50) return 'webp';
  if (b.length > 3 && b[0] === 0xff && b[1] === 0xd8 && b[2] === 0xff) return 'jpg';
  if (b.length > 8 && b[0] === 0x89 && b[1] === 0x50 && b[2] === 0x4e && b[3] === 0x47) return 'png';
  return null;
}

Deno.serve(async (req) => {
  if (req.method === 'OPTIONS') return new Response(null, { status: 204, headers: cors(req) });
  const url = new URL(req.url);
  // /functions/v1/mm-admin/<route>
  const route = url.pathname.replace(/^.*\/mm-admin/, '') || '/';

  try {
    await loadConfig();
    if (route === '/login' && req.method === 'POST') return await login(req);
    if (route === '/setup' && req.method === 'POST') return await setup(req);
    if (route === '/health') return json(req, 200, { ok: true, configured: configured() });
    const cb = route.match(/^\/oauth\/(google|instagram)\/callback$/);
    if (cb && req.method === 'GET') return await oauthCallback(req, cb[1], url);

    if (!(await verifyToken(req))) return json(req, 401, { error: 'Session expiree, reconnecte-toi.' });

    if (route === '/session') return json(req, 200, { email: ownerEmail() });
    if (route === '/password' && req.method === 'POST') return await changePassword(req);
    if (route === '/connections' && req.method === 'GET') return await connectionsInfo(req);
    const ca = route.match(/^\/connections\/(google|instagram)(\/disconnect)?$/);
    if (ca && req.method === 'POST') return ca[2] ? await disconnect(req, ca[1]) : await saveApp(req, ca[1]);
    if (route === '/connections/google/property' && req.method === 'POST') return await setProperty(req);
    const os = route.match(/^\/oauth\/(google|instagram)\/start$/);
    if (os && req.method === 'GET') return await oauthStart(req, os[1]);
    if (route === '/stats/live' && req.method === 'GET') return await statsLive(req, url.searchParams.has('force'));
    if (route === '/spotify' && req.method === 'GET') return await spotifyInfo(req);
    if (route === '/spotify/sync' && req.method === 'POST') return await spotifyInfo(req, { force: true });
    if (route === '/spotify/credentials' && req.method === 'POST') return await spotifySaveCreds(req);
    if (route === '/spotify/disconnect' && req.method === 'POST') return await spotifyDisconnect(req);
    if (route === '/spotify/visibility' && req.method === 'POST') return await spotifyVisibility(req);

    const m = route.match(/^\/data\/([a-z]+)$/);
    if (m) {
      const f = FILES[m[1]];
      if (!f) return json(req, 404, { error: 'Section inconnue' });
      if (req.method === 'GET') {
        const file = await readFile(f.path);
        if (!file) return json(req, 404, { error: 'Fichier introuvable' });
        return json(req, 200, { data: JSON.parse(file.text), sha: file.sha, path: f.path });
      }
      if (req.method === 'PUT') {
        const body = await req.json();
        const problem = f.check(body?.data);
        if (problem) return json(req, 400, { error: problem });
        const text = JSON.stringify(body.data, null, 2) + '\n';
        if (/[\u2013\u2014]/.test(text)) return json(req, 400, { error: "Tiret long interdit : remplace-le par un trait d'union (-)." });
        if (text.length > 1_500_000) return json(req, 400, { error: 'Fichier trop gros' });
        const summary = String(body.message ?? '').replace(/[\r\n\u2013\u2014]/g, ' ').slice(0, 90);
        const msg = `admin(${m[1]}): ${summary || 'mise a jour depuis /admin'}`;
        const r = await writeFile(f.path, utf8b64(text), msg, String(body.sha ?? '') || undefined);
        if (r.conflict) return json(req, 409, { error: 'Le fichier a change entre-temps. Recharge la section puis refais ta modification.' });
        return json(req, 200, { sha: r.sha, commit: r.commit });
      }
    }

    if (route === '/upload' && req.method === 'POST') {
      const body = await req.json();
      const dir = UPLOAD_DIRS[String(body.dir)];
      if (!dir) return json(req, 400, { error: 'Dossier refuse' });
      const base = String(body.name ?? '').toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/\.[a-z0-9]+$/, '').replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '').slice(0, 60);
      if (!base) return json(req, 400, { error: 'Nom de fichier invalide' });
      const bytes = Uint8Array.from(atob(String(body.base64 ?? '')), (c) => c.charCodeAt(0));
      if (bytes.length === 0 || bytes.length > MAX_UPLOAD) return json(req, 400, { error: 'Image vide ou de plus de 4 Mo' });
      const ext = sniffImage(bytes);
      if (!ext) return json(req, 400, { error: 'Seules les images WebP, JPEG et PNG sont acceptees' });
      let path = `${dir}/${base}.${ext}`;
      if (await readFile(path).catch(() => null)) path = `${dir}/${base}-${Date.now().toString(36)}.${ext}`;
      const r = await writeFile(path, b64(bytes), `admin(images): ${path.split('/').pop()}`);
      if (r.conflict) return json(req, 409, { error: 'Conflit, reessaie' });
      // Chemin public (sans public/)
      return json(req, 200, { path: path.replace(/^public\//, ''), commit: r.commit });
    }

    if (route === '/deploy' && req.method === 'GET') {
      const [runs, commits] = await Promise.all([
        gh('/actions/workflows/pages.yml/runs?per_page=6&branch=main').then((r) => r.json()),
        gh(`/commits?sha=${BRANCH}&per_page=15`).then((r) => r.json()),
      ]);
      return json(req, 200, {
        runs: (runs.workflow_runs ?? []).map((r: Record<string, unknown>) => ({
          id: r.id, status: r.status, conclusion: r.conclusion, created: r.created_at, updated: r.updated_at,
          title: r.display_title, sha: String(r.head_sha ?? '').slice(0, 7), url: r.html_url,
        })),
        // deno-lint-ignore no-explicit-any
        commits: (Array.isArray(commits) ? commits : []).map((c: Record<string, any>) => ({
          sha: String(c.sha).slice(0, 7), message: String(c.commit?.message ?? '').split('\n')[0], date: c.commit?.committer?.date,
          author: c.commit?.author?.name, url: c.html_url,
        })),
      });
    }

    return json(req, 404, { error: 'Route inconnue' });
  } catch (e) {
    console.error(e);
    return json(req, 500, { error: 'Erreur serveur : ' + String((e as Error).message ?? e).slice(0, 200) });
  }
});

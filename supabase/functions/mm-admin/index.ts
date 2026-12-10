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

    if (!(await verifyToken(req))) return json(req, 401, { error: 'Session expiree, reconnecte-toi.' });

    if (route === '/session') return json(req, 200, { email: ownerEmail() });
    if (route === '/password' && req.method === 'POST') return await changePassword(req);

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

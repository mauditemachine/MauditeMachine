/**
 * Client de l'API du panneau /admin (2026-12-10) : la fonction Supabase mm-admin (supabase/functions/mm-admin).
 * Le verrou est cote serveur : sans jeton valide signe par la fonction, aucune lecture privee ni ecriture.
 * Le jeton (24 h) est garde dans localStorage ; un 401 ramene a l'ecran de connexion.
 */

export const API_BASE = 'https://jmpznduhnbcqyyznsyhe.supabase.co/functions/v1/mm-admin';
const KEY = 'mm.admin.session.v2';
export const UNAUTHORIZED = 'mm-admin:unauthorized';

interface Session {
  token: string;
  exp: number;
  email: string;
}

export function getSession(): Session | null {
  try {
    const s = JSON.parse(localStorage.getItem(KEY) || 'null') as Session | null;
    if (!s || !s.token || s.exp < Date.now()) return null;
    return s;
  } catch {
    return null;
  }
}

export function clearSession() {
  localStorage.removeItem(KEY);
}

export class ApiError extends Error {
  status: number;
  constructor(message: string, status: number) {
    super(message);
    this.status = status;
  }
}

async function call<T>(path: string, init: RequestInit = {}): Promise<T> {
  const s = getSession();
  let res: Response;
  try {
    res = await fetch(`${API_BASE}${path}`, {
      ...init,
      headers: {
        ...(init.body ? { 'Content-Type': 'application/json' } : {}),
        ...(s ? { 'x-mm-admin': s.token } : {}),
      },
    });
  } catch {
    throw new ApiError('Connexion au serveur impossible. Vérifie ta connexion internet.', 0);
  }
  let body: Record<string, unknown> = {};
  try {
    body = await res.json();
  } catch {
    /* corps vide */
  }
  if (res.status === 401 && path !== '/login' && path !== '/setup') {
    clearSession();
    window.dispatchEvent(new CustomEvent(UNAUTHORIZED));
  }
  if (!res.ok) throw new ApiError(String(body.error || `Erreur ${res.status}`), res.status);
  return body as T;
}

export async function login(email: string, password: string): Promise<Session> {
  const r = await call<Session>('/login', { method: 'POST', body: JSON.stringify({ email, password }) });
  localStorage.setItem(KEY, JSON.stringify(r));
  return r;
}

/** Premiere activation de l'admin (code a usage unique). */
export async function setup(code: string, email: string, password: string, token: string): Promise<Session> {
  const r = await call<Session>('/setup', { method: 'POST', body: JSON.stringify({ code, email, password, token }) });
  localStorage.setItem(KEY, JSON.stringify(r));
  return r;
}

export const health = () => call<{ ok: boolean; configured: boolean }>('/health');

export const checkSession = () => call<{ email: string }>('/session');

export interface Loaded<T> {
  data: T;
  sha: string;
  path: string;
}

export const loadData = <T,>(name: string) => call<Loaded<T>>(`/data/${name}`);

export const saveData = (name: string, data: unknown, sha: string, message: string) =>
  call<{ sha: string; commit: string }>(`/data/${name}`, { method: 'PUT', body: JSON.stringify({ data, sha, message }) });

export interface DeployInfo {
  runs: { id: number; status: string; conclusion: string | null; created: string; updated: string; title: string; sha: string; url: string }[];
  commits: { sha: string; message: string; date: string; author: string; url: string }[];
}

export const loadDeploy = () => call<DeployInfo>('/deploy');

/** Convertit l'image en WebP (1600 px max) dans le navigateur, puis l'envoie dans le depot. */
export async function uploadImage(file: File, dir: string, maxSide = 1600): Promise<{ path: string; preview: string }> {
  const preview = URL.createObjectURL(file);
  let blob: Blob = file;
  try {
    const img = await new Promise<HTMLImageElement>((ok, ko) => {
      const i = new Image();
      i.onload = () => ok(i);
      i.onerror = ko;
      i.src = preview;
    });
    const scale = Math.min(1, maxSide / Math.max(img.naturalWidth, img.naturalHeight));
    const c = document.createElement('canvas');
    c.width = Math.round(img.naturalWidth * scale);
    c.height = Math.round(img.naturalHeight * scale);
    c.getContext('2d')!.drawImage(img, 0, 0, c.width, c.height);
    const webp = await new Promise<Blob | null>((ok) => c.toBlob(ok, 'image/webp', 0.86));
    if (webp && webp.type === 'image/webp') blob = webp;
  } catch {
    /* on envoie l'original */
  }
  const buf = new Uint8Array(await blob.arrayBuffer());
  let bin = '';
  for (let i = 0; i < buf.length; i += 0x8000) bin += String.fromCharCode(...buf.subarray(i, i + 0x8000));
  const r = await call<{ path: string }>('/upload', {
    method: 'POST',
    body: JSON.stringify({ dir, name: file.name, base64: btoa(bin) }),
  });
  return { path: r.path, preview };
}

/* Connexions Google / Instagram (jetons gardes cote serveur, jamais dans le navigateur) */
export interface Connections {
  google: { app: boolean; clientId: string; connected: boolean; account: string; property: string; properties: { id: string; name: string; account: string }[]; redirect: string };
  instagram: { app: boolean; appId: string; connected: boolean; username: string; expires: number | null; redirect: string };
}
export type Provider = 'google' | 'instagram';
export const loadConnections = () => call<Connections>('/connections');
export const saveApp = (p: Provider, id: string, secret: string) =>
  call<Connections>(`/connections/${p}`, { method: 'POST', body: JSON.stringify({ id, secret }) });
export const disconnectProvider = (p: Provider) => call<Connections>(`/connections/${p}/disconnect`, { method: 'POST', body: '{}' });
export const setGaProperty = (property: string) =>
  call<Connections>('/connections/google/property', { method: 'POST', body: JSON.stringify({ property }) });
export const oauthUrl = (p: Provider) => call<{ url: string }>(`/oauth/${p}/start`);
// eslint-disable-next-line @typescript-eslint/no-explicit-any
export const loadLiveStats = (force = false) => call<Record<string, any>>(`/stats/live${force ? '?force=1' : ''}`);

/* Spotify for Developers (cles et jeton gardes dans la fonction mm-admin, jamais dans le navigateur) */
export interface SpImage { url: string; width: number | null; height: number | null }
export interface SpTrack { id: string; name: string; number: number; disc: number; durationMs: number; explicit: boolean; isrc: string | null; url: string; artists: string[] }
export interface SpRelease {
  id: string; name: string; type: string; group: string | null; date: string | null; datePrecision: string | null; totalTracks: number;
  upc: string | null; label: string | null; url: string; images: SpImage[]; artists: string[]; tracks: SpTrack[];
}
export interface SpTopTrack { id: string; name: string; album: string | null; image: string | null; durationMs: number; popularity: number | null; isrc: string | null; url: string }
export interface SpotifyState {
  configured: boolean;
  source: 'env' | 'admin' | null;
  clientId: string;
  artistId: string;
  artistFromEnv: boolean;
  token: { ok: boolean | null; error: string | null; expiresAt: number | null };
  syncedAt: string | null;
  nextSync: string | null;
  error: string | null;
  errorAt: string | null;
  publishError: string | null;
  hidden: string[];
  publicPath: string;
  commit?: string | null;
  data: null | {
    artist: { id: string; name: string; url: string; images: SpImage[]; genres: string[]; followers: number | null; popularity: number | null };
    releases: SpRelease[];
    topTracks: SpTopTrack[] | null;
    topTracksNote: string | null;
    fetchedAt: string;
  };
}
export const loadSpotify = () => call<SpotifyState>('/spotify');
export const syncSpotify = () => call<SpotifyState>('/spotify/sync', { method: 'POST', body: '{}' });
export const saveSpotifyKeys = (id: string, secret: string, artist: string) =>
  call<SpotifyState>('/spotify/credentials', { method: 'POST', body: JSON.stringify({ id, secret, artist }) });
export const disconnectSpotify = () => call<SpotifyState>('/spotify/disconnect', { method: 'POST', body: '{}' });
export const setSpotifyHidden = (hidden: string[]) =>
  call<SpotifyState>('/spotify/visibility', { method: 'POST', body: JSON.stringify({ hidden }) });

/**
 * Les morceaux et les mixtapes de la page /tracks/ et /mixtapes/ (2026-11-28) : la meme source que la machine
 * (src/v3/data/beads.ts, pochettes src/v4/data/covers.json), sans rien charger de la machine.
 */

import type { V2Track } from '../../v2/context/AudioPlayerContext';
import { BEADS, type Bead } from '../../v3/data/beads';
import TRACK_COVERS from '../../v4/data/covers.json';

export interface MusicItem {
  id: string;
  title: string;
  meta: string;
  playable: boolean;
  buy: string | null;
  link: string;
  track: V2Track;
  cover: string | null;
}

const BUY_RE = /^https:\/\/[a-z0-9-]+\.bandcamp\.com\/(track|album)\/[^/?#]+\/?$/;

function trackMeta(b: Bead): string {
  const parts = [b.categoryLabel, String(b.year)];
  if (b.track.project && b.track.project !== b.categoryLabel) parts.push(b.track.project);
  return parts.join(', ');
}

const item = (b: Bead, meta: string): MusicItem => ({
  id: b.id,
  title: b.track.title,
  meta,
  playable: b.playable,
  buy: b.kind === 'track' && b.track.link && BUY_RE.test(b.track.link) ? b.track.link : null,
  link: b.track.link,
  track: b.track,
  cover: b.kind === 'track' ? ((TRACK_COVERS as Record<string, string>)[b.track.id] ?? null) : b.mixtape?.artwork ? encodeURI(b.mixtape.artwork) : null,
});

/** Les morceaux, du plus recent au plus ancien. */
export const MUSIC_TRACKS: readonly MusicItem[] = BEADS.filter((b) => b.kind === 'track')
  .slice()
  .sort((a, b) => (b.track.releaseDate ?? String(b.year)).localeCompare(a.track.releaseDate ?? String(a.year)))
  .map((b) => item(b, trackMeta(b)));

/** Les mixtapes, la plus recente d'abord. */
export const MUSIC_MIXTAPES: readonly MusicItem[] = BEADS.filter((b) => b.kind === 'mixtape')
  .slice()
  .reverse()
  .map((b) => item(b, [`Mixtape ${b.mixtape?.number ?? ''}`, String(b.year), b.mixtape?.duration ?? ''].join(', ')));

export const queueOf = (list: readonly MusicItem[]): V2Track[] => list.filter((i) => i.playable).map((i) => i.track);

-- Cache 24 h de la synchro Spotify du panneau /admin (fonction mm-admin). Applique sur massive-medias le 2026-12-11.
create table if not exists public.mm_spotify_cache (
  id smallint primary key default 1 check (id = 1),
  data jsonb,
  synced_at timestamptz,
  error text,
  error_at timestamptz
);
alter table public.mm_spotify_cache enable row level security;
revoke all on public.mm_spotify_cache from anon, authenticated;

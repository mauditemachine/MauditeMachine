/**
 * Les sections editables du panneau /admin : quel fichier, comment l'afficher en liste, quels champs.
 * L'editeur generique (CollectionPage.tsx) travaille sur un tableau d'objets ; load / save adaptent le fichier.
 */

export type Item = Record<string, unknown>;

export type Field =
  | { key: string; label: string; type: 'text' | 'url' | 'textarea' | 'date' | 'color'; required?: boolean; hint?: string; placeholder?: string; half?: boolean }
  | { key: string; label: string; type: 'number'; required?: boolean; hint?: string; half?: boolean }
  | { key: string; label: string; type: 'bool'; hint?: string; half?: boolean }
  | { key: string; label: string; type: 'select'; options: { value: string; label: string }[]; hint?: string; half?: boolean }
  | { key: string; label: string; type: 'tags'; hint?: string; placeholder?: string }
  | { key: string; label: string; type: 'sizes'; hint?: string }
  | { key: string; label: string; type: 'image'; dir: string; leadingSlash?: boolean; hint?: string; ratio?: string };

export interface Collection {
  id: string;
  file: string;
  title: string;
  singular: string;
  intro: string;
  group: 'Contenu' | 'Musique' | 'Boutique & presse';
  load: (data: unknown) => Item[];
  save: (items: Item[], original: unknown) => unknown;
  fields: Field[];
  label: (it: Item) => string;
  sub: (it: Item) => string;
  thumb?: (it: Item) => string | null;
  badge?: (it: Item) => { text: string; tone: 'ok' | 'warn' | 'mute' | 'accent' } | null;
  blank: (items: Item[]) => Item;
  /** Tri de l'affichage (la sauvegarde garde l'ordre du fichier sauf si sortOnSave). */
  sort?: (a: Item, b: Item) => number;
  sortOnSave?: boolean;
  searchKeys: string[];
  /** Adresse publique ou voir le resultat. */
  live: string;
}

const s = (v: unknown) => (v == null ? '' : String(v));
const today = () => new Date().toISOString().slice(0, 10);
const nextId = (items: Item[]) => items.reduce((m, it) => Math.max(m, Number(it.id) || 0), 0) + 1;
const img = (p: unknown) => {
  const v = s(p);
  if (!v) return null;
  if (/^https?:/.test(v)) return v;
  return v.startsWith('/') ? v : `/${v}`;
};
export const slugify = (v: string) =>
  v.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '');

const arr = (d: unknown, key?: string): Item[] => {
  const v = key ? (d as Record<string, unknown>)?.[key] : d;
  return Array.isArray(v) ? (v as Item[]) : [];
};

const fmtDate = (d: string) => {
  if (!/^\d{4}-\d{2}-\d{2}$/.test(d)) return d;
  return new Date(`${d}T12:00:00`).toLocaleDateString('fr-CA', { day: 'numeric', month: 'short', year: 'numeric' });
};

export const isUpcoming = (it: Item) => s(it.date) >= today();

export const COLLECTIONS: Collection[] = [
  {
    id: 'events',
    file: 'public/events.json',
    title: 'Agenda des shows',
    singular: 'show',
    intro: 'Les dates de la page Shows et de Google (données MusicEvent). Une date passée y reste et passe en bas de la page.',
    group: 'Contenu',
    load: (d) => arr(d),
    save: (items) => items,
    sort: (a, b) => s(b.date).localeCompare(s(a.date)),
    sortOnSave: true,
    fields: [
      { key: 'title', label: 'Titre du show', type: 'text', required: true, placeholder: 'LUMINARIUM 03 · Live set' },
      { key: 'date', label: 'Date', type: 'date', required: true, half: true },
      { key: 'startTime', label: 'Heures', type: 'text', placeholder: '21:00-03:00', half: true, hint: 'Début-fin, format 24 h' },
      { key: 'venue', label: 'Salle', type: 'text', half: true },
      { key: 'street', label: 'Adresse', type: 'text', half: true },
      { key: 'city', label: 'Ville', type: 'text', half: true },
      { key: 'region', label: 'Province / région', type: 'text', placeholder: 'QC', half: true },
      { key: 'country', label: 'Pays (code)', type: 'text', placeholder: 'CA', half: true },
      { key: 'location', label: 'Lieu affiché', type: 'text', placeholder: 'Bain Mathieu - Mtl', half: true },
      { key: 'image', label: 'Affiche', type: 'image', dir: 'events', ratio: '3 / 4', hint: 'Format vertical (4:5 ou 9:16) de préférence. Convertie en WebP automatiquement.' },
      { key: 'ticketUrl', label: 'Billetterie', type: 'url', placeholder: 'https://' },
      { key: 'url', label: 'Lien de l\'événement', type: 'url', placeholder: 'https://', hint: 'Facebook, Resident Advisor ou billetterie' },
      { key: 'price', label: 'Prix', type: 'text', placeholder: '55', half: true },
      { key: 'currency', label: 'Devise', type: 'select', half: true, options: [{ value: 'CAD', label: 'CAD' }, { value: 'USD', label: 'USD' }, { value: 'EUR', label: 'EUR' }] },
      { key: 'availability', label: 'Billets', type: 'select', half: true, options: [
        { value: 'InStock', label: 'En vente' },
        { value: 'PreOrder', label: 'Prévente' },
        { value: 'SoldOut', label: 'Complet' },
        { value: '', label: 'Non précisé' },
      ] },
      { key: 'organizer', label: 'Organisateur', type: 'text', half: true },
      { key: 'endDate', label: 'Fin (ISO)', type: 'text', placeholder: '2027-02-28T08:00-05:00', half: true, hint: 'Optionnel, pour Google' },
      { key: 'color', label: 'Couleur', type: 'color', half: true },
    ],
    label: (it) => s(it.title) || 'Sans titre',
    sub: (it) => [fmtDate(s(it.date)), s(it.venue), s(it.city)].filter(Boolean).join(' · '),
    thumb: (it) => img(it.image),
    badge: (it) => (isUpcoming(it) ? { text: 'à venir', tone: 'accent' } : { text: 'passé', tone: 'mute' }),
    blank: () => ({ title: '', date: today(), venue: '', city: 'Montréal', region: 'QC', country: 'CA', currency: 'CAD', availability: 'InStock', image: '' }),
    searchKeys: ['title', 'venue', 'city', 'date'],
    live: '/shows/',
  },
  {
    id: 'past',
    file: 'public/past-events.json',
    title: 'Archives des shows',
    singular: 'show passé',
    intro: 'Les shows plus anciens, listés par année en bas de la page Shows. Rangés automatiquement par année et par date.',
    group: 'Contenu',
    load: (d) =>
      arr(d, 'events').flatMap((y) =>
        arr(y, 'shows').map((sh) => ({ ...sh, _year: Number((y as Item).year) }))
      ),
    save: (items, original) => {
      const byYear = new Map<number, Item[]>();
      for (const it of items) {
        const { _year, ...rest } = it;
        const year = Number(s(rest.date).slice(0, 4)) || Number(_year) || new Date().getFullYear();
        if (!byYear.has(year)) byYear.set(year, []);
        byYear.get(year)!.push(rest);
      }
      const events = [...byYear.entries()]
        .sort((a, b) => b[0] - a[0])
        .map(([year, shows]) => ({ year, shows: shows.sort((a, b) => s(b.date).localeCompare(s(a.date))) }));
      return { ...(original as object), events };
    },
    sort: (a, b) => s(b.date).localeCompare(s(a.date)) || Number(b._year) - Number(a._year),
    fields: [
      { key: 'name', label: 'Nom du show', type: 'text', required: true },
      { key: 'date', label: 'Date', type: 'date', half: true, hint: 'L\'année du classement vient de la date' },
      { key: 'venue', label: 'Salle', type: 'text', half: true },
      { key: 'city', label: 'Ville', type: 'text', half: true },
      { key: 'facebook_event', label: 'Événement Facebook', type: 'url', placeholder: 'https://www.facebook.com/events/...' },
      { key: 'lineup', label: 'Line-up', type: 'tags', placeholder: 'Ajoute un artiste puis Entrée' },
    ],
    label: (it) => s(it.name) || 'Sans nom',
    sub: (it) => [it.date ? fmtDate(s(it.date)) : s(it._year), s(it.venue), s(it.city)].filter(Boolean).join(' · '),
    blank: () => ({ name: '', date: today(), venue: '', city: 'Montréal', _year: new Date().getFullYear() }),
    searchKeys: ['name', 'venue', 'city', 'date'],
    live: '/shows/',
  },
  {
    id: 'discography',
    file: 'src/v2/data/discography.json',
    title: 'Discographie',
    singular: 'morceau',
    intro: 'Les morceaux de la page Tracks, de la machine et des pages /tracks/<morceau>/ pour Google.',
    group: 'Musique',
    load: (d) => arr(d, 'tracks'),
    save: (items, original) => ({ ...(original as object), tracks: items }),
    sort: (a, b) => s(b.releaseDate || b.year).localeCompare(s(a.releaseDate || a.year)),
    fields: [
      { key: 'title', label: 'Titre', type: 'text', required: true },
      { key: 'id', label: 'Identifiant (adresse)', type: 'text', required: true, hint: 'mauditemachine.com/tracks/<identifiant>/ : minuscules et tirets. Ne pas changer après publication.' },
      { key: 'artist', label: 'Artiste', type: 'text', half: true },
      { key: 'role', label: 'Rôle', type: 'text', placeholder: 'Producer', half: true },
      { key: 'project', label: 'Projet / sortie', type: 'text', placeholder: 'Limbos LP', half: true },
      { key: 'category', label: 'Catégorie', type: 'select', half: true, options: [
        { value: 'originals', label: 'Original' },
        { value: 'remixes', label: 'Remix' },
        { value: 'vrstl', label: 'VRSTL Records' },
      ] },
      { key: 'year', label: 'Année', type: 'number', required: true, half: true },
      { key: 'releaseDate', label: 'Date de sortie', type: 'date', half: true },
      { key: 'trackNo', label: 'N° de piste', type: 'number', half: true },
      { key: 'link', label: 'Lien d\'achat (Bandcamp)', type: 'url', placeholder: 'https://mauditemachine.bandcamp.com/track/...' },
      { key: 'soundcloudUrl', label: 'Lien SoundCloud', type: 'url', placeholder: 'https://soundcloud.com/mauditemachine/...' },
      { key: 'featured', label: 'Mis en avant', type: 'bool', half: true },
      { key: 'dateApprox', label: 'Date approximative', type: 'bool', half: true },
    ],
    label: (it) => s(it.title) || 'Sans titre',
    sub: (it) => [s(it.year), s(it.project), s(it.artist)].filter(Boolean).join(' · '),
    badge: (it) =>
      it.category === 'remixes' ? { text: 'remix', tone: 'mute' } : it.category === 'vrstl' ? { text: 'vrstl', tone: 'mute' } : it.featured ? { text: 'en avant', tone: 'accent' } : null,
    blank: () => ({ id: '', title: '', artist: 'Maudite Machine', role: 'Producer', year: new Date().getFullYear(), category: 'originals', releaseDate: today() }),
    searchKeys: ['title', 'project', 'artist', 'id'],
    live: '/tracks/',
  },
  {
    id: 'mixtapes',
    file: 'src/v2/data/mixtapes.json',
    title: 'Mixtapes',
    singular: 'mixtape',
    intro: 'Les mixtapes de la page Mixtapes et du lecteur.',
    group: 'Musique',
    load: (d) => arr(d, 'mixtapes'),
    save: (items, original) => ({ ...(original as object), mixtapes: items }),
    sort: (a, b) => Number(b.number) - Number(a.number),
    sortOnSave: true,
    fields: [
      { key: 'title', label: 'Titre', type: 'text', required: true },
      { key: 'number', label: 'Numéro', type: 'number', required: true, half: true },
      { key: 'year', label: 'Année', type: 'number', half: true },
      { key: 'duration', label: 'Durée', type: 'text', placeholder: '1:16:07', half: true },
      { key: 'featured', label: 'Mise en avant', type: 'bool', half: true },
      { key: 'soundcloudUrl', label: 'Lien SoundCloud', type: 'url', placeholder: 'https://soundcloud.com/mauditemachine/...' },
      { key: 'artwork', label: 'Pochette', type: 'image', dir: 'mixtapes', leadingSlash: true, ratio: '1 / 1' },
    ],
    label: (it) => s(it.title) || 'Sans titre',
    sub: (it) => [`#${s(it.number)}`, s(it.year), s(it.duration)].filter(Boolean).join(' · '),
    thumb: (it) => img(it.artwork),
    badge: (it) => (it.featured ? { text: 'en avant', tone: 'accent' } : null),
    blank: (items) => ({
      title: '',
      number: items.reduce((m, it) => Math.max(m, Number(it.number) || 0), 0) + 1,
      year: new Date().getFullYear(),
      duration: '',
      soundcloudUrl: 'https://soundcloud.com/mauditemachine/',
      artwork: '',
    }),
    searchKeys: ['title', 'number', 'year'],
    live: '/mixtapes/',
  },
  {
    id: 'store',
    file: 'public/store.json',
    title: 'Merch',
    singular: 'produit',
    intro: 'Les produits de la boutique (MERCH) : prix, tailles disponibles, rupture.',
    group: 'Boutique & presse',
    load: (d) => arr(d),
    save: (items) => items,
    fields: [
      { key: 'caption', label: 'Nom du produit', type: 'text', required: true },
      { key: 'price', label: 'Prix', type: 'text', placeholder: '50$ CAD', half: true },
      { key: 'category', label: 'Catégorie (code)', type: 'text', placeholder: 'hoodie-wamm', half: true, hint: 'Même code pour l\'avant et le dos d\'un produit' },
      { key: 'src', label: 'Photo', type: 'image', dir: 'merch', leadingSlash: true, ratio: '1 / 1' },
      { key: 'alt', label: 'Description de la photo', type: 'text' },
      { key: 'active', label: 'Visible', type: 'bool', half: true },
      { key: 'soldOut', label: 'Rupture de stock', type: 'bool', half: true },
      { key: 'sizes', label: 'Tailles disponibles', type: 'sizes' },
    ],
    label: (it) => s(it.caption) || 'Sans nom',
    sub: (it) => [s(it.price), s(it.category)].filter(Boolean).join(' · '),
    thumb: (it) => img(it.src),
    badge: (it) => (it.soldOut ? { text: 'rupture', tone: 'warn' } : it.active === false ? { text: 'caché', tone: 'mute' } : { text: 'en ligne', tone: 'ok' }),
    blank: (items) => ({ id: nextId(items), caption: '', alt: '', price: '', category: '', src: '', active: true, soldOut: false, sizes: { S: true, M: true, L: true, XL: true } }),
    searchKeys: ['caption', 'category', 'price'],
    live: '/merch/',
  },
  {
    id: 'releases',
    file: 'public/releases.json',
    title: 'Radar',
    singular: 'sortie',
    intro: 'La veille musicale de la page /radar/ : sorties coups de cœur, labels et artistes.',
    group: 'Musique',
    load: (d) => arr(d),
    save: (items) => items,
    sort: (a, b) => s(b.releaseDate).localeCompare(s(a.releaseDate)),
    fields: [
      { key: 'artist', label: 'Artiste', type: 'text', required: true, half: true },
      { key: 'title', label: 'Titre', type: 'text', required: true, half: true },
      { key: 'label', label: 'Label', type: 'text', half: true },
      { key: 'releaseDate', label: 'Date de sortie', type: 'date', half: true },
      { key: 'genre', label: 'Genre', type: 'text', half: true },
      { key: 'format', label: 'Format', type: 'select', half: true, options: ['Single', 'EP', 'Album', 'Compilation', 'VA'].map((v) => ({ value: v, label: v })) },
      { key: 'section', label: 'Rubrique', type: 'select', half: true, options: [
        { value: 'feature', label: 'Coups de cœur' },
        { value: 'labels', label: 'Labels' },
        { value: 'artistes', label: 'Artistes' },
      ] },
      { key: 'publishedRadar', label: 'Publiée', type: 'bool', half: true },
      { key: 'favorite', label: 'Favori', type: 'bool', half: true },
      { key: 'link', label: 'Lien (Beatport, Bandcamp...)', type: 'url' },
      { key: 'soundcloudUrl', label: 'SoundCloud (écoute complète)', type: 'url' },
      { key: 'cover', label: 'Pochette', type: 'image', dir: 'releases', ratio: '1 / 1', hint: 'Sans pochette : un dégradé avec les initiales' },
      { key: 'colorFrom', label: 'Dégradé, début', type: 'color', half: true },
      { key: 'colorTo', label: 'Dégradé, fin', type: 'color', half: true },
    ],
    label: (it) => `${s(it.artist)} - ${s(it.title)}`,
    sub: (it) => [fmtDate(s(it.releaseDate)), s(it.label), s(it.format)].filter(Boolean).join(' · '),
    thumb: (it) => img(it.cover),
    badge: (it) => (it.publishedRadar === false ? { text: 'masquée', tone: 'mute' } : it.favorite ? { text: 'favori', tone: 'accent' } : null),
    blank: (items) => ({ id: nextId(items), artist: '', title: '', label: '', releaseDate: today(), genre: 'Indie Dance', format: 'EP', link: '', cover: '', section: 'feature', favorite: false, colorFrom: '#ff2e4d', colorTo: '#3a0d18', publishedRadar: true }),
    searchKeys: ['artist', 'title', 'label', 'genre'],
    live: '/radar/',
  },
];

export const byId = (id: string) => COLLECTIONS.find((c) => c.id === id);

/** Champs obligatoires vides, pour bloquer la publication avec un message clair. */
export function missing(col: Collection, it: Item): string[] {
  return col.fields
    .filter((f) => 'required' in f && f.required)
    .filter((f) => it[f.key] === undefined || it[f.key] === null || s(it[f.key]).trim() === '')
    .map((f) => f.label);
}

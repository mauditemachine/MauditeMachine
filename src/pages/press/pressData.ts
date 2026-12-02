/**
 * La page PRESS pleine page (2026-12-02, Mika : "faudrait avoir une page pleine page pour la presse avec des medias des
 * photos et tous le contenu de ce petit popup ! met la video du set de versatile") : ses donnees. Les fichiers sont ceux
 * de /press/ (public/press/), les vignettes WebP dans public/press/thumbs/.
 */

/**
 * La video en tete de page (YouTube) : le set le plus recent. 2026-12-02 : Mika veut le set de Soiree Versatile ; en
 * attendant son lien (absent de la chaine publique), le dernier set publie, Groove & Bass 2026.
 */
export const VIDEO: { id: string; title: string; meta: string } | null = {
  id: '4bmpR6F6FPc',
  title: 'Live at Groove & Bass 2026, Groove Town stage',
  meta: 'DJ set · Mixtape 39',
};

export const PRESS_LEAD = 'Press kit, tech rider, hi-res photos, logos and artwork. Free to use for press, promoters and venues.';

export const SETUP: readonly string[] = [
  'DJ set on CDJs, or hybrid live set with synths and grooveboxes.',
  'Length: 90 minutes to 4 hours as a DJ, 60 to 75 minutes live.',
];

export const DOCS: readonly { label: string; href: string; meta: string; download?: boolean }[] = [
  { label: 'Press kit 2027', href: '/Presskit_Maudite_Machine_2027_generic.pdf', meta: 'PDF · 6 pages' },
  { label: 'Tech rider', href: '/Tech_Rider_Maudite_Machine_2026-27.pdf', meta: 'PDF · 2 pages', download: true },
  { label: 'Everything', href: '/press/maudite-machine-press-kit.zip', meta: 'ZIP · photos, logos, PDF', download: true },
];

export interface PressPhoto {
  file: string;
  label: string;
  meta: string;
  alt: string;
  /** largeur / hauteur */
  ratio: number;
}

const ph = (file: string, label: string, meta: string, alt: string, w: number, h: number): PressPhoto => ({ file, label, meta, alt, ratio: w / h });

export const PHOTOS: readonly PressPhoto[] = [
  ph('maudite-machine-2027-cover-dj', '2027 · DJ', 'Colour · 2480 x 3508', 'Maudite Machine at the decks, green stage light', 2480, 3508),
  ph('maudite-machine-2027-booth-blue', '2027 · Booth', 'Colour · 2480 x 1754', 'Maudite Machine in the booth under a blue spotlight', 2480, 1754),
  ph('maudite-machine-2027-portrait-bw', '2027 · Portrait', 'B&W · 1936 x 2711', 'Maudite Machine, black and white portrait', 1936, 2711),
  ph('maudite-machine-2027-crowd', '2027 · Crowd', 'Colour · 2048 x 1366', 'Maudite Machine playing to a crowd, wide shot', 2048, 1366),
  ph('maudite-machine-press-03-color', 'Press 03', 'Colour · 1231 x 1600', 'Maudite Machine, colour press photo', 1231, 1600),
  ph('maudite-machine-press-01-bw', 'Press 01', 'B&W · 2059 x 1563', 'Maudite Machine, black and white press photo', 2059, 1563),
  ph('maudite-machine-press-04-color', 'Press 04', 'Colour · 1600 x 1067', 'Maudite Machine, colour press photo', 1600, 1067),
  ph('maudite-machine-press-05-color', 'Press 05', 'Colour · 1050 x 700', 'Maudite Machine, colour press photo', 1050, 700),
  ph('maudite-machine-press-02-bw-wide', 'Press 02', 'B&W wide · 2059 x 618', 'Maudite Machine, wide black and white press photo', 2059, 618),
];

export const LOGOS: readonly { href: string; label: string; meta: string; light?: boolean }[] = [
  { href: '/logo/mauditemachine-logo.svg', label: 'Logo · white', meta: 'SVG · dark backgrounds' },
  { href: '/logo/mauditemachine-logo-yellow.svg', label: 'Logo · yellow', meta: 'SVG · dark backgrounds' },
  { href: '/logo/mauditemachine-logo-ink.svg', label: 'Logo · ink', meta: 'SVG · light backgrounds', light: true },
  { href: '/logo/mauditemachine-logotype.svg', label: 'A mark · white', meta: 'SVG · dark backgrounds' },
  { href: '/press/maudite-machine-logo.png', label: 'Logo · white', meta: 'PNG · dark backgrounds' },
];

export const KIT_PAGES: readonly string[] = [1, 2, 3, 4, 5, 6].map((n) => `/press/pages/presskit-2027-0${n}.webp`);

export const CONTACTS: readonly { who: string; label: string; href: string }[] = [
  { who: 'International booking', label: 'Diane · vrstlrecords@gmail.com', href: 'mailto:vrstlrecords@gmail.com' },
  { who: 'Canada / USA booking and press', label: 'Mika · mauditemachine@gmail.com', href: 'mailto:mauditemachine@gmail.com' },
];

export const LISTEN: readonly [string, string][] = [
  ['SoundCloud', 'https://soundcloud.com/mauditemachine'],
  ['Bandcamp', 'https://mauditemachine.bandcamp.com/'],
  ['Spotify', 'https://open.spotify.com/artist/2FHPGWPEBQbCsgkLP9uuI4'],
  ['Beatport', 'https://www.beatport.com/artist/maudite-machine/500537'],
  ['YouTube', 'https://www.youtube.com/@mauditemachine-official'],
  ['Instagram', 'https://www.instagram.com/mauditemachine/'],
];

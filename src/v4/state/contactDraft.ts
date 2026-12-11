/**
 * Brouillon du formulaire de CONTACT (2026-10-01) : l'objet (et parfois le
 * message) se remplit selon d'ou le visiteur arrive. CONTACT ouvert
 * directement : Booking ; STUDIO, "Ask about a lesson" : Lesson ; MERCH,
 * "Order" : Merch order - <produit>, avec la commande dans le message ;
 * LIVE : Booking - live set ; PRESS : Press. seq change a chaque demande :
 * le formulaire reprend l'objet et le message proposes (sans toucher au nom
 * ni au courriel deja tapes).
 */

export type ContactTopic = 'booking' | 'live' | 'merch' | 'lesson' | 'press' | 'other';

export interface ContactDraft {
  topic: ContactTopic;
  subject: string;
  message: string;
  seq: number;
  /** le panneau defile jusqu'au formulaire (demande venue d'un bouton, pas du pad CONTACT) */
  scroll: boolean;
}

export const TOPIC_SUBJECT: Readonly<Record<ContactTopic, string>> = {
  booking: 'Booking',
  live: 'Booking - live set',
  merch: 'Merch order',
  lesson: 'Lesson',
  press: 'Press',
  other: 'Message',
};

/**
 * 2026-12-02 : /contact/?topic=live ou ?topic=press (boutons Book a set et Interview de la page /presskit/, hors de la
 * machine) : l'objet propose au chargement.
 */
function initialTopic(): ContactTopic {
  if (typeof window === 'undefined') return 'booking';
  const t = new URLSearchParams(window.location.search).get('topic');
  return t && t in TOPIC_SUBJECT ? (t as ContactTopic) : 'booking';
}

const firstTopic = initialTopic();
let draft: ContactDraft = { topic: firstTopic, subject: TOPIC_SUBJECT[firstTopic], message: '', seq: 0, scroll: false };
const listeners = new Set<() => void>();

export const contactDraft = {
  get: (): ContactDraft => draft,
  subscribe(fn: () => void): () => void {
    listeners.add(fn);
    return () => {
      listeners.delete(fn);
    };
  },
  /** Nouvel objet propose (et message, s'il y en a un). */
  set(topic: ContactTopic, subject?: string, message = '', scroll = false): void {
    draft = { topic, subject: subject ?? TOPIC_SUBJECT[topic], message, seq: draft.seq + 1, scroll };
    listeners.forEach((fn) => fn());
  },
};

/**
 * /presskit/ en page a part (2026-12-02, Mika : "faudrait avoir une page pleine page pour la presse avec des medias des
 * photos et tous le contenu de ce petit popup ! met la video du set de versatile") : tout le popup PRESS de la machine
 * (texte, setup, Book a set, Interview, documents) en pleine page, avec la video du dernier set, la bio a copier, le
 * press kit page par page, les photos et les logos en telechargement direct. Coquille SiteShell, sans three.
 */

import React, { useState } from 'react';
import PRESS_BIO from '../../data/pressBio.json';
import { Ext, SiteShell } from '../site/SiteShell';
import { CONTACTS, DOCS, KIT_PAGES, LISTEN, LOGOS, PHOTOS, PRESS_LEAD, SETUP, VIDEO } from './pressData';
import './press.css';

const KIT_PDF = DOCS[0].href;

const DlIcon: React.FC = () => (
  <svg viewBox="0 0 12 12" width="12" height="12" aria-hidden="true" focusable="false">
    <path d="M6 2v7M2.5 5.5L6 9l3.5-3.5M2.5 11h7" fill="none" stroke="currentColor" strokeWidth="1.4" strokeLinecap="round" strokeLinejoin="round" />
  </svg>
);

/** La video : la vignette d'abord, le lecteur YouTube (sans cookie) seulement au clic. Jamais de son au chargement. */
const Video: React.FC<{ id: string; title: string; meta: string }> = ({ id, title, meta }) => {
  const [on, setOn] = useState(false);
  return (
    <section className="mmp-video" aria-labelledby="mmp-video-t">
      <div className="mmp-video-frame">
        {on ? (
          <iframe
            src={`https://www.youtube-nocookie.com/embed/${id}?autoplay=1&rel=0`}
            title={title}
            allow="autoplay; encrypted-media; picture-in-picture; fullscreen"
            allowFullScreen
          />
        ) : (
          <button type="button" className="mmp-video-play" onClick={() => setOn(true)} aria-label={`Play the video: ${title}`}>
            <img
              src={`https://i.ytimg.com/vi/${id}/maxresdefault.jpg`}
              alt=""
              loading="eager"
              decoding="async"
              onError={(e) => {
                const img = e.currentTarget;
                if (!img.src.includes('hqdefault')) img.src = `https://i.ytimg.com/vi/${id}/hqdefault.jpg`;
              }}
            />
            <span className="mmp-video-btn" aria-hidden="true">
              <svg viewBox="0 0 24 24" width="28" height="28">
                <path d="M8 5.5v13l11-6.5z" fill="currentColor" />
              </svg>
            </span>
          </button>
        )}
      </div>
      <div className="mmp-video-cap">
        <h2 id="mmp-video-t">{title}</h2>
        <span>{meta}</span>
      </div>
    </section>
  );
};

/** Une bio, avec son bouton Copy (le texte brut, paragraphes separes d'une ligne vide). */
const Bio: React.FC<{ title: string; paras: readonly string[] }> = ({ title, paras }) => {
  const [done, setDone] = useState(false);
  const copy = (): void => {
    navigator.clipboard?.writeText(paras.join('\n\n')).then(
      () => {
        setDone(true);
        window.setTimeout(() => setDone(false), 2000);
      },
      () => undefined,
    );
  };
  return (
    <article className="mmp-bio">
      <div className="mmp-bio-head">
        <h3>{title}</h3>
        <button type="button" className="mmp-copy" onClick={copy} aria-live="polite">
          {done ? 'Copied' : 'Copy'}
        </button>
      </div>
      {paras.map((t) => (
        <p key={t.slice(0, 32)}>{t}</p>
      ))}
    </article>
  );
};

const PressPage: React.FC = () => (
  <SiteShell current="/presskit/">
    <div className="mms-up-head mmp-head">
      <div>
        <p className="mms-k">Press kit 2027</p>
        <h1 className="mms-title">Press</h1>
        <p className="mmp-lead">{PRESS_LEAD}</p>
      </div>
      <div className="mmp-actions">
        <a className="mms-btn mmp-btn-main" href={DOCS[2].href} download>
          <DlIcon /> Download everything
        </a>
        <a className="mmp-pill" href="/contact/?topic=live">
          Book a set
        </a>
      </div>
    </div>

    {VIDEO ? <Video {...VIDEO} /> : null}

    <div className="mmp-cols">
      <section className="mmp-sec" aria-labelledby="mmp-setup">
        <h2 className="mms-k" id="mmp-setup">
          Setup
        </h2>
        {SETUP.map((t) => (
          <p key={t} className="mmp-text">
            {t}
          </p>
        ))}
        <div className="mmp-row">
          <a className="mmp-pill" href="/contact/?topic=live">
            Book a set
          </a>
          <a className="mmp-pill" href="/contact/?topic=press">
            Interview or press request
          </a>
        </div>
        <ul className="mmp-contacts">
          {CONTACTS.map((c) => (
            <li key={c.href}>
              <span>{c.who}</span>
              <a href={c.href}>{c.label}</a>
            </li>
          ))}
        </ul>
      </section>

      <section className="mmp-sec" aria-labelledby="mmp-docs">
        <h2 className="mms-k" id="mmp-docs">
          Documents
        </h2>
        <ul className="mmp-docs">
          {DOCS.map((d) => (
            <li key={d.href}>
              {d.download ? (
                <a href={d.href} download>
                  <span className="mmp-doc-l">
                    <DlIcon /> {d.label}
                  </span>
                  <span className="mmp-doc-m">{d.meta}</span>
                </a>
              ) : (
                <Ext href={d.href}>
                  <span className="mmp-doc-l">
                    <DlIcon /> {d.label}
                  </span>
                  <span className="mmp-doc-m">{d.meta}</span>
                </Ext>
              )}
            </li>
          ))}
          <li>
            <a href="/techrider/">
              <span className="mmp-doc-l">Full tech rider</span>
              <span className="mmp-doc-m">Page</span>
            </a>
          </li>
          <li>
            <a href="/press/">
              <span className="mmp-doc-l">Press assets in English, French, Spanish</span>
              <span className="mmp-doc-m">EN · FR · ES</span>
            </a>
          </li>
        </ul>
      </section>
    </div>

    <section className="mmp-sec" aria-labelledby="mmp-kit">
      <div className="mmp-sec-head">
        <h2 className="mms-k" id="mmp-kit">
          Press kit 2027
        </h2>
        <Ext href={KIT_PDF} className="mmp-more">
          Open the PDF ↗
        </Ext>
      </div>
      <ul className="mmp-kit">
        {KIT_PAGES.map((src, i) => (
          <li key={src}>
            <Ext href={KIT_PDF}>
              <img src={src} alt={`Press kit 2027, page ${i + 1}`} loading="lazy" decoding="async" width={1200} height={1697} />
            </Ext>
          </li>
        ))}
      </ul>
    </section>

    <section className="mmp-sec" aria-labelledby="mmp-bio">
      <h2 className="mms-k" id="mmp-bio">
        Bio
      </h2>
      <div className="mmp-bios">
        <Bio title="Short bio" paras={[PRESS_BIO.en.short]} />
        <Bio title="Long bio" paras={PRESS_BIO.en.long} />
      </div>
    </section>

    <section className="mmp-sec" aria-labelledby="mmp-photos">
      <div className="mmp-sec-head">
        <h2 className="mms-k" id="mmp-photos">
          Photos
        </h2>
        <span className="mmp-note">{PHOTOS.length} files · JPG · free to use, credit welcome</span>
      </div>
      <ul className="mmp-photos">
        {PHOTOS.map((p) => (
          <li key={p.file} style={{ ['--r' as string]: String(p.ratio) }}>
            <a href={`/press/${p.file}.jpg`} download={`${p.file}.jpg`} aria-label={`Download ${p.label}, ${p.meta}`}>
              <span className="mmp-ph">
                <img src={`/press/thumbs/${p.file}.webp`} alt={p.alt} loading="lazy" decoding="async" />
              </span>
              <span className="mmp-ph-meta">
                <span className="mmp-ph-t">{p.label}</span>
                <span className="mmp-ph-m">
                  <DlIcon /> {p.meta}
                </span>
              </span>
            </a>
          </li>
        ))}
      </ul>
    </section>

    <section className="mmp-sec" aria-labelledby="mmp-logos">
      <h2 className="mms-k" id="mmp-logos">
        Logos
      </h2>
      <ul className="mmp-logos">
        {LOGOS.map((l) => (
          <li key={l.href}>
            <a href={l.href} download>
              <span className="mmp-logo" data-light={l.light ? '1' : '0'}>
                <img src={l.href} alt={l.label} loading="lazy" decoding="async" />
              </span>
              <span className="mmp-ph-meta">
                <span className="mmp-ph-t">{l.label}</span>
                <span className="mmp-ph-m">
                  <DlIcon /> {l.meta}
                </span>
              </span>
            </a>
          </li>
        ))}
      </ul>
    </section>

    <section className="mmp-sec" aria-labelledby="mmp-listen">
      <h2 className="mms-k" id="mmp-listen">
        Listen and follow
      </h2>
      <ul className="mmp-row mmp-listen">
        {LISTEN.map(([label, href]) => (
          <li key={href}>
            <Ext href={href} className="mmp-pill">
              {label} ↗
            </Ext>
          </li>
        ))}
      </ul>
    </section>
  </SiteShell>
);

export default PressPage;

/** Les champs du formulaire d'edition du panneau /admin. */

import React, { useRef, useState } from 'react';
import type { Field, Item } from './schema';
import { uploadImage } from './api';

const s = (v: unknown) => (v == null ? '' : String(v));

const TagInput: React.FC<{ value: string[]; onChange: (v: string[]) => void; placeholder?: string }> = ({ value, onChange, placeholder }) => {
  const [draft, setDraft] = useState('');
  const add = () => {
    const v = draft.trim();
    if (v && !value.includes(v)) onChange([...value, v]);
    setDraft('');
  };
  return (
    <div className="mma-tags">
      {value.map((t) => (
        <span key={t} className="mma-tag">
          {t}
          <button type="button" aria-label={`Retirer ${t}`} onClick={() => onChange(value.filter((x) => x !== t))}>×</button>
        </span>
      ))}
      <input
        value={draft}
        placeholder={placeholder}
        onChange={(e) => setDraft(e.target.value)}
        onKeyDown={(e) => {
          if (e.key === 'Enter' || e.key === ',') {
            e.preventDefault();
            add();
          } else if (e.key === 'Backspace' && !draft && value.length) onChange(value.slice(0, -1));
        }}
        onBlur={add}
      />
    </div>
  );
};

const SIZES = ['XS', 'S', 'M', 'L', 'XL', 'XXL'];

const SizesInput: React.FC<{ value: Record<string, boolean> | undefined; onChange: (v: Record<string, boolean>) => void }> = ({ value, onChange }) => {
  const v = value || {};
  const keys = Array.from(new Set([...SIZES.filter((k) => k in v || ['S', 'M', 'L', 'XL'].includes(k)), ...Object.keys(v)]));
  return (
    <div className="mma-sizes">
      {keys.map((k) => (
        <button key={k} type="button" className={`mma-size${v[k] ? ' is-on' : ''}`} aria-pressed={!!v[k]} onClick={() => onChange({ ...v, [k]: !v[k] })}>
          {k}
        </button>
      ))}
    </div>
  );
};

const ImageInput: React.FC<{ value: string; dir: string; leadingSlash?: boolean; ratio?: string; onChange: (v: string) => void }> = ({ value, dir, leadingSlash, ratio, onChange }) => {
  const [busy, setBusy] = useState(false);
  const [err, setErr] = useState('');
  const [preview, setPreview] = useState<string | null>(null);
  const [over, setOver] = useState(false);
  const input = useRef<HTMLInputElement>(null);
  const src = preview || (value ? (/^https?:/.test(value) ? value : value.startsWith('/') ? value : `/${value}`) : '');

  const send = async (file: File | undefined) => {
    if (!file) return;
    if (!/^image\//.test(file.type)) return setErr('Choisis une image (JPEG, PNG ou WebP).');
    setBusy(true);
    setErr('');
    try {
      const r = await uploadImage(file, dir);
      setPreview(r.preview);
      onChange(leadingSlash ? `/${r.path}` : r.path);
    } catch (e) {
      setErr((e as Error).message);
    } finally {
      setBusy(false);
    }
  };

  return (
    <div className="mma-image">
      <div
        className={`mma-drop${over ? ' is-over' : ''}${src ? ' has-img' : ''}`}
        style={{ aspectRatio: ratio || '4 / 3' }}
        onDragOver={(e) => {
          e.preventDefault();
          setOver(true);
        }}
        onDragLeave={() => setOver(false)}
        onDrop={(e) => {
          e.preventDefault();
          setOver(false);
          send(e.dataTransfer.files?.[0]);
        }}
        onClick={() => input.current?.click()}
        role="button"
        tabIndex={0}
        onKeyDown={(e) => (e.key === 'Enter' || e.key === ' ') && input.current?.click()}
      >
        {src ? <img src={src} alt="" onError={(e) => ((e.target as HTMLImageElement).style.opacity = '0.15')} /> : null}
        <span className="mma-drop-label">{busy ? 'Envoi…' : src ? 'Remplacer l\'image' : 'Glisse une image ici ou clique'}</span>
      </div>
      <input ref={input} type="file" accept="image/jpeg,image/png,image/webp" hidden onChange={(e) => send(e.target.files?.[0])} />
      <div className="mma-image-path">
        <input value={value} onChange={(e) => onChange(e.target.value)} placeholder="chemin ou URL de l'image" spellCheck={false} />
        {value && (
          <button type="button" className="mma-link" onClick={() => { setPreview(null); onChange(''); }}>
            Retirer
          </button>
        )}
      </div>
      {preview && <p className="mma-hint">Image envoyée. Elle sera visible sur le site après la publication.</p>}
      {err && <p className="mma-err">{err}</p>}
    </div>
  );
};

export const FieldInput: React.FC<{ field: Field; item: Item; onChange: (key: string, v: unknown) => void; error?: boolean }> = ({ field, item, onChange, error }) => {
  const id = `f-${field.key}`;
  const v = item[field.key];
  let control: React.ReactNode;

  switch (field.type) {
    case 'textarea':
      control = <textarea id={id} value={s(v)} rows={4} onChange={(e) => onChange(field.key, e.target.value)} placeholder={field.placeholder} />;
      break;
    case 'number':
      control = (
        <input
          id={id}
          type="number"
          inputMode="numeric"
          value={v === undefined || v === null ? '' : String(v)}
          onChange={(e) => onChange(field.key, e.target.value === '' ? undefined : Number(e.target.value))}
        />
      );
      break;
    case 'bool':
      return (
        <label className={`mma-field mma-switch-row${field.half ? ' half' : ''}`}>
          <span className="mma-switch">
            <input type="checkbox" checked={!!v} onChange={(e) => onChange(field.key, e.target.checked)} />
            <i />
          </span>
          <span>
            <span className="mma-label">{field.label}</span>
            {field.hint && <span className="mma-hint">{field.hint}</span>}
          </span>
        </label>
      );
    case 'select':
      control = (
        <select id={id} value={s(v)} onChange={(e) => onChange(field.key, e.target.value || undefined)}>
          {!field.options.some((o) => o.value === s(v)) && <option value={s(v)}>{s(v) || '-'}</option>}
          {field.options.map((o) => (
            <option key={o.value} value={o.value}>{o.label}</option>
          ))}
        </select>
      );
      break;
    case 'color':
      control = (
        <div className="mma-color">
          <input type="color" value={/^#[0-9a-f]{6}$/i.test(s(v)) ? s(v) : '#f2c230'} onChange={(e) => onChange(field.key, e.target.value)} />
          <input id={id} value={s(v)} onChange={(e) => onChange(field.key, e.target.value || undefined)} placeholder="#ff9a1f" spellCheck={false} />
        </div>
      );
      break;
    case 'tags':
      control = <TagInput value={Array.isArray(v) ? (v as string[]) : []} onChange={(x) => onChange(field.key, x.length ? x : undefined)} placeholder={field.placeholder} />;
      break;
    case 'sizes':
      control = <SizesInput value={v as Record<string, boolean>} onChange={(x) => onChange(field.key, x)} />;
      break;
    case 'image':
      control = <ImageInput value={s(v)} dir={field.dir} leadingSlash={field.leadingSlash} ratio={field.ratio} onChange={(x) => onChange(field.key, x)} />;
      break;
    default:
      control = (
        <input
          id={id}
          type={field.type === 'date' ? 'date' : field.type === 'url' ? 'url' : 'text'}
          value={s(v)}
          placeholder={'placeholder' in field ? field.placeholder : undefined}
          spellCheck={field.type === 'url' ? false : undefined}
          onChange={(e) => onChange(field.key, e.target.value === '' && !('required' in field && field.required) ? undefined : e.target.value)}
        />
      );
  }

  const half = 'half' in field && field.half;
  return (
    <div className={`mma-field${half ? ' half' : ''}${error ? ' has-error' : ''}`}>
      <label className="mma-label" htmlFor={id}>
        {field.label}
        {'required' in field && field.required && <em> *</em>}
        {field.type === 'url' && s(v) && /^https?:\/\//.test(s(v)) && (
          <a className="mma-open" href={s(v)} target="_blank" rel="noreferrer">ouvrir ↗</a>
        )}
      </label>
      {control}
      {field.hint && <span className="mma-hint">{field.hint}</span>}
    </div>
  );
};

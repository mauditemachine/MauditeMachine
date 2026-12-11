#!/usr/bin/env node
// Le niveau de sortie reel de MM-RYTM et MM-ARP dans le navigateur (/mm-rytm/play/, /mm-arp/play/), etat par defaut
// d'un nouveau visiteur, RUN : crete (dBFS), RMS (dBFS) et sonie integree (LUFS, BS.1770 a porte -70 / -10).
// Chromium sans tete et MUET (--mute-audio, regle de Mika : jamais de son) : la sortie est enregistree avant les
// enceintes par un ScriptProcessor branche sur le dernier noeud avant la destination.
//
//   node scripts/plugin-level.mjs http://localhost:4173 [secondes]
//
// Lance par .github/workflows/plugin-level.yml (build du site avec les deux moteurs WebAssembly). La cible du site :
// -3 dBFS en crete pour les deux plugins (src/v4/plugin/webLevel.ts, 30 nov 2026).
import { chromium } from 'playwright';
import fs from 'node:fs';

const BASE = (process.argv[2] || 'http://localhost:4173').replace(/\/$/, '');
const SECS = Number(process.argv[3] || 16);

const db = (x) => (x > 0 ? 20 * Math.log10(x) : -Infinity);

// Filtre K de BS.1770 pour une frequence quelconque (coefficients de pyloudnorm)
function kFilter(fs) {
  const shelf = (() => {
    const G = 3.99984385397, Q = 0.7071752369554193, fc = 1681.974450955533;
    const A = Math.pow(10, G / 40), w0 = (2 * Math.PI * fc) / fs, a = Math.sin(w0) / (2 * Q), c = Math.cos(w0);
    const b0 = A * (A + 1 + (A - 1) * c + 2 * Math.sqrt(A) * a);
    const b1 = -2 * A * (A - 1 + (A + 1) * c);
    const b2 = A * (A + 1 + (A - 1) * c - 2 * Math.sqrt(A) * a);
    const a0 = A + 1 - (A - 1) * c + 2 * Math.sqrt(A) * a;
    const a1 = 2 * (A - 1 - (A + 1) * c);
    const a2 = A + 1 - (A - 1) * c - 2 * Math.sqrt(A) * a;
    return [b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0];
  })();
  const hp = (() => {
    const Q = 0.5003270373253953, fc = 38.13547087613982;
    const w0 = (2 * Math.PI * fc) / fs, a = Math.sin(w0) / (2 * Q), c = Math.cos(w0);
    const a0 = 1 + a;
    return [1 / a0 * ((1 + c) / 2), -(1 + c) / a0, ((1 + c) / 2) / a0, (-2 * c) / a0, (1 - a) / a0];
  })();
  return [shelf, hp];
}

function biquad(x, [b0, b1, b2, a1, a2]) {
  const y = new Float64Array(x.length);
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < x.length; i++) {
    const v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v;
  }
  return y;
}

function lufs(L, R, fs) {
  const [s, h] = kFilter(fs);
  const kl = biquad(biquad(L, s), h), kr = biquad(biquad(R, s), h);
  const blk = Math.round(0.4 * fs), hop = Math.round(0.1 * fs);
  const z = [];
  for (let st = 0; st + blk <= kl.length; st += hop) {
    let sl = 0, sr = 0;
    for (let i = st; i < st + blk; i++) { sl += kl[i] * kl[i]; sr += kr[i] * kr[i]; }
    z.push((sl + sr) / blk);
  }
  const ld = (v) => -0.691 + 10 * Math.log10(v);
  const abs = z.filter((v) => ld(v) > -70);
  if (!abs.length) return -Infinity;
  const rel = ld(abs.reduce((a, b) => a + b, 0) / abs.length) - 10;
  const g = abs.filter((v) => ld(v) > rel);
  return ld(g.reduce((a, b) => a + b, 0) / g.length);
}

async function measure(kind) {
  const browser = await chromium.launch({ args: ['--mute-audio', '--autoplay-policy=no-user-gesture-required', '--use-gl=swiftshader', '--enable-unsafe-swiftshader'] });
  const page = await browser.newPage({ viewport: { width: 1200, height: 760 } });
  const errs = [];
  page.on('pageerror', (e) => errs.push(String(e).slice(0, 160)));
  page.on('console', (m) => { if (m.type() === 'error') errs.push(m.text().slice(0, 160)); });
  await page.addInitScript(() => {
    const W = window;
    W.__nodes = [];
    W.__rec = null;
    const O = W.AudioWorkletNode;
    W.AudioWorkletNode = function (c, name, opts) {
      const n = new O(c, name, opts);
      if (!/^mm-(arp|rytm)-engine$/.test(name)) return n; // les autres worklets du site (contexte muet)
      n.__mmEngine = true;
      W.__nodes.push(n);
      // diagnostic : ce que la face envoie au moteur, ce que le moteur repond
      W.__sent = {};
      W.__got = {};
      const pm = n.port.postMessage.bind(n.port);
      n.port.postMessage = (m, t) => { const k = (m && m.type) || '?'; W.__sent[k] = (W.__sent[k] || 0) + 1; if (k === 'program') { W.__progMsg = m; W.__prog = JSON.stringify(m).slice(0, 300); } if (k === 'run') (W.__runs = W.__runs || []).push(`${Math.round(performance.now())}:${m.on}`); return pm(m, t); };
      n.port.addEventListener('message', (e) => { const k = (e.data && e.data.type) || '?'; W.__got[k] = (W.__got[k] || 0) + 1; if (k === 'tick') { const t = e.data.tele; W.__tick = `head ${Array.from(t).slice(0, 12).join(',')} voices ${t[59]} tail ${Array.from(t).slice(64).join(',')} peak ${JSON.stringify(e.data.peak)}`; } });
      return n;
    };
    W.AudioWorkletNode.prototype = O.prototype;
    const oc = AudioNode.prototype.connect;
    AudioNode.prototype.connect = function (dst, ...r) {
      // le dernier noeud avant les enceintes (le moteur, ou son gain de sortie), pas le contexte muet du site
      if (dst instanceof AudioDestinationNode && !W.__rec && (this.__mmEngine || this.__mmFromEngine)) {
        const sp = this.context.createScriptProcessor(4096, 2, 2);
        const rec = (W.__rec = { L: [], R: [], on: false, sr: this.context.sampleRate });
        sp.onaudioprocess = (e) => {
          if (!rec.on) return;
          rec.L.push(Array.from(e.inputBuffer.getChannelData(0)));
          rec.R.push(Array.from(e.inputBuffer.getChannelData(1)));
        };
        oc.call(this, sp);
        oc.call(sp, dst);
      }
      if ((this.__mmEngine || this.__mmFromEngine) && !(dst instanceof AudioDestinationNode)) dst.__mmFromEngine = true;
      return oc.call(this, dst, ...r);
    };
  });
  await page.goto(`${BASE}/mm-${kind}/play/?frame=1`, { waitUntil: 'load', timeout: 120000 });
  await page.waitForTimeout(4000);
  await page.keyboard.press('Shift');
  await page.waitForFunction(() => window.__nodes.length > 0 && !!window.__rec, null, { timeout: 60000 });
  await page.waitForTimeout(8000); // programme, samples de la banque, reverb
  await page.evaluate((k) => {
    // MM-ARP : un nouveau visiteur n'a pas de suite d'accords (prog vide, rien ne joue) ; on pose quatre pads, le son
    // du patch par defaut de la face, comme quand on clique les pads du site
    const m = window.__progMsg;
    if (k === 'arp' && m && typeof m.json === 'string') {
      const o = JSON.parse(m.json);
      if (!Array.isArray(o.prog) || o.prog.length === 0) o.prog = [0, 5, 3, 4];
      for (const n of window.__nodes) n.port.postMessage({ type: 'program', json: JSON.stringify(o) });
    }
    for (const n of window.__nodes) n.port.postMessage({ type: 'run', on: true });
  }, kind);
  await page.waitForTimeout(2000);
  await page.evaluate(() => { window.__rec.on = true; });
  await page.waitForTimeout(SECS * 1000);
  const d = await page.evaluate(() => { const r = window.__rec; r.on = false; return { sr: r.sr, L: r.L.flat(), R: r.R.flat(), sent: window.__sent, got: window.__got, runs: window.__runs, tick: window.__tick, prog: window.__prog, now: Math.round(performance.now()) }; });
  const diag = `runs ${JSON.stringify(d.runs)} now ${d.now} tick ${d.tick} prog ${d.prog} envoye ${JSON.stringify(d.sent)} recu ${JSON.stringify(d.got)} erreurs ${JSON.stringify(errs.slice(0, 4))}`;
  await browser.close();
  const L = Float64Array.from(d.L), R = Float64Array.from(d.R);
  let pk = 0, ss = 0;
  for (let i = 0; i < L.length; i++) {
    pk = Math.max(pk, Math.abs(L[i]), Math.abs(R[i]));
    ss += L[i] * L[i] + R[i] * R[i];
  }
  return { kind, seconds: +(L.length / d.sr).toFixed(1), peak: db(pk), rms: db(Math.sqrt(ss / (2 * Math.max(1, L.length)))), lufs: lufs(L, R, d.sr), diag };
}

const rows = [];
for (const k of ['rytm', 'arp']) {
  try {
    rows.push(await measure(k));
  } catch (e) {
    console.log(`[${k}] echec`, String(e).slice(0, 300));
    rows.push({ kind: k, error: String(e).slice(0, 200) });
  }
}
const f = (v) => (Number.isFinite(v) ? v.toFixed(2) : String(v));
const lines = rows.map((r) => (r.error ? `MM-${r.kind.toUpperCase()} : ${r.error}` : `MM-${r.kind.toUpperCase()} : crete ${f(r.peak)} dBFS, RMS ${f(r.rms)} dBFS, ${f(r.lufs)} LUFS (${r.seconds} s)`));
for (const r of rows) if (r.diag) lines.push(`MM-${r.kind.toUpperCase()} diag : ${r.diag}`);
for (const l of lines) {
  console.log(l);
  if (process.env.GITHUB_ACTIONS) console.log(`::notice title=plugin-level::${l}`);
}
if (process.env.GITHUB_STEP_SUMMARY) fs.appendFileSync(process.env.GITHUB_STEP_SUMMARY, `## Niveau des plugins web\n\n${lines.map((l) => `- ${l}`).join('\n')}\n`);

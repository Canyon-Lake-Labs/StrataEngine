#!/usr/bin/env node
// Team Create client: pull the server's project, then push local edits and apply remote ones live.
//   node sync.mjs --url=https://host --token=... --dir=./MyProject [--once]
import { createHash } from 'node:crypto';
import { mkdir, readdir, readFile, rm, stat, writeFile } from 'node:fs/promises';
import { dirname, join, relative, resolve, sep } from 'node:path';
import { watch } from 'node:fs';

const arg = (n, d) => { const h = process.argv.find((a) => a.startsWith(`--${n}=`)); return h ? h.split('=').slice(1).join('=') : d; };
const URLB = arg('url', 'http://127.0.0.1:10560').replace(/\/$/, '');
const TOKEN = process.env.TEAM_TOKEN || arg('token', '');
const DIR = resolve(arg('dir', '.'));
const H = { authorization: `Bearer ${TOKEN}` };
const SKIP = new Set(['.git', 'Build', 'build', 'Cache', '.strata-cache', 'node_modules']);
const known = new Map();   // path -> hash we last saw in sync with the server
const echo = new Set();    // paths we just wrote ourselves; ignore their fs events

const sha = (b) => createHash('sha256').update(b).digest('hex');
const api = (p, o = {}) => fetch(URLB + p, { ...o, headers: { ...H, ...(o.headers || {}) } });
const abs = (p) => { const a = resolve(DIR, p); if (!a.startsWith(DIR + sep)) throw new Error('bad path ' + p); return a; };

async function pull(path) {
  const r = await api('/api/file?path=' + encodeURIComponent(path));
  if (!r.ok) return;
  const b = Buffer.from(await r.arrayBuffer());
  echo.add(path);
  await mkdir(dirname(abs(path)), { recursive: true }); await writeFile(abs(path), b);
  known.set(path, sha(b)); setTimeout(() => echo.delete(path), 500);
  console.log('pulled', path);
}

async function push(path) {
  let b; try { b = await readFile(abs(path)); } catch { return; }
  const h = sha(b); if (known.get(path) === h) return;
  const base = known.get(path) ?? '';
  const r = await api(`/api/file?path=${encodeURIComponent(path)}&base=${base}`, { method: 'PUT', body: b });
  if (r.status === 409) return console.log('CONFLICT', path, '- remote changed; keeping local copy unsynced');
  if (r.ok) { known.set(path, h); console.log('pushed', path); }
}

async function initial() {
  const m = await (await api('/api/manifest')).json();
  for (const [p, f] of Object.entries(m.files)) {
    let local = ''; try { local = sha(await readFile(abs(p))); } catch {}
    if (local !== f.hash) await pull(p); else known.set(p, f.hash);
  }
  return m.rev;
}

async function localFiles(dir, out = []) {
  for (const e of await readdir(dir, { withFileTypes: true })) {
    if (SKIP.has(e.name) || e.name.startsWith('.') || e.name.endsWith('.tc-tmp')) continue;
    const f = join(dir, e.name);
    if (e.isDirectory()) await localFiles(f, out); else out.push(relative(DIR, f).split(sep).join('/'));
  }
  return out;
}

await mkdir(DIR, { recursive: true });
let rev = await initial();
for (const p of await localFiles(DIR)) await push(p);
if (process.argv.includes('--once')) process.exit(0);
console.log('Synced. Watching for changes...');

const timers = new Map();
watch(DIR, { recursive: true }, (_e, name) => {
  if (!name) return;
  const p = name.split(sep).join('/');
  if (echo.has(p) || p.split('/').some((s) => SKIP.has(s) || s.startsWith('.')) || p.endsWith('.tc-tmp')) return;
  clearTimeout(timers.get(p));
  timers.set(p, setTimeout(async () => {
    try { await stat(abs(p)); await push(p); }
    catch { if (known.delete(p)) { await api('/api/file?path=' + encodeURIComponent(p), { method: 'DELETE' }); console.log('deleted', p); } }
  }, 250));
});

for (;;) {
  try {
    const d = await (await api('/api/changes?since=' + rev)).json();
    rev = d.rev;
    for (const c of d.changes) {
      if (c.op === 'delete') { known.delete(c.path); echo.add(c.path); await rm(abs(c.path), { force: true }); console.log('removed', c.path); }
      else if (!known.has(c.path) || true) await pull(c.path);
    }
  } catch (e) { console.log('reconnecting:', e.message); await new Promise((r) => setTimeout(r, 3000)); }
}

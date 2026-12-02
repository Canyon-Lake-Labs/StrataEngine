#!/usr/bin/env node
// Strata Team Create server. Serves one project folder to collaborators over HTTP.
// Loopback only; expose it with a Cloudflare tunnel. Every request needs the bearer token.
//   node server.mjs --project=/path/to/project [--port=10560] [--token=...]
import { createServer } from 'node:http';
import { createHash, randomBytes, timingSafeEqual } from 'node:crypto';
import { mkdir, readdir, readFile, rename, rm, stat, writeFile } from 'node:fs/promises';
import { dirname, join, relative, resolve, sep } from 'node:path';

const arg = (n, d) => { const h = process.argv.find((a) => a.startsWith(`--${n}=`)); return h ? h.split('=').slice(1).join('=') : d; };
const ROOT = resolve(arg('project', '.'));
const PORT = Number(process.env.PORT || arg('port', 10560));
const TOKEN = process.env.TEAM_TOKEN || arg('token', '') || randomBytes(24).toString('hex');
const MAX_BODY = 256 * 1024 * 1024;
const SKIP = new Set(['.git', 'Build', 'build', 'Cache', '.strata-cache', 'node_modules']);

let rev = 1;
const log = [];                 // [{rev, path, op}] recent changes for /api/changes
const waiters = new Set();
const hashCache = new Map();    // path -> {mtimeMs, size, hash}

const bump = (path, op) => {
  rev++; log.push({ rev, path, op }); if (log.length > 5000) log.shift();
  for (const w of [...waiters]) w();
};

// Maps a client path to an absolute path inside ROOT, or null. Rejects traversal and skipped folders.
function safe(p) {
  if (typeof p !== 'string' || !p || p.includes('\0') || p.includes('\\')) return null;
  const abs = resolve(ROOT, p);
  if (abs !== ROOT && !abs.startsWith(ROOT + sep)) return null;
  const rel = relative(ROOT, abs);
  if (!rel || rel.split(sep).some((s) => SKIP.has(s) || s.startsWith('.'))) return null;
  return abs;
}

async function walk(dir, out) {
  for (const e of await readdir(dir, { withFileTypes: true })) {
    if (SKIP.has(e.name) || e.name.startsWith('.')) continue;
    const full = join(dir, e.name);
    if (e.isDirectory()) await walk(full, out);
    else if (e.isFile()) {
      const rel = relative(ROOT, full).split(sep).join('/');
      const st = await stat(full);
      let c = hashCache.get(rel);
      if (!c || c.mtimeMs !== st.mtimeMs || c.size !== st.size)
        c = { mtimeMs: st.mtimeMs, size: st.size, hash: createHash('sha256').update(await readFile(full)).digest('hex') };
      hashCache.set(rel, c);
      out[rel] = { hash: c.hash, size: st.size };
    }
  }
}

function authed(req) {
  const h = req.headers.authorization || '';
  const got = Buffer.from(h.startsWith('Bearer ') ? h.slice(7) : '');
  const want = Buffer.from(TOKEN);
  return got.length === want.length && timingSafeEqual(got, want);
}

const send = (res, code, body, type = 'application/json') => {
  res.writeHead(code, { 'content-type': type, 'cache-control': 'no-store' });
  res.end(typeof body === 'string' || Buffer.isBuffer(body) ? body : JSON.stringify(body));
};

async function readBody(req) {
  const chunks = []; let n = 0;
  for await (const c of req) { n += c.length; if (n > MAX_BODY) throw Object.assign(new Error('too large'), { code: 413 }); chunks.push(c); }
  return Buffer.concat(chunks);
}

createServer(async (req, res) => {
  try {
    if (!authed(req)) return send(res, 401, { error: 'bad token' });
    const u = new URL(req.url, 'http://x');
    if (u.pathname === '/api/manifest' && req.method === 'GET') {
      const files = {}; await walk(ROOT, files);
      return send(res, 200, { rev, files });
    }
    if (u.pathname === '/api/changes' && req.method === 'GET') {
      const since = Number(u.searchParams.get('since') || 0);
      const ready = () => log.filter((c) => c.rev > since);
      if (!ready().length) await new Promise((ok) => {
        const done = () => { clearTimeout(t); waiters.delete(done); ok(); };
        const t = setTimeout(done, 25000); waiters.add(done); res.on('close', done);
      });
      return send(res, 200, { rev, changes: ready() });
    }
    if (u.pathname === '/api/file') {
      const abs = safe(u.searchParams.get('path'));
      if (!abs) return send(res, 400, { error: 'bad path' });
      const rel = relative(ROOT, abs).split(sep).join('/');
      if (req.method === 'GET') {
        try { return send(res, 200, await readFile(abs), 'application/octet-stream'); }
        catch { return send(res, 404, { error: 'not found' }); }
      }
      if (req.method === 'PUT') {
        // Optimistic concurrency: a client that sends base=<hash> loses if the file changed since.
        const base = u.searchParams.get('base');
        if (base !== null) {
          let cur = '';
          try { cur = createHash('sha256').update(await readFile(abs)).digest('hex'); } catch {}
          if (cur !== base) return send(res, 409, { error: 'conflict', hash: cur });
        }
        const body = await readBody(req);
        await mkdir(dirname(abs), { recursive: true });
        const tmp = abs + '.tc-tmp';
        await writeFile(tmp, body); await rename(tmp, abs);
        bump(rel, 'put');
        return send(res, 200, { rev, hash: createHash('sha256').update(body).digest('hex') });
      }
      if (req.method === 'DELETE') { await rm(abs, { force: true }); bump(rel, 'delete'); return send(res, 200, { rev }); }
    }
    send(res, 404, { error: 'not found' });
  } catch (e) {
    send(res, e.code === 413 ? 413 : 500, { error: String(e.message || e) });
  }
}).listen(PORT, '127.0.0.1', () => {
  console.log(`Team Create serving ${ROOT} on 127.0.0.1:${PORT}`);
  if (!process.env.TEAM_TOKEN && !arg('token', '')) console.log(`Token: ${TOKEN}`);
});

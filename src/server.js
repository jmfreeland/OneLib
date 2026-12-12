import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { libraryDir, port, publicDir } from './config.js';
import { Library, NotFound } from './library.js';

const STATIC = {
  '/': ['index.html', 'text/html'],
  '/app.js': ['app.js', 'text/javascript'],
  '/style.css': ['style.css', 'text/css'],
};

export function createServer(library) {
  const routes = [
    ['GET', /^\/api\/presets$/, () => library.list()],
    ['GET', /^\/api\/presets\/(\w+)$/, (_, id) => library.detail(id)],
    ['POST', /^\/api\/presets\/(\w+)\/annotate$/, (body, id) => library.annotate(id, body)],
    ['POST', /^\/api\/presets\/(\w+)\/copy$/, (body, id) => library.saveCopy(id, body)],
    ['GET', /^\/api\/diff\/(\w+)\/(\w+)$/, (_, a, b) => library.diff(a, b)],
    ['POST', /^\/api\/import$/, (body) => library.importFrom(folder(body.path))],
    ['POST', /^\/api\/export$/, (body) => library.exportTo(body.ids, folder(body.path))],
    ['GET', /^\/api\/volumes$/, volumes],
  ];

  return http.createServer(async (req, res) => {
    const send = (status, body, type = 'application/json') => {
      res.writeHead(status, {
        'Content-Type': `${type}; charset=utf-8`, 'Cache-Control': 'no-store',
        'Content-Security-Policy': "default-src 'self'", 'X-Content-Type-Options': 'nosniff',
      });
      res.end(type === 'application/json' ? JSON.stringify(body) : body);
    };
    try {
      // This server reads and writes local files, so other websites must not reach it.
      const host = req.headers.host ?? '';
      const origin = req.headers.origin;
      if (!/^(localhost|127\.0\.0\.1):\d+$/.test(host) || (origin && origin !== `http://${host}`)) {
        return send(403, { error: 'Forbidden' });
      }
      const { pathname } = new URL(req.url, 'http://localhost');
      if (req.method === 'GET' && Object.hasOwn(STATIC, pathname)) {
        const [file, type] = STATIC[pathname];
        return send(200, await fs.readFile(path.join(publicDir, file)), type);
      }
      for (const [method, pattern, handler] of routes) {
        const match = req.method === method && pattern.exec(pathname);
        if (!match) continue;
        const body = method === 'POST' ? await readJson(req) : null;
        return send(200, await handler(body, ...match.slice(1)));
      }
      send(404, { error: 'Not found' });
    } catch (error) {
      send(error instanceof NotFound ? 404 : 400, { error: error.message });
    }
  });
}

async function readJson(req) {
  if (!req.headers['content-type']?.startsWith('application/json')) throw new Error('Expected JSON');
  let text = '';
  for await (const chunk of req.setEncoding('utf8')) {
    text += chunk;
    if (text.length > 1_000_000) throw new Error('Request too large');
  }
  const body = JSON.parse(text);
  if (!body || typeof body !== 'object') throw new Error('Expected a JSON object');
  return body;
}

function folder(value) {
  if (typeof value !== 'string' || !path.isAbsolute(value.trim())) throw new Error('Enter a full path, such as /Volumes/MOOG');
  return value.trim();
}

async function volumes() {
  try {
    return (await fs.readdir('/Volumes')).filter((name) => !name.startsWith('.') && !name.startsWith('com.apple'))
      .map((name) => `/Volumes/${name}`);
  } catch { return []; }
}

if (import.meta.url === pathToFileURL(process.argv[1]).href) {
  const server = createServer(await Library.open(libraryDir));
  server.listen(port, '127.0.0.1', () => console.log(`OneLib is running at http://localhost:${port}`));
}

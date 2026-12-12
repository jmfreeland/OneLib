import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { Library } from '../src/library.js';
import { Preset, diffPresets } from '../src/m1p.js';
import { createServer } from '../src/server.js';

// Made-up preset in the One's format, so no real preset has to be committed.
const sample = (name, cutoff = '135.0760040283203') => `/meta/name "${name}"
/meta/comment ""
/meta/type "SINGLE"
/meta/category "BASS"
/meta/mood ""
/meta/group ""
/meta/synth1name "INIT"
/meta/synth2name "INIT"
/meta/synth3name "INIT"
/p/version 14
/p/part/t/1/en true
/p/part/t/1/a/chord/ofs null
/p/part/t/1/p/fm/route [3, 1]
/p/part/t/1/p/fb/p ${cutoff}
/p/part/t/1/p/fb/r 0.0
/p/part/t/1/p/o1/oct 0
/p/part/t/1/p/o1/fo 0.0 #raw
/p/part/t/2/en false
/p/part/t/3/en false
`;
const CUTOFF = '/p/part/t/1/p/fb/p';
const temp = () => fs.mkdtemp(path.join(os.tmpdir(), 'onelib-'));

test('round trip is byte for byte', () => {
  assert.equal(Preset.parse(sample('A')).serialize(), sample('A'));
});

test('an edit changes only its own line and keeps the number style', () => {
  const preset = Preset.parse(sample('A'));
  preset.set(CUTOFF, 60);
  assert.equal(preset.serialize(), sample('A', '60.0'));
  assert.throws(() => preset.set('/p/part/t/1/p/o1/oct', 0.5), /whole number/);
  assert.throws(() => preset.set('/meta/name', 'SAY "HI"'), /plain ASCII/);
  assert.throws(() => preset.set('/p/nope', 1), /Unknown/);
});

test('rejects damaged or unrelated files', () => {
  for (const text of ['', 'hello\n', sample('A').slice(0, -1), '/meta/name "A"\n', `${sample('A')}/p/version 14\n`]) {
    assert.throws(() => Preset.parse(text));
  }
});

test('the #raw marker is not a difference', () => {
  const a = Preset.parse(sample('A'));
  const b = Preset.parse(sample('A').replace(' #raw', ''));
  assert.deepEqual(diffPresets(a, b), []);
});

test('import, duplicates, edit, export and reopen', async () => {
  const [source, root, out] = await Promise.all([temp(), temp(), temp()]);
  await fs.mkdir(path.join(source, 'Presets'));
  await fs.writeFile(path.join(source, 'Presets', 'a.m1p'), sample('A'));
  await fs.writeFile(path.join(source, 'Presets', 'b.m1p'), sample('B'));
  await fs.writeFile(path.join(source, 'Presets', '._a.m1p'), 'junk');
  await fs.writeFile(path.join(source, 'bad.m1p'), 'junk');

  const library = await Library.open(root);
  const first = await library.importFrom(source);
  assert.deepEqual([first.found, first.added, first.failed.length], [3, 2, 1]);
  assert.equal((await library.importFrom(source)).alreadyInLibrary, 2);

  const a = library.list().find((entry) => entry.name === 'A');
  assert.deepEqual((await library.detail(a.id)).duplicates.map((d) => d.name), ['B']);
  await library.annotate(a.id, { tags: ['Live', 'live ', ''], favorite: true });

  await assert.rejects(library.saveCopy(a.id, { params: { [CUTOFF]: 60 } }), /new name/);
  await assert.rejects(library.saveCopy(a.id, { meta: { name: 'C' }, params: { [CUTOFF]: 500 } }), /between/);
  const copy = await library.saveCopy(a.id, { meta: { name: 'WHAT? 1/2' }, params: { [CUTOFF]: 60 } });
  assert.equal((await library.diff(a.id, copy.id)).length, 2);

  assert.deepEqual((await library.exportTo([copy.id], out)).written, ['WHAT 12.m1p']);
  assert.deepEqual((await library.exportTo([copy.id], out)).written, ['WHAT 12 2.m1p']);
  assert.equal(await fs.readFile(path.join(out, 'WHAT 12.m1p'), 'latin1'), sample('WHAT? 1/2', '60.0'));
  assert.equal((await library.preset(a.id)).serialize(), sample('A'));

  const reopened = await Library.open(root);
  assert.equal(reopened.list().length, 3);
  assert.deepEqual(reopened.entry(a.id).tags, ['live']);
});

test('server refuses requests from other sites', async () => {
  const server = createServer(await Library.open(await temp()));
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  const { port } = server.address();
  const get = (headers) => new Promise((resolve, reject) => {
    http.get({ port, host: '127.0.0.1', path: '/api/presets', headers }, (res) => { res.resume(); resolve(res.statusCode); }).on('error', reject);
  });
  try {
    assert.equal(await get({}), 200);
    assert.equal(await get({ Host: 'evil.example:80' }), 403);
    assert.equal(await get({ Origin: 'https://evil.example' }), 403);
  } finally { server.close(); }
});

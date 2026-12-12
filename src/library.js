import { createHash, randomUUID } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { Preset, diffPresets, soundText } from './m1p.js';
import { describeKey, synthParams } from './params.js';

const sha = (data) => createHash('sha256').update(data).digest('hex').slice(0, 20);
const ID = /^[0-9a-f]{20}$/;
const META_FIELDS = ['name', 'category', 'mood', 'group', 'comment'];

export class NotFound extends Error {}

// Layout: <root>/presets/<id>.m1p holds file contents, never modified once
// written. <root>/index.json holds searchable details plus your own notes.
export class Library {
  constructor(root, entries) {
    this.root = root;
    this.entries = entries;
    this.queue = Promise.resolve();
  }

  static async open(root) {
    await fs.mkdir(path.join(root, 'presets'), { recursive: true });
    let entries = [];
    try {
      entries = JSON.parse(await fs.readFile(path.join(root, 'index.json'), 'utf8')).entries;
    } catch (error) {
      if (error.code !== 'ENOENT') throw error; // never replace an unreadable index
    }
    return new Library(root, new Map(entries.map((entry) => [entry.id, entry])));
  }

  list() { return [...this.entries.values()]; }

  entry(id) {
    const entry = ID.test(id) && this.entries.get(id);
    if (!entry) throw new NotFound('Preset not found');
    return entry;
  }

  file(id) { return path.join(this.root, 'presets', `${id}.m1p`); }

  async preset(id) {
    this.entry(id);
    return Preset.parse(await fs.readFile(this.file(id), 'latin1'));
  }

  async importFrom(source) {
    const stat = await fs.stat(source);
    const root = stat.isDirectory() ? source : path.dirname(source);
    const files = stat.isDirectory() ? await findPresets(source) : [source];
    const result = { found: files.length, added: 0, alreadyInLibrary: 0, failed: [] };
    for (const file of files) {
      try {
        const added = await this.add(await fs.readFile(file, 'latin1'), { source: path.relative(root, file) });
        if (added.isNew) result.added++; else result.alreadyInLibrary++;
      } catch (error) {
        result.failed.push({ file: path.relative(root, file), error: error.message });
      }
    }
    await this.save();
    return result;
  }

  async add(text, origin) {
    const id = sha(Buffer.from(text, 'latin1'));
    const existing = this.entries.get(id);
    if (existing) return { entry: existing, isNew: false };
    const preset = Preset.parse(text);
    await writeAtomic(this.file(id), text, 'latin1');
    const entry = {
      id, ...summarize(preset), ...origin,
      addedAt: new Date().toISOString(), favorite: false, tags: [], notes: '',
    };
    this.entries.set(id, entry);
    return { entry, isNew: true };
  }

  async detail(id) {
    const entry = this.entry(id);
    const preset = await this.preset(id);
    return {
      entry,
      synths: entry.synths.map((synth) => ({ ...synth, params: synthParams(preset, synth.number) })),
      duplicates: this.list().filter((other) => other.sound === entry.sound && other.id !== id)
        .map(({ id, name }) => ({ id, name })),
    };
  }

  async annotate(id, { favorite, tags, notes }) {
    const entry = this.entry(id);
    if (favorite !== undefined) entry.favorite = Boolean(favorite);
    if (tags !== undefined) {
      if (!Array.isArray(tags)) throw new Error('Tags must be a list');
      entry.tags = [...new Set(tags.map((tag) => String(tag).trim().toLowerCase()).filter(Boolean))];
    }
    if (notes !== undefined) entry.notes = String(notes);
    await this.save();
    return entry;
  }

  // Edits always become a new preset, so the original is never at risk.
  async saveCopy(id, { meta = {}, params = {} }) {
    const original = this.entry(id);
    const preset = await this.preset(id);
    for (const [field, value] of Object.entries(meta)) {
      if (!META_FIELDS.includes(field)) throw new Error(`Unknown field: ${field}`);
      if (field === 'name' && !String(value).trim()) throw new Error('Name is required');
      preset.set(`/meta/${field}`, value);
    }
    for (const [key, value] of Object.entries(params)) {
      const range = describeKey(key)?.range;
      if (!range) throw new Error(`Not editable yet: ${key}`);
      // `!(in range)` also rejects NaN and non-numbers.
      if (!(typeof value === 'number' && value >= range[0] && value <= range[1])) {
        throw new Error(`${describeKey(key).label} must be between ${range[0]} and ${range[1]}`);
      }
      preset.set(key, value);
    }
    if (preset.get('/meta/name') === original.name) throw new Error('Give the copy a new name');
    const { entry } = await this.add(preset.serialize(), { source: null, editedFrom: id });
    await this.save();
    return entry;
  }

  async diff(a, b) {
    return diffPresets(await this.preset(a), await this.preset(b))
      .map((change) => ({ ...change, known: describeKey(change.key) }));
  }

  // Never overwrites: a taken filename gets a number instead.
  async exportTo(ids, destination) {
    const entries = ids.map((id) => this.entry(id));
    if (!(await fs.stat(destination)).isDirectory()) throw new Error('Destination is not a folder');
    const written = [];
    for (const entry of entries) {
      const text = await fs.readFile(this.file(entry.id));
      const base = fileName(entry.name);
      for (let n = 1; ; n++) {
        const name = n === 1 ? `${base}.m1p` : `${base} ${n}.m1p`;
        try {
          await fs.writeFile(path.join(destination, name), text, { flag: 'wx' });
          // macOS may add a "._" companion on FAT/exFAT sticks; the One has no use for it.
          await fs.rm(path.join(destination, `._${name}`), { force: true });
          written.push(name);
          break;
        } catch (error) {
          if (error.code !== 'EEXIST') throw error;
        }
      }
    }
    return { written };
  }

  save() {
    const write = () => writeAtomic(
      path.join(this.root, 'index.json'),
      JSON.stringify({ version: 1, entries: this.list() }, null, 1),
    );
    this.queue = this.queue.then(write, write);
    return this.queue;
  }
}

function summarize(preset) {
  const meta = (field) => String(preset.get(`/meta/${field}`) ?? '');
  return {
    name: meta('name'), category: meta('category'), mood: meta('mood'),
    group: meta('group'), comment: meta('comment'), type: meta('type'),
    formatVersion: preset.get('/p/version'),
    sound: sha(soundText(preset)),
    synths: [1, 2, 3].map((number) => ({
      number, name: meta(`synth${number}name`), enabled: preset.get(`/p/part/t/${number}/en`) === true,
    })),
  };
}

async function findPresets(folder) {
  const found = [];
  for (const item of await fs.readdir(folder, { withFileTypes: true })) {
    if (item.name.startsWith('.')) continue; // includes macOS "._" companions
    const full = path.join(folder, item.name);
    if (item.isDirectory()) found.push(...await findPresets(full));
    else if (item.isFile() && item.name.toLowerCase().endsWith('.m1p')) found.push(full);
  }
  return found.sort();
}

function fileName(name) {
  return name.replace(/[^\x20-\x7e]|[\\/:*?"<>|]/g, '').replace(/^\.+/, '').trim() || 'UNTITLED';
}

async function writeAtomic(file, data, encoding = 'utf8') {
  const temp = `${file}.${randomUUID()}.tmp`;
  await fs.writeFile(temp, data, encoding);
  await fs.rename(temp, file);
}

// Lossless reader/writer for Moog One .m1p presets.
//
// A preset is ASCII text, one `key value` pair per line. Unedited lines are
// kept verbatim, so parse -> serialize reproduces the input byte for byte.

const RAW_SUFFIX = / #raw$/;

export class Preset {
  constructor(lines) {
    this.lines = lines; // [{ key, raw }], raw = text after the first space
    this.index = new Map(lines.map((line, i) => [line.key, i]));
  }

  static parse(text) {
    if (!text.startsWith('/')) throw new Error('Not a Moog One preset (unexpected first line)');
    if (!text.endsWith('\n')) throw new Error('Preset looks truncated (no final newline)');
    const lines = text.slice(0, -1).split('\n').map((line, i) => {
      const space = line.indexOf(' ');
      if (!line.startsWith('/') || space < 0) throw new Error(`Unrecognized preset line ${i + 1}`);
      return { key: line.slice(0, space), raw: line.slice(space + 1) };
    });
    const preset = new Preset(lines);
    if (preset.index.size !== lines.length) throw new Error('Preset has duplicate keys');
    if (!preset.has('/meta/name') || !preset.has('/p/version')) {
      throw new Error('Not a Moog One preset (missing name or version)');
    }
    return preset;
  }

  serialize() {
    return this.lines.map(({ key, raw }) => `${key} ${raw}\n`).join('');
  }

  has(key) { return this.index.has(key); }
  raw(key) { return this.lines[this.index.get(key)]?.raw; }
  get(key) { return this.has(key) ? decode(this.raw(key)) : undefined; }

  // Only existing keys, and only with the type they already have.
  set(key, value) {
    if (!this.has(key)) throw new Error(`Unknown parameter: ${key}`);
    this.lines[this.index.get(key)].raw = encode(value, this.raw(key), key);
  }

  clone() { return new Preset(this.lines.map((line) => ({ ...line }))); }
}

export function decode(raw) {
  const text = raw.replace(RAW_SUFFIX, '');
  try { return JSON.parse(text); } catch { return text; }
}

function encode(value, previousRaw, key) {
  const previous = decode(previousRaw);
  if (previous === null || typeof previous === 'object' || typeof value !== typeof previous) {
    throw new Error(`Cannot write that kind of value to ${key}`);
  }
  if (typeof value === 'string') {
    // How the One escapes quotes and non-ASCII text is unknown, so refuse them.
    if (!/^[\x20-\x7e]*$/.test(value) || /["\\]/.test(value)) {
      throw new Error('Text must be plain ASCII without quotes or backslashes');
    }
    return `"${value}"`;
  }
  if (typeof value === 'number') {
    if (!Number.isFinite(value)) throw new Error(`Invalid number for ${key}`);
    const isInt = /^-?\d+$/.test(previousRaw);
    if (isInt) {
      if (!Number.isInteger(value)) throw new Error(`${key} needs a whole number`);
      return String(value);
    }
    const single = Math.fround(value); // the One stores single precision
    return Number.isInteger(single) ? single.toFixed(1) : String(single);
  }
  return String(value);
}

// Differences by value; the `#raw` marker alone does not count as a change.
export function diffPresets(a, b) {
  const keys = new Set([...a.index.keys(), ...b.index.keys()]);
  const changes = [];
  for (const key of keys) {
    const left = a.raw(key)?.replace(RAW_SUFFIX, '');
    const right = b.raw(key)?.replace(RAW_SUFFIX, '');
    if (left !== right) changes.push({ key, a: left ?? null, b: right ?? null });
  }
  return changes;
}

// Text covering only what affects the sound, for spotting renamed duplicates.
export function soundText(preset) {
  return preset.lines
    .filter(({ key }) => !key.startsWith('/meta/') && !key.startsWith('/p/panel_focus/'))
    .map(({ key, raw }) => `${key} ${raw.replace(RAW_SUFFIX, '')}`)
    .sort()
    .join('\n');
}

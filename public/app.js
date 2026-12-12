const $ = (id) => document.getElementById(id);
let presets = [];
let currentId = null;
const selected = new Set();

// Text always goes through textContent: preset names come from files.
function el(tag, props = {}, ...children) {
  const node = Object.assign(document.createElement(tag), props);
  node.append(...children.filter((child) => child != null));
  return node;
}

// replaceChildren would print null as text.
function showDetail(...nodes) { $('detail').replaceChildren(...nodes.filter(Boolean)); }

async function api(url, body) {
  const response = await fetch(url, body && {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body),
  });
  const data = await response.json();
  if (!response.ok) throw new Error(data.error);
  return data;
}

function status(message, isError = false) {
  $('status').textContent = message;
  $('status').className = isError ? 'error' : 'muted';
}
const guard = (fn) => async (...args) => {
  try { await fn(...args); } catch (error) { status(error.message, true); }
};

async function refresh() {
  presets = (await api('/api/presets')).sort((a, b) => a.name.localeCompare(b.name));
  for (const field of ['category', 'mood']) {
    const chosen = $(field).value;
    const values = [...new Set(presets.map((p) => p[field]).filter(Boolean))].sort();
    $(field).replaceChildren(
      new Option(field === 'category' ? 'All categories' : 'All moods', ''),
      ...values.map((value) => new Option(value, value)),
    );
    if (values.includes(chosen)) $(field).value = chosen;
  }
  render();
}

const activeSynths = (preset) => preset.synths.filter((s) => s.enabled).map((s) => s.name || `Synth ${s.number}`);

function visible() {
  const words = $('search').value.toLowerCase().split(/\s+/).filter(Boolean);
  const counts = new Map();
  for (const { sound } of presets) counts.set(sound, (counts.get(sound) ?? 0) + 1);
  return presets.filter((p) => {
    const text = [p.name, p.category, p.mood, p.group, p.comment, p.notes, ...p.tags, ...activeSynths(p)].join(' ').toLowerCase();
    return words.every((word) => text.includes(word))
      && (!$('category').value || p.category === $('category').value)
      && (!$('mood').value || p.mood === $('mood').value)
      && (!$('favorites').checked || p.favorite)
      && (!$('duplicates').checked || counts.get(p.sound) > 1);
  });
}

function render() {
  const shown = visible();
  if ($('duplicates').checked) shown.sort((a, b) => a.sound.localeCompare(b.sound));
  $('rows').replaceChildren(...shown.map((p) => {
    const box = el('input', { type: 'checkbox', checked: selected.has(p.id), ariaLabel: `Select ${p.name}` });
    box.onchange = () => { box.checked ? selected.add(p.id) : selected.delete(p.id); updateButtons(); };
    return el('tr', { className: p.id === currentId ? 'current' : '' },
      el('td', {}, box),
      el('td', {}, el('button', { className: 'open', textContent: `${p.favorite ? '★ ' : ''}${p.name || '(unnamed)'}`, onclick: guard(() => open(p.id)) })),
      el('td', { textContent: p.category }), el('td', { textContent: p.mood }),
      el('td', { textContent: activeSynths(p).join(', ') }), el('td', { textContent: p.tags.join(', ') }));
  }));
  $('empty').hidden = shown.length > 0;
  $('empty').textContent = presets.length ? 'No presets match.' : 'Your library is empty. Enter the folder holding your Moog One export above, then choose Import from folder.';
  updateButtons();
}

function updateButtons() {
  $('export').disabled = selected.size === 0;
  $('export').textContent = selected.size ? `Export ${selected.size} selected` : 'Export selected';
  $('compare').disabled = selected.size !== 2;
}

// Cutoffs are stored as MIDI note numbers (135.08 is 20 kHz).
const hz = (note) => 440 * 2 ** ((note - 69) / 12);
const WAVES = { v: 'Triangle', F: 'Saw' };
function format(value, unit) {
  if (unit === 'wave') return WAVES[value] ?? String(value);
  if (typeof value === 'boolean') return value ? 'On' : 'Off';
  if (typeof value !== 'number') return String(value ?? 'Not present');
  if (unit === 'pitch') return `${Math.round(hz(value)).toLocaleString()} Hz`;
  if (unit === 'hz') return `${value.toFixed(2)} Hz`;
  return Number.isInteger(value) ? String(value) : value.toFixed(3);
}

function field(label, control) { return el('label', { className: 'field' }, label, control); }

async function open(id) {
  const { entry, synths, duplicates } = await api(`/api/presets/${id}`);
  currentId = id;
  const tags = el('input', { value: entry.tags.join(', ') });
  const notes = el('textarea', { value: entry.notes, rows: 3 });
  const annotate = guard(async (change) => {
    await api(`/api/presets/${id}/annotate`, change);
    await refresh();
    status('Saved');
  });
  showDetail(
    el('h2', { textContent: entry.name || '(unnamed)' }),
    el('div', { className: 'muted', textContent: [entry.category, entry.mood, entry.group, entry.source].filter(Boolean).join(' · ') }),
    entry.comment ? el('p', { textContent: entry.comment }) : null,
    duplicates.length ? el('p', { textContent: `Same sound as: ${duplicates.map((d) => d.name).join(', ')}` }) : null,
    el('div', { className: 'actions' },
      el('button', { textContent: entry.favorite ? 'Remove favorite' : 'Add favorite', onclick: async () => { await annotate({ favorite: !entry.favorite }); await guard(open)(id); } }),
      el('button', { textContent: 'Edit a copy', onclick: () => edit(entry, synths) })),
    field('Tags, separated by commas', tags), field('Notes', notes),
    el('button', { textContent: 'Save tags and notes', onclick: () => annotate({ tags: tags.value.split(','), notes: notes.value }) }),
    ...synths.filter((s) => s.enabled).flatMap((s) => paramTables(s, (p) => format(p.value, p.unit))),
  );
  render();
}

function paramTables(synth, cell) {
  const nodes = [el('h2', { textContent: `Synth ${synth.number}: ${synth.name}`, style: 'margin-top:20px' })];
  for (const section of new Set(synth.params.map((p) => p.section))) {
    nodes.push(el('h3', { textContent: section }), el('table', {}, el('tbody', {},
      ...synth.params.filter((p) => p.section === section).map((p) =>
        el('tr', {}, el('td', { textContent: p.label }), el('td', {}, cell(p)))))));
  }
  return nodes;
}

function edit(entry, synths) {
  const meta = Object.fromEntries(['name', 'category', 'mood', 'group', 'comment']
    .map((name) => [name, el('input', { value: name === 'name' ? `${entry.name} COPY` : entry[name] })]));
  const inputs = [];
  const editable = synths.filter((s) => s.enabled).map((s) => ({ ...s, params: s.params.filter((p) => p.range) }));
  const tables = editable.flatMap((s) => paramTables(s, (p) => {
    const show = (value) => (p.unit === 'pitch' ? hz(value) : value);
    const digits = p.unit === 'pitch' ? 1 : 4;
    const input = el('input', { type: 'number', step: 'any', value: show(p.value).toFixed(digits), ariaLabel: `Synth ${s.number} ${p.label}` });
    inputs.push({ p, input, initial: input.value });
    return el('span', {}, input, p.unit === 'pitch' ? ' Hz' : '');
  }));
  const save = guard(async () => {
    const params = {};
    // Only touched controls are sent, so rounding never alters the rest.
    for (const { p, input, initial } of inputs) {
      if (input.value === initial) continue;
      if (input.value === '') throw new Error(`Enter a value for ${p.label}`);
      const number = Number(input.value);
      if (p.unit === 'pitch' && number <= 0) throw new Error(`${p.label} must be above 0 Hz`);
      params[p.key] = p.unit === 'pitch' ? 69 + 12 * Math.log2(number / 440) : number;
    }
    const changed = Object.fromEntries(Object.entries(meta)
      .filter(([name, input]) => input.value !== entry[name]).map(([name, input]) => [name, input.value]));
    const copy = await api(`/api/presets/${entry.id}/copy`, { meta: changed, params });
    await refresh();
    await open(copy.id);
    status(`Saved ${copy.name} as a new preset`);
  });
  showDetail(
    el('h2', { textContent: `Copy of ${entry.name}` }),
    el('p', { className: 'muted', textContent: 'The original stays unchanged.' }),
    ...Object.entries(meta).map(([name, input]) => field(name[0].toUpperCase() + name.slice(1), input)),
    ...tables,
    el('div', { className: 'actions' },
      el('button', { textContent: 'Save copy', onclick: save }),
      el('button', { textContent: 'Cancel', onclick: guard(() => open(entry.id)) })),
  );
  $('detail').scrollTop = 0;
}

const parse = (raw) => { try { return JSON.parse(raw); } catch { return raw; } };
$('compare').onclick = guard(async () => {
  const [a, b] = [...selected].map((id) => presets.find((p) => p.id === id));
  const changes = await api(`/api/diff/${a.id}/${b.id}`);
  const known = changes.filter((c) => c.known);
  const other = changes.filter((c) => !c.known);
  const table = (rows, label, cell) => el('table', {}, el('thead', {}, el('tr', {},
    ...['Parameter', a.name, b.name].map((text) => el('th', { textContent: text })))), el('tbody', {},
    ...rows.map((c) => el('tr', {}, el('td', { textContent: label(c) }), el('td', { textContent: cell(c, c.a) }), el('td', { textContent: cell(c, c.b) })))));
  showDetail(
    el('h2', { textContent: `${changes.length} differences` }),
    known.length ? table(known, (c) => `Synth ${c.known.synth} ${c.known.section}: ${c.known.label}`, (c, raw) => format(parse(raw), c.known.unit)) : null,
    other.length ? el('details', {}, el('summary', { textContent: `Other changes (${other.length})` }), table(other, (c) => c.key, (_, raw) => raw ?? 'Not present')) : null,
  );
});

$('transfer').onsubmit = guard(async (event) => {
  event.preventDefault();
  const path = $('path').value;
  if (event.submitter?.value === 'export') {
    const { written } = await api('/api/export', { path, ids: [...selected] });
    status(`Exported ${written.length} to ${path}`);
    return;
  }
  status('Importing…');
  const r = await api('/api/import', { path });
  await refresh();
  const failed = r.failed.length ? ` ${r.failed.length} could not be read, starting with ${r.failed[0].file}: ${r.failed[0].error}` : '';
  status(r.found ? `Added ${r.added}, already had ${r.alreadyInLibrary}.${failed}` : 'No .m1p files in that folder', Boolean(failed) || !r.found);
});

for (const id of ['search', 'category', 'mood', 'favorites', 'duplicates']) $(id).oninput = render;
guard(async () => {
  await refresh();
  $('volumes').replaceChildren(...(await api('/api/volumes')).map((value) => el('option', { value })));
})();

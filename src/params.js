// Friendly names for known parameters. Paths are relative to /p/part/t/<synth>/p/.
//
// `edit` gives the allowed range. Only parameters stored in a single place are
// editable: envelopes and LFO rates also have a `knobs/` copy, and how the One
// reconciles the two has not been tested on hardware.
const level = [0, 1];
const PARAMS = [
  ['Oscillators', 'Osc 1 octave', 'o1/oct'],
  ['Oscillators', 'Osc 1 wave', 'o1/m', null, 'wave'],
  ['Oscillators', 'Osc 1 wave angle', 'o1/d'],
  ['Oscillators', 'Osc 2 octave', 'o2/oct'],
  ['Oscillators', 'Osc 2 wave', 'o2/m', null, 'wave'],
  ['Oscillators', 'Osc 2 wave angle', 'o2/d'],
  ['Oscillators', 'Osc 3 octave', 'o3/oct'],
  ['Oscillators', 'Osc 3 wave', 'o3/m', null, 'wave'],
  ['Oscillators', 'Osc 3 wave angle', 'o3/d'],
  ['Oscillators', 'FM amount', 'fm/amt'],
  ['Mixer', 'Osc 1 level', 'mix/o1/g', level],
  ['Mixer', 'Osc 2 level', 'mix/o2/g', level],
  ['Mixer', 'Osc 3 level', 'mix/o3/g', level],
  ['Mixer', 'Ring mod level', 'mix/rm/g', level],
  ['Mixer', 'Noise level', 'mix/n/g', level],
  ['Filters', 'SVF cutoff', 'fa/p', [15, 135], 'pitch'],
  ['Filters', 'SVF resonance', 'fa/r', level],
  ['Filters', 'Ladder cutoff', 'fb/p', [15, 135], 'pitch'],
  ['Filters', 'Ladder resonance', 'fb/r', level],
  ['Filters', 'Ladder highpass', 'fb/hp'],
  ['Filter envelope', 'Attack', 'e1/knobs/a'],
  ['Filter envelope', 'Decay', 'e1/knobs/d'],
  ['Filter envelope', 'Sustain', 'e1/s'],
  ['Filter envelope', 'Release', 'e1/knobs/r'],
  ['Amp envelope', 'Attack', 'e2/knobs/a'],
  ['Amp envelope', 'Decay', 'e2/knobs/d'],
  ['Amp envelope', 'Sustain', 'e2/s'],
  ['Amp envelope', 'Release', 'e2/knobs/r'],
  ['Mod envelope', 'Attack', 'e3/knobs/a'],
  ['Mod envelope', 'Decay', 'e3/knobs/d'],
  ['Mod envelope', 'Sustain', 'e3/s'],
  ['Mod envelope', 'Release', 'e3/knobs/r'],
  ['LFOs', 'LFO 1 wave', 'l1/w'],
  ['LFOs', 'LFO 1 rate', 'l1/f', null, 'hz'],
  ['LFOs', 'LFO 2 wave', 'l2/w'],
  ['LFOs', 'LFO 2 rate', 'l2/f', null, 'hz'],
  ['LFOs', 'LFO 3 wave', 'l3/w'],
  ['LFOs', 'LFO 3 rate', 'l3/f', null, 'hz'],
  ['LFOs', 'LFO 4 wave', 'l4/w'],
  ['LFOs', 'LFO 4 rate', 'l4/f', null, 'hz'],
  ['Output', 'Level', 'g', level],
  ['Output', 'Pan', 'pan', level],
  ['Output', 'Effect', 'fx/ins/name'],
  ['Output', 'Effect on', 'fx/ins/en'],
  ['Output', 'Arpeggiator on', 'arp/p/on'],
].map(([section, label, path, range, unit]) => ({ section, label, path, range: range ?? null, unit: unit ?? null }));

const BY_PATH = new Map(PARAMS.map((p) => [p.path, p]));
const SYNTH_KEY = /^\/p\/part\/t\/([123])\/p\/(.+)$/;

export function describeKey(key) {
  const match = SYNTH_KEY.exec(key);
  const param = match && BY_PATH.get(match[2]);
  return param ? { synth: Number(match[1]), ...param } : null;
}

export function synthParams(preset, synth) {
  return PARAMS
    .map((param) => ({ ...param, key: `/p/part/t/${synth}/p/${param.path}` }))
    .filter(({ key }) => preset.has(key))
    .map((param) => ({ ...param, value: preset.get(param.key) }));
}

# `.m1p` format notes

Worked out from two public sample presets, both `/p/version 14`. Items marked *inferred* have not been confirmed on hardware.

- ASCII text with LF line endings, one `key value` pair per line, about 3,200 lines
- No checksum seen
- Values are JSON-like: `true`, `0`, `0.5`, `"text"`, `[3, 1]`, `null`
- Some numbers end in ` #raw`; meaning unknown
- Decimals are single precision, written with up to 16 significant digits

| Path | Meaning |
| --- | --- |
| `/meta/*` | Name, category, mood, group, comment, synth names |
| `/p/version` | Format version |
| `/p/part/t/1..3/` | The three synths; `en` is on or off |
| `/p/part/las-fx/1..2/` | Master effects (*inferred*) |

Within a synth, under `p/`:

| Path | Meaning |
| --- | --- |
| `o1`..`o3` | Oscillators; `m` is wave (`v` triangle, `F` saw) |
| `mix/*/g` | Mixer levels; `fa` and `fb` route to each filter |
| `fa`, `fb` | State variable filter, ladder filter |
| `fa/p`, `fb/p` | Cutoff as a MIDI note number; the maximum seen, 135.076, is 20 kHz (*inferred*) |
| `e1`, `e2`, `e3` | Filter, amp and mod envelopes (*inferred* from defaults and NRPN order) |
| `l1`..`l4` | LFOs; `f` is rate in Hz (*inferred*) |
| `modmatrix/entry/*` | Mod matrix rows |
| `*/knobs/*` | Knob position from 0 to 1, stored next to the resulting value |

Sources: [Moog One manual](https://cdn.inmusicbrands.com/Moog/MoogOne/Moog_One_Manual_8_2_19.pdf) (NRPN table from page 149) and [mlazarev/MoogOne](https://github.com/mlazarev/MoogOne), whose sample presets and parameter names were a reference. No code or presets from it are included here.

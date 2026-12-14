# Moog One file formats

## `.m1u` User Space

An SQLite 3 database. Seen from UI version 2.0.8.

| Table | Contents |
| --- | --- |
| `presets` | Name, comment, synth names and `data`, which is the `/p/...` part of an `.m1p` file, byte for byte |
| `tags`, `preset_tags` | Type (`SINGLE`, `MULTI`, `LAYER`, `SPLIT`), category, mood and group |
| `sets` | Performance Set slots: set, bank 1-8 (A-H), preset 1-8, and the preset's id |
| `set_descriptions` | Performance Set number, order, name and notes |
| `effects_presets`, `mod_matrix_presets`, `sequence_presets`, `midi_map_presets` | Named presets of each kind |
| `snapshots` | Automatic saves of edits in progress |
| `global` | One `settings` row in the same key/value text form |

An `.m1p` file is nine `/meta/...` lines followed by `data`. Rebuilding them this way matched 100 of 100 files exported by the One itself.

## `.m1f` Performance Set

One Performance Set, as the One exports it. Read from two files exported by firmware 1.8.2; the layout below matches them byte for byte once rewritten as JSON.

```
[ [setNumber, order, "Apr 19 2008 21:45", name, notes, [[setNumber, bank 1-8, preset 1-8, presetId], ...]],
  [[presetId, "<the .m1p text>"], ...],
  1 ]
```

- Pretty-printed JSON, two-space indent, CRLF line ends, no newline at the end
- A preset used in two slots is stored once; one file had 64 slots and 62 presets
- **Importing one on the One always adds every preset as a new one**, with ids after the highest in use, even when the file's `presetId` and the preset's data match one already there. Names must be unique (`presets` has `UNIQUE (name)`), so the One adds " COPY 1" to each. A 64-slot set added 64 copies. Importing a `.m1f` also names the set after the file, not the name inside it
- So OneLib does not write these. To add sets without copies, write a User Space (below)

## Adding sets to a `.m1u`

A set is rows in two tables, so a User Space with more sets needs no new presets:

- `set_descriptions (setNumber, ordinal, timestamp, name, comment)`, with an ISO time such as `2008-04-19T21:45:01.368Z`
- `sets (setNumber, bankNumber, presetNumber, presetId)`, with `presetId` pointing at `presets.id`

A preset the One doesn't have is a row in `presets` (`timestamp`, `name` which must be unique, `comment`, the three synth names, and `data`, which is the .m1p text from its first `/p/` line on) plus one `preset_tags` row for each of its type, category, mood and group, adding to `tags` (type, name) if the label is new.

The database is in plain journal mode. Importing a User Space on the One replaces everything on it.

## `.m1p` preset

Worked out from 395 presets in one User Space (`/p/version` 6, 9, 10 and 14) and two public samples. Items marked *inferred* have not been confirmed on hardware.

- ASCII text with LF line endings, one `key value` pair per line, 3,000 to 13,000 lines
- No checksum seen
- Values are JSON-like: `true`, `0`, `0.5`, `"text"`, `[3, 1]`, `null`
- Some numbers end in ` #raw`; meaning unknown
- Decimals are single precision, written with 20 decimals by firmware 2 and up to 16 significant digits before that

| Path | Meaning |
| --- | --- |
| `/meta/*` | Type, name, category, mood, group, comment, synth names |
| `/p/version` | Format version |
| `/p/part/t/1..3/` | The three synths; `in/local/on` is on or off. `en` is not: it is false for many synths that play |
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

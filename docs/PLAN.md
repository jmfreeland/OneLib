# Plan

## Goal

A dependable librarian for the Moog One first, then as much live editing as its MIDI support allows.

## Constraints

- Presets move by USB stick. No documented way to request or send a preset over MIDI has been found.
- The 2019 manual lists NRPNs for most front panel controls on each synth. Effects, the mod matrix, the arpeggiator and the sequencer are not listed.
- The One therefore cannot be kept fully in sync with the screen. The file is the source of truth.

Built as a native JUCE app, like LARP 300. The window is a plain component, so a plugin version stays possible if the live editor makes one useful.

## Phase 1: Librarian (built, needs hardware test)

- [x] Lossless `.m1p` reading and writing
- [x] Import a folder, skipping exact copies
- [x] Search, category and mood filters, favorites, tags, notes
- [x] Find presets that sound the same under different names
- [x] Compare two presets
- [x] Edit a copy: name, category, mood, group, comment, mixer, filters, level, pan
- [x] Export to a folder
- [x] Standalone macOS app
- [x] Import a whole User Space (`.m1u`), tested with a real export of 395 presets
- [x] Show Performance Sets as a grid of banks and slots
- [x] Call up Performance Set slots over MIDI, confirmed on a Moog One
- [ ] **Hardware test** (below)

### Hardware test

Everything after this depends on the result.

1. Export All Data (User Space) from the One.
2. Import it into OneLib.
3. Choose a simple bright preset that uses the ladder filter, then Edit a copy. Name it `ONELIB TEST` and set the ladder cutoff to about 300 Hz.
4. Export it to the top folder of the stick, where the One puts its own presets.
5. Import it on the One and compare it with the original.

Pass: it loads, shows the new name and sounds darker. Then export it again from the One and compare that file with ours, to see what the One rewrites.

## Phase 2: Better librarian

- Presets grouped into sets for export
- Swap or copy a synth layer between presets
- Batch tagging and renaming
- [x] Plan new Performance Sets by type of sound, and rearrange them
- [x] Write the planned sets into a copy of a User Space (`.m1f` files don't work: the One imports every preset in them as a copy). Loaded on a Moog One (firmware 1.8.2) with the new sets and added presets, and it worked
- Browse the effects presets stored in a User Space

## Phase 3: Live editor

- Send NRPNs over MIDI
- Map file values to NRPN values by moving one control at a time and comparing exports
- Follow knob movements, with the One's MIDI Control Output set to NRPN

## Phase 4: Extras

- Variations and blends of presets
- Offline editing of effects and the mod matrix

## Open questions

- Does the One accept edited files, and does it check anything we can't see?
- What has changed in the NRPN list since the 2019 manual?
- Which value wins when a parameter and its `knobs/` copy disagree?
- How are accented characters stored in names?
- ~~Does Bank Select change the Performance Set?~~ Yes, on firmware 1.8.2: Bank Select MSB 0, LSB set number minus 1, then Program Change 0 (reported working by the owner; the Select set button sends this)
- Are changes made by NRPN kept when a preset is saved on the One? One forum post says most are not, in some firmware

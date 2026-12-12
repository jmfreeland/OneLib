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
- [ ] **Hardware test** (below)
- [ ] Import a full real export and fix whatever it turns up

### Hardware test

Everything after this depends on the result.

1. Export all presets and one complete User Space from the One. Note the firmware version.
2. Import the presets into OneLib.
3. Choose a simple bright preset that uses the ladder filter, then Edit a copy. Name it `ONELIB TEST` and set the ladder cutoff to about 300 Hz.
4. Export it to the stick, in the same folder the One used for its own presets.
5. Import it on the One and compare it with the original.

Pass: it loads, shows the new name and sounds darker. Then export it again from the One and compare that file with ours, to see what the One rewrites.

## Phase 2: Better librarian

- Presets grouped into sets for export
- Swap or copy a synth layer between presets
- Batch tagging and renaming
- Performance Sets, sequences and User Spaces, once sample files are available

## Phase 3: Live editor

- Send NRPNs over MIDI
- Map file values to NRPN values by moving one control at a time and comparing exports
- Follow knob movements, with the One's MIDI Control Output set to NRPN
- Audition presets by Program and Bank change, which the manual mentions for Performance Sets

## Phase 4: Extras

- Variations and blends of presets
- Offline editing of effects and the mod matrix

## Open questions

- Does the One accept edited files, and does it check anything we can't see?
- What has changed in the format and NRPN list since the files and manual we have?
- Which value wins when a parameter and its `knobs/` copy disagree?
- How are quotes and accented characters stored in names?
- What folder layout does the USB stick need for import?

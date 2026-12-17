# OneLib

A macOS librarian for the Moog One, with a live editor planned.

The Moog One exchanges data by USB stick. OneLib reads its exports, either a whole User Space (`.m1u`) or single presets (`.m1p`), so you can search, tag and compare presets, see your Performance Sets, and edit copies to export back to a stick.

**Status:** early. Reading, editing and exporting files works. A User Space with new Performance Sets and added presets, written by OneLib, has been loaded on a Moog One (firmware 1.8.2) successfully. Loading an edited single preset back has **not been tested yet**. Calling up presets over MIDI works on a real One.

## Build

Needs Xcode and CMake.

    git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git external/JUCE
    cmake -B build -G Xcode
    cmake --build build --config Release --target OneLib

The app is in `build/OneLib_artefacts/Release/`. `tools/package.sh` builds it, runs the tests and makes a release zip in `dist/`.

## Use

1. Put a USB stick in the One's USB Type A port. On the One, go to Settings, Library, Export, All Data (User Space). This one file holds every preset and the Performance Sets. Format the stick as FAT32: exporting presets one by one to a FAT16 stick can stop early when its top folder runs out of entries.
2. Move the stick to your Mac and drop the file on the OneLib window, or choose Import. Importing the same files again is safe; exact copies are skipped.
3. With nothing selected, the right-hand panel summarizes the library, or with the buttons under the count, only the User Space you last imported (leaving out presets you added on their own, such as preset packs): presets by type and category, how much of the One's Performance Sets are filled, and your favorites. Use the menu above the list to switch between all presets and the banks and slots of a Performance Set. Importing a newer User Space replaces the sets shown.
4. Select one preset to see its settings, or two to compare them.
5. Edit a copy changes labels, mixer levels, filter cutoff and resonance, level and pan.
6. Select presets and choose Export to write them to a folder or stick.

### Audition presets over MIDI

1. Connect the One by USB or a MIDI interface, and choose that port above the list. A port named Moog One is chosen by itself.
2. Match the channel to MIDI In Channel in the One's settings.
3. Load the same Performance Set on the One, then click a slot, or use the arrow keys to step through them. Filters apply, so you can step through only the basses.
4. Press F to add or remove a favorite, and Space to call up the preset again. Press D to flag a preset with a thumbs-down, to remind you to take it out of a Performance Set. The flag shows in the list and on the set's grid, and sorts to the top when you click its column. Nothing is removed for you.

The One is sent a Program Change from 0 to 63 for slots A1 to H8 of the set it has loaded. Presets that aren't in that set can't be called up this way. While viewing a set, Select set sends Bank Select (MSB 0, LSB set number minus 1) and Program Change 1 to make the One load that Performance Set. This works on a Moog One with firmware 1.8.2. Edits you haven't saved on the One are lost when the preset changes.

### Plan new Performance Sets

Choose Make new sets by sound in the menu above the list. OneLib sorts the library into sets such as Pads, Basses and Leads, using the One's categories and, where those don't say, the preset's name. Similar moods sit next to each other. The last set follows your favorites. To put them on the One, choose Write the new sets into a User Space in the same menu. OneLib starts from the User Space you imported (it remembers where it came from; Write them using a different User Space picks another) and asks you to name the new file, suggesting "... NEW SETS.m1u" beside it. The copy has the new sets added as the next Performance Sets, and any presets in them that the One doesn't have yet (such as preset packs) are added too, with their type, category, mood and group. The original is never changed. Before it keeps the file OneLib checks that every original preset is unchanged, that no two presets share a name, that each slot points at a real preset, that the set and slot counts are right, that SQLite's own integrity check passes and that OneLib can read the file back; if any check fails, no file is kept. A User Space has no name inside it, only its file name. To rename a new set, open it and choose Rename the open new set in the same menu. Importing the file on the One replaces everything there, so export a backup first. Loading one like this has worked on a Moog One running firmware 1.8.2. The first restart after loading a large one may be slow (one load, with 222 added presets and 15 new sets, appeared to hang on the One logo with the three bars full until power cycled; the next start was fine), so give it a good while before you power cycle. Take the USB stick out of the One before restarting: a stick left in the port has been reported to stop a One booting, and it may have been the cause here. Once a new set has been written, OneLib remembers its number on the One and picking its presets sends Program Changes for it, with the new set loaded on the One. If you wrote the file with an older OneLib, import the written file back into OneLib and it works out which new sets are on the One. Changing a new set afterwards means it no longer matches what was written.

Drag a preset to another slot to swap them, or right-click it to move it to another set. The menu also offers to add presets that aren't in a new set yet, such as a pack you just imported.

These sets exist only in OneLib. Writing them for the One is not built yet.

### Add preset packs

Drop the pack's folder on the window (unzip it first). The new presets are selected when it finishes, so Export writes just those to a stick for the One.

Shortcuts: Cmd+F search, Cmd+I import, Cmd+E edit a copy, Cmd+S save the copy.

## How your presets are protected

- Imported presets are never modified. An edit is always saved as a new preset.
- Exporting never overwrites a file. If the name is taken, a number is added.
- Removing a preset moves its file to the Trash.
- The library is in `~/Library/Application Support/OneLib/`. Include it in your backups. Set `ONELIB_LIBRARY_ROOT` to use a different folder.

## Tests

    cmake --build build --config Release --target OneLibTests OneLibSnapshot
    ctest --test-dir build -C Release
    build/OneLibTests_artefacts/Release/OneLibTests path/to/*.m1p      # also check real presets
    build/OneLibSnapshot_artefacts/Release/OneLibSnapshot out.png <library folder> [--edit] [--set | --plan] [preset] [preset]

See [docs/PLAN.md](docs/PLAN.md) for the roadmap and [docs/FORMAT.md](docs/FORMAT.md) for the file format.

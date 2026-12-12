# OneLib

A macOS librarian for the Moog One, with a live editor planned.

The Moog One exchanges data by USB stick. OneLib reads its exports, either a whole User Space (`.m1u`) or single presets (`.m1p`), so you can search, tag and compare presets, see your Performance Sets, and edit copies to export back to a stick.

**Status:** early. Reading, editing and exporting files works. Loading an edited file back into a Moog One has **not been tested yet**.

## Build

Needs Xcode and CMake.

    git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git external/JUCE
    cmake -B build -G Xcode
    cmake --build build --config Release --target OneLib

The app is in `build/OneLib_artefacts/Release/`. `tools/package.sh` builds it, runs the tests and makes a release zip in `dist/`.

## Use

1. Put a USB stick in the One's USB Type A port. On the One, go to Settings, Library, Export, All Data (User Space). This one file holds every preset and the Performance Sets. Format the stick as FAT32: exporting presets one by one to a FAT16 stick can stop early when its top folder runs out of entries.
2. Move the stick to your Mac and drop the file on the OneLib window, or choose Import. Importing the same files again is safe; exact copies are skipped.
3. Use the menu above the list to switch between all presets and the banks and slots of a Performance Set. Importing a newer User Space replaces the sets shown.
4. Select one preset to see its settings, or two to compare them.
5. Edit a copy changes labels, mixer levels, filter cutoff and resonance, level and pan.
6. Select presets and choose Export to write them to a folder or stick.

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
    build/OneLibSnapshot_artefacts/Release/OneLibSnapshot out.png <library folder> [--edit] [--set] [preset] [preset]

See [docs/PLAN.md](docs/PLAN.md) for the roadmap and [docs/FORMAT.md](docs/FORMAT.md) for the file format.

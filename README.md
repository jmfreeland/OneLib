# OneLib

A librarian for the Moog One, with a live editor planned. It runs locally in your browser.

Moog One presets move by USB stick: the One exports each preset as an `.m1p` file, and OneLib imports those files so you can search, tag, compare and edit copies of them.

**Status:** early. Reading, editing and exporting files works. Loading an edited file back into a Moog One has **not been tested yet**.

## Run it

Needs Node 22 or newer. There is nothing to install.

    npm start

Then open http://localhost:4747.

## Get presets in

1. Put a USB stick in the One's USB Type A port.
2. On the One, go to Settings, Library, Export, Presets. Choose Select All, then Export.
3. Move the stick to your Mac, enter its folder in OneLib (such as `/Volumes/MOOG`) and choose Import from folder.

Importing the same files again is safe; exact copies are skipped.

## How your presets are protected

- Imported presets are never modified. An edit is always saved as a new preset.
- Exporting never overwrites a file. If the name is taken, a number is added.
- Presets live in `library/`, which git ignores, so they are not uploaded to GitHub. Back that folder up yourself, or set `ONELIB_LIBRARY` to keep it elsewhere.

## Tests

    npm test

See [docs/PLAN.md](docs/PLAN.md) for the roadmap and [docs/FORMAT.md](docs/FORMAT.md) for the file format.

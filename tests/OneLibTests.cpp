// Offline tests. Uses a made-up preset in the One's format, so no real preset has to be committed.
// Optionally pass real .m1p files to check that each one survives a round trip byte for byte.
#include "../Source/Library.h"
#include "../Source/SetPlan.h"
#include <iostream>
#include <sqlite3.h>

static int checks = 0, failures = 0;
#define CHECK(x) do { ++checks; if (! (x)) { ++failures; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (false)
#define CHECK_THROWS(x) do { bool threw = false; try { x; } catch (const m1p::Error&) { threw = true; } ++checks; \
    if (! threw) { ++failures; std::cout << "FAIL line " << __LINE__ << ": no error from " #x "\n"; } } while (false)

static const std::string cutoff = "/p/part/t/1/p/fb/p";

static std::string sample (const std::string& name, const std::string& cut = "135.0760040283203")
{
    return "/meta/name \"" + name + "\"\n/meta/comment \"\"\n/meta/category \"BASS\"\n/meta/mood \"\"\n/meta/group \"\"\n"
           "/meta/synth1name \"INIT\"\n/meta/synth2name \"INIT\"\n/meta/synth3name \"INIT\"\n/p/version 14\n"
           "/p/part/t/1/en false\n/p/part/t/1/in/local/on true\n/p/part/t/1/a/chord/ofs null\n/p/part/t/1/p/fm/route [3, 1]\n"
           + cutoff + " " + cut + "\n/p/part/t/1/p/o1/oct 0\n/p/part/t/1/p/o1/fo 0.0 #raw\n/p/part/t/2/en true\n/p/part/t/2/in/local/on false\n/p/part/t/3/en true\n";
}

static juce::File junkFile (const juce::File& dir) { auto f = dir.getChildFile ("junk-copy.m1u"); f.replaceWithText ("not a database"); return f; }

static std::string replaced (std::string s, const std::string& a, const std::string& b) { return s.replace (s.find (a), a.size(), b); }

int main (int argc, char** argv)
{
    using m1p::Preset;

    // Format
    CHECK (Preset::parse (sample ("A")).serialize() == sample ("A"));
    auto p = Preset::parse (sample ("A"));
    p.setNumber (cutoff, 60);
    CHECK (p.serialize() == sample ("A", "60.0"));
    CHECK_THROWS (p.setNumber ("/p/part/t/1/p/o1/oct", 0.5));
    CHECK_THROWS (p.setNumber ("/p/nope", 1));
    CHECK_THROWS (p.setNumber ("/meta/name", 1));
    CHECK_THROWS (p.setText ("/meta/name", "SAY \"HI\""));
    for (const auto& bad : { std::string(), std::string ("hello\n"), sample ("A").substr (0, 60), std::string ("/meta/name \"A\"\n"),
                             sample ("A") + "/p/version 14\n" })
        CHECK_THROWS (Preset::parse (bad));
    CHECK (Preset::diff (Preset::parse (sample ("A")), Preset::parse (replaced (sample ("A"), " #raw", ""))).empty());
    CHECK (Preset::diff (Preset::parse (sample ("A")), Preset::parse (sample ("B", "60.0"))).size() == 2);

    // Numbers are written the way the One writes them
    for (const char* n : { "0.0", "1.0", "-2.0", "120.0", "135.0760040283203", "0.5000076293945312", "0.00001012802113109501",
                           "2.861022885269904e-8", "-1.144409154107962e-7", "0.009999999776482582" })
        CHECK (m1p::formatNumber (std::strtod (n, nullptr)) == n);

    // Display
    CHECK (m1p::display (std::string ("135.0760040283203"), m1p::Unit::pitch) == "20000 Hz");
    CHECK (m1p::display (std::string ("\"F\""), m1p::Unit::wave) == "Saw");
    CHECK (std::abs (m1p::hzToPitch (m1p::pitchToHz (74.17)) - 74.17) < 1e-9);

    // Newer firmware writes 20 decimals; edits follow suit
    auto v2 = Preset::parse (sample ("A", "86.47837066650390625000"));
    v2.setNumber (cutoff, 60);
    CHECK (v2.raw (cutoff) == "60.00000000000000000000");

    // Library
    const auto temp = juce::File::createTempFile ("onelib");
    const auto source = temp.getChildFile ("stick"), root = temp.getChildFile ("lib"), out = temp.getChildFile ("out");
    auto put = [] (const juce::File& f, const std::string& s) { f.create(); f.replaceWithData (s.data(), s.size()); };
    put (source.getChildFile ("Presets/a.m1p"), sample ("A"));
    put (source.getChildFile ("Presets/b.m1p"), sample ("B"));
    put (source.getChildFile ("Presets/._a.m1p"), "junk");
    put (source.getChildFile ("bad.m1p"), "junk");
    out.createDirectory();
    juce::String a, copy;
    {
        Library lib (root);
        lib.useTrash = false;
        auto import = [&] { auto r = Library::prepareImport (lib.presetsDir(), { source.getFullPathName() }, lib.ids()); lib.commit (r); return r; };
        const auto first = import();
        CHECK (first.found == 3 && first.added.size() == 2 && first.failed.size() == 1);
        const auto second = import();
        CHECK (second.added.empty() && second.alreadyHad == 2);
        for (const auto& [id, e] : lib.entries()) if (e.name == "A") a = id;
        CHECK (lib.find (a)->synths[0].enabled && ! lib.find (a)->synths[1].enabled && ! lib.find (a)->synths[2].enabled);
        CHECK (lib.duplicatesOf (*lib.find (a)) == juce::StringArray ("B"));
        lib.annotate (a, true, true, "Live, live ,,Pads", "for the encore");

        CHECK_THROWS (lib.saveCopy (a, {}, { { cutoff, 60 } }));
        CHECK_THROWS (lib.saveCopy (a, { { "name", " " } }, {}));
        CHECK_THROWS (lib.saveCopy (a, { { "name", "C" } }, { { cutoff, 500 } }));
        CHECK_THROWS (lib.saveCopy (a, { { "name", "C" } }, { { "/p/part/t/1/p/o1/oct", 1 } }));
        copy = lib.saveCopy (a, { { "name", "WHAT? 1/2" } }, { { cutoff, 60 } });
        CHECK (lib.exportTo ({ copy }, out) == juce::StringArray ("WHAT 12.m1p"));
        CHECK (lib.exportTo ({ copy }, out) == juce::StringArray ("WHAT 12 2.m1p"));
        CHECK (out.getChildFile ("WHAT 12.m1p").loadFileAsString().toStdString() == sample ("WHAT? 1/2", "60.0"));
        CHECK (lib.preset (a).serialize() == sample ("A"));
    }
    {
        Library lib (root);
        lib.useTrash = false;
        CHECK (lib.entries().size() == 3);
        CHECK (lib.find (a)->favorite && lib.find (a)->thumbsDown && lib.find (a)->tags == juce::StringArray ("live", "pads") && lib.find (a)->notes == "for the encore");
        lib.remove (copy);
        CHECK (lib.entries().size() == 2 && ! lib.presetFile (copy).exists());
    }
    root.getChildFile ("index.json").replaceWithText ("{ broken");
    {
        Library lib (root);
        CHECK (lib.entries().size() == 2 && lib.warning().isNotEmpty());
        CHECK (root.getChildFile ("index damaged.json").existsAsFile());
    }
    // User Space: a small database with the One's tables
    {
        const auto file = temp.getChildFile ("MY ONE #1 .m1u");
        const auto all = sample ("X");
        const auto data = all.substr (all.find ("/p/version"));
        sqlite3* db = nullptr;
        sqlite3_open (file.getFullPathName().toRawUTF8(), &db);
        const std::string sql =
            "CREATE TABLE presets (id INTEGER PRIMARY KEY, timestamp TEXT, name TEXT UNIQUE, comment TEXT, synth1Name TEXT, synth2Name TEXT, synth3Name TEXT, data TEXT);"
            "CREATE TABLE tags (id INTEGER PRIMARY KEY, type TEXT, name TEXT); CREATE TABLE preset_tags (presetId INTEGER, tagId INTEGER);"
            "CREATE TABLE sets (setNumber INTEGER, bankNumber INTEGER, presetNumber INTEGER, presetId INTEGER);"
            "CREATE TABLE set_descriptions (setNumber INTEGER, ordinal INTEGER, timestamp TEXT, name TEXT, comment TEXT);"
            "INSERT INTO presets VALUES (7, '2000-06-18T12:19:04.836Z', 'PAD', 'Say \"hi\"' || char(10), 'INIT', 'INIT', 'INIT', '" + data + "'), (9, '2000-06-18T12:19:04.836Z', 'BAD', '', '', '', '', 'junk');"
            "INSERT INTO tags VALUES (1, 'category', 'KEYS'), (2, 'mood', 'DARK'), (3, 'type', 'MULTI'); INSERT INTO preset_tags VALUES (7, 1), (7, 2), (7, 3);"
            "INSERT INTO set_descriptions VALUES (1, 1, '2007-11-27T19:31:34.909Z', 'LIVE', ''); INSERT INTO sets VALUES (1, 1, 1, 7), (1, 8, 8, 7), (1, 9, 1, 7), (1, 2, 1, 99);";
        CHECK (sqlite3_exec (db, sql.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK);
        sqlite3_close (db);
        const auto lib2 = temp.getChildFile ("lib2");
        {
            Library lib (lib2);
            const auto read = Library::prepareImport (lib.presetsDir(), { file.getFullPathName() }, lib.ids());
            CHECK (read.added.size() == 1 && read.failed.size() == 1 && read.sets && read.sets->size() == 1);
            lib.commit (read);
        }
        Library lib (lib2);
        CHECK (lib.entries().size() == 1 && lib.sets().size() == 1 && lib.sets()[0].slots.size() == 2);
        const auto& e = lib.entries().begin()->second;
        CHECK (e.name == "PAD" && e.category == "KEYS" && e.mood == "DARK" && e.comment == "Say \"hi\"\n");
        CHECK (lib.slotsOf (e.id) == juce::StringArray ("A1", "H8"));
        {
            const auto st = lib.stats (true);
            CHECK (st.presets == 1 && st.setsUsed == 1 && st.slotsFilled == 2 && st.inSets == 1 && st.sameSound == 0 && st.planned == 0);
            CHECK (st.types.size() == 1 && st.types[0] == std::make_pair (juce::String ("MULTI"), 1));
            CHECK (st.categories.size() == 1 && st.categories[0].first == "KEYS");
        }
        {
            // A preset added on its own is in the library but not in the User Space, so it is not counted
            const auto extra = temp.getChildFile ("extra.m1p");
            extra.replaceWithText (sample ("EXTRA"), false, false, "\n");   // the One writes LF, which JUCE would turn into CRLF
            lib.commit (Library::prepareImport (lib.presetsDir(), { extra.getFullPathName() }, lib.ids()));
            CHECK (lib.entries().size() == 2 && lib.stats (true).presets == 1 && lib.stats (true).scope == "MY ONE #1 .m1u");
            CHECK (lib.stats().presets == 2 && lib.stats().scope.isEmpty() && lib.stats().all == 2 && lib.stats().inUserSpace == 1);
            Library again (lib2);
            CHECK (again.entries().size() == 2 && again.stats (true).presets == 1 && again.stats().presets == 2 && again.stats().userSpaceFile == "MY ONE #1 .m1u");
        }
        {
            // Adding a set writes a copy and leaves the original alone
            PerformanceSet more;
            more.name = "NEW";
            more.slots[0] = { "x", "PAD" };
            more.slots[3] = { "y", "NOT THERE" };
            PerformanceSet empty;
            empty.name = "EMPTY";
            empty.slots[0] = { "z", "NOT THERE" };
            const auto before = file.loadFileAsString();
            const auto copy = temp.getChildFile ("MY ONE #1 NEW SETS.m1u");
            const auto added = addSetsToUserSpace (file, copy, { more, empty }, juce::Time::getCurrentTime());
            CHECK (added.sets == 1 && added.slots == 1 && added.missing == 2 && added.names.size() == 1);
            CHECK (file.loadFileAsString() == before);
            CHECK_THROWS (addSetsToUserSpace (file, copy, { more }, juce::Time::getCurrentTime()));      // never overwrites
            int presets = 0;
            const auto sets = readUserSpace (copy, [&] (const juce::String&, const std::string&) { ++presets; return juce::String ("p"); }, {});
            CHECK (presets == 2 && sets.size() == 2 && sets[1].number == 2 && sets[1].name == "NEW");
            CHECK (sets[1].slots.size() == 1 && sets[1].slots.count (0) == 1 && sets[0].slots.size() == 2);
            CHECK_THROWS (addSetsToUserSpace (junkFile (temp), temp.getChildFile ("no.m1u"), { more }, juce::Time::getCurrentTime()));
            CHECK (! temp.getChildFile ("no.m1u").exists());                                              // no half-made copy
        }
        {
            // Naming the new User Space, and the new sets
            juce::String extraId;
            for (const auto& [id, entry] : lib.entries()) if (entry.name == "EXTRA") extraId = id;
            PerformanceSet one;
            one.name = "BASSES";
            one.slots[0] = { e.id, "PAD" };
            one.slots[1] = { extraId, "EXTRA" };                                                         // not in the User Space
            PerformanceSet favs;
            favs.name = setplan::favoritesName;
            favs.slots[0] = { e.id, "PAD" };
            lib.setPlan ({ one, favs });
            lib.renamePlanned (0, "  my bass set ");
            CHECK (lib.plan()[0].name == "MY BASS SET");
            CHECK_THROWS (lib.renamePlanned (0, "   "));
            CHECK_THROWS (lib.renamePlanned (1, "NOPE"));                                                // follows the favorites
            CHECK (Library::suggestedUserSpaceFile (file).getFileName() == "MY ONE #1 NEW SETS.m1u" || Library::suggestedUserSpaceFile (file).getFileName().endsWith (" 2.m1u"));
            AddedSets added;
            const auto target = temp.getChildFile ("Chosen name");                                       // no extension given
            const auto first = lib.writeUserSpaceWithPlan (file, target, added);
            CHECK (first.getFileName() == "Chosen name.m1u" && first.existsAsFile() && added.sets == 2);
            CHECK (added.numbers == std::vector<int> ({ 2, 3 }) && lib.plan()[0].onOne == 2 && lib.plan()[1].onOne == 3);   // remembered, so presets can be called up
            {
                Library again2 (lib2);
                CHECK (again2.plan()[0].onOne == 2);                                                             // and kept
            }
            CHECK (added.presetsAdded == 1 && added.clashes == 0 && added.missing == 0 && added.checks >= 8);
            const auto size = first.getSize();
            first.replaceWithText ("old");
            lib.writeUserSpaceWithPlan (file, first, added);                                             // replaces what is there
            CHECK (first.getSize() == size && ! temp.getChildFile ("Chosen name.m1u.partial").exists());
            CHECK_THROWS (lib.writeUserSpaceWithPlan (file, file, added));                               // never the original
            CHECK_THROWS (lib.writeUserSpaceWithPlan (junkFile (temp), temp.getChildFile ("bad.m1u"), added));
            CHECK (! temp.getChildFile ("bad.m1u").exists() && ! temp.getChildFile ("bad.m1u.partial").exists());
            std::vector<juce::String> names;
            const auto back = readUserSpace (first, [&] (const juce::String& n, const std::string&) { names.push_back (n); return juce::String ("p"); }, {});
            CHECK (back[1].name == "MY BASS SET" && back[1].slots.size() == 2 && names.size() == 3 && names[2] == "EXTRA");
            // A different preset with a name that is already there is not written, and does not take its place
            const auto other = temp.getChildFile ("other.m1p");
            other.replaceWithText (sample ("PAD", "100.0"), false, false, "\n");
            lib.commit (Library::prepareImport (lib.presetsDir(), { other.getFullPathName() }, lib.ids()));
            juce::String otherId;
            for (const auto& [id, entry] : lib.entries()) if (entry.name == "PAD" && id != e.id) otherId = id;
            CHECK (otherId.isNotEmpty());
            PerformanceSet clash;
            clash.name = "CLASH";
            clash.slots[0] = { otherId, "PAD" };
            clash.slots[1] = { e.id, "PAD" };
            const auto clashCopy = temp.getChildFile ("clash.m1u");
            const auto result = addSetsToUserSpace (file, clashCopy, { clash }, juce::Time::getCurrentTime(),
                                                    [&] (const juce::String& id) { return lib.preset (id).serialize(); });
            CHECK (result.clashes == 1 && result.slots == 1 && result.presetsAdded == 0);
            auto moved = lib.plan();
            moved[0].slots.erase (1);                                                                          // changing a set means it is no longer what was written
            lib.setPlan (moved);
            CHECK (lib.plan()[0].onOne == 0 && lib.plan()[1].onOne == 3);
            {
                // Reading the written User Space back tells a library which of its new sets are on the One
                const auto root3 = temp.getChildFile ("lib3");
                Library lib3 (root3);
                lib3.commit (Library::prepareImport (lib3.presetsDir(), { file.getFullPathName() }, lib3.ids()));
                PerformanceSet fav3;
                fav3.name = setplan::favoritesName;
                fav3.slots[0] = { e.id, "PAD" };
                lib3.setPlan ({ fav3 });
                CHECK (lib3.plan()[0].onOne == 0);
                lib3.commit (Library::prepareImport (lib3.presetsDir(), { first.getFullPathName() }, lib3.ids()));
                CHECK (lib3.plan()[0].onOne == 3 && lib3.sets().size() == 3);
            }
        }
        auto stopped = Library::prepareImport (lib.presetsDir(), { file.getFullPathName() }, {}, [] (double p) { return p <= 0.0; });
        CHECK (stopped.cancelled && ! stopped.sets);
        const auto junk = temp.getChildFile ("junk.m1u");
        junk.replaceWithText ("not a database");
        CHECK (Library::prepareImport (lib.presetsDir(), { junk.getFullPathName() }, {}).failed.size() == 1);
    }
    // New sets by sound
    {
        std::map<juce::String, Entry> all;
        const auto add = [&] (const juce::String& name, const juce::String& category, const juce::String& mood, bool favorite = false)
        {
            Entry e;
            e.id = "id" + juce::String (all.size()).paddedLeft ('0', 4);
            e.name = name; e.category = category; e.mood = mood; e.favorite = favorite;
            all[e.id] = e;
            return e.id;
        };
        for (int i = 0; i < 70; ++i) add ("PAD " + juce::String (i), "PAD", i % 2 ? "DARK" : "BRIGHT");
        const auto razor = add ("RAZOR LEAD", "MODERN", "");
        const auto star = add ("FRETFUL BASS", "CLASSIC", "", true);
        add ("INIT", "", "");
        add ("FLUTE", "WINDS", "");
        add ("HORN", "BRASS", "");
        auto plan = setplan::build (all);
        const auto named = [&] (const juce::String& n) -> PerformanceSet&
        { return *std::find_if (plan.begin(), plan.end(), [&] (auto& s) { return s.name == n; }); };
        int total = 0;
        for (size_t i = 0; i < plan.size(); ++i) { CHECK (plan[i].number == (int) i + 1); total += (int) plan[i].slots.size(); }
        CHECK (total == 74 + 1);                             // all but INIT, plus one favorite
        CHECK (named ("PADS").slots.size() == 64 && named ("PADS 2").slots.size() == 6);
        CHECK (named ("PADS").slots[0].name == "PAD 0" && named ("PADS 2").slots[5].name == "PAD 69");
        CHECK (named ("LEADS").slots[0].id == razor && named ("BASSES").slots[0].id == star);
        CHECK (named ("BRASS + WINDS").slots[0].name == "HORN" && named ("BRASS + WINDS").slots[8].name == "FLUTE");
        CHECK (named (setplan::favoritesName).slots[0].id == star);
        CHECK (setplan::missing (plan, all).empty());
        const auto extra = add ("BOUGHT", "LEADS", "", true);
        const auto more = setplan::missing (plan, all);
        CHECK (more.size() == 1 && more[0].slots.at (0).id == extra && more[0].number == plan.back().number + 1);
        all[star].favorite = false;
        setplan::updateFavorites (plan, all);
        CHECK (named (setplan::favoritesName).slots.size() == 1 && named (setplan::favoritesName).slots[0].id == extra);

        const auto root = temp.getChildFile ("plan");
        { Library lib (root); lib.setPlan (plan); }
        Library lib (root);
        CHECK (lib.plan().size() == plan.size() && lib.plan()[0].name == "PADS" && lib.plan()[0].slots.size() == 64);
    }
    // Optional: a real User Space (ONELIB_USERSPACE=path) gets a set made of its first presets, written to a copy in ONELIB_USERSPACE_OUT
    if (const char* real = std::getenv ("ONELIB_USERSPACE"))
    {
        PerformanceSet set;
        set.name = "CHECK";
        std::vector<juce::String> names;
        readUserSpace (juce::File (real), [&] (const juce::String& n, const std::string&) { names.push_back (n); return juce::String ("p"); }, {});
        for (int i = 0; i < 64 && i < (int) names.size(); ++i) set.slots[i] = { "p", names[(size_t) i] };
        const auto out = juce::File (std::getenv ("ONELIB_USERSPACE_OUT"));
        const auto added = addSetsToUserSpace (juce::File (real), out, { set }, juce::Time::getCurrentTime());
        CHECK (added.sets == 1 && added.slots == juce::jmin (64, (int) names.size()));
        // ONELIB_PACKS=folder: presets the User Space doesn't have are added to it as well
        if (const char* packs = std::getenv ("ONELIB_PACKS"))
        {
            PerformanceSet fresh;
            fresh.name = "PACKS";
            int slot = 0;
            for (const auto& f : juce::File (packs).findChildFiles (juce::File::findFiles, true, "*.m1p"))
            {
                if (slot >= 64) break;
                fresh.slots[slot++] = { f.getFullPathName(), Preset::parse (f.loadFileAsString().toStdString()).text ("/meta/name") };
            }
            const auto out2 = juce::File (std::getenv ("ONELIB_USERSPACE_OUT2"));
            const auto more = addSetsToUserSpace (juce::File (real), out2, { fresh }, juce::Time::getCurrentTime(), [] (const juce::String& path)
            {
                juce::MemoryBlock b;
                juce::File (path).loadFileAsData (b);
                return std::string (static_cast<const char*> (b.getData()), b.getSize());
            });
            std::cout << "packs: " << more.slots << " slots, " << more.presetsAdded << " presets added, " << more.clashes << " clashes, " << more.checks << " checks\n";
            CHECK (more.slots == slot && more.presetsAdded == slot && more.clashes == 0);
        }
    }
    temp.deleteRecursively();

    for (int i = 1; i < argc; ++i)
    {
        juce::MemoryBlock b;
        juce::File (juce::String (argv[i])).loadFileAsData (b);
        const std::string bytes (static_cast<const char*> (b.getData()), b.getSize());
        const auto real = Preset::parse (bytes);
        CHECK (real.serialize() == bytes);
        for (const auto& line : juce::StringArray::fromLines (juce::String (bytes)))
        {
            const auto v = line.fromFirstOccurrenceOf (" ", false, false).replace (" #raw", "").toStdString();
            if (v.find ('.') != std::string::npos && v.find_first_not_of ("0123456789.-e") == std::string::npos)
                CHECK (std::strtof (m1p::formatNumber (std::strtod (v.c_str(), nullptr)).c_str(), nullptr) == std::strtof (v.c_str(), nullptr));
        }
        int shown = 0;
        for (const auto& q : m1p::params()) shown += real.has (m1p::paramKey (1, q));
        CHECK (shown == (int) m1p::params().size());
    }

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}

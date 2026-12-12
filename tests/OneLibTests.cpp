// Offline tests. Uses a made-up preset in the One's format, so no real preset has to be committed.
// Optionally pass real .m1p files to check that each one survives a round trip byte for byte.
#include "../Source/Library.h"
#include <iostream>

static int checks = 0, failures = 0;
#define CHECK(x) do { ++checks; if (! (x)) { ++failures; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (false)
#define CHECK_THROWS(x) do { bool threw = false; try { x; } catch (const m1p::Error&) { threw = true; } ++checks; \
    if (! threw) { ++failures; std::cout << "FAIL line " << __LINE__ << ": no error from " #x "\n"; } } while (false)

static const std::string cutoff = "/p/part/t/1/p/fb/p";

static std::string sample (const std::string& name, const std::string& cut = "135.0760040283203")
{
    return "/meta/name \"" + name + "\"\n/meta/comment \"\"\n/meta/category \"BASS\"\n/meta/mood \"\"\n/meta/group \"\"\n"
           "/meta/synth1name \"INIT\"\n/meta/synth2name \"INIT\"\n/meta/synth3name \"INIT\"\n/p/version 14\n"
           "/p/part/t/1/en true\n/p/part/t/1/a/chord/ofs null\n/p/part/t/1/p/fm/route [3, 1]\n"
           + cutoff + " " + cut + "\n/p/part/t/1/p/o1/oct 0\n/p/part/t/1/p/o1/fo 0.0 #raw\n/p/part/t/2/en false\n/p/part/t/3/en false\n";
}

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
        CHECK (lib.duplicatesOf (*lib.find (a)) == juce::StringArray ("B"));
        lib.annotate (a, true, "Live, live ,,Pads", "for the encore");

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
        CHECK (lib.find (a)->favorite && lib.find (a)->tags == juce::StringArray ("live", "pads") && lib.find (a)->notes == "for the encore");
        lib.remove (copy);
        CHECK (lib.entries().size() == 2 && ! lib.presetFile (copy).exists());
    }
    root.getChildFile ("index.json").replaceWithText ("{ broken");
    {
        Library lib (root);
        CHECK (lib.entries().size() == 2 && lib.warning().isNotEmpty());
        CHECK (root.getChildFile ("index damaged.json").existsAsFile());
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

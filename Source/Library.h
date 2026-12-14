// The preset library on this computer.
//   ~/Library/Application Support/OneLib/Presets/<id>.m1p   preset files, never modified once written
//   ~/Library/Application Support/OneLib/index.json         searchable details, favorites, tags, notes
// Edits always become a new preset. Set ONELIB_LIBRARY_ROOT to use a different folder.
#pragma once
#include "Params.h"
#include "UserSpace.h"
#include <atomic>
#include <map>

struct Entry
{
    struct Synth { juce::String name; bool enabled = false; };

    juce::String id, name, category, mood, group, comment, source, editedFrom, notes;
    juce::String type;                       // SINGLE, MULTI, LAYER or SPLIT
    juce::String sound;                      // equal for presets that differ only in name and labels
    int formatVersion = 0;
    std::array<Synth, 3> synths;
    juce::StringArray tags;
    bool favorite = false;
    bool thumbsDown = false;                 // marked for removal from a Performance Set
    juce::Time added;

    juce::String synthNames() const;         // enabled synths, comma separated
    juce::var toVar() const;
    static std::optional<Entry> fromVar (const juce::var&);
};

class Library
{
public:
    using Error = m1p::Error;
    struct Stats
    {
        int presets = 0, favorites = 0, thumbsDown = 0, tagged = 0;
        int sameSound = 0;                                           // presets that share their sound with another
        int inSets = 0, setsUsed = 0, slotsFilled = 0, planned = 0;  // on the One, and new sets
        std::vector<std::pair<juce::String, int>> types, categories; // types in the One's order, categories by count
        int all = 0, inUserSpace = 0;                                // presets in the library, and how many of those are in the User Space
        juce::String userSpaceFile;                                  // empty if no User Space has been read
        juce::String scope;                                          // userSpaceFile if only the User Space was counted, else empty
    };
    Stats stats (bool userSpaceOnly = false) const;                  // of the whole library, or the User Space last read

    struct Import
    {
        int found = 0, alreadyHad = 0;
        std::vector<Entry> added;
        std::vector<std::pair<juce::String, juce::String>> failed;   // file, reason
        std::optional<std::vector<PerformanceSet>> sets;             // present if a User Space was read
        std::set<juce::String> userSpaceIds;                         // the presets in it, whether or not they were new
        juce::String userSpaceFile;
        juce::File userSpacePath;
        bool cancelled = false;
    };

    explicit Library (juce::File root = defaultRoot());
    static juce::File defaultRoot();

    const std::map<juce::String, Entry>& entries() const { return items; }
    const Entry* find (const juce::String& id) const;
    m1p::Preset preset (const juce::String& id) const;               // throws Error
    juce::File presetFile (const juce::String& id) const { return presetsDir().getChildFile (id + ".m1p"); }
    juce::StringArray duplicatesOf (const Entry&) const;             // names
    const std::vector<PerformanceSet>& sets() const { return performanceSets; }   // from the latest User Space
    const std::vector<PerformanceSet>& plan() const { return plannedSets; }       // new sets, not on the One yet
    void setPlan (std::vector<PerformanceSet>);
    juce::StringArray slotsOf (const juce::String& id) const;        // "A1", or "2:A1" if several sets are in use
    juce::String warning() const { return startupWarning; }

    // Import in two steps: prepare only adds preset files, so it can run on a worker thread;
    // commit updates the library and belongs on the message thread.
    static Import prepareImport (const juce::File& presetsDir, const juce::StringArray& paths,
                                 const std::set<juce::String>& known,
                                 std::function<bool (double)> progress = {});   // return false to cancel
    void commit (const Import&);
    juce::File presetsDir() const { return root.getChildFile ("Presets"); }
    std::set<juce::String> ids() const;

    void annotate (const juce::String& id, bool favorite, bool thumbsDown, const juce::String& tags, const juce::String& notes);
    juce::String saveCopy (const juce::String& id, const std::map<std::string, juce::String>& meta,
                           const std::map<std::string, double>& params);        // returns the new id
    void remove (const juce::String& id);                                       // moves the file to the Trash
    juce::StringArray exportTo (const juce::StringArray& ids, const juce::File& folder) const; // never overwrites

    // Writes a copy of a User Space, as the file named, with the new sets added. A file already there is replaced,
    // but never the original. Returns the file written. Throws if the new sets are empty or the file can't be made.
    juce::File writeUserSpaceWithPlan (const juce::File& original, juce::File target, AddedSets& added) const;
    juce::File rememberedUserSpace() const { return userSpacePath; }       // {} if none
    void rememberUserSpace (const juce::File& f) { userSpacePath = f; save(); }
    static juce::File suggestedUserSpaceFile (const juce::File& original);   // "<name> NEW SETS.m1u" beside it, not yet taken

    void renamePlanned (int index, const juce::String& name);               // names are capitals, as on the One

    bool useTrash = true;                                                       // tests: delete instead

private:
    void save() const;
    void indexSlots();

    juce::File root;
    std::map<juce::String, Entry> items;
    std::vector<PerformanceSet> performanceSets, plannedSets;
    std::set<juce::String> userSpaceIds;                             // presets in the User Space last read
    juce::String userSpaceFile;
    juce::File userSpacePath;                                        // where it was read from; it may not be there any more
    std::map<juce::String, juce::StringArray> slots;
    juce::String startupWarning;
};

// Reads a Moog One User Space export (.m1u). It is an SQLite database holding every preset, plus the
// Performance Sets: up to 128 lists of 64 slots, banks A-H by presets 1-8.
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct PerformanceSet
{
    static constexpr int numSlots = 64;
    struct Slot { juce::String id, name; };              // id in the OneLib library

    int number = 0;
    int onOne = 0;                                       // a new set's number on the One, once written into a User Space; 0 if not
    juce::String name, notes;
    std::map<int, Slot> slots;                           // 0 = A1 ... 63 = H8

    static juce::String slotName (int slot);             // "A1"
    juce::var toVar() const;
    static PerformanceSet fromVar (const juce::var&);
};

struct AddedSets
{
    int sets = 0, slots = 0, missing = 0, presetsAdded = 0, clashes = 0, checks = 0;
    juce::StringArray names;
    std::vector<int> numbers;                            // for each set given: its number in the copy, or 0 if it was left out
};

// Writes a copy of a User Space with more Performance Sets in it, numbered after the ones it has. The presets
// are found in the copy by name, which the One keeps unique. Sets with nothing to put in them are left out. The original is
// not touched, and the copy must not exist yet. Importing the copy on the One replaces everything on it.
// Throws m1p::Error, leaving no copy behind.
//
// presetBytes, if given, returns the .m1p text for a library id. A slot's preset that the User Space doesn't have is then
// added to it, with its labels. A preset whose name is already taken by a different preset is left out and counted in clashes.
// Without it, such a slot is left empty and counted in missing. Several checks run on the result (counted in checks).
AddedSets addSetsToUserSpace (const juce::File& original, const juce::File& copy, const std::vector<PerformanceSet>& sets, juce::Time now,
                              const std::function<std::string (const juce::String& id)>& presetBytes = {});

// Calls addPreset with the bytes of each preset, the same as the One's own .m1p export would contain.
// It returns the preset's library id, or {} if it could not be added. Opens the file read-only.
// onProgress returns false to cancel. Throws m1p::Error if the file can't be read.
std::vector<PerformanceSet> readUserSpace (const juce::File&,
                                           const std::function<juce::String (const juce::String& name, const std::string& bytes)>& addPreset,
                                           const std::function<bool (double)>& onProgress);

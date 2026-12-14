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
    juce::String name, notes;
    std::map<int, Slot> slots;                           // 0 = A1 ... 63 = H8

    static juce::String slotName (int slot);             // "A1"
    juce::var toVar() const;
    static PerformanceSet fromVar (const juce::var&);
};

struct AddedSets { int sets = 0, slots = 0, missing = 0; juce::StringArray names; };

// Writes a copy of a User Space with more Performance Sets in it, numbered after the ones it has. The presets
// are found in the copy by name, which the One keeps unique, so no preset is added. A slot whose preset is not
// there is left empty and counted in missing. Sets with nothing to put in them are left out. The original is
// not touched, and the copy must not exist yet. Importing the copy on the One replaces everything on it.
// Throws m1p::Error, leaving no copy behind.
AddedSets addSetsToUserSpace (const juce::File& original, const juce::File& copy, const std::vector<PerformanceSet>& sets, juce::Time now);

// Calls addPreset with the bytes of each preset, the same as the One's own .m1p export would contain.
// It returns the preset's library id, or {} if it could not be added. Opens the file read-only.
// onProgress returns false to cancel. Throws m1p::Error if the file can't be read.
std::vector<PerformanceSet> readUserSpace (const juce::File&,
                                           const std::function<juce::String (const juce::String& name, const std::string& bytes)>& addPreset,
                                           const std::function<bool (double)>& onProgress);

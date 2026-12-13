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

// Calls addPreset with the bytes of each preset, the same as the One's own .m1p export would contain,
// and the preset's id in the One's database.
// It returns the preset's library id, or {} if it could not be added. Opens the file read-only.
// onProgress returns false to cancel. Throws m1p::Error if the file can't be read.
std::vector<PerformanceSet> readUserSpace (const juce::File&,
                                           const std::function<juce::String (const juce::String& name, const std::string& bytes, juce::int64 oneId)>& addPreset,
                                           const std::function<bool (double)>& onProgress);

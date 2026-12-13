// Writes one Performance Set as a .m1f file, the form the One exports a single set in. Layout seen in two
// exports from the One (firmware 1.8.2), each of which this reproduces byte for byte:
//   [ [setNumber, order, "Mon dd yyyy hh:mm", name, notes, [[setNumber, bank 1-8, preset 1-8, presetId], ...]],
//     [[presetId, "<the .m1p text>"], ...],
//     1 ]
// Pretty-printed JSON, two-space indent, CRLF line ends, no newline at the end. Not yet tried on a One.
#pragma once
#include "UserSpace.h"

namespace setfile
{
// presetBytes returns the .m1p text for a library id. Presets used in more than one slot are stored once.
// Throws whatever presetBytes throws.
std::string write (const PerformanceSet&, int setNumber, juce::Time when,
                   const std::function<std::string (const juce::String& id)>& presetBytes);

// "Apr 19 2008 21:45"
juce::String stamp (juce::Time);
} // namespace setfile
